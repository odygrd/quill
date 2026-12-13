#include "doctest/doctest.h"

#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/UserClockSource.h"
#include "quill/sinks/Sink.h"

#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string>
#include <thread>
#include <vector>

using namespace quill;

namespace
{
struct MdcReadLimitFrontendOptions : FrontendOptions
{
  static constexpr size_t initial_queue_capacity = 1024;
};

using MdcReadLimitFrontend = FrontendImpl<MdcReadLimitFrontendOptions>;
using MdcReadLimitLogger = LoggerImpl<MdcReadLimitFrontendOptions>;

class MdcReadLimitClock : public UserClockSource
{
public:
  explicit MdcReadLimitClock(TimestampType timestamp_type = TimestampType::EpochNanoseconds)
    : _timestamp_type(timestamp_type)
  {
  }

  uint64_t now() const noexcept override { return _timestamp.load(std::memory_order_relaxed); }

  TimestampType timestamp_type() const noexcept override { return _timestamp_type; }

  void set_timestamp(uint64_t timestamp) { _timestamp.store(timestamp, std::memory_order_relaxed); }

private:
  std::atomic<uint64_t> _timestamp{0};
  TimestampType _timestamp_type;
};

/** Keeps the records in the order the backend writes them */
class MdcReadLimitSink final : public Sink
{
public:
  void write_log(LogRecord const& record) override { records.emplace_back(record.log_message); }

  void flush_sink(SinkFlushReason /* flush_reason */) override {}

  std::vector<std::string> records;
};
} // namespace

/**
 * A read of a queue takes at most its capacity in bytes. When MDC updates, which are not cached,
 * take all of it, the record that follows them is still in the queue, and the newer record of
 * another thread must not be written first, also when the update has the time of another clock
 * that follows wall time. A read that takes every record of its queue, or MDC updates newer than
 * the oldest cached record, does not hold back the poll.
 */
