#ifndef QUILL_USE_SEQUENTIAL_THREAD_ID
  #define QUILL_USE_SEQUENTIAL_THREAD_ID
#endif

#include "doctest/doctest.h"

#include "misc/TestUtilities.h"
#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/Utility.h"
#include "quill/backend/BackendUtilities.h"
#include "quill/backend/SignalHandlerFlush.h"
#include "quill/backend/ThreadUtilities.h"
#include "quill/core/ThreadContextManager.h"
#include "quill/sinks/FileSink.h"

#include <atomic>
#include <csignal>
#include <cstddef>
#include <cstdint>
#include <string>
#include <thread>
#include <utility>
#include <vector>

QUILL_DEFINE_SEQUENTIAL_THREAD_ID

using namespace quill;

namespace
{
size_t count_live_thread_contexts()
{
  size_t thread_contexts{0};
  detail::ThreadContextManager::instance().for_each_thread_context(
    [&thread_contexts](detail::ThreadContext const* context)
    {
      if (context->is_valid())
      {
        ++thread_contexts;
      }
    });
  return thread_contexts;
}
} // namespace

/**
 * A signal on a thread that has never logged. The handler does not log on that thread, so it
 * creates no queue for it: the backend thread writes the records of the other threads and then
 * the message of the handler, with the id of the thread that received the signal.
 */
TEST_CASE("signal_handler_thread_without_queue")
{
  static constexpr char const* filename = "signal_handler_thread_without_queue.log";
  static std::string const logger_name = "signal_handler_thread_without_queue_logger";

  SignalHandlerOptions signal_handler_options{};
  signal_handler_options.catchable_signals = std::vector<int>{SIGABRT};
  signal_handler_options.timeout_seconds = 40;

  // Keep the retired thread's queue nonempty until the signal arrives.
  BackendOptions options;
  options.backend_worker_on_poll_begin = [first_poll = true]() mutable
  {
    if (first_poll)
    {
      while (detail::SignalHandlerFlushContext::instance().flush_requests.load() == 0)
      {
        std::this_thread::yield();
      }
      first_poll = false;
    }
  };
  Backend::start(options, signal_handler_options);

  // To keep the test running, the handler does not raise the signal again
  detail::SignalHandlerContext::instance().should_reraise_signal.store(false);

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
    logger_name, std::move(file_sink), PatternFormatterOptions{"[%(thread_id)|%(thread_name)] %(message)"});

  uint32_t signalled_thread_id{0};
  std::thread retired_thread{[&]()
                             {
                               detail::set_thread_name("retired");
                               signalled_thread_id = detail::get_thread_id();
                               LOG_INFO(logger, "Logged before the signal");
                             }};
  retired_thread.join();

  size_t const thread_contexts_before_signal = count_live_thread_contexts();
  size_t thread_contexts_after_signal{0};

  std::thread signalled_thread{[&thread_contexts_after_signal, &signalled_thread_id]()
                               {
#if defined(_WIN32)
                                 // On Windows the signal handler is installed on each thread
                                 quill::init_signal_handler();
#endif

                                 // Reuse the id without inheriting the retired thread's name.
                                 detail::g_cached_thread_id = signalled_thread_id;
                                 std::raise(SIGABRT);

                                 // Counted here, while a queue of this thread would still exist
                                 thread_contexts_after_signal = count_live_thread_contexts();
                               }};
  signalled_thread.join();

  // Without a flush: the handler returned after the backend thread wrote and flushed them
  std::vector<std::string> const file_contents = testing::file_contents(filename);
  std::string const expected_signal_message = "[" + std::to_string(signalled_thread_id) +
    "|] Received signal: SIGABRT (signum: " + std::to_string(SIGABRT) + ")";

  REQUIRE_EQ(file_contents.size(), 2);
  REQUIRE(testing::file_contains(file_contents, "Logged before the signal"));
  REQUIRE_EQ(file_contents[1], expected_signal_message);

  REQUIRE_EQ(thread_contexts_after_signal, thread_contexts_before_signal);

  for (Logger* created_logger : Frontend::get_all_loggers())
  {
    created_logger->flush_log();
    Frontend::remove_logger(created_logger);
  }

  Backend::stop();
  REQUIRE_FALSE(Backend::is_running());

  testing::remove_file(filename);
}
