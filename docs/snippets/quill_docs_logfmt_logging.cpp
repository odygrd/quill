#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/Logger.h"
#include "quill/sinks/LogfmtSink.h"

#include <string>
#include <utility>

int main()
{
  quill::Backend::start();

  // Or a quill::LogfmtFileSink, created as a quill::FileSink with a path and a FileSinkConfig
  auto logfmt_sink =
    quill::Frontend::create_or_get_sink<quill::LogfmtConsoleSink>("logfmt_console");

  // A logfmt sink writes no pattern, so a logger with only logfmt sinks needs none
  quill::Logger* logger = quill::Frontend::create_or_get_logger("app", std::move(logfmt_sink),
                                                                quill::PatternFormatterOptions{""});

  int request_id = 7;
  std::string user = "alice";

  LOG_INFO(logger, "Request {request_id} from {user} done", request_id, user);
  LOGJ_WARNING(logger, "Slow request", request_id, user);
}
