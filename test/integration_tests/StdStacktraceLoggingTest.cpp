#include "doctest/doctest.h"

#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/Logger.h"
#include "quill/sinks/LogRecord.h"
#include "quill/sinks/Sink.h"
#include "quill/std/Stacktrace.h"

#include <stacktrace>
#include <string>
#include <utility>

namespace
{
class TraceSink final : public quill::Sink
{
public:
  void write_log(quill::LogRecord const& record) override { message = record.log_message; }
  void flush_sink(quill::SinkFlushReason) override {}
  std::string message;
};
} // namespace

TEST_CASE("std_stacktrace_logging")
{
  auto sink = quill::Frontend::create_or_get_sink<TraceSink>("std_stacktrace_sink");
  auto* logger = quill::Frontend::create_logger("std_stacktrace_logger", sink);
  auto trace = std::stacktrace::current(0, 8);
  std::string const expected = "trace " + std::to_string(trace);
  LOG_ERROR(logger, "trace {}", std::move(trace));

  // The backend formats the saved frames after the caller has moved the trace into the queue.
  quill::BackendOptions options;
  options.check_printable_char = {};
  quill::Backend::start(options);
  quill::Frontend::remove_logger_blocking(logger);
  quill::Backend::stop();
  REQUIRE_EQ(sink->message, expected);
}
