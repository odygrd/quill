#include "doctest/doctest.h"

#include "misc/TestUtilities.h"
#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/backend/BackendWorker.h"
#include "quill/backend/SignalHandlerFlush.h"
#include "quill/backend/ThreadUtilities.h"
#include "quill/sinks/FileSink.h"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <string>
#include <thread>
#include <utility>
#include <vector>

using namespace quill;

/**
 * Threads have an unhandled exception at the same time on Windows, more of them than the entries
 * of SignalHandlerFlushContext::exception_messages. Each waits for the backend thread with a
 * request of its own, after waiting for an entry when the others have them all, and the backend
 * thread writes the messages of every one, each with the code of its exception and the id of its
 * thread.
 */
TEST_CASE("signal_handler_simultaneous_exceptions")
{
#if defined(_WIN32)
  static constexpr char const* filename = "signal_handler_simultaneous_exceptions.log";
  static std::string const logger_name = "signal_handler_simultaneous_exceptions_logger";

  // The last one is the code of a C++ exception
  static constexpr DWORD exception_codes[] = {EXCEPTION_INT_DIVIDE_BY_ZERO,
                                              EXCEPTION_INT_OVERFLOW,
                                              EXCEPTION_ACCESS_VIOLATION,
                                              EXCEPTION_ILLEGAL_INSTRUCTION,
                                              EXCEPTION_PRIV_INSTRUCTION,
                                              EXCEPTION_ARRAY_BOUNDS_EXCEEDED,
                                              0xE06D7363};
  static constexpr size_t number_of_threads = sizeof(exception_codes) / sizeof(exception_codes[0]);

  REQUIRE_GT(number_of_threads, detail::SignalHandlerFlushContext::instance().exception_messages.size());

  Backend::start(BackendOptions{}, SignalHandlerOptions{});

  // The test calls the exception filter itself, which must not pass the exception on, e.g. to a
  // filter of the test framework
  auto& previous_exception_filter = detail::SignalHandlerContext::instance().previous_exception_filter;
  LPTOP_LEVEL_EXCEPTION_FILTER const previous_filter = previous_exception_filter.exchange(nullptr);

  auto file_sink = Frontend::create_or_get_sink<FileSink>(
    filename,
    []()
    {
      FileSinkConfig cfg;
      cfg.set_open_mode('w');
      return cfg;
    }(),
    FileEventNotifier{});

  Logger* logger = Frontend::create_or_get_logger(
    logger_name, std::move(file_sink), PatternFormatterOptions{"[%(thread_id)] %(message)"});

  LOG_INFO(logger, "Logged before the exceptions");

  std::atomic<size_t> threads_ready{0};
  std::vector<uint32_t> thread_ids(number_of_threads);
  std::vector<LONG> filter_results(number_of_threads);
  std::vector<std::thread> threads;

  for (size_t i = 0; i < number_of_threads; ++i)
  {
    threads.emplace_back(
      [&threads_ready, &thread_ids, &filter_results, i]()
      {
        thread_ids[i] = detail::get_thread_id();

        EXCEPTION_RECORD exception_record{};
        exception_record.ExceptionCode = exception_codes[i];
        EXCEPTION_POINTERS exception_pointers{&exception_record, nullptr};

        threads_ready.fetch_add(1);

        while (threads_ready.load() != number_of_threads)
        {
          std::this_thread::yield();
        }

        // What Windows calls for an unhandled exception of this thread
        filter_results[i] = detail::on_exception(&exception_pointers);
      });
  }

  for (std::thread& exception_thread : threads)
  {
    exception_thread.join();
  }

  // Without a flush: each filter returned after the backend thread wrote and flushed its messages
  std::vector<std::string> const file_contents = testing::file_contents(filename);

  REQUIRE_EQ(file_contents.size(), 1 + (2 * number_of_threads));
  REQUIRE(testing::file_contains(file_contents, "Logged before the exceptions"));

  for (size_t i = 0; i < number_of_threads; ++i)
  {
    REQUIRE_EQ(filter_results[i], EXCEPTION_CONTINUE_SEARCH);

    std::string const thread_prefix = "[" + std::to_string(thread_ids[i]) + "] ";
    std::string const exception = std::string{detail::get_error_message(exception_codes[i])} +
      " (Code: " + std::to_string(exception_codes[i]) + ")";

    REQUIRE(testing::file_contains(file_contents, thread_prefix + "Received exception: " + exception));
    REQUIRE(testing::file_contains(
      file_contents, thread_prefix + "Program terminated unexpectedly due to exception: " + exception));
  }

  REQUIRE(testing::file_contains(file_contents,
                                 "Received exception: Uncaught C++ exception (Code: 3765269347)"));

  logger->flush_log();
  Frontend::remove_logger(logger);

  previous_exception_filter.store(previous_filter);

  Backend::stop();
  REQUIRE_FALSE(Backend::is_running());

  testing::remove_file(filename);
#else
  return;
#endif
}
