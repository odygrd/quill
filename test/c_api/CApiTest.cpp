#include "doctest/doctest.h"

#include "misc/TestUtilities.h"
#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/c/c_api_impl.h"
#include "quill/sinks/FileSink.h"

#include <string>
#include <vector>

using namespace quill;

// In LogFromC.c
extern "C" int quill_test_log_from_c(quill_logger* logger);

/***/
TEST_CASE("c_api")
{
  static constexpr char const* filename = "c_api.log";
  static constexpr char const* simple_filename = "c_api_simple.log";
  testing::remove_file(filename);
  testing::remove_file(simple_filename);

  // C code logs with a logger of C++ code
  Backend::start();
  Frontend::create_or_get_logger(
    "c_api_logger", Frontend::create_or_get_sink<FileSink>(filename),
    PatternFormatterOptions{"%(short_source_location) %(caller_function) %(log_level) %(message)"});

  quill_logger* logger = quill_get_logger("c_api_logger");
  REQUIRE(logger);
  REQUIRE_FALSE(quill_get_logger("c_api_unknown_logger"));
  REQUIRE_FALSE(quill_get_logger(nullptr));

  int const first_line = quill_test_log_from_c(logger);

  // The messages are in the file after a flush
  quill_flush_log(logger);
  std::vector<std::string> const file_contents = testing::file_contents(filename);

  std::vector<std::string> const messages{"INFO no arguments",
                                          "INFO bool true char c",
                                          "INFO signed -1 -2 -3 -4 -5",
                                          "INFO unsigned 1 2 3 4 5",
                                          "INFO enumerations 7 0 bit-fields 5 -2",
                                          "INFO floating point 0.1 0.2 0.3",
                                          "INFO pointers 0x12 0x34",
                                          "INFO format    1 2.00 0xff \"text\"",
                                          "INFO named user_1 login",
                                          "INFO strings literal text []",
                                          "INFO maximum a b c d e f g h i j k l m n o p",
                                          "INFO evaluated 1",
                                          "TRACE_L3 level 0",
                                          "TRACE_L2 level 1",
                                          "TRACE_L1 level 2",
                                          "DEBUG level 3",
                                          "INFO level 4",
                                          "NOTICE level 5",
                                          "WARNING level 6",
                                          "ERROR level 7",
                                          "CRITICAL level 8",
                                          "ERROR dynamic level"};

  REQUIRE_EQ(file_contents.size(), messages.size());

  for (std::string const& message : messages)
  {
    CAPTURE(message);
    REQUIRE(testing::file_contains(file_contents, " quill_test_log_from_c " + message));
  }

  std::string const first_location = "LogFromC.c:" + std::to_string(first_line) + " ";
  REQUIRE(testing::file_contains(file_contents, first_location + "quill_test_log_from_c INFO no arguments"));

  quill_set_log_level(logger, QUILL_LOG_LEVEL_WARNING);
  REQUIRE(quill_should_log(logger, QUILL_LOG_LEVEL_WARNING));
  REQUIRE_FALSE(quill_should_log(logger, QUILL_LOG_LEVEL_INFO));

  // Nothing happens without a logger
  quill_set_log_level(nullptr, QUILL_LOG_LEVEL_INFO);
  quill_log(nullptr, QUILL_LOG_LEVEL_INFO, nullptr, 0, nullptr, "without a logger", nullptr, 0);
  quill_flush_log(nullptr);
  REQUIRE_FALSE(quill_should_log(nullptr, QUILL_LOG_LEVEL_CRITICAL));

#if !defined(QUILL_NO_EXCEPTIONS)
  // A directory is not a file, and neither is a missing name, e.g. of getenv()
  REQUIRE_FALSE(quill_simple_logger("."));
  REQUIRE_FALSE(quill_simple_logger(nullptr));

  // A wrong format string, here without its argument, is an error at run time
  quill_log(logger, QUILL_LOG_LEVEL_WARNING, nullptr, 0, nullptr, "missing {}", nullptr, 0);
  quill_flush_log(logger);
  REQUIRE(
    testing::file_contains(testing::file_contents(filename), "[Could not format log statement"));
#endif

  // A logger of C code, and a message of another language, which has no macros
  quill_logger* simple_logger = quill_simple_logger(simple_filename);
  REQUIRE(simple_logger);
  REQUIRE_EQ(quill_simple_logger(simple_filename), simple_logger);
  quill_log(simple_logger, QUILL_LOG_LEVEL_INFO, nullptr, 0, nullptr, "without a macro", nullptr, 0);

  // The message is in the file after the backend has stopped
  quill_stop();
  REQUIRE_FALSE(Backend::is_running());

  std::vector<std::string> const simple_file_contents = testing::file_contents(simple_filename);
  REQUIRE_EQ(simple_file_contents.size(), 1);
  REQUIRE(testing::file_contains(simple_file_contents, "without a macro"));

  testing::remove_file(filename);
  testing::remove_file(simple_filename);
}
