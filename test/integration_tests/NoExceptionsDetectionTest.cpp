#include "doctest/doctest.h"

#include "misc/TestUtilities.h"
#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/sinks/FileSink.h"

#include <cstdio>
#include <string>
#include <utility>
#include <vector>

// Compiled with -fno-exceptions
#if !defined(QUILL_NO_EXCEPTIONS)
  #error "Quill defines QUILL_NO_EXCEPTIONS when exceptions are off"
#endif

using namespace quill;

/***/
TEST_CASE("no_exceptions_detection")
{
  static constexpr char const* filename = "no_exceptions_detection.log";
  static std::string const logger_name = "no_exceptions_detection_logger";

  Backend::start();

  auto file_sink = Frontend::create_or_get_sink<FileSink>(
    filename,
    []()
    {
      FileSinkConfig cfg;
      cfg.set_open_mode('w');
      return cfg;
    }(),
    FileEventNotifier{});

  Logger* logger = Frontend::create_or_get_logger(logger_name, std::move(file_sink));

  LOG_INFO(logger, "Hello {}", 1);

  logger->flush_log();
  Frontend::remove_logger(logger);
  Backend::stop();

  std::vector<std::string> const file_contents = quill::testing::file_contents(filename);
  CHECK(quill::testing::file_contains(file_contents, logger_name + " Hello 1"));

  testing::remove_file(filename);
}
