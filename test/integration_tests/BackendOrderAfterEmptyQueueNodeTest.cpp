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
class EmptyQueueNodeClock : public UserClockSource
{
public:
  uint64_t now() const noexcept override { return _timestamp.load(std::memory_order_relaxed); }

  void set_timestamp(uint64_t timestamp) { _timestamp.store(timestamp, std::memory_order_relaxed); }

private:
  std::atomic<uint64_t> _timestamp{0};
};

/** Keeps the first word of each record, in the order the backend writes them */
class EmptyQueueNodeSink final : public Sink
{
public:
  void write_log(LogRecord const& record) override
  {
    records.emplace_back(record.log_message.substr(0, record.log_message.find(' ')));
  }

  void flush_sink(SinkFlushReason /* flush_reason */) override {}

  std::vector<std::string> records;
};
} // namespace

/**
 * A thread that shrinks its queue and then logs a record that does not fit the new node leaves
 * that node empty: the record is in the node after it. The read that reaches the empty node takes
 * no record, and the newer record of another thread must not be written first. A read that takes
 * every record of its queue, or has a record of that queue cached, does not hold back the poll.
 */
TEST_CASE("backend_order_after_empty_queue_node")
{
  BackendOptions backend_options;
  backend_options.sleep_duration = std::chrono::nanoseconds{0};

  ManualBackendWorker* manual_backend_worker = Backend::acquire_manual_backend_worker();
  manual_backend_worker->init(backend_options);

  auto sink =
    Frontend::create_or_get_sink<EmptyQueueNodeSink>("backend_order_after_empty_queue_node_sink");

  EmptyQueueNodeClock clock;
  Logger* logger =
    Frontend::create_or_get_logger("backend_order_after_empty_queue_node_logger", sink,
                                   PatternFormatterOptions{"%(message)"}, ClockSource::custom(clock));
  logger->set_log_level(LogLevel::Info);

  std::thread first_thread{[logger, &clock]()
                           {
                             Frontend::preallocate();
                             Frontend::shrink_thread_local_queue(2048);

                             clock.set_timestamp(10);
                             LOG_INFO(logger, "early {}", std::string(6000, 'x'));
                           }};
  first_thread.join();

  clock.set_timestamp(20);
  LOG_INFO(logger, "later");

  manual_backend_worker->poll();
  std::vector<std::string> const records = sink->records;

  // An empty node with nothing after it, of a thread that shrinks its queue and logs nothing,
  // leaves no record behind, so the next poll writes one record as usual
  std::thread second_thread{[]()
                            {
                              Frontend::preallocate();
                              Frontend::shrink_thread_local_queue(2048);
                            }};
  second_thread.join();
  manual_backend_worker->poll();

  clock.set_timestamp(30);
  for (int i = 0; i < 8; ++i)
  {
    LOG_INFO(logger, "event {}", i);
  }

  manual_backend_worker->poll_one();
  size_t const records_of_one_poll = sink->records.size() - records.size();

  // A read that reaches an empty node after a record of the same thread: the records after the
  // node are newer than that record, so the poll writes it
  manual_backend_worker->poll();
  size_t const records_before_cached_poll = sink->records.size();

  std::thread third_thread{[logger, &clock]()
                           {
                             clock.set_timestamp(40);
                             LOG_INFO(logger, "short");
                             Frontend::shrink_thread_local_queue(2048);
                             LOG_INFO(logger, "large {}", std::string(6000, 'x'));
                           }};
  third_thread.join();

  manual_backend_worker->poll_one();
  std::vector<std::string> const records_of_cached_poll{
    sink->records.begin() + static_cast<std::ptrdiff_t>(records_before_cached_poll), sink->records.end()};

  // The shutdown comes before the checks, as the backend reads the clock until it stops
  Frontend::remove_logger(logger);
  manual_backend_worker->poll();
  manual_backend_worker->shutdown();

  REQUIRE_EQ(records.size(), 2u);
  REQUIRE_EQ(records[0], "early");
  REQUIRE_EQ(records[1], "later");
  REQUIRE_EQ(records_of_one_poll, 1u);
  REQUIRE_EQ(records_of_cached_poll.size(), 1u);
  REQUIRE_EQ(records_of_cached_poll[0], "short");
}
