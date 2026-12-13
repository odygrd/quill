#include "doctest/doctest.h"

#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/Logger.h"
#include "quill/UserClockSource.h"
#include "quill/sinks/Sink.h"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <string>
#include <thread>
#include <vector>

using namespace quill;

namespace
{
/** Wall time with an offset, which the test sets back as a time synchronisation can */
class BatchGracePeriodStepClock final : public UserClockSource
{
public:
  uint64_t now() const noexcept override
  {
    auto const time = std::chrono::system_clock::now().time_since_epoch() +
      std::chrono::milliseconds{_offset_ms.load(std::memory_order_relaxed)};
    return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(time).count());
  }

  TimestampType timestamp_type() const noexcept override
  {
    return TimestampType::WallClockNanoseconds;
  }

  void set_offset(std::chrono::milliseconds offset)
  {
    _offset_ms.store(offset.count(), std::memory_order_relaxed);
  }

private:
  std::atomic<int64_t> _offset_ms{0};
};

/** Keeps the records in the order the backend writes them */
class BatchGracePeriodStepSink final : public Sink
{
public:
  void write_log(LogRecord const& record) override { records.emplace_back(record.log_message); }

  void flush_sink(SinkFlushReason /* flush_reason */) override {}

  std::vector<std::string> records;
};
} // namespace

/**
 * After the wall clock steps back, the record of another thread waits for its grace period and
 * holds every newer record of a batch. A record logged before the step, past its own grace
 * period, does not wait for the clock to catch up, also when the batch writes an earlier record.
 */
TEST_CASE("backend_batch_grace_period_clock_step")
{
  static constexpr std::chrono::milliseconds grace_period{200};

  // Each poll that finds a cached record writes it as a batch
  BackendOptions backend_options;
  backend_options.transit_events_soft_limit = 1;
  backend_options.log_timestamp_ordering_grace_period = grace_period;

  ManualBackendWorker* manual_backend_worker = Backend::acquire_manual_backend_worker();
  manual_backend_worker->init(backend_options);

  auto sink = Frontend::create_or_get_sink<BatchGracePeriodStepSink>(
    "backend_batch_grace_period_clock_step_sink");

  BatchGracePeriodStepClock clock;
  clock.set_offset(std::chrono::seconds{1});
  Logger* logger =
    Frontend::create_or_get_logger("backend_batch_grace_period_clock_step_logger", sink,
                                   PatternFormatterOptions{"%(message)"}, ClockSource::custom(clock));
  logger->set_log_level(LogLevel::Info);

  // The first poll starts the grace period of the record
  std::thread before_step_thread{[logger]() { LOG_INFO(logger, "before step"); }};
  before_step_thread.join();
  manual_backend_worker->poll_one();
  clock.set_offset(std::chrono::milliseconds{0});
  LOG_INFO(logger, "eligible");
  std::this_thread::sleep_for(grace_period + std::chrono::milliseconds{50});

  LOG_INFO(logger, "after step");

  manual_backend_worker->poll_one();
  manual_backend_worker->poll_one();
  std::vector<std::string> const records_after_step = sink->records;

  // The shutdown comes before the checks, as the backend reads the clock until it stops
  Frontend::remove_logger(logger);
  manual_backend_worker->shutdown();

  REQUIRE_EQ(records_after_step.size(), 2u);
  REQUIRE_EQ(records_after_step[0], std::string{"eligible"});
  REQUIRE_EQ(records_after_step[1], std::string{"before step"});

  REQUIRE_EQ(sink->records.size(), 3u);
  REQUIRE_EQ(sink->records[2], std::string{"after step"});
}
