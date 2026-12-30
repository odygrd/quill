#include "doctest/doctest.h"

#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/Logger.h"
#include "quill/sinks/Sink.h"

#include <atomic>
#include <cstddef>
#include <memory>
#include <string>
#include <thread>

using namespace quill;

namespace
{
class SynchronousBackendStartSink final : public Sink
{
public:
  void write_log(LogRecord const&) override { ++_written; }
  void flush_sink(SinkFlushReason) override { flushed.store(_written); }

  std::atomic<size_t> flushed{0};

private:
  size_t _written{0};
};
} // namespace

// A thread that waits for Backend::is_running() finds its message written when its first log call
// returns, although another thread is still in Backend::start()
TEST_CASE("synchronous_backend_start")
{
  static constexpr size_t number_of_starts = 100;
  static constexpr size_t number_of_loggers = 2'000;

  auto sink =
    Frontend::create_or_get_sink<SynchronousBackendStartSink>("synchronous_backend_start_sink");
  auto* const test_sink = static_cast<SynchronousBackendStartSink*>(sink.get());

  // The start changes each logger, so with many of them there is time to log before it ends
  Logger* logger{nullptr};

  for (size_t i = 0; i < number_of_loggers; ++i)
  {
    logger = Frontend::create_or_get_logger(
      "synchronous_backend_start_logger_" + std::to_string(10'000 + i), sink);
  }

  BackendOptions backend_options;
  backend_options.synchronous = true;

  size_t late_messages{0};

  for (size_t i = 0; i < number_of_starts; ++i)
  {
    std::atomic<bool> is_waiting{false};

    std::thread waiting_thread{[i, logger, test_sink, &is_waiting, &late_messages]()
                               {
                                 Frontend::preallocate();
                                 is_waiting.store(true);

                                 while (!Backend::is_running())
                                 {
                                   std::this_thread::yield();
                                 }

                                 LOG_INFO(logger, "message {}", i);

                                 if (test_sink->flushed.load() != (i + 1))
                                 {
                                   ++late_messages;
                                 }
                               }};

    while (!is_waiting.load())
    {
      std::this_thread::yield();
    }

    Backend::start(backend_options);
    waiting_thread.join();
    Backend::stop();
    REQUIRE_FALSE(Backend::is_running());
  }

  CHECK_EQ(late_messages, 0);
  CHECK_EQ(test_sink->flushed.load(), number_of_starts);

  for (Logger* logger_to_remove : Frontend::get_all_loggers())
  {
    Frontend::remove_logger(logger_to_remove);
  }
}
