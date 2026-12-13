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

using namespace quill;

namespace
{
struct StopBatchOptions : FrontendOptions
{
  static constexpr size_t initial_queue_capacity = 1024;
};

using StopBatchFrontend = FrontendImpl<StopBatchOptions>;

struct StopBatchClock final : UserClockSource
{
  uint64_t now() const noexcept override { return timestamp; }

  uint64_t timestamp{1};
};

class StopBatchSink final : public Sink
{
public:
  void write_log(LogRecord const& record) override
  {
    if (record.log_message != "cached")
    {
      order += record.log_message;
    }

    if (++written == 1)
    {
      first_written.store(true);
      while (!updates_ready.load() && Backend::is_running())
      {
        std::this_thread::yield();
      }
    }
  }

  void flush_sink(SinkFlushReason) override {}

  std::string order;
  size_t written{0};
  std::atomic<bool> first_written{false};
  std::atomic<bool> updates_ready{false};
};
} // namespace

TEST_CASE("backend_stop_during_mdc_batch")
{
  static constexpr size_t batch_size{16};
  StopBatchClock clock;
  auto sink =
    StopBatchFrontend::create_or_get_sink<StopBatchSink>("backend_stop_during_mdc_batch_sink");
  auto* logger = StopBatchFrontend::create_or_get_logger("backend_stop_during_mdc_batch_logger",
                                                         sink, PatternFormatterOptions{"%(message)"},
                                                         ClockSource::custom(clock));

  logger->set_log_level(LogLevel::Info);
  StopBatchFrontend::preallocate();
  std::thread producer{[logger]()
                       {
                         for (size_t i = 0; i < batch_size; ++i)
                         {
                           LOG_INFO(logger, "cached");
                         }
                       }};
  producer.join();

  std::atomic<size_t> queue_switches{0};
  size_t stop_at_switch{1};
  BackendOptions options;
  options.transit_events_soft_limit = batch_size;
  options.log_timestamp_ordering_grace_period = std::chrono::microseconds{0};
  options.wait_for_queues_to_empty_before_exit = false;
  options.error_notifier = [&](std::string const& message)
  {
    // Stop between switching to the node with the large MDC value and decoding it.
    if (message.find("Allocated a new SPSC queue") != std::string::npos)
    {
      size_t const switches = ++queue_switches;
      if (switches == stop_at_switch)
      {
        while (Backend::is_running())
        {
          std::this_thread::yield();
        }
      }
    }
  };

  auto const wait_for_switch = [&]()
  {
    auto const limit = std::chrono::steady_clock::now() + std::chrono::seconds{5};
    while ((queue_switches.load() < stop_at_switch) && (std::chrono::steady_clock::now() < limit))
    {
      std::this_thread::yield();
    }
  };

  Backend::start(options);
  auto const deadline = std::chrono::steady_clock::now() + std::chrono::seconds{5};
  while (!sink->first_written.load() && (std::chrono::steady_clock::now() < deadline))
  {
    std::this_thread::yield();
  }
  logger->set_mdc("key", std::string(1100, 'x'));
  logger->clear_mdc();
  sink->updates_ready.store(true);

  wait_for_switch();
  logger->set_mdc("key", "new value");
  logger->clear_mdc();
  Backend::stop();
  size_t const written_at_stop = sink->written;
  size_t const batch_switches = queue_switches.load();

  // The first poll must leave the remaining cached records for the next start.
  Backend::start();
  Backend::stop();
  size_t const written_after_restart = sink->written;

  // In a single-event poll the first read takes the first update. The recheck
  // reaches the second node with an update. Stopping there must leave both the
  // earlier record behind it and the later cached record for the next start.
  queue_switches.store(0);
  stop_at_switch = 2;
  std::thread earlier{[logger]()
                      {
                        logger->set_mdc("key", std::string(1100, 'a'));
                        logger->clear_mdc();
                        logger->set_mdc("key", std::string(2200, 'b'));
                        LOG_INFO(logger, "earlier");
                      }};
  earlier.join();
  clock.timestamp = 2;
  LOG_INFO(logger, "later");

  Backend::start(options);
  wait_for_switch();
  Backend::stop();
  size_t const written_at_recheck = sink->written;

  Backend::start();
  Backend::stop();
  StopBatchFrontend::remove_logger(logger);

  REQUIRE_EQ(batch_switches, 1u);
  CHECK_EQ(written_at_stop, 1u);
  CHECK_EQ(written_after_restart, batch_size);
  REQUIRE_EQ(queue_switches.load(), stop_at_switch);
  CHECK_EQ(written_at_recheck, batch_size);
  CHECK_EQ(sink->order, "earlierlater");
}
