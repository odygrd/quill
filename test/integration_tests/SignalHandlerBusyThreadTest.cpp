#include "doctest/doctest.h"

#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/UserClockSource.h"
#include "quill/backend/SignalHandlerFlush.h"
#include "quill/sinks/Sink.h"

#include <atomic>
#include <chrono>
#include <csignal>
#include <cstddef>
#include <cstdint>
#include <string>
#include <thread>
#include <vector>

using namespace quill;

namespace
{
/** A full queue blocks the thread that logs, so it logs as fast as the backend thread writes */
struct SignalHandlerBusyThreadFrontendOptions : FrontendOptions
{
  static constexpr QueueType queue_type = QueueType::BoundedBlocking;
  static constexpr size_t initial_queue_capacity = 4096;
};

using BusyThreadFrontend = FrontendImpl<SignalHandlerBusyThreadFrontendOptions>;
using BusyThreadLogger = LoggerImpl<SignalHandlerBusyThreadFrontendOptions>;

/** The time of a replay, which starts in the year 2000 and is not compared with the system time */
class SignalHandlerReplayClock final : public UserClockSource
{
public:
  uint64_t now() const noexcept override
  {
    return 946'684'800'000'000'000ull +
      static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(
                              std::chrono::steady_clock::now().time_since_epoch())
                              .count());
  }

  TimestampType timestamp_type() const noexcept override { return TimestampType::EpochNanoseconds; }
};

/**
 * Counts the records that are written before the message of the handler. Until then it is slower
 * than the thread that logs, which fills its queue again while the sink sleeps: the queue is
 * never empty when the backend thread reads it.
 */
class SignalHandlerBusyThreadSink final : public Sink
{
public:
  void write_log(LogRecord const& record) override
  {
    if (record.log_message == "Logged with the system clock")
    {
      ++status_records;
      status_written_before_signal.store(!signal_message_written.load());
      return;
    }

    if (signal_message_written.load(std::memory_order_relaxed))
    {
      return;
    }

    if (record.log_message.rfind("Received signal", 0) == 0)
    {
      signal_message_written.store(true);
      return;
    }

    uint64_t const written = records_written.fetch_add(1) + 1;
    if (written == 1)
    {
      // A new thread publishes a status line after the queue marks but before any refill.
      while (!status_logged.load())
      {
        std::this_thread::yield();
      }
    }

    if ((written % 16) == 0)
    {
      std::this_thread::sleep_for(std::chrono::milliseconds{1});
    }
  }

  void flush_sink(SinkFlushReason /* flush_reason */) override {}

  uint64_t status_records{0};
  std::atomic<uint64_t> records_written{0};
  std::atomic<bool> status_logged{false};
  std::atomic<bool> status_written_before_signal{false};
  std::atomic<bool> signal_message_written{false};
};
} // namespace

/**
 * A thread keeps logging without a pause while another thread receives a signal. Its logger has
 * the clock of a replay, so every record that it logs is older than the system time. The backend
 * thread writes the records that were logged before the handler asked and then the message of the
 * handler. It does not go on until the queue of the busy thread is empty, which it never is, so
 * the handler would wait until its alarm ends the process.
 *
 * While the backend thread writes them, a third thread logs with the system clock. The records of
 * the replay are older than that record for as long as they come, so the handler does not wait
 * for it either.
 */
TEST_CASE("signal_handler_busy_thread")
{
  static std::string const logger_name = "signal_handler_busy_thread_logger";

  SignalHandlerOptions signal_handler_options{};
  signal_handler_options.catchable_signals = std::vector<int>{SIGABRT};
  signal_handler_options.timeout_seconds = 40;

  // Hold the first poll until the request arrives. The first sink write then happens during
  // the drain. The small buffer forces it to refill while both other threads are logging.
  BackendOptions backend_options;
  backend_options.transit_event_buffer_initial_capacity = 16;
  backend_options.transit_events_soft_limit = 16;
  backend_options.transit_events_hard_limit = 16;
  backend_options.backend_worker_on_poll_begin = [first_poll = true]() mutable
  {
    if (first_poll)
    {
      while (detail::SignalHandlerFlushContext::instance().flush_requests.load() == 0)
      {
        std::this_thread::yield();
      }
      first_poll = false;
    }
  };
  Backend::start(backend_options, signal_handler_options);

  // To keep the test running, the handler does not raise the signal again
  detail::SignalHandlerContext::instance().should_reraise_signal.store(false);

#if defined(_WIN32)
  // On Windows the signal handler is installed on each thread
  quill::init_signal_handler();
#endif

  auto sink = BusyThreadFrontend::create_or_get_sink<SignalHandlerBusyThreadSink>(
    "signal_handler_busy_thread_sink");

  SignalHandlerReplayClock replay_clock;
  BusyThreadLogger* logger = BusyThreadFrontend::create_or_get_logger(
    logger_name, sink, PatternFormatterOptions{}, ClockSource::custom(replay_clock));

  BusyThreadLogger* system_clock_logger =
    BusyThreadFrontend::create_or_get_logger("signal_handler_busy_thread_system_clock_logger", sink);

  std::atomic<uint64_t> records_logged{0};
  std::atomic<bool> stop_busy_thread{false};

  std::thread busy_thread{[logger, &records_logged, &stop_busy_thread]()
                          {
                            for (uint64_t i = 0; !stop_busy_thread.load(std::memory_order_relaxed); ++i)
                            {
                              LOG_INFO(logger, "Logged without a pause {}", i);
                              records_logged.store(i + 1);
                            }
                          }};

  std::thread system_clock_thread{[system_clock_logger, sink, &stop_busy_thread]()
                                  {
                                    while ((sink->records_written.load() == 0) && !stop_busy_thread.load())
                                    {
                                      std::this_thread::yield();
                                    }

                                    LOG_INFO(system_clock_logger, "Logged with the system clock");
                                    sink->status_logged.store(true);
                                  }};

  // At least two buffers of records must be drained.
  while (records_logged.load() < 32)
  {
    std::this_thread::yield();
  }

  uint64_t const records_logged_before_signal = records_logged.load();

  std::raise(SIGABRT);

  // The busy thread is still logging here
  bool const signal_message_written = sink->signal_message_written.load();
  uint64_t const records_written = sink->records_written.load();

  stop_busy_thread.store(true);
  busy_thread.join();
  system_clock_thread.join();

  // The records that were logged before the signal are written before the message
  REQUIRE(signal_message_written);
  REQUIRE_FALSE(sink->status_written_before_signal.load());
  REQUIRE_GE(records_written, records_logged_before_signal);

  // The backend reads the clock until the logger is removed
  logger->flush_log();
  BusyThreadFrontend::remove_logger_blocking(logger);

  Backend::stop();
  REQUIRE_FALSE(Backend::is_running());
  REQUIRE_EQ(sink->status_records, 1u);
}
