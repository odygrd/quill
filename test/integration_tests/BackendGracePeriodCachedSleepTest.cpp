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
#include <initializer_list>
#include <string>
#include <thread>

using namespace quill;

namespace
{
struct CachedSleepOptions : FrontendOptions
{
  static constexpr size_t initial_queue_capacity = 1024;
};

using CachedSleepFrontend = FrontendImpl<CachedSleepOptions>;

class CachedSleepClock final : public UserClockSource
{
public:
  uint64_t now() const noexcept override { return timestamp; }
  TimestampType timestamp_type() const noexcept override
  {
    return TimestampType::WallClockNanoseconds;
  }
  uint64_t timestamp{1};
};

class CachedSleepSink final : public Sink
{
public:
  void write_log(LogRecord const& record) override
  {
    order += record.log_message.front();
    if (order.size() == 1)
    {
      // Let the deadline of the later record expire before the next poll sees the earlier one.
      std::this_thread::sleep_for(std::chrono::milliseconds{40});
    }
    if (order.size() == 3)
    {
      written_at.store(polls);
    }
  }

  void flush_sink(SinkFlushReason /* flush_reason */) override {}

  std::string order;
  size_t polls{0};
  std::atomic<size_t> written_at{0};
};
} // namespace

TEST_CASE("backend_grace_period_cached_sleep")
{
  for (size_t const soft_limit : {1u, 8192u})
  {
    BackendOptions options;
    options.transit_events_soft_limit = soft_limit;
    options.sleep_duration = std::chrono::milliseconds{5};
    options.log_timestamp_ordering_grace_period = std::chrono::milliseconds{30};

    CachedSleepClock clock;
    std::string const name = "backend_grace_period_cached_sleep_" + std::to_string(soft_limit);
    auto sink = CachedSleepFrontend::create_or_get_sink<CachedSleepSink>(name);
    auto* logger = CachedSleepFrontend::create_or_get_logger(
      name, sink, PatternFormatterOptions{"%(message)"}, ClockSource::custom(clock));
    logger->set_log_level(LogLevel::Info);

    // Both timestamps stay ahead of the wall-clock cutoff. The first record fills its
    // queue's read budget, so the backend observes "late" one poll before "early".
    auto const future = std::chrono::system_clock::now().time_since_epoch() + std::chrono::minutes{1};
    std::thread first{[&]()
                      {
                        LOG_INFO(logger, "first {}", std::string(1100, 'x'));
                        clock.timestamp = static_cast<uint64_t>(
                          std::chrono::duration_cast<std::chrono::nanoseconds>(future).count());
                        LOG_INFO(logger, "early");
                      }};
    first.join();
    ++clock.timestamp;
    LOG_INFO(logger, "late");

    options.backend_worker_on_poll_begin = [sink]() { ++sink->polls; };
    Backend::start(options);
    auto const deadline = std::chrono::steady_clock::now() + std::chrono::seconds{5};
    while ((sink->written_at.load() == 0) && (std::chrono::steady_clock::now() < deadline))
    {
      std::this_thread::sleep_for(std::chrono::milliseconds{1});
    }
    size_t const polls_until_written = sink->written_at.load();
    CachedSleepFrontend::remove_logger(logger);
    Backend::stop();

    REQUIRE_GT(polls_until_written, 0u);
    CHECK_EQ(sink->order, "fel");
    // A busy loop during the 30 ms wait ran tens of thousands of polls.
    CHECK_LT(polls_until_written, 100u);
  }
}
