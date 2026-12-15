#include "doctest/doctest.h"

#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/Logger.h"
#include "quill/sinks/Sink.h"

#include <chrono>
#include <cstddef>
#include <string>
#include <thread>

using namespace quill;

namespace
{
struct MdcBatchProgressOptions : FrontendOptions
{
  static constexpr size_t initial_queue_capacity = 4096;
};

class MdcBatchProgressSink final : public Sink
{
public:
  void write_log(LogRecord const&) override { ++writes; }
  void flush_sink(SinkFlushReason) override {}

  size_t writes{0};
};
} // namespace

/** New queues of MDC updates on each poll must not delay a lone record or removal forever. */
TEST_CASE("backend_mdc_batch_progress")
{
  using AppFrontend = FrontendImpl<MdcBatchProgressOptions>;
  auto sink =
    AppFrontend::create_or_get_sink<MdcBatchProgressSink>("backend_mdc_batch_progress_sink");
  auto* logger = AppFrontend::create_or_get_logger(
    "backend_mdc_batch_progress_logger", sink, PatternFormatterOptions{}, ClockSource::system());

  BackendOptions options;
  options.log_timestamp_ordering_grace_period = std::chrono::microseconds{0};
  ManualBackendWorker* worker = Backend::acquire_manual_backend_worker();
  worker->init(options);

  // Each queue grows past its starting capacity. The first read consumes the large MDC
  // value and leaves the clear queued. A batch with one record can refill only one queue.
  auto const poll_with_updates = [logger, worker]()
  {
    auto const update = [logger]()
    {
      logger->set_mdc("request", std::string(5000, 'v'));
      logger->clear_mdc();
    };

    for (size_t i = 0; i < 3; ++i)
    {
      std::thread first{update};
      std::thread second{update};
      first.join();
      second.join();
      worker->poll_one();
    }
  };

  LOG_INFO(logger, "waiting record");
  poll_with_updates();
  size_t const writes_while_busy = sink->writes;
  worker->shutdown();
  REQUIRE_EQ(writes_while_busy, 1u);
  REQUIRE_EQ(sink->writes, 1u);

  // With a soft limit of one, even a lone removal request starts a batch. It must also
  // complete while the other threads keep publishing MDC updates.
  options.transit_events_soft_limit = 1;
  worker->init(options);
  static constexpr char const* retiring_name = "backend_mdc_batch_progress_retiring_logger";
  auto* retiring = AppFrontend::create_or_get_logger(retiring_name, sink);
  std::thread removing{[retiring]() { AppFrontend::remove_logger_blocking(retiring); }};
  while (AppFrontend::get_logger(retiring_name) != nullptr)
  {
    std::this_thread::yield();
  }

  poll_with_updates();
  size_t const loggers_while_busy = AppFrontend::get_number_of_loggers();
  worker->shutdown();
  removing.join();

  REQUIRE_EQ(loggers_while_busy, 1u);
}
