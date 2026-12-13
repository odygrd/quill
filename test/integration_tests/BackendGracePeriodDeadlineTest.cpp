#include "doctest/doctest.h"

#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/UserClockSource.h"
#include "quill/sinks/Sink.h"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string>
#include <thread>
#include <vector>

using namespace quill;

namespace
{
struct DeadlineFrontendOptions : FrontendOptions
{
  static constexpr size_t initial_queue_capacity = 1024;
};

using DeadlineFrontend = FrontendImpl<DeadlineFrontendOptions>;

class DeadlineWallClock final : public UserClockSource
{
public:
  uint64_t now() const noexcept override { return timestamp; }

  TimestampType timestamp_type() const noexcept override
  {
    return TimestampType::WallClockNanoseconds;
  }

  uint64_t timestamp{1};
};

class DeadlineSink final : public Sink
{
public:
  void write_log(LogRecord const& record) override { records.emplace_back(record.log_message); }

  void flush_sink(SinkFlushReason) override {}

  std::vector<std::string> records;
};
} // namespace

TEST_CASE("backend_grace_period_deadline")
{
  BackendOptions options;
  options.log_timestamp_ordering_grace_period = std::chrono::milliseconds{1};
  ManualBackendWorker* worker = Backend::acquire_manual_backend_worker();
  worker->init(options);

  auto sink =
    DeadlineFrontend::create_or_get_sink<DeadlineSink>("backend_grace_period_deadline_sink");
  DeadlineWallClock clock;
  auto* logger = DeadlineFrontend::create_or_get_logger("backend_grace_period_deadline_logger",
                                                        sink, PatternFormatterOptions{"%(message)"},
                                                        ClockSource::custom(clock));
  logger->set_log_level(LogLevel::Info);

  // Keep both timestamps ahead of wall time so only the steady deadlines release them.
  auto const wall_time = std::chrono::system_clock::now().time_since_epoch();
  auto const future = wall_time + std::chrono::minutes{1};
  auto const timestamp =
    static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(future).count());

  std::thread first{[&]()
                    {
                      // The large record takes the first poll's read budget. The backend sees
                      // "early" one poll later than "late", though both are already queued.
                      LOG_INFO(logger, "{}", std::string(1100, 'a'));
                      clock.timestamp = timestamp;
                      LOG_INFO(logger, "early");
                    }};
  first.join();
  clock.timestamp = timestamp + 1;
  LOG_INFO(logger, "late");

  worker->poll_one();
  std::this_thread::sleep_for(std::chrono::milliseconds{2});
  worker->poll_one();
  worker->poll();

  // A clock step larger than the grace period must not hold a record whose deadline has
  // expired behind each new record arriving on the corrected clock.
  clock.timestamp = timestamp + 1'000'000'000;
  LOG_INFO(logger, "before correction");
  worker->poll_one();
  std::this_thread::sleep_for(std::chrono::milliseconds{2});

  clock.timestamp = timestamp;
  std::thread second{[logger]() { LOG_INFO(logger, "after correction"); }};
  second.join();
  worker->poll_one();
  size_t const written_after_correction = sink->records.size();
  worker->poll();

  // A worker on the corrected clock can spend a full read on MDC updates and leave a clear
  // in its queue. The pending record must not wait for wall time to catch up.
  clock.timestamp = timestamp + 2'000'000'000;
  LOG_INFO(logger, "before MDC");
  worker->poll_one();

  clock.timestamp =
    static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(wall_time).count());
  auto const update_mdc = [logger]()
  {
    logger->set_mdc("request", std::string(1100, 'b'));
    logger->clear_mdc();
  };
  std::thread job{update_mdc};
  job.join();
  std::this_thread::sleep_for(std::chrono::milliseconds{2});
  worker->poll_one();
  size_t const written_after_job = sink->records.size();
  worker->poll();

  // A hardware clock can step back even when it was already behind system time.
  clock.timestamp -= 1'000'000'000;
  LOG_INFO(logger, "before second correction");
  clock.timestamp -= 1'000'000'000;
  std::thread second_job{update_mdc};
  second_job.join();
  worker->poll_one();
  size_t const written_after_second_job = sink->records.size();
  worker->poll();

  // Model a switch from TSC to system time after setting the MDC. Even with the
  // clocks only 250 ns apart, the last update can be newer than both visible records.
  DeadlineWallClock other_clock;
  auto* other = DeadlineFrontend::create_or_get_logger("backend_grace_period_deadline_other", sink,
                                                       PatternFormatterOptions{"%(message)"},
                                                       ClockSource::custom(other_clock));
  other->set_log_level(LogLevel::Info);

  logger->set_mdc("request", std::string(1100, 'c'));
  clock.timestamp += 100;
  std::thread pending{[logger]() { LOG_INFO(logger, "TSC later"); }};
  pending.join();

  clock.timestamp += 100;
  logger->clear_mdc();
  clock.timestamp += 100;
  logger->set_mdc("id", 42);
  other_clock.timestamp = clock.timestamp - 250;
  LOG_INFO(other, "system earlier");
  worker->poll();

  DeadlineFrontend::remove_logger(other);
  DeadlineFrontend::remove_logger(logger);
  worker->shutdown();

  REQUIRE_EQ(sink->records.size(), 9u);
  CHECK_EQ(sink->records[1], "early");
  CHECK_EQ(sink->records[2], "late");
  CHECK_EQ(written_after_correction, 4u);
  CHECK_EQ(sink->records[3], "before correction");
  CHECK_EQ(sink->records[4], "after correction");
  CHECK_EQ(written_after_job, 6u);
  CHECK_EQ(sink->records[5], "before MDC");
  CHECK_EQ(written_after_second_job, 7u);
  CHECK_EQ(sink->records[6], "before second correction");
  CHECK_EQ(sink->records[7], "system earlier");
  CHECK_EQ(sink->records[8], "TSC later");
}
