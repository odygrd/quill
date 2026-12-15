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
#include <vector>

using namespace quill;

namespace
{
struct MdcQueueGrowthOptions : FrontendOptions
{
  static constexpr size_t initial_queue_capacity = 4096;
};

class MdcQueueGrowthSink final : public Sink
{
public:
  void write_log(LogRecord const& record) override { messages.emplace_back(record.log_message); }
  void flush_sink(SinkFlushReason /* reason */) override {}

  std::vector<std::string> messages;
};
} // namespace

/** A queue read consisting entirely of MDC updates must not hide an older message. */
TEST_CASE("backend_mdc_queue_growth_order")
{
  using AppFrontend = FrontendImpl<MdcQueueGrowthOptions>;
  ManualBackendWorker* worker = Backend::acquire_manual_backend_worker();
  BackendOptions options;
  options.log_timestamp_ordering_grace_period = std::chrono::microseconds{0};
  worker->init(options);

  auto sink =
    AppFrontend::create_or_get_sink<MdcQueueGrowthSink>("backend_mdc_queue_growth_order_sink");
  auto* logger = AppFrontend::create_or_get_logger("backend_mdc_queue_growth_order_logger", sink,
                                                   PatternFormatterOptions{}, ClockSource::system());

  // The first scan and its refill both run out of bytes on MDC alone. Even after that
  // stalled batch the third update must not hide the earlier record on the next scan.
  std::thread first{[logger]()
                    {
                      logger->set_mdc("request", std::string(5000, 'x'));
                      logger->set_mdc("request", std::string(10000, 'y'));
                      logger->set_mdc("request", std::string(20000, 'z'));
                      LOG_INFO(logger, "earlier");
                    }};
  first.join();

  std::this_thread::sleep_for(std::chrono::milliseconds{1});
  LOG_INFO(logger, "later");

  // Both records are published before the first poll, below the batch threshold.
  worker->poll();

  // An empty queue node between two shrinks can hide an older record in the same way.
  std::thread shrunk{[logger]()
                     {
                       AppFrontend::shrink_thread_local_queue(2048);
                       AppFrontend::shrink_thread_local_queue(1024);
                       AppFrontend::shrink_thread_local_queue(512);
                       LOG_INFO(logger, "after shrinking");
                     }};
  shrunk.join();

  std::this_thread::sleep_for(std::chrono::milliseconds{1});
  LOG_INFO(logger, "last");
  worker->poll();
  worker->shutdown();

  REQUIRE_EQ(sink->messages.size(), 4u);
  CHECK_EQ(sink->messages[0], "earlier");
  CHECK_EQ(sink->messages[1], "later");
  CHECK_EQ(sink->messages[2], "after shrinking");
  CHECK_EQ(sink->messages[3], "last");
}
