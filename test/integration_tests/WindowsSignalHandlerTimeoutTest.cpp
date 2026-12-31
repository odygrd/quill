#include "doctest/doctest.h"

#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/sinks/Sink.h"

#include <atomic>
#include <chrono>
#include <string>
#include <thread>

using namespace quill;

/** Keeps the backend thread in a write until the test releases it, like a disk that does not answer */
class StuckSink final : public Sink
{
public:
  void write_log(LogRecord const&) override
  {
    is_writing.store(true);

    while (!is_released.load())
    {
      std::this_thread::sleep_for(std::chrono::milliseconds{1});
    }
  }

  void flush_sink(SinkFlushReason) override {}

  std::atomic<bool> is_writing{false};
  std::atomic<bool> is_released{false};
};

/***/
static bool wait_for(std::atomic<bool> const& flag)
{
  auto const deadline = std::chrono::steady_clock::now() + std::chrono::seconds{20};

  while (!flag.load() && (std::chrono::steady_clock::now() < deadline))
  {
    std::this_thread::sleep_for(std::chrono::milliseconds{1});
  }

  return flag.load();
}

/**
 * A crash or Ctrl+C while the backend thread cannot answer: the handlers stop waiting for it after
 * SignalHandlerOptions::timeout_seconds, so that the program ends
 */
TEST_CASE("windows_signal_handler_timeout")
{
#if defined(_WIN32)
  SignalHandlerOptions signal_handler_options;
  signal_handler_options.timeout_seconds = 1;
  Backend::start(BackendOptions{}, signal_handler_options);

  std::string const name{"windows_signal_handler_timeout"};
  auto sink = Frontend::create_or_get_sink<StuckSink>(name);
  Logger* logger = Frontend::create_or_get_logger(name, sink);

  LOG_INFO(logger, "The backend thread does not return from this record");
  REQUIRE(wait_for(sink->is_writing));

  // On another thread, so that the test fails instead of hanging when the wait has no limit
  bool is_flushed{true};
  std::atomic<bool> is_returned{false};
  std::thread crashed_thread{[&]()
                             {
                               is_flushed = Backend::flush_from_exception_filter(EXCEPTION_ACCESS_VIOLATION);
                               is_returned.store(true);
                             }};

  CHECK(wait_for(is_returned));

  // The next console control handler gets the event, by default the one that ends the program
  if (is_returned.load())
  {
    CHECK_EQ(detail::on_console_signal(CTRL_C_EVENT), FALSE);
  }

  // Ends the wait when it has no limit
  sink->is_released.store(true);
  crashed_thread.join();
  CHECK_FALSE(is_flushed);

  Frontend::remove_logger_blocking(logger);
  Backend::stop();
#endif
}
