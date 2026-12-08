#include "doctest/doctest.h"

#include "misc/TestUtilities.h"
#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogFunctions.h"
#include "quill/sinks/FileSink.h"
#include "quill/sinks/NullSink.h"

#include <chrono>
#include <cstdio>
#include <string>
#include <vector>

/***/
TEST_CASE("macro_free_backtrace_flush_on_error")
{
  using namespace quill;

  static constexpr char const* filename = "macro_free_backtrace_flush_on_error.log";
  static std::string const logger_name = "logger";

  // Start the logging backend thread
  Backend::start();

  Frontend::preallocate();

  // Set writing logging to a file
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

  Logger* filler_logger = Frontend::create_or_get_logger(
    "filler", Frontend::create_or_get_sink<NullSink>("macro_free_backtrace_flush_null_sink"));

  // Enable backtrace for 2 messages for error
  logger->init_backtrace(2, LogLevel::Error);

  // flush backtrace on error
  info(logger, "Before backtrace log");
  for (size_t i = 0; i < 12; ++i)
  {
#if defined(__aarch64__) || ((__ARM_ARCH >= 6) || defined(_M_ARM64))
    // On ARM we add a small delay because log messages can get the same timestamp from rdtsc
    // when in this loop and make the test unstable
    std::this_thread::sleep_for(std::chrono::microseconds{200});
#endif
    backtrace(logger, "Backtrace log {}", i);
  }

  // The events of another logger of this thread take the slots of the stored backtrace events in
  // the backend before the error flushes them, so the stored events must not refer to anything in
  // those slots. Flushed in batches, so that the backend's buffer does not grow
  for (size_t batch = 0; batch < 4; ++batch)
  {
    for (size_t i = 0; i < 100; ++i)
    {
      info(filler_logger, "Filler log {}", i);
    }

    filler_logger->flush_log();
  }

  error(logger, "After error");

  // flush here and resume test
  logger->flush_log();

  // reset backtrace for 4 messages for error
  logger->init_backtrace(4, LogLevel::Error);

  for (size_t i = 0; i < 512; ++i)
  {
    backtrace(logger, "More backtrace log {}", i);
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
  error(logger, "After another error");

  logger->flush_log();
  Frontend::remove_logger(filler_logger);
  Frontend::remove_logger(logger);

  // Wait until the backend thread stops for test stability
  Backend::stop();

  // Read file and check
  std::vector<std::string> const file_contents = quill::testing::file_contents(filename);

  REQUIRE_EQ(file_contents.size(), 9);

  std::string expected_string_1 = "LOG_INFO      " + logger_name + "       Before backtrace log";
  REQUIRE(quill::testing::file_contains(file_contents, expected_string_1));

  std::string expected_string_2 = "LOG_ERROR     " + logger_name + "       After error";
  REQUIRE(quill::testing::file_contains(file_contents, expected_string_2));

  std::string expected_string_3 = "LOG_BACKTRACE " + logger_name + "       Backtrace log 10";
  REQUIRE(quill::testing::file_contains(file_contents, expected_string_3));

  std::string expected_string_4 = "LOG_BACKTRACE " + logger_name + "       Backtrace log 11";
  REQUIRE(quill::testing::file_contains(file_contents, expected_string_4));

  std::string expected_string_5 = "LOG_BACKTRACE " + logger_name + "       More backtrace log 508";
  REQUIRE(quill::testing::file_contains(file_contents, expected_string_5));

  std::string expected_string_6 = "LOG_BACKTRACE " + logger_name + "       More backtrace log 509";
  REQUIRE(quill::testing::file_contains(file_contents, expected_string_6));

  std::string expected_string_7 = "LOG_BACKTRACE " + logger_name + "       More backtrace log 510";
  REQUIRE(quill::testing::file_contains(file_contents, expected_string_7));

  std::string expected_string_8 = "LOG_BACKTRACE " + logger_name + "       More backtrace log 511";
  REQUIRE(quill::testing::file_contains(file_contents, expected_string_8));

  std::string expected_string_9 = "LOG_ERROR     " + logger_name + "       After another error";
  REQUIRE(quill::testing::file_contains(file_contents, expected_string_9));

  testing::remove_file(filename);
}