TEST_CASE("backend_order_after_mdc_read_limit")
{
  BackendOptions backend_options;
  backend_options.log_timestamp_ordering_grace_period = std::chrono::microseconds{0};
  backend_options.sleep_duration = std::chrono::nanoseconds{0};

  ManualBackendWorker* manual_backend_worker = Backend::acquire_manual_backend_worker();
  manual_backend_worker->init(backend_options);

  auto sink = MdcReadLimitFrontend::create_or_get_sink<MdcReadLimitSink>(
    "backend_order_after_mdc_read_limit_sink");

  MdcReadLimitClock clock;
  MdcReadLimitLogger* logger = MdcReadLimitFrontend::create_or_get_logger(
    "backend_order_after_mdc_read_limit_logger", sink, PatternFormatterOptions{"%(message)"},
    ClockSource::custom(clock));
  logger->set_log_level(LogLevel::Info);

  std::thread first_thread{[logger, &clock]()
                           {
                             // Larger than the queue capacity
                             logger->set_mdc("request", std::string(1100, 'a'));

                             clock.set_timestamp(10);
                             LOG_INFO(logger, "early");
                           }};
  first_thread.join();

  clock.set_timestamp(20);
  LOG_INFO(logger, "later");

  manual_backend_worker->poll();
  std::vector<std::string> const records = sink->records;

  // MDC updates that take the whole read of a thread that logs nothing else leave no record
  // behind, so the next poll writes one record as usual
  std::thread second_thread{[logger]() { logger->set_mdc("request", std::string(1100, 'b')); }};
  second_thread.join();
  manual_backend_worker->poll();

  clock.set_timestamp(30);
  for (int i = 0; i < 8; ++i)
  {
    LOG_INFO(logger, "event {}", i);
  }

  manual_backend_worker->poll_one();
  size_t const records_of_one_poll = sink->records.size() - records.size();

  // MDC updates that take the whole read and are newer than a cached record leave only newer
  // records behind, so the poll writes the cached one
  manual_backend_worker->poll();
  size_t const records_before_newer_updates = sink->records.size();

  clock.set_timestamp(40);
  LOG_INFO(logger, "ready");

  std::thread third_thread{[logger, &clock]()
                           {
                             clock.set_timestamp(50);
                             logger->set_mdc("request", std::string(1100, 'c'));
                             LOG_INFO(logger, "next");
                           }};
  third_thread.join();

  manual_backend_worker->poll_one();
  std::vector<std::string> const records_of_newer_updates_poll{
    sink->records.begin() + static_cast<std::ptrdiff_t>(records_before_newer_updates), sink->records.end()};

  // The application logger sets the thread's MDC in wall time. The replay logger timestamps both
  // records on its own clock, so the MDC timestamp cannot put "replay later" ahead of "replay early".
  manual_backend_worker->poll();
  size_t const records_before_replay = sink->records.size();
  MdcReadLimitLogger* application_logger = MdcReadLimitFrontend::create_or_get_logger(
    "backend_order_after_mdc_read_limit_application", sink, PatternFormatterOptions{"%(message)"},
    ClockSource::system());
  application_logger->set_log_level(LogLevel::Info);

  std::thread replay_thread{[application_logger, logger, &clock]()
                            {
                              application_logger->set_mdc("request", std::string(1100, 'd'));
                              clock.set_timestamp(60);
                              LOG_INFO(logger, "replay early");
                            }};
  replay_thread.join();

  clock.set_timestamp(70);
  LOG_INFO(logger, "replay later");

  manual_backend_worker->poll();

  // A job updates its MDC across several queue nodes without logging a record. A new job
  // can start before every poll, so the replay record must reach the sink on the first one.
  size_t const records_before_job = sink->records.size();
  clock.set_timestamp(80);
  LOG_INFO(logger, "replay ready");

  auto const update_mdc = [](MdcReadLimitLogger* job_logger)
  {
    job_logger->set_mdc("request", std::string(1100, 'e'));
    job_logger->clear_mdc();
    job_logger->set_mdc("request", std::string(2200, 'f'));
    job_logger->clear_mdc();
    MdcReadLimitFrontend::shrink_thread_local_queue(1024);
  };

  std::thread job{update_mdc, application_logger};
  job.join();
  manual_backend_worker->poll_one();
  size_t const records_after_first_poll = sink->records.size();

  // After a replay seeks back, another job can leave a clear with an earlier timestamp
  // on every poll. An update without a log record must not block the pre-seek record.
  manual_backend_worker->poll();
  size_t const records_before_seek = sink->records.size();
  clock.set_timestamp(110);
  LOG_INFO(logger, "before seek");
  clock.set_timestamp(10);
  std::thread after_seek{update_mdc, logger};
  after_seek.join();
  manual_backend_worker->poll_one();
  size_t const records_after_seek = sink->records.size();

  // A device logger sets the thread's MDC on a wall clock ahead of the clock of the records.
  // Its time does not show that "device later" can go before the record behind the update.
  manual_backend_worker->poll();
  size_t const records_before_device = sink->records.size();
  MdcReadLimitClock device_clock{TimestampType::WallClockNanoseconds};
  MdcReadLimitClock events_clock{TimestampType::WallClockNanoseconds};
  MdcReadLimitLogger* device_logger = MdcReadLimitFrontend::create_or_get_logger(
    "backend_order_after_mdc_read_limit_device", sink, PatternFormatterOptions{"%(message)"},
    ClockSource::custom(device_clock));
  MdcReadLimitLogger* events_logger = MdcReadLimitFrontend::create_or_get_logger(
    "backend_order_after_mdc_read_limit_events", sink, PatternFormatterOptions{"%(message)"},
    ClockSource::custom(events_clock));
  device_logger->set_log_level(LogLevel::Info);
  events_logger->set_log_level(LogLevel::Info);

  std::thread device_thread{[device_logger, events_logger, &device_clock, &events_clock]()
                            {
                              device_clock.set_timestamp(300);
                              device_logger->set_mdc("request", std::string(1100, 'h'));
                              events_clock.set_timestamp(100);
                              LOG_INFO(events_logger, "device early");
                            }};
  device_thread.join();

  events_clock.set_timestamp(200);
  LOG_INFO(events_logger, "device later");
  manual_backend_worker->poll();

  // The shutdown comes before the checks, as the backend reads the clock until it stops
  MdcReadLimitFrontend::remove_logger(application_logger);
  MdcReadLimitFrontend::remove_logger(logger);
  MdcReadLimitFrontend::remove_logger(device_logger);
  MdcReadLimitFrontend::remove_logger(events_logger);
  manual_backend_worker->poll();
  manual_backend_worker->shutdown();

  REQUIRE_EQ(records.size(), 2u);
  REQUIRE_EQ(records[0], "early");
  REQUIRE_EQ(records[1], "later");
  REQUIRE_EQ(records_of_one_poll, 1u);

  REQUIRE_EQ(records_of_newer_updates_poll.size(), 1u);
  REQUIRE_EQ(records_of_newer_updates_poll[0], "ready");
  REQUIRE_EQ(records_before_replay, records_before_newer_updates + 2u);
  REQUIRE_EQ(sink->records[records_before_newer_updates + 1u], "next");

  REQUIRE_EQ(records_before_job, records_before_replay + 2u);
  REQUIRE_EQ(sink->records[records_before_replay], "replay early");
  REQUIRE_EQ(sink->records[records_before_replay + 1u], "replay later");

  REQUIRE_EQ(records_after_first_poll, records_before_job + 1u);
  REQUIRE_EQ(records_before_seek, records_after_first_poll);
  REQUIRE_EQ(sink->records[records_before_job], "replay ready");
  REQUIRE_EQ(records_after_seek, records_before_seek + 1u);
  CHECK_EQ(sink->records[records_before_seek], "before seek");

  REQUIRE_EQ(sink->records.size(), records_before_device + 2u);
  CHECK_EQ(sink->records[records_before_device], "device early");
  CHECK_EQ(sink->records[records_before_device + 1u], "device later");
}
