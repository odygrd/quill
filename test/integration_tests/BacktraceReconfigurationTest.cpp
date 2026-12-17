#include "doctest/doctest.h"

#include "misc/TestUtilities.h"
#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/Logger.h"
#include "quill/sinks/FileSink.h"

#include <string>
#include <vector>

TEST_CASE("backtrace_reconfiguration_follows_queued_errors")
{
  static constexpr char const* filename = "backtrace_reconfiguration.log";
  auto* worker = quill::Backend::acquire_manual_backend_worker();
  worker->init({});

  quill::FileSinkConfig config;
  config.set_open_mode('w');
  auto* logger = quill::Frontend::create_logger(
    "backtrace_reconfiguration", quill::Frontend::create_or_get_sink<quill::FileSink>(filename, config),
    quill::PatternFormatterOptions{"%(message)"});

  // Both errors are still queued when their flush settings change.
  logger->init_backtrace(2, quill::LogLevel::Error);
  LOG_BACKTRACE(logger, "first context");
  LOG_ERROR(logger, "first error");
  logger->init_backtrace(4);
  worker->poll();

  LOG_BACKTRACE(logger, "manual context");
  LOG_ERROR(logger, "second error");
  logger->init_backtrace(2, quill::LogLevel::Error);
  worker->poll();

  quill::Frontend::remove_logger(logger);
  worker->shutdown();

  std::vector<std::string> const expected{"first error", "first context", "second error"};
  CHECK_EQ(quill::testing::file_contents(filename), expected);
  quill::testing::remove_file(filename);
}
