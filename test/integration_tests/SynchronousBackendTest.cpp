#include "doctest/doctest.h"

#include "quill/Backend.h"
#include "quill/BackendTscClock.h"
#include "quill/Frontend.h"
#include "quill/LogFunctions.h"
#include "quill/LogMacros.h"
#include "quill/Logger.h"
#include "quill/core/ClockSource.h"
#include "quill/core/Metric.h"
#include "quill/core/PatternFormatterOptions.h"
#include "quill/sinks/Sink.h"

#include <cerrno>
#include <chrono>
#include <memory>
#include <string>
#include <thread>

namespace
{
/** Keeps what it has written. The threads that log run the sink, so this test needs no lock for it */
class SynchronousBackendSink final : public quill::Sink
{
public:
  void write_log(quill::LogRecord const& record) override
  {
    _write(std::string{record.log_message});
    log_timestamp = std::chrono::nanoseconds{record.log_timestamp};

    if (record.log_message == "before start")
    {
      // As a helper does that starts the backend on its first use
      quill::Backend::start();
    }
    else if (record.log_message == "sink that logs")
    {
      LOG_INFO(nested_logger, "nested");
      nested_message_was_queued = (_written == "sink that logs;");
    }
  }

  void write_metric(quill::MetricRecord const& record) override
  {
    _write("metric " + std::to_string(static_cast<int>(record.value)));
  }

  void write_binary(quill::BinaryRecord const& record) override
  {
    _write("binary " + std::to_string(record.size));
  }

  void flush_sink(quill::SinkFlushReason) override
  {
    _flushed += _written;
    _written.clear();

    if (flush_logs)
    {
      LOG_INFO(nested_logger, "flush");
    }
  }

  void run_periodic_tasks() override
  {
    if (periodic_tasks_log)
    {
      LOG_INFO(nested_logger, "periodic");
    }
  }

  /** @return the messages that were written and flushed since the last call, each followed by ';' */
  std::string take_flushed()
  {
    std::string flushed;
    flushed.swap(_flushed);
    return flushed;
  }

  quill::Logger* nested_logger{nullptr};
  std::chrono::nanoseconds log_timestamp{0};
  bool nested_message_was_queued{false};
  bool periodic_tasks_log{false};
  bool flush_logs{false};
  bool ran_on_another_thread{false};

private:
  void _write(std::string const& message)
  {
    _written += message + ";";
    errno = ERANGE;
#if defined(_WIN32)
    ::SetLastError(ERROR_INVALID_DATA);
#endif
    ran_on_another_thread |= (std::this_thread::get_id() != _thread_id);
  }

  std::string _written;
  std::string _flushed;
  std::thread::id _thread_id{std::this_thread::get_id()};
};
} // namespace

