#include "doctest/doctest.h"

#include "misc/TestUtilities.h"
#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/UserClockSource.h"
#include "quill/sinks/FileSink.h"

#include <chrono>
#include <csignal>
#include <cstddef>
#include <cstdint>
#include <string>
#include <thread>
#include <utility>
#include <vector>

using namespace quill;

namespace
{
/** A clock of wall time, such as a PTP clock, that runs a minute ahead of the system time */
class SignalHandlerAheadClock : public UserClockSource
{
public:
  uint64_t now() const noexcept override
  {
    return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(
                                   (std::chrono::system_clock::now() + std::chrono::minutes{1}).time_since_epoch())
                                   .count());
  }

  TimestampType timestamp_type() const noexcept override
  {
    return TimestampType::WallClockNanoseconds;
  }
};
} // namespace

/**
 * For a signal handler, the backend thread writes the records that were logged before the handler
 * asked, whatever their timestamps and whichever thread logged them. Here the clock of the logger
 * runs a minute ahead of the system time, and the thread that receives the signal is not the one
 * that logged: the records are in the file, before the message of the handler, when the handler
 * returns. The message has the time of the last record and not the system time, which is a minute
 * behind it.
 */
TEST_CASE("signal_handler_clock_ahead")
{
  static constexpr char const* filename = "signal_handler_clock_ahead.log";
  static std::string const logger_name = "signal_handler_clock_ahead_logger";
  static constexpr size_t number_of_messages = 100;

  // The pattern writes the time first, in 18 characters
  static constexpr size_t time_length = 18;

  SignalHandlerOptions signal_handler_options{};
  signal_handler_options.catchable_signals = std::vector<int>{SIGABRT};
  signal_handler_options.timeout_seconds = 40;
  Backend::start(BackendOptions{}, signal_handler_options);

  // To keep the test running, the handler does not raise the signal again
  detail::SignalHandlerContext::instance().should_reraise_signal.store(false);

  auto file_sink = Frontend::create_or_get_sink<FileSink>(
    filename,
    []()
    {
      FileSinkConfig cfg;
      cfg.set_open_mode('w');
      return cfg;
    }(),
    FileEventNotifier{});

  SignalHandlerAheadClock ahead_clock;
  Logger* logger = Frontend::create_or_get_logger(logger_name, std::move(file_sink),
                                                  PatternFormatterOptions{"%(time) %(message)"},
                                                  ClockSource::custom(ahead_clock));

  for (size_t i = 0; i < number_of_messages; ++i)
  {
    LOG_INFO(logger, "Logged before the signal {}", i);
  }

  // A thread that has never logged receives the signal
  std::thread signalled_thread{[]()
                               {
#if defined(_WIN32)
                                 // On Windows the signal handler is installed on each thread
                                 quill::init_signal_handler();
#endif

                                 std::raise(SIGABRT);
                               }};
  signalled_thread.join();

  // Without a flush: the handler returned after the backend thread wrote and flushed them
  std::vector<std::string> const file_contents = testing::file_contents(filename);
  std::string const expected_signal_message =
    "Received signal: SIGABRT (signum: " + std::to_string(SIGABRT) + ")";

  REQUIRE_EQ(file_contents.size(), number_of_messages + 1);

  for (size_t i = 0; i < number_of_messages; ++i)
  {
    std::string const expected_message = "Logged before the signal " + std::to_string(i);
    REQUIRE_EQ(file_contents[i].substr(time_length + 1), expected_message);
  }

  REQUIRE_EQ(file_contents[number_of_messages].substr(time_length + 1), expected_signal_message);
  REQUIRE_EQ(file_contents[number_of_messages].substr(0, time_length),
             file_contents[number_of_messages - 1].substr(0, time_length));

  // The backend reads the clock until the logger is removed
  logger->flush_log();
  Frontend::remove_logger_blocking(logger);

  Backend::stop();
  REQUIRE_FALSE(Backend::is_running());

  testing::remove_file(filename);
}
