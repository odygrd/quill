#include "doctest/doctest.h"

#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/Logger.h"
#include "quill/backend/SignalHandlerFlush.h"
#include "quill/sinks/Sink.h"

#include <array>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>

using namespace quill;

namespace
{
/** Where the backend thread waits in the sink until the test releases it */
struct Gate
{
  std::atomic<bool> reached{false};
  std::atomic<bool> released{false};
};

bool wait_for(std::atomic<bool> const& flag)
{
  auto const deadline = std::chrono::steady_clock::now() + std::chrono::seconds{10};

  while (!flag.load())
  {
    if (std::chrono::steady_clock::now() > deadline)
    {
      return false;
    }

    std::this_thread::yield();
  }

  return true;
}

/** Keeps the messages written, and waits at each of the first records until it is released */
class BackendFlushFromSignalHandlerStopSink final : public Sink
{
public:
  void write_log(LogRecord const& record) override
  {
    size_t index{0};

    {
      std::lock_guard<std::mutex> const lock{_mutex};
      index = _records_written++;
      _messages += record.log_message;
      _messages += ' ';
    }

    if (index < gates.size())
    {
      gates[index].reached.store(true);
      wait_for(gates[index].released);
    }
  }

  void flush_sink(SinkFlushReason /* flush_reason */) override {}

  std::string messages()
  {
    std::lock_guard<std::mutex> const lock{_mutex};
    return _messages;
  }

  std::array<Gate, 3> gates;

private:
  std::mutex _mutex;
  std::string _messages;
  size_t _records_written{0};
};
} // namespace

/**
 * Backend::stop() without draining the queues, e.g. from exit() on another thread, while the
 * backend writes the records for Backend::flush_from_signal_handler(). The flush still writes
 * every record logged before it, also behind an MDC update and of a logger being removed, whose
 * records a later start must not find.
 */
TEST_CASE("backend_flush_from_signal_handler_stop")
{
  BackendOptions options;
  options.wait_for_queues_to_empty_before_exit = false;
  options.log_timestamp_ordering_grace_period = std::chrono::microseconds{0};
  Backend::start(options);

  auto sink = Frontend::create_or_get_sink<BackendFlushFromSignalHandlerStopSink>(
    "backend_flush_from_signal_handler_stop_sink");
  Logger* logger = Frontend::create_or_get_logger("backend_flush_from_signal_handler_stop_logger", sink);
  logger->set_log_level(LogLevel::Info);

  // A poll writes "a" and waits. The next one caches "b", "c" and "d", writes "b" and waits
  LOG_INFO(logger, "a");
  REQUIRE(wait_for(sink->gates[0].reached));

  LOG_INFO(logger, "b");
  LOG_INFO(logger, "c");
  LOG_INFO(logger, "d");
  sink->gates[0].released.store(true);
  REQUIRE(wait_for(sink->gates[1].reached));

  logger->set_mdc("request", "42");
  LOG_INFO(logger, "e");
  LOG_INFO(logger, "f");
  Frontend::remove_logger(logger);

  auto& flush_context = detail::SignalHandlerFlushContext::instance();
  uint64_t const flush_requests = flush_context.flush_requests.load();

  std::atomic<bool> flushed{false};
  std::string messages_at_return;
  std::thread flushing_thread{[&]()
                              {
                                bool const result = Backend::flush_from_signal_handler();
                                messages_at_return = sink->messages();
                                flushed.store(result);
                              }};

  while (flush_context.flush_requests.load() == flush_requests)
  {
    std::this_thread::yield();
  }

  // The next poll writes the marked records for the flush, and waits at "c"
  sink->gates[1].released.store(true);
  REQUIRE(wait_for(sink->gates[2].reached));

  std::thread stopping_thread{[]() { Backend::stop(); }};
  while (Backend::is_running())
  {
    std::this_thread::yield();
  }

  sink->gates[2].released.store(true);
  flushing_thread.join();
  stopping_thread.join();

  REQUIRE(flushed.load());
  REQUIRE_EQ(messages_at_return, std::string{"a b c d e f "});

  // Nothing is left of the removed logger
  options.wait_for_queues_to_empty_before_exit = true;
  Backend::start(options);
  Backend::stop();

  REQUIRE_EQ(sink->messages(), std::string{"a b c d e f "});
}
