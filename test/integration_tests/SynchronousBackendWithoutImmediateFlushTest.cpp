#include "doctest/doctest.h"

#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/Logger.h"
#include "quill/core/FrontendOptions.h"
#include "quill/sinks/Sink.h"

#include <atomic>
#include <cstddef>
#include <string>
#include <thread>

using namespace quill;

namespace
{
/** A log call only runs the backend when it waits for space in the queue */
struct BlockingOptions : FrontendOptions
{
  static constexpr QueueType queue_type = QueueType::BoundedBlocking;
  static constexpr size_t initial_queue_capacity = 1024;
  static constexpr bool enable_immediate_flush = false;
};

/** A log call never runs the backend */
struct DroppingOptions : FrontendOptions
{
  static constexpr QueueType queue_type = QueueType::BoundedDropping;
  static constexpr size_t initial_queue_capacity = 1024;
  static constexpr bool enable_immediate_flush = false;
};

/** Keeps what it has written, except the messages of the thread that logs without a pause */
class SynchronousBackendWithoutImmediateFlushSink final : public Sink
{
public:
  void write_log(LogRecord const& record) override
  {
    if (record.log_message == "busy")
    {
      return;
    }

    _written += std::string{record.log_message} + ";";

    if (record.log_message == large_message)
    {
      char const* const argument = "sink";
      LOG_INFO(blocking_logger, "logged by the {} {}", argument, argument);
    }
  }

  void flush_sink(SinkFlushReason) override
  {
    flushed += _written;
    _written.clear();

    if (flushes_to_log != 0)
    {
      --flushes_to_log;
      LOG_INFO(blocking_logger, "flush");
    }
  }

  std::string const large_message = std::string(700, 'x');
  std::string flushed;
  LoggerImpl<BlockingOptions>* blocking_logger{nullptr};
  int flushes_to_log{0};

private:
  std::string _written;
};
} // namespace

// Loggers whose log calls do not write their records share the backend with the ones that do
TEST_CASE("synchronous_backend_without_immediate_flush")
{
  static std::string const logger_name = "synchronous_backend_without_immediate_flush_logger";

  auto sink = Frontend::create_or_get_sink<SynchronousBackendWithoutImmediateFlushSink>(
    "synchronous_backend_without_immediate_flush_sink");
  auto* const test_sink = static_cast<SynchronousBackendWithoutImmediateFlushSink*>(sink.get());

  BackendOptions backend_options;
  backend_options.synchronous = true;
  backend_options.error_notifier = {}; // reports that the queues are full
  Backend::start(backend_options);

  // The second call waits for space after it has read the lengths of its arguments. The sink that
  // it runs meanwhile logs other arguments on the same thread
  std::string const long_argument(400, 'y');

  std::thread blocking_thread{[&sink, &long_argument, test_sink]()
                              {
                                auto* logger = FrontendImpl<BlockingOptions>::create_or_get_logger(
                                  logger_name + "_blocking", sink);
                                test_sink->blocking_logger = logger;

                                LOG_INFO(logger, "{}", test_sink->large_message);
                                CHECK_EQ(test_sink->flushed, "");

                                char const* const argument = "argument";
                                LOG_INFO(logger, "{} {}", long_argument.c_str(), argument);
                                logger->flush_log();

                                CHECK_EQ(test_sink->flushed,
                                         test_sink->large_message + ";logged by the sink sink;" +
                                           long_argument + " argument;");

                                // This one needs an empty queue, and the sink logs about each flush
                                test_sink->flushes_to_log = 1000;
                                LOG_INFO(logger, "small message");
                                LOG_INFO(logger, "{}", std::string(970, 'z'));
                                CHECK_GT(test_sink->flushes_to_log, 990);

                                test_sink->flushes_to_log = 0;
                                logger->flush_log();
                              }};

  blocking_thread.join();

  // A call returns once its own record is written, while another thread keeps the queues busy
  std::atomic<bool> is_busy{false};
  std::atomic<bool> has_returned{false};

  std::thread busy_thread{[&sink, &is_busy, &has_returned]()
                          {
                            auto* logger = FrontendImpl<DroppingOptions>::create_or_get_logger(
                              logger_name + "_dropping", sink);

                            while (!has_returned.load())
                            {
                              LOG_INFO(logger, "busy");
                              is_busy.store(true);
                            }
                          }};

  Logger* logger = Frontend::create_or_get_logger(logger_name, sink);

  while (!is_busy.load())
  {
    std::this_thread::yield();
  }

  test_sink->flushed.clear();
  LOG_INFO(logger, "message");
  CHECK_EQ(test_sink->flushed, "message;");

  has_returned.store(true);
  busy_thread.join();

  for (auto* logger_base : Frontend::get_all_loggers())
  {
    Frontend::remove_logger(logger_base);
  }

  Backend::stop();
  REQUIRE_FALSE(Backend::is_running());
}
