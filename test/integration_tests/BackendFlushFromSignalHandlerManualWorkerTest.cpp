#include "doctest/doctest.h"

#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/Logger.h"
#include "quill/backend/SignalHandlerFlush.h"
#include "quill/sinks/Sink.h"

#include <atomic>
#include <chrono>
#include <cstddef>
#include <string>
#include <thread>
#include <vector>

using namespace quill;

namespace
{
constexpr size_t later_callers{8};

// Each condition is expected to become true. The deadline only turns a hang into a failure, and is
// long because slow CI machines, e.g. emulated BSDs, can take seconds to reach it
template <typename Predicate>
bool wait_until(Predicate ready)
{
  auto const deadline = std::chrono::steady_clock::now() + std::chrono::seconds{30};
  while (!ready() && (std::chrono::steady_clock::now() < deadline))
  {
    std::this_thread::yield();
  }

  return ready();
}

class BackendFlushFromSignalHandlerManualWorkerSink final : public Sink
{
public:
  void write_log(LogRecord const& /* record */) override { ++records_written; }

  void flush_sink(SinkFlushReason reason) override
  {
    if (reason != SinkFlushReason::Explicit)
    {
      return;
    }

    ++flushes;
    records_flushed = records_written;

    if (flushes == 1)
    {
      // The later calls arrive while the backend is still serving the first request.
      flushing.store(true);
      all_calls_overlap = wait_until(
        []()
        {
          return detail::SignalHandlerFlushContext::instance().flush_requests.load() == later_callers + 1;
        });
    }
  }

  size_t records_written{0};
  size_t records_flushed{0};
  size_t flushes{0};
  std::atomic<bool> flushing{false};
  bool all_calls_overlap{false};
};
} // namespace

/** Each caller can return after its own flush, even if later requests still need another poll. */
TEST_CASE("backend_flush_from_signal_handler_manual_worker")
{
  ManualBackendWorker* worker = Backend::acquire_manual_backend_worker();
  BackendOptions options;
  options.log_timestamp_ordering_grace_period = std::chrono::microseconds{0};
  worker->init(options);

  auto sink = Frontend::create_or_get_sink<BackendFlushFromSignalHandlerManualWorkerSink>(
    "backend_flush_from_signal_handler_manual_worker_sink");
  Logger* logger =
    Frontend::create_or_get_logger("backend_flush_from_signal_handler_manual_worker_logger", sink);

  // An ordinary queue read can consume its entire byte budget on MDC updates without caching a
  // single record. The first explicit flush must include the record in the next queue node.
  std::string const mdc_value(1024, 'v');
  for (size_t i = 0; i < 600; ++i)
  {
    logger->set_mdc("request_id", mdc_value);
  }
  LOG_INFO(logger, "Logged after the MDC values");
  Frontend::remove_logger(logger);

  Logger* other_logger =
    Frontend::create_or_get_logger("backend_flush_from_signal_handler_manual_worker_other_logger", sink);

  std::atomic<bool> first_served{false};
  std::thread first_caller{[&first_served]()
                           { first_served.store(Backend::flush_from_signal_handler()); }};

  std::atomic<size_t> later_callers_ready{0};
  std::atomic<size_t> later_calls_served{0};
  std::vector<std::thread> threads;
  for (size_t i = 0; i < later_callers; ++i)
  {
    threads.emplace_back(
      [&]()
      {
        // The first poll can then cache these threads' records as soon as the flush ends.
        Frontend::preallocate();
        later_callers_ready.fetch_add(1);
        if (wait_until([&sink]() { return sink->flushing.load(); }))
        {
          LOG_INFO(other_logger, "Logged during the first flush");
          if (Backend::flush_from_signal_handler())
          {
            later_calls_served.fetch_add(1);
          }
        }
      });
  }

  auto const request_pending = []()
  {
    detail::SignalHandlerFlushContext const& context = detail::SignalHandlerFlushContext::instance();
    return context.flush_requests.load() != context.flush_requests_served.load();
  };
  CHECK(wait_until([&later_callers_ready]() { return later_callers_ready.load() == later_callers; }));
  CHECK(wait_until(request_pending));
  worker->poll_one();

  // The next poll must see the later requests even before their callers wake up.
  CHECK(request_pending());

  // Hold back the next poll until the first caller has had a chance to return.
  CHECK(wait_until([&first_served]() { return first_served.load(); }));
  CHECK(sink->all_calls_overlap);
  CHECK_EQ(sink->flushes, 1u);
  CHECK_EQ(sink->records_flushed, 1u);
  CHECK_EQ(later_calls_served.load(), 0u);

  worker->poll_one();

  // The first flush drained the removed logger. Later calls must not make removal wait for
  // the records cached after that flush, or a flush on every poll could postpone it forever.
  CHECK_EQ(Frontend::get_number_of_loggers(), 1u);
  worker->shutdown();

  first_caller.join();
  for (std::thread& thread : threads)
  {
    thread.join();
  }

  REQUIRE(first_served.load());
  REQUIRE_EQ(sink->records_flushed, later_callers + 1);
  REQUIRE_EQ(later_calls_served.load(), later_callers);
  REQUIRE_FALSE(Backend::flush_from_signal_handler());

  // A caller that waits when the backend stops returns false. Its request stays counted, and the
  // next worker serves it with one flush on its first poll.
  worker->init(options);
  bool served_before_stop{true};
  std::thread pending{[&served_before_stop]()
                      { served_before_stop = Backend::flush_from_signal_handler(); }};
  CHECK(wait_until(request_pending));
  worker->shutdown();
  pending.join();
  REQUIRE_FALSE(served_before_stop);
  CHECK(request_pending());

  // A migratable worker has no thread that a handler can tell apart from its own
  worker->init(options, true);
  CHECK_FALSE(Backend::flush_from_signal_handler());

  size_t const previous_flushes = sink->flushes;
  worker->poll_one();
  CHECK_FALSE(request_pending());
  CHECK_EQ(sink->flushes, previous_flushes + 1);
  worker->shutdown();
}
