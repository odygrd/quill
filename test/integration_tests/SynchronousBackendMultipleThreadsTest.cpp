#include "doctest/doctest.h"

#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/Logger.h"
#include "quill/core/FrontendOptions.h"
#include "quill/core/ThreadContextManager.h"
#include "quill/sinks/Sink.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <limits>
#include <string>
#include <thread>
#include <vector>

using namespace quill;

namespace
{
constexpr size_t number_of_threads{4};
constexpr size_t number_of_messages{5'000};

/** Counts the messages of each thread. Any thread that logs can run it, one at a time */
class SynchronousBackendThreadsSink final : public Sink
{
public:
  void write_log(LogRecord const& record) override
  {
    // The message is the number of the thread and that of the message
    std::string const message{record.log_message};
    size_t const separator = message.find(' ');
    size_t const thread_index = std::stoul(message.substr(0, separator));
    size_t const message_index = std::stoul(message.substr(separator));

    // Sometimes the threads that wait for this one also sleep
    if (slow.load() || ((message_index % 1'000) == 0))
    {
      std::this_thread::sleep_for(std::chrono::microseconds{100});
    }

    if (message_index != _written[thread_index])
    {
      ++out_of_order_messages;
    }

    ++_written[thread_index];
  }

  void flush_sink(SinkFlushReason) override
  {
    for (size_t i = 0; i < flushed.size(); ++i)
    {
      flushed[i].store(_written[i]);
    }
  }

  std::array<std::atomic<size_t>, number_of_threads + 1> flushed{};
  std::atomic<size_t> out_of_order_messages{0};
  std::atomic<bool> slow{false};

private:
  std::array<size_t, number_of_threads + 1> _written{};
};

/** Its log calls do not write their records: a full queue does */
struct WithoutImmediateFlushOptions : FrontendOptions
{
  static constexpr QueueType queue_type = QueueType::BoundedBlocking;
  static constexpr size_t initial_queue_capacity = 1024;
  static constexpr bool enable_immediate_flush = false;
};

/** A thread that creates it before its first log destroys it after its queue has been given up */
struct LogsInDestructor
{
  ~LogsInDestructor()
  {
    LOG_INFO(logger, "{} {}", 3, number_of_messages + 1);
    LOG_INFO(logger, "{} {}", 3, number_of_messages + 2);
  }

  Logger* logger{nullptr};
};

size_t count_thread_contexts()
{
  size_t count{0};
  detail::ThreadContextManager::instance().for_each_thread_context([&count](detail::ThreadContext const*)
                                                                   { ++count; });
  return count;
}

/** @return the capacity of the smallest queue that the backend reads */
size_t smallest_queue_capacity()
{
  size_t capacity{(std::numeric_limits<size_t>::max)()};
  detail::ThreadContextManager::instance().for_each_thread_context(
    [&capacity](detail::ThreadContext const* thread_context)
    {
      capacity =
        (std::min)(capacity, thread_context->get_spsc_queue_union().unbounded_spsc_queue.capacity());
    });
  return capacity;
}
} // namespace

// Each thread finds its own message written and flushed when its log call returns, and a thread
// that logs without a pause does not keep another one waiting
TEST_CASE("synchronous_backend_multiple_threads")
{
  BackendOptions backend_options;
  backend_options.synchronous = true;
  backend_options.error_notifier = {}; // reports that the full queue blocks
  Backend::start(backend_options);

  auto sink = Frontend::create_or_get_sink<SynchronousBackendThreadsSink>(
    "synchronous_backend_multiple_threads_sink");
  auto* const test_sink = static_cast<SynchronousBackendThreadsSink*>(sink.get());

  std::atomic<size_t> late_messages{0};
  std::vector<std::thread> threads;

  for (size_t i = 0; i < number_of_threads; ++i)
  {
    threads.emplace_back(
      [i, test_sink, &sink, &late_messages]()
      {
        Logger* logger = Frontend::create_or_get_logger(
          "synchronous_backend_multiple_threads_logger_" + std::to_string(i), sink);

        for (size_t j = 0; j < number_of_messages; ++j)
        {
          LOG_INFO(logger, "{} {}", i, j);

          if (test_sink->flushed[i].load() != (j + 1))
          {
            ++late_messages;
          }
        }
      });
  }

  threads.emplace_back(
    [&sink]()
    {
      auto* logger = FrontendImpl<WithoutImmediateFlushOptions>::create_or_get_logger(
        "synchronous_backend_multiple_threads_full_queue_logger", sink);

      for (size_t j = 0; j < number_of_messages; ++j)
      {
        LOG_INFO(logger, "{} {}", number_of_threads, j);
      }

      logger->flush_log();
    });

  for (std::thread& thread : threads)
  {
    thread.join();
  }

  CHECK_EQ(late_messages.load(), 0);
  CHECK_EQ(test_sink->out_of_order_messages.load(), 0);

  for (std::atomic<size_t> const& flushed : test_sink->flushed)
  {
    CHECK_EQ(flushed.load(), number_of_messages);
  }

  // One thread logs until the log call of another one returns
  test_sink->slow.store(true);

  Logger* logger = Frontend::create_or_get_logger("synchronous_backend_multiple_threads_logger", sink);
  std::atomic<bool> is_busy{false};
  std::atomic<bool> has_logged{false};

  std::thread waiting_thread{[logger, &is_busy, &has_logged]()
                             {
                               while (!is_busy.load())
                               {
                                 std::this_thread::yield();
                               }

                               LOG_INFO(logger, "{} {}", 1, number_of_messages);
                               has_logged.store(true);
                             }};

  // It returns after a few of these messages, not only when they end
  for (size_t j = 0; (j < 2'000) && !has_logged.load(); ++j)
  {
    LOG_INFO(logger, "{} {}", 0, number_of_messages + j);
    is_busy.store(true);
  }

  CHECK(has_logged.load());
  waiting_thread.join();

  // The next call frees the queues of the threads that have finished, also of one that ended with
  // the empty node of a smaller queue
  std::thread shrinking_thread{[logger]()
                               {
                                 LOG_INFO(logger, "{} {}", 2, number_of_messages);
                                 Frontend::shrink_thread_local_queue(1024);
                               }};
  shrinking_thread.join();

  LOG_INFO(logger, "{} {}", 3, number_of_messages);

  CHECK_EQ(count_thread_contexts(), 1);

  // It also frees the large queue of a thread that has shrunk it and does not log again
  std::atomic<bool> has_shrunk{false};
  std::atomic<bool> has_checked{false};

  std::thread idle_thread{[logger, &has_shrunk, &has_checked]()
                          {
                            LOG_INFO(logger, "{} {}", 2, number_of_messages + 1);
                            Frontend::shrink_thread_local_queue(1024);
                            has_shrunk.store(true);

                            while (!has_checked.load())
                            {
                              std::this_thread::yield();
                            }
                          }};

  while (!has_shrunk.load())
  {
    std::this_thread::yield();
  }

  logger->flush_log();
  CHECK_EQ(smallest_queue_capacity(), 1024);
  has_checked.store(true);
  idle_thread.join();

  // A thread can log while it finishes. Its own calls do not free its queue
  std::thread finishing_thread{[logger]()
                               {
                                 thread_local LogsInDestructor logs_in_destructor;
                                 logs_in_destructor.logger = logger;
                                 LOG_INFO(logger, "{} {}", 2, number_of_messages + 2);
                               }};
  finishing_thread.join();
  CHECK_EQ(test_sink->flushed[3].load(), number_of_messages + 3);

  logger->flush_log();
  CHECK_EQ(count_thread_contexts(), 1);

  // A thread that never logs also frees the queues of the ones that have finished
  auto* full_queue_logger = FrontendImpl<WithoutImmediateFlushOptions>::get_logger(
    "synchronous_backend_multiple_threads_full_queue_logger");

  std::thread logging_thread{
    [full_queue_logger]()
    { LOG_INFO(full_queue_logger, "{} {}", number_of_threads, number_of_messages); }};
  logging_thread.join();
  CHECK_EQ(count_thread_contexts(), 2);

  std::thread removing_thread{
    [full_queue_logger]()
    { FrontendImpl<WithoutImmediateFlushOptions>::remove_logger(full_queue_logger); }};
  removing_thread.join();
  CHECK_EQ(test_sink->flushed[number_of_threads].load(), number_of_messages + 1);
  CHECK_EQ(count_thread_contexts(), 1);

  for (auto* removed_logger : Frontend::get_all_loggers())
  {
    Frontend::remove_logger(removed_logger);
  }

  Backend::stop();
  REQUIRE_FALSE(Backend::is_running());
}
