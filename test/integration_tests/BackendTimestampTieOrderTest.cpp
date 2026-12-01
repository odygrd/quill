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
class TieOrderClock : public UserClockSource
{
public:
  uint64_t now() const noexcept override { return _timestamp; }

  void set_timestamp(uint64_t timestamp) { _timestamp = timestamp; }

private:
  // Each producer sets and reads it on its own thread and is joined before the next one starts
  uint64_t _timestamp{0};
};

/** Keeps the records in the order the backend writes them */
class TieOrderSink final : public Sink
{
public:
  void write_log(LogRecord const& record) override { records.emplace_back(record.log_statement); }

  void flush_sink(SinkFlushReason /* flush_reason */) override {}

  std::vector<std::string> records;
};

struct ThreadRecords
{
  char name;
  std::vector<uint64_t> timestamps;
};
} // namespace

/**
 * The records of several threads, whose timestamps interleave and tie, are written in the order of
 * their timestamps, and records with the same timestamp in the order that the backend picks among
 * the threads. The backend caches two records of each thread at a time and writes them in batches,
 * so it reads a thread again in the middle of a batch when its cached records run out
 */
TEST_CASE("backend_timestamp_tie_order")
{
  BackendOptions backend_options;
  backend_options.transit_event_buffer_initial_capacity = 2;
  backend_options.transit_events_soft_limit = 1;
  backend_options.transit_events_hard_limit = 2;
  backend_options.log_timestamp_ordering_grace_period = std::chrono::microseconds{0};

  ManualBackendWorker* manual_backend_worker = Backend::acquire_manual_backend_worker();
  manual_backend_worker->init(backend_options);

  auto sink = Frontend::create_or_get_sink<TieOrderSink>("backend_timestamp_tie_order_sink");

  TieOrderClock clock;
  Logger* logger =
    Frontend::create_or_get_logger("backend_timestamp_tie_order_logger", sink,
                                   PatternFormatterOptions{"%(message)"}, ClockSource::custom(clock));

  // Each thread logs to a queue of its own, one after the other, before the backend reads them
  std::vector<ThreadRecords> const threads{{'A', {10, 20, 20, 30, 50, 50, 70, 90}},
                                           {'B', {10, 15, 20, 40, 50, 60, 70, 80}},
                                           {'C', {5, 20, 25, 30, 50, 65, 70, 100}},
                                           {'D', {20, 20, 50, 50, 50, 70, 70, 70}}};

  for (ThreadRecords const& thread_records : threads)
  {
    std::thread thread{[logger, &clock, &thread_records]()
                       {
                         for (size_t i = 0; i < thread_records.timestamps.size(); ++i)
                         {
                           clock.set_timestamp(thread_records.timestamps[i]);
                           LOG_INFO(logger, "{}{} {}", thread_records.name, i, thread_records.timestamps[i]);
                         }
                       }};
    thread.join();
  }

  manual_backend_worker->poll();

  // A drained thread is read again and goes after the others, so threads with records of the same
  // timestamp are not always taken in the order they started logging
  std::vector<std::string> const expected_records{
    "C0 5",  "A0 10", "B0 10", "B1 15", "A1 20", "C1 20", "D0 20", "D1 20",
    "A2 20", "B2 20", "C2 25", "A3 30", "C3 30", "B3 40", "D2 50", "D3 50",
    "A4 50", "A5 50", "B4 50", "C4 50", "D4 50", "B5 60", "C5 65", "D5 70",
    "A6 70", "B6 70", "C6 70", "D6 70", "D7 70", "B7 80", "A7 90", "C7 100"};

  REQUIRE_EQ(sink->records.size(), expected_records.size());

  for (size_t i = 0; i < expected_records.size(); ++i)
  {
    REQUIRE_EQ(sink->records[i], expected_records[i] + "\n");
  }

  Frontend::remove_logger(logger);
  manual_backend_worker->poll();
  manual_backend_worker->shutdown();
}
