#include "doctest/doctest.h"

#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/Logger.h"
#include "quill/UserClockSource.h"
#include "quill/backend/SignalHandlerFlush.h"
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
class BackendFlushFromSignalHandlerGracePeriodSink final : public Sink
{
public:
  void write_log(LogRecord const& record) override { messages.emplace_back(record.log_message); }
  void flush_sink(SinkFlushReason /* flush_reason */) override {}

  std::vector<std::string> messages;
};

/**
 * Wall time a minute ahead of the system time: no record is old enough to be written before its
 * grace period ends, however slowly the test runs
 */
class GracePeriodAheadClock final : public UserClockSource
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

/** A returning signal handler must not leave an expired grace deadline for the next record. */
TEST_CASE("backend_flush_from_signal_handler_grace_period")
{
  static constexpr std::chrono::milliseconds grace_period{200};
  BackendOptions options;
  options.log_timestamp_ordering_grace_period = grace_period;
  ManualBackendWorker* worker = Backend::acquire_manual_backend_worker();
  worker->init(options);

  static GracePeriodAheadClock ahead_clock;
  auto sink = Frontend::create_or_get_sink<BackendFlushFromSignalHandlerGracePeriodSink>(
    "backend_flush_from_signal_handler_grace_period_sink");
  Logger* logger =
    Frontend::create_or_get_logger("backend_flush_from_signal_handler_grace_period_logger", sink,
                                   PatternFormatterOptions{}, ClockSource::custom(ahead_clock));

  // The first poll leaves this record waiting for the grace period.
  LOG_INFO(logger, "Logged before the call");
  worker->poll_one();
  CHECK(sink->messages.empty());

  bool served{false};
  std::thread caller{[&served]() { served = Backend::flush_from_signal_handler(); }};
  while (detail::SignalHandlerFlushContext::instance().flush_requests.load() == 0)
  {
    std::this_thread::yield();
  }

  worker->poll_one();
  caller.join();
  CHECK(served);
  CHECK_EQ(sink->messages.size(), 1u);

  // Once the old deadline expires, both new records should still get their own grace period.
  std::this_thread::sleep_for(grace_period + std::chrono::milliseconds{20});
  std::thread earlier_thread{[logger]() { LOG_INFO(logger, "Logged earlier by another thread"); }};
  earlier_thread.join();

  LOG_INFO(logger, "Logged later by this thread");

  worker->poll_one();
  CHECK_EQ(sink->messages.size(), 1u);
  worker->shutdown();

  REQUIRE_EQ(sink->messages.size(), 3u);
  REQUIRE_EQ(sink->messages[0], "Logged before the call");
  REQUIRE_EQ(sink->messages[1], "Logged earlier by another thread");
  REQUIRE_EQ(sink->messages[2], "Logged later by this thread");
}
