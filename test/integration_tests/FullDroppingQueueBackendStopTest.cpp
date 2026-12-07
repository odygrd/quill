#include "doctest/doctest.h"

#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/sinks/NullSink.h"

#include <atomic>
#include <chrono>
#include <thread>

using namespace quill;

struct DroppingFrontendOptions : FrontendOptions
{
  static constexpr QueueType queue_type = QueueType::BoundedDropping;
  static constexpr size_t initial_queue_capacity = 4096;
};

using DroppingFrontend = FrontendImpl<DroppingFrontendOptions>;
using DroppingLogger = LoggerImpl<DroppingFrontendOptions>;

namespace
{
/**
 * Fills the queue of a new thread, which the backend never polls, and runs the call there. The
 * backend stops without draining the queue while the call waits for space, and the call must then
 * return
 */
template <typename TCall>
void stop_backend_during(ManualBackendWorker* manual_backend_worker, DroppingLogger* logger, TCall call)
{
  BackendOptions backend_options;
  backend_options.wait_for_queues_to_empty_before_exit = false;
  backend_options.error_notifier = {};
  manual_backend_worker->init(backend_options);

  std::atomic<bool> queue_full{false};
  std::thread caller(
    [logger, &call, &queue_full]()
    {
      static constexpr MacroMetadata metadata{
        "", "", "message", nullptr, LogLevel::Info, MacroMetadata::Event::Log};

      while (logger->log_statement(&metadata))
      {
      }

      queue_full.store(true);
      call();
    });

  while (!queue_full.load())
  {
    std::this_thread::yield();
  }

  // Give the call time to find the queue full and wait for space
  std::this_thread::sleep_for(std::chrono::milliseconds{20});
  manual_backend_worker->shutdown();
  caller.join();
}
} // namespace

/***/
TEST_CASE("full_dropping_queue_backend_stop")
{
  ManualBackendWorker* manual_backend_worker = Backend::acquire_manual_backend_worker();

  auto sink =
    DroppingFrontend::create_or_get_sink<NullSink>("full_dropping_queue_backend_stop_sink");
  DroppingLogger* logger =
    DroppingFrontend::create_or_get_logger("full_dropping_queue_backend_stop_logger", sink);
  DroppingLogger* removed_logger =
    DroppingFrontend::create_or_get_logger("full_dropping_queue_backend_stop_removed_logger", sink);

  // A full dropping queue that a stopped backend no longer drains
  stop_backend_during(manual_backend_worker, logger, [logger]() { logger->flush_log(); });

  // The removal is only requested: the logger stays registered until a backend removes it
  stop_backend_during(manual_backend_worker, logger,
                      [removed_logger]()
                      { DroppingFrontend::remove_logger_blocking(removed_logger); });
  REQUIRE_EQ(DroppingFrontend::get_logger("full_dropping_queue_backend_stop_removed_logger"), nullptr);
  REQUIRE_EQ(DroppingFrontend::get_number_of_loggers(), 2);

  // An MDC change that no backend would apply is dropped
  stop_backend_during(manual_backend_worker, logger,
                      [logger]() { logger->set_mdc("request", "dropped"); });

  // A backend that drains the queues removes it
  BackendOptions backend_options;
  backend_options.error_notifier = {};
  manual_backend_worker->init(backend_options);
  manual_backend_worker->shutdown();
  REQUIRE_EQ(DroppingFrontend::get_number_of_loggers(), 1);
}
