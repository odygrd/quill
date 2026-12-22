#include "doctest/doctest.h"

#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/Logger.h"
#include "quill/sinks/LogRecord.h"
#include "quill/sinks/Sink.h"
#include "quill/std/Stacktrace.h"

#include <chrono>
#include <stacktrace>
#include <string>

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
  auto const trace = std::stacktrace::current(0, 8);
  LOG_ERROR(logger, "trace {}", trace);

  quill::BackendOptions options;
  // Longer than the rest of the test, so that the exit handler writes the last record
  options.sleep_duration = std::chrono::seconds{1};
  options.check_printable_char = {};
  quill::Backend::start(options);
  logger->flush_log();
  REQUIRE_EQ(sink->message, "trace " + std::to_string(trace));

  // Written by the exit handler of Backend::start(). The Microsoft library registers an exit handler
  // of its own when it formats a trace, which hangs the exit when the backend thread does it there.
  LOG_ERROR(logger, "last trace {}", std::stacktrace::current(0, 8));
}
