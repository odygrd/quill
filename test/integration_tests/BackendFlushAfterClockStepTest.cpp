#include "doctest/doctest.h"

#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/Logger.h"
#include "quill/UserClockSource.h"
#include "quill/sinks/Sink.h"

#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <thread>

using namespace quill;

namespace
{
/** Wall time with an offset, which the test sets back as a time synchronisation can */
class FlushAfterClockStepClock final : public UserClockSource
{
public:
  uint64_t now() const noexcept override
  {
    auto const time = std::chrono::system_clock::now().time_since_epoch() +
      std::chrono::hours{_offset_hours.load(std::memory_order_relaxed)};
    return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(time).count());
  }

  /** Only the backend asks, when it reads a record */
  TimestampType timestamp_type() const noexcept override
  {
    read_by_backend.store(true);
    return TimestampType::WallClockNanoseconds;
  }

  void set_offset(std::chrono::hours offset)
  {
    _offset_hours.store(offset.count(), std::memory_order_relaxed);
  }

  mutable std::atomic<bool> read_by_backend{false};

private:
  std::atomic<int64_t> _offset_hours{0};
};

/** Counts the records the backend writes */
class FlushAfterClockStepSink final : public Sink
{
public:
  void write_log(LogRecord const& /* record */) override { ++records; }

  void flush_sink(SinkFlushReason /* flush_reason */) override {}

  size_t records{0};
};
} // namespace

/**
 * After the wall clock steps back, each record that another thread keeps logging waits for its
 * grace period, and the backend sleeps between polls. A flush requested before the step does not
 * wait for the clock to catch up.
 */
TEST_CASE("backend_flush_after_clock_step")
{
  BackendOptions backend_options;
  backend_options.transit_events_soft_limit = 1;
  backend_options.log_timestamp_ordering_grace_period = std::chrono::milliseconds{10};
  backend_options.sleep_duration = std::chrono::milliseconds{10};
  Backend::start(backend_options);

  auto sink =
    Frontend::create_or_get_sink<FlushAfterClockStepSink>("backend_flush_after_clock_step_sink");

  FlushAfterClockStepClock clock;
  clock.set_offset(std::chrono::hours{1});
  Logger* logger =
    Frontend::create_or_get_logger("backend_flush_after_clock_step_logger", sink,
                                   PatternFormatterOptions{"%(message)"}, ClockSource::custom(clock));
  logger->set_log_level(LogLevel::Info);

  std::atomic<bool> flushed{false};
  std::thread flush_thread{[logger, &flushed]()
                           {
                             logger->flush_log();
                             flushed.store(true);
                           }};

  // Step back once the backend has read the flush request
  auto const deadline = std::chrono::steady_clock::now() + std::chrono::seconds{10};
  while (!clock.read_by_backend.load() && (std::chrono::steady_clock::now() < deadline))
  {
    std::this_thread::yield();
  }
  clock.set_offset(std::chrono::hours{0});

  // Log between the backend's 10 ms sleeps, so that a sleep can end with a new eligible record
  std::this_thread::sleep_for(std::chrono::milliseconds{4});

  size_t after_step_records{0};
  while (!flushed.load() && (std::chrono::steady_clock::now() < deadline))
  {
    LOG_INFO(logger, "after step");
    ++after_step_records;
    std::this_thread::sleep_for(std::chrono::milliseconds{10});
  }
  bool const flushed_while_logging = flushed.load();

  flush_thread.join();
  Frontend::remove_logger(logger);
  Backend::stop();

  REQUIRE(flushed_while_logging);
  REQUIRE_EQ(sink->records, after_step_records);
}