// Without a backend thread each call that logs writes its record and flushes it before it returns
TEST_CASE("synchronous_backend")
{
  using namespace quill;

  static std::string const logger_name = "synchronous_backend_logger";

  auto sink = Frontend::create_or_get_sink<SynchronousBackendSink>("synchronous_backend_sink");
  auto* const test_sink = static_cast<SynchronousBackendSink*>(sink.get());

  Logger* logger = Frontend::create_or_get_logger(logger_name, sink);
  test_sink->nested_logger = logger;

  auto const system_time = []() { return std::chrono::system_clock::now().time_since_epoch(); };
  std::chrono::milliseconds constexpr tolerance{20};

  auto const time_before_log = system_time();
  LOG_INFO(logger, "before start");
  auto const time_after_log = system_time();
  CHECK_EQ(test_sink->take_flushed(), "");

  // The record keeps the time when it was logged, not the one when it is written
  std::this_thread::sleep_for(std::chrono::milliseconds{100});

  BackendOptions backend_options;
  backend_options.synchronous = true;

  // The hooks belong to the backend thread and do not run
  backend_options.backend_worker_on_poll_begin = [logger]() { LOG_INFO(logger, "poll begin"); };
  backend_options.backend_worker_on_poll_end = [logger]() { LOG_INFO(logger, "poll end"); };

  // Neither does the sleep of that thread apply, which would be too long for BackendTscClock
  backend_options.sleep_duration = std::chrono::seconds{5};
  Backend::start(backend_options);

  REQUIRE(Backend::is_running());
  CHECK_EQ(Backend::get_thread_id(), 0u);
  CHECK_EQ(test_sink->take_flushed(), "before start;");
  CHECK_GE(test_sink->log_timestamp, time_before_log - tolerance);
  CHECK_LE(test_sink->log_timestamp, time_after_log + tolerance);

  auto const time_before_tsc = system_time();
  auto const tsc_time = BackendTscClock::to_time_point(BackendTscClock::rdtsc()).time_since_epoch();
  auto const tsc_time_now = BackendTscClock::now().time_since_epoch();
  auto const time_after_tsc = system_time();
  CHECK_GE(tsc_time, time_before_tsc - tolerance);
  CHECK_LE(tsc_time, time_after_tsc + tolerance);
  CHECK_GE(tsc_time_now, time_before_tsc - tolerance);
  CHECK_LE(tsc_time_now, time_after_tsc + tolerance);

  // Starting it again does nothing, not even a flush
  test_sink->flush_logs = true;
  Backend::start(backend_options);
  test_sink->flush_logs = false;

  // The caller can still need the last error, which the sink changes
  errno = EDOM;
#if defined(_WIN32)
  ::SetLastError(ERROR_FILE_NOT_FOUND);
#endif

  LOG_INFO(logger, "macro {}", 1);

#if defined(_WIN32)
  DWORD const last_error = ::GetLastError();
  CHECK_EQ(last_error, DWORD{ERROR_FILE_NOT_FOUND});
#endif
  int const error = errno;
  CHECK_EQ(error, EDOM);
  CHECK_EQ(test_sink->take_flushed(), "macro 1;");

  info(logger, "function {}", 2);
  CHECK_EQ(test_sink->take_flushed(), "function 2;");

  LOG_DYNAMIC(logger, LogLevel::Warning, "dynamic level {}", 3);
  CHECK_EQ(test_sink->take_flushed(), "dynamic level 3;");

  LOG_INFO(logger, "sink that logs");
  CHECK_EQ(test_sink->take_flushed(), "sink that logs;nested;");
  CHECK(test_sink->nested_message_was_queued);

  // The periodic tasks run once for each call, so it also returns when they log each time
  test_sink->periodic_tasks_log = true;
  LOG_INFO(logger, "periodic tasks that log");
  CHECK_EQ(test_sink->take_flushed(), "periodic tasks that log;periodic;");
  test_sink->periodic_tasks_log = false;

  // It also returns when each flush logs. What the last one logs is flushed by the next call
  test_sink->flush_logs = true;
  LOG_INFO(logger, "flush that logs");
  CHECK_EQ(test_sink->take_flushed(), "flush that logs;flush;");
  test_sink->flush_logs = false;

  LOG_INFO(logger, "next call");
  CHECK_EQ(test_sink->take_flushed(), "flush;next call;");

  // Also the records that set_immediate_flush() does not flush
  MetricMetadata const* metric_metadata =
    Frontend::create_metric("synchronous_backend_requests", "requests_total", {{"method", "GET"}});

  METRIC(logger, metric_metadata, 4);
  CHECK_EQ(test_sink->take_flushed(), "metric 4;");

  DYNAMIC_METRIC(logger, "synchronous_backend_dynamic", {{"method", "PUT"}}, 5);
  CHECK_EQ(test_sink->take_flushed(), "metric 5;");

  LOG_BINARY(logger, "data", 4);
  CHECK_EQ(test_sink->take_flushed(), "binary 4;");

  logger->init_backtrace(2);
  LOG_BACKTRACE(logger, "backtrace");
  CHECK_EQ(test_sink->take_flushed(), "");

  logger->flush_backtrace();
  CHECK_EQ(test_sink->take_flushed(), "backtrace;");

  // Loggers that are created later. This one publishes metrics through another path
  Logger* system_clock_logger = Frontend::create_or_get_logger(
    logger_name + "_system_clock", sink, PatternFormatterOptions{}, ClockSource::system());

  LOG_INFO(system_clock_logger, "new logger");
  CHECK_EQ(test_sink->take_flushed(), "new logger;");

  METRIC(system_clock_logger, metric_metadata, 6);
  CHECK_EQ(test_sink->take_flushed(), "metric 6;");

  // Not the end of the synchronous writes
  logger->set_immediate_flush(0);
  LOG_INFO(logger, "without immediate flush");
  CHECK_EQ(test_sink->take_flushed(), "without immediate flush;");

  // Calls that wait for the backend
  logger->flush_log();
  CHECK_EQ(Frontend::get_number_of_loggers(), 2);

  Frontend::remove_logger_blocking(system_clock_logger);
  CHECK_EQ(Frontend::get_number_of_loggers(), 1);

  Frontend::remove_logger(logger);
  CHECK_EQ(Frontend::get_number_of_loggers(), 0);

  CHECK_FALSE(test_sink->ran_on_another_thread);

  Backend::stop();
  REQUIRE_FALSE(Backend::is_running());
}
