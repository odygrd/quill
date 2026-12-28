#include "doctest/doctest.h"

#include "misc/TestUtilities.h"
#include "quill/Backend.h"
#include "quill/CompactLogReader.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/Logger.h"
#include "quill/backend/SignalHandler.h"
#include "quill/backend/SignalHandlerFlush.h"
#include "quill/backend/ThreadUtilities.h"
#include "quill/sinks/CompactFileSink.h"
#include "quill/sinks/Sink.h"

#include <atomic>
#include <csignal>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#if defined(_WIN32)
  #if !defined(WIN32_LEAN_AND_MEAN)
    #define WIN32_LEAN_AND_MEAN
  #endif
  #if !defined(NOMINMAX)
    #define NOMINMAX
  #endif
  #include <windows.h>
#endif

using namespace quill;

namespace
{
/** 1 or 0 for what Backend::flush_from_signal_handler() returned in the handler */
std::atomic<int> flush_result_in_handler{-1};

/** A handler of the application that asks for the crash message of its signal */
void backend_flush_from_signal_handler_message_test_handler(int signal_number)
{
  flush_result_in_handler.store(Backend::flush_from_signal_handler(signal_number) ? 1 : 0);
}

/** @return "<level> <thread id> <message><mdc>" */
std::string format_message(LogRecord const& record)
{
  return std::string{record.log_level_description} + " " + std::string{record.thread_id} + " " +
    std::string{record.log_message} + std::string{record.mdc};
}

/** Keeps the format_message() of each record, in the order in which they are written */
class BackendFlushFromSignalHandlerMessageSink final : public Sink
{
public:
  void write_log(LogRecord const& record) override
  {
    std::lock_guard<std::mutex> const lock{_mutex};
    _messages.push_back(format_message(record));
  }

  void flush_sink(SinkFlushReason /* flush_reason */) override {}

  /** @return the messages written so far */
  std::vector<std::string> messages()
  {
    std::lock_guard<std::mutex> const lock{_mutex};
    return _messages;
  }

private:
  std::mutex _mutex;
  std::vector<std::string> _messages;
};
} // namespace

/**
 * Backend::flush_from_signal_handler() with the number of the signal writes the crash message of
 * the built-in handler after the records that were logged before, with the id and the MDC fields of
 * the calling thread. Threads that call it at the same time each get their message, also more
 * threads than the entries for the messages, and a call does not wait for the built-in handler. The
 * BackendOptions of each start select the logger of the messages, without SignalHandlerOptions too,
 * and a named logger that does not exist is reported. On Windows, the calls for an exception filter
 * and a console handler of the application write the messages of Quill's, and a CRT handler flushes
 * after a start without SignalHandlerOptions. A sink that writes the arguments of a record in place
 * of its message gets the messages too.
 */
