#include "doctest/doctest.h"

#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/Logger.h"
#include "quill/sinks/Sink.h"

#include <array>
#include <atomic>
#include <chrono>
#include <csignal>
#include <cstddef>
#include <cstdint>
#include <string>
#include <thread>
#include <vector>

using namespace quill;

namespace
{
constexpr size_t number_of_threads{4};

// The records of the main thread are counted after those of the other threads
constexpr size_t main_thread_index{number_of_threads};

/** 1 or 0 for what Backend::flush_from_signal_handler() returned in the handler */
std::atomic<int> flush_result_in_handler{-1};

/** A handler of the application: it does not log, the backend thread writes what is queued */
void backend_flush_from_signal_handler_test_handler(int /* signal_number */)
{
  flush_result_in_handler.store(Backend::flush_from_signal_handler() ? 1 : 0);
}

/**
 * Counts the records of each thread, and the records that were written when it was last flushed.
 * It is slow, so that a call that returned before the backend thread was done would miss records.
 */
class BackendFlushFromSignalHandlerSink final : public Sink
{
public:
  void write_log(LogRecord const& record) override
  {
    if (flush_result_on_backend_thread.load() == -1)
    {
      // The backend thread cannot wait for itself
      flush_result_on_backend_thread.store(Backend::flush_from_signal_handler() ? 1 : 0);
    }

    // The message is "thread <index> record <number>"
    size_t const thread_index = static_cast<size_t>(record.log_message[7] - '0');
    records_written_of_thread[thread_index].fetch_add(1);

    uint64_t const written = records_written.fetch_add(1) + 1;

    if ((written % 16) == 0)
    {
      std::this_thread::sleep_for(std::chrono::milliseconds{1});
    }
  }

  void flush_sink(SinkFlushReason /* flush_reason */) override
  {
    records_written_at_last_flush.store(records_written.load());
  }

  std::array<std::atomic<uint64_t>, number_of_threads + 1> records_written_of_thread{};
  std::atomic<uint64_t> records_written{0};
  std::atomic<uint64_t> records_written_at_last_flush{0};
  std::atomic<int> flush_result_on_backend_thread{-1};
};
} // namespace

/**
 * A signal handler of the application calls Backend::flush_from_signal_handler(). It returns when
 * the backend thread has written the records that the threads logged before the call and flushed
 * the sinks, also when threads call it at the same time.
 */
TEST_CASE("backend_flush_from_signal_handler")
{
  static std::string const logger_name = "backend_flush_from_signal_handler_logger";
  static constexpr uint64_t records_before_signal{64};
  static constexpr uint64_t rounds{20};
  static constexpr uint64_t records_in_round{16};

  // Nothing to wait for without a backend
  REQUIRE_FALSE(Backend::flush_from_signal_handler());

  Backend::start();

  auto sink = Frontend::create_or_get_sink<BackendFlushFromSignalHandlerSink>(
    "backend_flush_from_signal_handler_sink");
  Logger* logger = Frontend::create_or_get_logger(logger_name, sink);

  // Records of threads that have exited, and of the thread that receives the signal
  {
    std::vector<std::thread> threads;

    for (size_t thread_index = 0; thread_index < number_of_threads; ++thread_index)
    {
      threads.emplace_back(
        [logger, thread_index]()
        {
          for (uint64_t i = 0; i < records_before_signal; ++i)
          {
            LOG_INFO(logger, "thread {} record {}", thread_index, i);
          }
        });
    }

    for (std::thread& thread : threads)
    {
      thread.join();
    }
  }

  for (uint64_t i = 0; i < records_before_signal; ++i)
  {
    LOG_INFO(logger, "thread {} record {}", main_thread_index, i);
  }

  auto const previous_handler = std::signal(SIGTERM, backend_flush_from_signal_handler_test_handler);
  bool const is_handler_installed = (previous_handler != SIG_ERR);
  REQUIRE(is_handler_installed);

  std::raise(SIGTERM);

  // Read at once: the handler returned after the backend thread had written and flushed them
  uint64_t const records_written_after_signal = sink->records_written.load();
  uint64_t const records_flushed_after_signal = sink->records_written_at_last_flush.load();

  std::signal(SIGTERM, previous_handler);

  REQUIRE_EQ(flush_result_in_handler.load(), 1);
  REQUIRE_EQ(records_written_after_signal, (number_of_threads + 1) * records_before_signal);
  REQUIRE_EQ(records_flushed_after_signal, records_written_after_signal);
  REQUIRE_EQ(sink->flush_result_on_backend_thread.load(), 0);

  // Threads that call it at the same time: each of them finds its own records written. They pause
  // for different times, so that a thread logs and calls while the backend thread is writing for
  // another one, which must not count for it
  std::array<std::atomic<bool>, number_of_threads> failed{};

  {
    std::vector<std::thread> threads;

    for (size_t thread_index = 0; thread_index < number_of_threads; ++thread_index)
    {
      threads.emplace_back(
        [logger, sink, thread_index, &failed]()
        {
          std::chrono::microseconds const pause{300 * (static_cast<int64_t>(thread_index) + 1)};

          for (uint64_t round = 1; round <= rounds; ++round)
          {
            std::this_thread::sleep_for(pause);

            for (uint64_t i = 0; i < records_in_round; ++i)
            {
              LOG_INFO(logger, "thread {} record {}", thread_index, i);
            }

            bool const flushed = Backend::flush_from_signal_handler();

            uint64_t const records_written = sink->records_written_of_thread[thread_index].load();

            if (!flushed || (records_written != (records_before_signal + (round * records_in_round))))
            {
              failed[thread_index].store(true);
            }
          }
        });
    }

    for (std::thread& thread : threads)
    {
      thread.join();
    }
  }

  for (size_t thread_index = 0; thread_index < number_of_threads; ++thread_index)
  {
    REQUIRE_FALSE(failed[thread_index].load());
  }

  Backend::stop();
  REQUIRE_FALSE(Backend::is_running());
  REQUIRE_FALSE(Backend::flush_from_signal_handler());
}
