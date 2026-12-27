#include "doctest/doctest.h"

#include "misc/DocTestExtensions.h"
#include "misc/TestUtilities.h"
#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/sinks/JsonSink.h"
#include "quill/sinks/RotatingJsonFileSink.h"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <sstream>
#include <string>
#include <vector>

using namespace quill;

/**
 * Replaces the value of `key` in a JSON line by `replacement`
 * @return the value it had
 */
std::string replace_json_value(std::string& line, std::string const& key, std::string const& replacement)
{
  std::string const prefix = "\"" + key + "\":\"";
  size_t const value_begin = line.find(prefix);
  REQUIRE_MESSAGE(value_begin != std::string::npos, line);

  size_t const begin = value_begin + prefix.size();
  size_t const end = line.find('"', begin);
  std::string const value = line.substr(begin, end - begin);
  line.replace(begin, end - begin, replacement);
  return value;
}

/** @return true for a time in RFC 3339 in UTC with nanoseconds, e.g. 2026-12-02T09:30:15.123456789Z */
bool is_rfc3339(std::string const& value)
{
  std::string const format{"dddd-dd-ddTdd:dd:dd.dddddddddZ"};

  if (value.size() != format.size())
  {
    return false;
  }

  for (size_t i = 0; i < format.size(); ++i)
  {
    bool const is_digit = std::isdigit(static_cast<unsigned char>(value[i])) != 0;

    if ((format[i] == 'd') ? !is_digit : (value[i] != format[i]))
    {
      return false;
    }
  }

  return true;
}

/** @return true for one or more digits */
bool is_number(std::string const& value)
{
  return !value.empty() &&
    std::all_of(value.begin(), value.end(),
                [](char c) { return std::isdigit(static_cast<unsigned char>(c)) != 0; });
}