TEST_CASE("backend_flush_from_signal_handler_message")
{
  static std::string const logger_name = "backend_flush_from_signal_handler_message_logger";
  static constexpr size_t number_of_threads{6};
  REQUIRE_GT(number_of_threads, detail::SignalHandlerFlushContext::instance().signal_messages.size());

  // Nothing to wait for without a backend
  REQUIRE_FALSE(Backend::flush_from_signal_handler(SIGTERM));

  Backend::start();

  auto sink = Frontend::create_or_get_sink<BackendFlushFromSignalHandlerMessageSink>(
    "backend_flush_from_signal_handler_message_sink");
  auto second_sink = Frontend::create_or_get_sink<BackendFlushFromSignalHandlerMessageSink>(
    "backend_flush_from_signal_handler_message_second_sink");

  static constexpr char const* compact_filename = "backend_flush_from_signal_handler_message.qlog";
  FileSinkConfig compact_config;
  compact_config.set_open_mode('w');
  auto compact_sink = Frontend::create_or_get_sink<CompactFileSink>(compact_filename, compact_config);

  Logger* logger = Frontend::create_or_get_logger(logger_name, {sink, second_sink, compact_sink});

  std::string const main_thread_id = std::to_string(detail::get_thread_id());
  std::string const sigabrt = std::to_string(SIGABRT);
  std::string const sigterm = std::to_string(SIGTERM);

  logger->set_mdc("request_id", 42);
  LOG_INFO(logger, "Logged before the signal");

  auto const previous_handler = std::signal(SIGABRT, backend_flush_from_signal_handler_message_test_handler);
  bool const is_handler_installed = (previous_handler != SIG_ERR);
  REQUIRE(is_handler_installed);

  std::raise(SIGABRT);

  // Read at once: the handler returned after the backend thread had written them
  std::vector<std::string> const messages_after_signal = sink->messages();
  std::vector<std::string> const second_sink_messages_after_signal = second_sink->messages();
  std::signal(SIGABRT, previous_handler);
  logger->clear_mdc();

  std::vector<std::string> const expected_messages_after_signal{
    "INFO " + main_thread_id + " Logged before the signal [request_id: 42]",
    "INFO " + main_thread_id + " Received signal: SIGABRT (signum: " + sigabrt +
      ") [request_id: 42]",
    "CRITICAL " + main_thread_id +
      " Program terminated unexpectedly due to signal: SIGABRT (signum: " + sigabrt +
      ") [request_id: 42]"};

  REQUIRE_EQ(flush_result_in_handler.load(), 1);
  REQUIRE_EQ(messages_after_signal.size(), expected_messages_after_signal.size());

  for (size_t i = 0; i < expected_messages_after_signal.size(); ++i)
  {
    REQUIRE_EQ(messages_after_signal[i], expected_messages_after_signal[i]);
  }

  // Every sink of the logger gets them
  REQUIRE(second_sink_messages_after_signal == expected_messages_after_signal);

  // Threads that call it at the same time each get their message. SIGTERM is not a crash, so it
  // has no second line
  std::vector<std::string> thread_ids(number_of_threads);
  std::vector<int> flush_results(number_of_threads, -1);
  std::atomic<bool> start_calls{false};

  {
    std::vector<std::thread> threads;

    for (size_t i = 0; i < number_of_threads; ++i)
    {
      threads.emplace_back(
        [i, &thread_ids, &flush_results, &start_calls]()
        {
          thread_ids[i] = std::to_string(detail::get_thread_id());

          while (!start_calls.load())
          {
            std::this_thread::yield();
          }

          flush_results[i] = Backend::flush_from_signal_handler(SIGTERM) ? 1 : 0;
        });
    }

    start_calls.store(true);

    for (std::thread& thread : threads)
    {
      thread.join();
    }
  }

  std::vector<std::string> const messages_after_threads = sink->messages();
  REQUIRE_EQ(messages_after_threads.size(), expected_messages_after_signal.size() + number_of_threads);

  for (size_t i = 0; i < number_of_threads; ++i)
  {
    std::string const expected_message =
      "INFO " + thread_ids[i] + " Received signal: SIGTERM (signum: " + sigterm + ")";

    size_t written{0};
    for (std::string const& message : messages_after_threads)
    {
      if (message == expected_message)
      {
        ++written;
      }
    }

    REQUIRE_EQ(flush_results[i], 1);
    REQUIRE_EQ(written, 1u);
  }

  // As if the built-in handler runs on another thread, e.g. waiting for the backend thread with
  // its alarm set: the call does not wait for it
  LOG_INFO(logger, "Logged while the built-in handler runs");

  detail::SignalHandlerContext::instance().lock.store(detail::get_thread_id() + 1);
  bool const is_flushed_while_handler_runs = Backend::flush_from_signal_handler(SIGTERM);
  detail::SignalHandlerContext::instance().lock.store(0);

  std::vector<std::string> const messages_while_handler_runs = sink->messages();

  REQUIRE(is_flushed_while_handler_runs);
  REQUIRE_EQ(messages_while_handler_runs.size(), messages_after_threads.size() + 2);
  REQUIRE_EQ(messages_while_handler_runs[messages_after_threads.size()],
             "INFO " + main_thread_id + " Logged while the built-in handler runs");
  REQUIRE_EQ(messages_while_handler_runs.back(),
             "INFO " + main_thread_id + " Received signal: SIGTERM (signum: " + sigterm + ")");

  Backend::stop();
  REQUIRE_FALSE(Backend::is_running());
  REQUIRE_FALSE(Backend::flush_from_signal_handler(SIGTERM));

  // A start whose BackendOptions name a second logger writes the message to it
  static std::string const other_logger_name =
    "backend_flush_from_signal_handler_message_other_logger";
  auto other_sink = Frontend::create_or_get_sink<BackendFlushFromSignalHandlerMessageSink>(
    "backend_flush_from_signal_handler_message_other_sink");
  Frontend::create_or_get_logger(other_logger_name, other_sink);

  std::string const received_sigterm =
    "INFO " + main_thread_id + " Received signal: SIGTERM (signum: " + sigterm + ")";

  BackendOptions backend_options;
  backend_options.signal_handler_logger_name = other_logger_name;
  Backend::start(backend_options);
  bool const is_flushed_to_named_logger = Backend::flush_from_signal_handler(SIGTERM);
  Backend::stop();

  REQUIRE(is_flushed_to_named_logger);
  REQUIRE_EQ(sink->messages().size(), messages_while_handler_runs.size());
  REQUIRE_EQ(other_sink->messages().size(), 1u);
  REQUIRE_EQ(other_sink->messages().back(), received_sigterm);

  // Automatic selection skips the excluded first logger by name
  backend_options.signal_handler_logger_name.clear();
  backend_options.signal_handler_excluded_logger_substrings = {logger_name};
  Backend::start(backend_options);
  bool const is_flushed_past_excluded_logger = Backend::flush_from_signal_handler(SIGTERM);
  Backend::stop();

  REQUIRE(is_flushed_past_excluded_logger);
  REQUIRE_EQ(sink->messages().size(), messages_while_handler_runs.size());
  REQUIRE_EQ(other_sink->messages().size(), 2u);
  REQUIRE_EQ(other_sink->messages().back(), received_sigterm);

  // A start with the default options selects the first valid logger by name again
  Backend::start();
  bool const is_flushed_after_restart = Backend::flush_from_signal_handler(SIGTERM);
  std::vector<std::string> const messages_after_restart = sink->messages();
  Backend::stop();

  REQUIRE(is_flushed_after_restart);
  REQUIRE_EQ(other_sink->messages().size(), 2u);
  REQUIRE_EQ(messages_after_restart.size(), messages_while_handler_runs.size() + 1);
  REQUIRE_EQ(messages_after_restart.back(), received_sigterm);

  // A named logger that does not exist is reported, and the first valid logger is used instead
  std::string const missing_logger_report =
    "\"backend_flush_from_signal_handler_message_missing_logger\" of "
    "BackendOptions::signal_handler_logger_name";
  std::vector<std::string> notified_errors;

  backend_options.signal_handler_excluded_logger_substrings.clear();
  backend_options.signal_handler_logger_name =
    "backend_flush_from_signal_handler_message_missing_logger";
  backend_options.error_notifier = [&notified_errors](std::string const& error)
  { notified_errors.push_back(error); };
  Backend::start(backend_options);
  bool const is_flushed_with_missing_logger = Backend::flush_from_signal_handler(SIGTERM);
  std::vector<std::string> const messages_with_missing_logger = sink->messages();
  Backend::stop();

  size_t missing_logger_reports{0};
  for (std::string const& error : notified_errors)
  {
    if (error.find(missing_logger_report) != std::string::npos)
    {
      ++missing_logger_reports;
    }
  }

  REQUIRE(is_flushed_with_missing_logger);
  REQUIRE_EQ(missing_logger_reports, 1u);
  REQUIRE_EQ(other_sink->messages().size(), 2u);
  REQUIRE_EQ(messages_with_missing_logger.size(), messages_after_restart.size() + 1);
  REQUIRE_EQ(messages_with_missing_logger.back(), received_sigterm);

#if defined(_WIN32)
  // The messages of the built-in exception filter, for an exception filter of the application
  Backend::start();
  bool const is_flushed_with_exception = Backend::flush_from_exception_filter(EXCEPTION_ACCESS_VIOLATION);
  std::vector<std::string> const messages_after_exception = sink->messages();
  Backend::stop();

  std::string const access_violation =
    "EXCEPTION_ACCESS_VIOLATION (Code: " + std::to_string(EXCEPTION_ACCESS_VIOLATION) + ")";

  REQUIRE(is_flushed_with_exception);
  REQUIRE_EQ(messages_after_exception.size(), messages_with_missing_logger.size() + 2);
  REQUIRE_EQ(messages_after_exception[messages_with_missing_logger.size()],
             "INFO " + main_thread_id + " Received exception: " + access_violation);
  REQUIRE_EQ(messages_after_exception.back(),
             "CRITICAL " + main_thread_id + " Program terminated unexpectedly due to exception: " + access_violation);

  // The message of the built-in console control handler, for a console handler of the application
  Backend::start();
  bool const is_flushed_with_console_message = Backend::flush_from_console_handler();
  bool const console_message_has_logger =
    detail::SignalHandlerFlushContext::instance().console_message_has_logger.load();
  std::vector<std::string> const messages_after_console_event = sink->messages();
  Backend::stop();

  REQUIRE(is_flushed_with_console_message);
  REQUIRE(console_message_has_logger);
  REQUIRE_EQ(messages_after_console_event.size(), messages_after_exception.size() + 1);
  REQUIRE_EQ(messages_after_console_event.back(),
             "INFO " + main_thread_id + " Program interrupted by Ctrl+C or Ctrl+Break signal");

  // A CRT handler of init_signal_handler() flushes after a start without SignalHandlerOptions. It
  // returns instead of ending the process
  Backend::start();
  detail::SignalHandlerContext::instance().should_reraise_signal.store(false);
  init_signal_handler({SIGABRT});
  std::raise(SIGABRT);
  std::vector<std::string> const messages_after_crt_signal = sink->messages();
  detail::SignalHandlerContext::instance().should_reraise_signal.store(true);
  Backend::stop();

  REQUIRE_EQ(messages_after_crt_signal.size(), messages_after_console_event.size() + 1);
  REQUIRE_EQ(messages_after_crt_signal.back(),
             "INFO " + main_thread_id + " Received signal: SIGABRT (signum: " + sigabrt + ")");
#endif

  std::vector<std::string> compact_messages;
  CompactLogReader reader{compact_filename};

  while (LogRecord const* record = reader.next())
  {
    compact_messages.push_back(format_message(*record));
  }

  bool const has_equal_messages = (compact_messages == sink->messages());
  REQUIRE(has_equal_messages);
  testing::remove_file(compact_filename);
}
