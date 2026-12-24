#include "doctest/doctest.h"

#include "misc/TestUtilities.h"
#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/Logger.h"
#include "quill/backend/SignalHandler.h"
#include "quill/core/Attributes.h"
#include "quill/core/PatternFormatterOptions.h"
#include "quill/sinks/FileSink.h"

#include <csignal>
#include <string>
#include <string_view>
#include <vector>

using namespace quill;

// Without a backend thread the thread in the signal handler writes the message of the handler
TEST_CASE("synchronous_backend_signal_handler")
{
#if QUILL_HAS_FEATURE(thread_sanitizer) || defined(__SANITIZE_THREAD__)
  // The thread sanitizer reports that the handler allocates
  return;
#else
  static constexpr char const* filename = "synchronous_backend_signal_handler.log";
  static std::string const signal_message =
    "Received signal: SIGABRT (signum: " + std::to_string(SIGABRT) + ")";

  SignalHandlerOptions signal_handler_options{};
  signal_handler_options.catchable_signals = std::vector<int>{SIGABRT};
  signal_handler_options.timeout_seconds = 40;

  BackendOptions backend_options;
  backend_options.synchronous = true;
  Backend::start(backend_options, signal_handler_options);

  // To keep the test running, the handler does not raise the signal again
  detail::SignalHandlerContext::instance().should_reraise_signal.store(false);

  bool flushed_in_sink{true};
  FileEventNotifier file_event_notifier;
  file_event_notifier.before_write = [&flushed_in_sink](std::string_view message)
  {
    if (message == "signal in the sink\n")
    {
      // A handler on this thread cannot wait for the message that this thread is writing
      flushed_in_sink = Backend::flush_from_signal_handler(SIGINT);

  #if !defined(_WIN32)
      std::raise(SIGABRT);
  #endif
    }

    return std::string{message};
  };

  auto file_sink = Frontend::create_or_get_sink<FileSink>(
    filename,
    []()
    {
      FileSinkConfig cfg;
      cfg.set_open_mode('w');
      return cfg;
    }(),
    file_event_notifier);

  Logger* logger = Frontend::create_or_get_logger("synchronous_backend_signal_handler_logger",
                                                  file_sink, PatternFormatterOptions{"%(message)"});

  std::vector<std::string> expected;

  LOG_INFO(logger, "before the signal");
  CHECK_EQ(std::raise(SIGABRT), 0);
  expected.insert(expected.end(), {"before the signal", signal_message});
  CHECK(testing::file_contents(filename) == expected);

  // The signal interrupts the thread while it writes: the handler runs when the message is written
  LOG_INFO(logger, "signal in the sink");
  CHECK_FALSE(flushed_in_sink);
  expected.emplace_back("signal in the sink");
  #if !defined(_WIN32)
  expected.push_back(signal_message);
  #endif
  CHECK(testing::file_contents(filename) == expected);

  // A handler of the application
  CHECK(Backend::flush_from_signal_handler());
  CHECK(Backend::flush_from_signal_handler(SIGINT));
  expected.push_back("Received signal: SIGINT (signum: " + std::to_string(SIGINT) + ")");
  CHECK(testing::file_contents(filename) == expected);

  Frontend::remove_logger(logger);
  Backend::stop();
  REQUIRE_FALSE(Backend::is_running());

  testing::remove_file(filename);
#endif
}