/***/
TEST_CASE("json_sink_config_logging")
{
  static constexpr char const* filename = "json_sink_config_logging.json";
  static constexpr char const* rotating_filename = "json_sink_config_logging_rotating.json";
  static constexpr char const* rotated_filename = "json_sink_config_logging_rotating.1.json";
  static std::string const logger_name = "json_sink_config_logger";

  // Start the logging backend thread
  BackendOptions bo;

  // Silence the error_notifier as we are capturing the stdout in the test
  bo.error_notifier = [](std::string const&) {};
  Backend::start(bo);

  testing::CaptureStdout();

  // Short keys and no thread id
  JsonSinkConfig console_config;
  console_config.set_timestamp_key("ts");
  console_config.set_thread_id_key("");
  console_config.set_log_level_key("severity");

  auto console_sink = Frontend::create_or_get_sink<JsonConsoleSink>("json_sink_config_console", console_config);

  // Every key renamed, and lower case level names
  JsonSinkConfig file_config;
  file_config.set_timestamp_key("when");
  file_config.set_file_name_key("src.file");
  file_config.set_line_key("src.line");
  file_config.set_thread_id_key("tid");
  file_config.set_logger_key("component");
  file_config.set_log_level_key("lvl");
  file_config.set_message_key("text");
  file_config.set_template_key("format");
  file_config.set_log_level_description(LogLevel::Info, "info");
  file_config.set_log_level_description(LogLevel::Warning, "warn");

  FileSinkConfig file_sink_config;
  file_sink_config.set_open_mode('w');
  auto file_sink = Frontend::create_or_get_sink<JsonFileSink>(filename, file_sink_config, file_config);

  // No source location or thread id, and the time in nanoseconds since epoch
  JsonSinkConfig rotating_config;
  rotating_config.set_timestamp_format(JsonSinkConfig::TimestampFormat::EpochNanoseconds);
  rotating_config.set_file_name_key("");
  rotating_config.set_line_key("");
  rotating_config.set_thread_id_key("");
  rotating_config.set_log_level_key("severity");

  // Each record of the rotating logger is larger than half of the file, so the second one rotates
  // the file on the size of its configured layout
  RotatingFileSinkConfig rotating_sink_config;
  rotating_sink_config.set_open_mode('w');
  rotating_sink_config.set_rotation_max_file_size(1024);
  auto rotating_sink = Frontend::create_or_get_sink<RotatingJsonFileSink>(
    rotating_filename, rotating_sink_config, rotating_config);

  // The sinks write no pattern, so the loggers format none
  Logger* logger = Frontend::create_or_get_logger(
    logger_name, {std::move(console_sink), std::move(file_sink)}, PatternFormatterOptions{""});
  Logger* rotating_logger = Frontend::create_or_get_logger(
    logger_name + "_rotating", std::move(rotating_sink), PatternFormatterOptions{""});

  size_t const info_line = __LINE__ + 1;
  LOG_INFO(logger, "Request {request_id} from {user} done", 7, "alice");

  // A named argument with a key of the record gets a suffix
  size_t const warning_line = __LINE__ + 1;
  LOG_WARNING(logger, "Slow {severity} request", "user value");

  std::string const first_payload(300, 'a');
  std::string const second_payload(300, 'b');
  LOG_INFO(rotating_logger, "Payload {payload}", first_payload);
  LOG_WARNING(rotating_logger, "Payload {payload}", second_payload);

  logger->flush_log();
  rotating_logger->flush_log();
  Frontend::remove_logger(logger);
  Frontend::remove_logger(rotating_logger);

  // Wait until the backend thread stops for test stability
  Backend::stop();

  std::string const captured_stdout = testing::GetCapturedStdout();
  std::stringstream stdout_stream{captured_stdout};
  std::vector<std::string> console_contents;
  for (std::string line; std::getline(stdout_stream, line);)
  {
    console_contents.push_back(line);
  }

#if defined(QUILL_DISABLE_FILE_INFO)
  // The source location is compiled out, and its fields are empty
  std::string const source_file{};
  auto const source_line = [](size_t) { return std::string{}; };
#else
  std::string const source_file{"JsonSinkConfigLoggingTest.cpp"};
  auto const source_line = [](size_t line_number) { return std::to_string(line_number); };
#endif

  std::string const info_args = R"("request_id":7,"user":"alice"})";

  REQUIRE_EQ(console_contents.size(), 2);
  for (std::string& line : console_contents)
  {
    REQUIRE(is_rfc3339(replace_json_value(line, "ts", "T")));
  }

  REQUIRE_EQ(console_contents[0],
             R"({"ts":"T","file_name":")" + source_file + R"(","line":")" + source_line(info_line) +
               R"(","logger":"json_sink_config_logger","severity":"INFO",)" +
               R"("message":"Request 7 from alice done",)" + info_args);
  REQUIRE_EQ(console_contents[1],
             R"({"ts":"T","file_name":")" + source_file + R"(","line":")" + source_line(warning_line) +
               R"(","logger":"json_sink_config_logger","severity":"WARNING",)" +
               R"("message":"Slow user value request",)" + R"("severity_1":"user value"})");

  std::vector<std::string> file_contents = testing::file_contents(filename);
  REQUIRE_EQ(file_contents.size(), 2);
  for (std::string& line : file_contents)
  {
    REQUIRE(is_rfc3339(replace_json_value(line, "when", "T")));
    REQUIRE(is_number(replace_json_value(line, "tid", "N")));
  }

  REQUIRE_EQ(file_contents[0],
             R"({"when":"T","src.file":")" + source_file + R"(","src.line":")" + source_line(info_line) +
               R"(","tid":"N","component":"json_sink_config_logger","lvl":"info",)" +
               R"("text":"Request 7 from alice done",)" +
               R"("format":"Request {request_id} from {user} done",)" + info_args);
  REQUIRE_EQ(file_contents[1],
             R"({"when":"T","src.file":")" + source_file + R"(","src.line":")" + source_line(warning_line) +
               R"(","tid":"N","component":"json_sink_config_logger","lvl":"warn",)" +
               R"("text":"Slow user value request","format":"Slow {severity} request",)" +
               R"("severity":"user value"})");

  // The first record is in the file that was rotated, the second in the new one
  std::vector<std::string> rotated_contents = testing::file_contents(rotated_filename);
  std::vector<std::string> rotating_contents = testing::file_contents(rotating_filename);
  REQUIRE_EQ(rotated_contents.size(), 1);
  REQUIRE_EQ(rotating_contents.size(), 1);
  REQUIRE(is_number(replace_json_value(rotated_contents[0], "timestamp", "T")));
  REQUIRE(is_number(replace_json_value(rotating_contents[0], "timestamp", "T")));

  REQUIRE_EQ(rotated_contents[0],
             R"({"timestamp":"T","logger":"json_sink_config_logger_rotating","severity":"INFO",)"
             R"("message":"Payload )" +
               first_payload + R"(","payload":")" + first_payload + R"("})");
  REQUIRE_EQ(rotating_contents[0],
             R"({"timestamp":"T","logger":"json_sink_config_logger_rotating","severity":"WARNING",)"
             R"("message":"Payload )" +
               second_payload + R"(","payload":")" + second_payload + R"("})");

  testing::remove_file(filename);
  testing::remove_file(rotating_filename);
  testing::remove_file(rotated_filename);
}
