#include "doctest/doctest.h"

#include "misc/TestUtilities.h"
#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/sinks/FileSink.h"
#include "quill/sinks/JsonSink.h"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <utility>
#include <vector>

using namespace quill;

/***/
TEST_CASE("json_multi_line_metadata")
{
  static constexpr char const* filename = "json_multi_line_metadata.log";
  static constexpr char const* json_filename = "json_multi_line_metadata.json";
  static std::string const logger_name_a = "logger_a";
  static std::string const logger_name_b = "logger_b";
  static std::string const logger_name_c = "json_multi_line_named_args";
  std::string const caller_function{QUILL_FUNCTION_NAME};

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

  auto json_file_sink = Frontend::create_or_get_sink<JsonFileSink>(
    json_filename,
    []()
    {
      FileSinkConfig cfg;
      cfg.set_open_mode('w');
      return cfg;
    }(),
    FileEventNotifier{});

  Logger* logger_a = Frontend::create_or_get_logger(
    logger_name_a, std::initializer_list<std::shared_ptr<Sink>>{json_file_sink, file_sink},
    PatternFormatterOptions{
      "%(time) [%(thread_id)] %(short_source_location:<28) LOG_%(log_level:<9) %(logger:<12) "
      "%(message) %(caller_function)",
      "%H:%M:%S.%Qns", Timezone::LocalTime, true});

  std::vector<std::shared_ptr<Sink>> sinks_vec{json_file_sink, file_sink};
  Logger* logger_b = Frontend::create_or_get_logger(
    logger_name_b, std::move(sinks_vec),
    PatternFormatterOptions{
      "%(time) [%(thread_id)] %(short_source_location:<28) LOG_%(log_level:<9) %(logger:<12) "
      "%(message) %(caller_function)",
      "%H:%M:%S.%Qns", Timezone::LocalTime, false});

  // A pattern with %(named_args) prints them once, after the last line
  Logger* logger_c = Frontend::create_or_get_logger(
    logger_name_c, file_sink, PatternFormatterOptions{"%(logger) %(message) [%(named_args)]"});

  LOG_INFO(logger_a, "This is a multiline info message.\nLine 2: {val_1}.\nLine 3: {val_2}.",
           "data1", "data2");
  LOG_WARNING(logger_a, "Warning: Multiple issues detected:\n1. {val_1}.\n2. {val_2}.\n3. {val_3}.",
              "issue1", "issue2", "issue3");
  LOG_INFO(logger_a, "Another multiline info message.\nLine 2: [{val_1}]\n", "data1");

  LOG_INFO(logger_b, "This is a multiline info message.\nLine 2: {val_1}.\nLine 3: {val_2}.",
           "data3", "data4");
  LOG_WARNING(logger_b, "Warning: Multiple issues detected:\n1. {val_1}.\n2. {val_2}.\n3. {val_3}.",
              "issue4", "issue5", "issue6");
  LOG_INFO(logger_b, "Another multiline info message.\nLine 2: [{val_1}]\n", "data1");

  LOG_INFO(logger_c, "Named arguments printed once.\nLine 2: {val_1}.", "data5");

  Logger* logger_d = Frontend::create_or_get_logger("json_multi_line_crlf", file_sink,
                                                    PatternFormatterOptions{"%(message)%(mdc)"});
  logger_d->set_mdc("id", 42);
  LOG_INFO(logger_d, "{text}", "OK\r\nReady");

  logger_a->flush_log();
  Frontend::remove_logger(logger_a);
  Frontend::remove_logger(logger_b);
  Frontend::remove_logger(logger_c);
  Frontend::remove_logger(logger_d);

  // Wait until the backend thread stops for test stability
  Backend::stop();

  // Read file and check
  std::vector<std::string> const file_contents = quill::testing::file_contents(filename);
  REQUIRE_EQ(file_contents.size(), 22);
  {
    std::ifstream file{filename, std::ios::binary};
    std::string const bytes{std::istreambuf_iterator<char>{file}, {}};
    CHECK_NE(bytes.find("OK [id: 42]\r\nReady [id: 42]\n"), std::string::npos);
  }

  // Each line of logger_a has the metadata, and no continuation line of logger_b has it
  auto const has_line = [&file_contents](std::string const& line)
  { return std::find(file_contents.begin(), file_contents.end(), line) != file_contents.end(); };

  std::string expected_string = logger_name_a + "     This is a multiline info message.";
  REQUIRE(quill::testing::file_contains(file_contents, expected_string));

  expected_string = logger_name_a + "     Line 2: data1. " + caller_function;
  REQUIRE(quill::testing::file_contains(file_contents, expected_string));

  expected_string = logger_name_a + "     Line 3: data2. " + caller_function;
  REQUIRE(quill::testing::file_contains(file_contents, expected_string));

  expected_string = logger_name_a + "     Warning: Multiple issues detected:";
  REQUIRE(quill::testing::file_contains(file_contents, expected_string));

  expected_string = logger_name_a + "     1. issue1. " + caller_function;
  REQUIRE(quill::testing::file_contains(file_contents, expected_string));

  expected_string = logger_name_a + "     2. issue2. " + caller_function;
  REQUIRE(quill::testing::file_contains(file_contents, expected_string));

  expected_string = logger_name_a + "     3. issue3. " + caller_function;
  REQUIRE(quill::testing::file_contains(file_contents, expected_string));

  expected_string = logger_name_a + "     Another multiline info message.";
  REQUIRE(quill::testing::file_contains(file_contents, expected_string));

  expected_string = logger_name_a + "     Line 2: [data1] " + caller_function;
  REQUIRE(quill::testing::file_contains(file_contents, expected_string));

  expected_string = logger_name_b + "     This is a multiline info message.";
  REQUIRE(quill::testing::file_contains(file_contents, expected_string));

  REQUIRE(has_line("Line 2: data3."));
  REQUIRE(has_line("Line 3: data4. " + caller_function));

  expected_string = logger_name_b + "     Warning: Multiple issues detected:";
  REQUIRE(quill::testing::file_contains(file_contents, expected_string));

  REQUIRE(has_line("1. issue4."));
  REQUIRE(has_line("2. issue5."));
  REQUIRE(has_line("3. issue6. " + caller_function));

  expected_string = logger_name_b + "     Another multiline info message.";
  REQUIRE(quill::testing::file_contains(file_contents, expected_string));

  REQUIRE(has_line("Line 2: [data1] " + caller_function));

  REQUIRE(has_line(logger_name_c + " Named arguments printed once."));
  REQUIRE(has_line("Line 2: data5. [val_1: data5]"));

  std::vector<std::string> const file_contents_json = quill::testing::file_contents(json_filename);
  REQUIRE_EQ(file_contents_json.size(), 6);

  expected_string = R"("logger":"logger_a","log_level":"INFO","message":"This is a multiline info message. Line 2: {val_1}. Line 3: {val_2}.","val_1":"data1","val_2":"data2"})";
  REQUIRE(quill::testing::file_contains(file_contents_json, expected_string));

  expected_string = R"("logger":"logger_b","log_level":"INFO","message":"Another multiline info message. Line 2: [{val_1}] ","val_1":"data1"})";
  REQUIRE(quill::testing::file_contains(file_contents_json, expected_string));

  testing::remove_file(filename);
  testing::remove_file(json_filename);
}
