#include "doctest/doctest.h"

#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/core/LoggerBase.h"
#include "quill/core/LoggerManager.h"
#include "quill/sinks/Sink.h"

#include <atomic>
#include <chrono>
#include <csignal>
#include <cstddef>
#include <string>
#include <thread>
#include <vector>

using namespace quill;

namespace
{
/** Counts the records that had been written when the backend thread last flushed */
class SignalHandlerLoggersLockSink final : public Sink
{
public:
  void write_log(LogRecord const& /* record */) override { ++_written_records; }

  void flush_sink(SinkFlushReason reason) override
  {
    if (reason == SinkFlushReason::Explicit)
    {
      flushed_records.store(_written_records);
    }
  }

  std::atomic<size_t> flushed_records{0};

private:
  size_t _written_records{0};
};
} // namespace

/**
 * A thread that is creating, removing or looking up a logger holds the lock of the loggers, and
 * a signal can stop it there. The backend thread needs that lock to find the logger that takes
 * the message of the handler, so it flushes the records before it looks for the logger: they are
 * flushed while the lock is still held. The message follows when the lock is released.
 */
TEST_CASE("signal_handler_loggers_lock")
{
  static std::string const logger_name = "signal_handler_loggers_lock_logger";
  static constexpr size_t number_of_messages = 100;

  SignalHandlerOptions signal_handler_options{};
  signal_handler_options.catchable_signals = std::vector<int>{SIGABRT};
  signal_handler_options.timeout_seconds = 40;
  Backend::start(BackendOptions{}, signal_handler_options);

  // To keep the test running, the handler does not raise the signal again
  detail::SignalHandlerContext::instance().should_reraise_signal.store(false);

#if defined(_WIN32)
  // On Windows the signal handler is installed on each thread
  quill::init_signal_handler();
#endif

  auto sink =
    Frontend::create_or_get_sink<SignalHandlerLoggersLockSink>("signal_handler_loggers_lock_sink");
  Logger* logger = Frontend::create_or_get_logger(logger_name, sink);

  // After its first record the backend writes the records of the logger without that lock
  LOG_INFO(logger, "Logged before the lock is held");
  logger->flush_log();

  std::atomic<bool> lock_is_held{false};
  std::atomic<bool> flushed_while_lock_is_held{false};

  std::thread lock_holder{[&sink, &lock_is_held, &flushed_while_lock_is_held]()
                          {
                            detail::LoggerManager::instance().for_each_logger(
                              [&sink, &lock_is_held, &flushed_while_lock_is_held](detail::LoggerBase const*)
                              {
                                lock_is_held.store(true);

                                for (int attempt = 0; attempt < 20'000; ++attempt)
                                {
                                  if (sink->flushed_records.load() == (number_of_messages + 1))
                                  {
                                    flushed_while_lock_is_held.store(true);
                                    break;
                                  }

                                  std::this_thread::sleep_for(std::chrono::milliseconds{1});
                                }

                                return true;
                              });
                          }};

  while (!lock_is_held.load())
  {
    std::this_thread::yield();
  }

  for (size_t i = 0; i < number_of_messages; ++i)
  {
    LOG_INFO(logger, "Logged while the lock is held {}", i);
  }

  CHECK_EQ(std::raise(SIGABRT), 0);
  lock_holder.join();

  REQUIRE(flushed_while_lock_is_held.load());

  // The handler returned after the backend thread wrote and flushed its message as well
  REQUIRE_EQ(sink->flushed_records.load(), number_of_messages + 2);

  logger->flush_log();
  Frontend::remove_logger(logger);

  Backend::stop();
  REQUIRE_FALSE(Backend::is_running());
}
