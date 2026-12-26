#include "doctest/doctest.h"

#include "misc/TestUtilities.h"
#include "quill/Backend.h"
#include "quill/CsvWriter.h"
#include "quill/Frontend.h"
#include "quill/Logger.h"
#include "quill/core/QuillError.h"
#include "quill/sinks/NullSink.h"

#include <cstdlib>
#include <string>
#include <vector>

using namespace quill;

struct FrontendSetLogLevelCsvSchema
{
  static constexpr char const* header = "request_id";
  static constexpr char const* format = "{}";
};

struct FrontendSetLogLevelOptions : FrontendOptions
{
  static constexpr QueueType queue_type = QueueType::BoundedBlocking;
};

/***/
TEST_CASE("frontend_set_log_level")
{
  static constexpr char const* filename = "frontend_set_log_level.csv";

  testing::remove_file(filename);

  // This test has its own executable, so the variable is set before the first logger is created
  static constexpr char const* env_log_levels =
    "debug,frontend_set_log_level_other_options=critical,frontend_set_log_level_later=critical";

#if defined(_WIN32)
  _putenv_s("QUILL_LOG_LEVEL", env_log_levels);
#else
  setenv("QUILL_LOG_LEVEL", env_log_levels, 1);
#endif

  Backend::start();

#if !defined(QUILL_NO_EXCEPTIONS)
  // An internal level, which log_level_from_string("backtrace") returns. It changes nothing
  REQUIRE_THROWS_AS(Frontend::set_log_level(LogLevel::Backtrace), QuillError);
#endif

  auto sink = Frontend::create_or_get_sink<NullSink>("frontend_set_log_level_sink");
  Logger* logger = Frontend::create_or_get_logger("frontend_set_log_level_logger", sink);
  auto* other_options_logger = FrontendImpl<FrontendSetLogLevelOptions>::create_or_get_logger(
    "frontend_set_log_level_other_options", sink);
  CsvWriter<FrontendSetLogLevelCsvSchema, FrontendOptions> csv_writer{filename};
  REQUIRE_EQ(logger->get_log_level(), LogLevel::Debug);
  REQUIRE_EQ(other_options_logger->get_log_level(), LogLevel::Critical);

  Frontend::set_log_level(LogLevel::Error);
  REQUIRE_EQ(logger->get_log_level(), LogLevel::Error);
  REQUIRE_EQ(other_options_logger->get_log_level(), LogLevel::Error);

  // A logger created later has the level too, in place of its own one of the environment
  Logger* later_logger = Frontend::create_or_get_logger("frontend_set_log_level_later", sink);
  REQUIRE_EQ(later_logger->get_log_level(), LogLevel::Error);

  later_logger->set_log_level(LogLevel::Info);
  REQUIRE_EQ(later_logger->get_log_level(), LogLevel::Info);
  REQUIRE_EQ(logger->get_log_level(), LogLevel::Error);

  // The rows of a writer are not log statements
  csv_writer.append_row(1001);
  csv_writer.close();

  Backend::stop();

  REQUIRE_EQ(testing::file_contents(filename).size(), 2);

  testing::remove_file(filename);
}
