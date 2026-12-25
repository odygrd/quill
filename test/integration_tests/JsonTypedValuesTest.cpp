#include "doctest/doctest.h"

#include "misc/TestUtilities.h"
#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/Logger.h"
#include "quill/sinks/JsonSink.h"

#include <chrono>
#include <cstdint>
#include <limits>
#include <string>
#include <utility>
#include <vector>

using namespace quill;

/***/
TEST_CASE("json_typed_values")
{
  static constexpr char const* typed_filename = "json_typed_values.json";
  static constexpr char const* default_filename = "json_typed_values_default.json";

  // A check that also rejects a character of numbers
  BackendOptions backend_options;
  backend_options.check_printable_char = [](char c)
  { return (((c >= ' ') && (c <= '~')) || (c == '\n')) && (c != '-'); };
  Backend::start(backend_options);

  FileSinkConfig file_config;
  file_config.set_open_mode('w');

  // Only the message and the arguments
  JsonSinkConfig json_config;
  json_config.set_timestamp_key("");
  json_config.set_file_name_key("");
  json_config.set_line_key("");
  json_config.set_thread_id_key("");
  json_config.set_logger_key("");
  json_config.set_log_level_key("");
  auto default_sink = Frontend::create_or_get_sink<JsonFileSink>(default_filename, file_config, json_config);

  json_config.set_typed_values(true);
  auto typed_sink = Frontend::create_or_get_sink<JsonFileSink>(typed_filename, file_config, json_config);

  Logger* logger = Frontend::create_or_get_logger("json_typed_values_logger",
                                                  {std::move(typed_sink), std::move(default_sink)});

  // Numbers and bools, also with a decimal format
  LOG_INFO(logger, "a {status} {ok} {ratio} {delta} {max}", 200, true, 0.25, -5,
           (std::numeric_limits<uint64_t>::max)());
  LOG_INFO(logger, "b {ms:.2f} {count:d} {size:e} {byte}", 12.5, 3, 1500.0, uint8_t{7});

  // Text, and numbers whose format JSON does not have or that would be read as another number
  LOG_INFO(logger, "c {text} {letter} {hex:x} {wide:3} {zeros:04} {sign:+} {left:<}", "200", '7',
           16, 200, 7, 5, (std::numeric_limits<uint64_t>::max)());
  LOG_INFO(logger, "d {nan} {inf} {negative:.1f}", std::numeric_limits<double>::quiet_NaN(),
           std::numeric_limits<double>::infinity(), -std::numeric_limits<double>::infinity());

  // The count that a rate-limited statement adds
  LOG_INFO_LIMIT(std::chrono::nanoseconds{0}, logger, "e {status}", 200);

  // A stored record keeps its types
  logger->init_backtrace(1);
  LOG_BACKTRACE(logger, "f {status}", 404);
  logger->flush_backtrace();

  // A key that is repaired to valid UTF-8
  LOG_INFO(logger, "g {\xE9} {text}", 1, "2");

  // Values are checked in a message with text, and a number that is changed becomes text
  LOG_INFO(logger, "h {text} {delta} {status}", "ok", -5, 200);

  logger->flush_log();
  Frontend::remove_logger(logger);
  Backend::stop();

  std::vector<std::string> const expected{
    R"({"message":"a {status} {ok} {ratio} {delta} {max}",)"
    R"("status":200,"ok":true,"ratio":0.25,"delta":-5,"max":18446744073709551615})",
    R"({"message":"b {ms:.2f} {count:d} {size:e} {byte}",)"
    R"("ms":12.50,"count":3,"size":1.500000e+03,"byte":7})",
    R"({"message":"c {text} {letter} {hex:x} {wide:3} {zeros:04} {sign:+} {left:<}",)"
    R"("text":"200","letter":"7","hex":"10","wide":"200","zeros":"0007","sign":"+5","left":"18446744073709551615"})",
    R"({"message":"d {nan} {inf} {negative:.1f}","nan":"nan","inf":"inf","negative":"-inf"})",
    "{\"message\":\"e {status} ({occurred}x)\",\"status\":200,\"occurred\":1}",
    R"({"message":"f {status}","status":404})",
    "{\"message\":\"g {\\uFFFD} {text}\",\"\xEF\xBF\xBD\":1,\"text\":\"2\"}",
    R"({"message":"h {text} {delta} {status}","text":"ok","delta":"\\x2D5","status":200})"};

  std::vector<std::string> const typed = testing::file_contents(typed_filename);
  REQUIRE_EQ(typed.size(), expected.size());
  for (size_t i = 0; i < expected.size(); ++i)
  {
    REQUIRE_EQ(typed[i], expected[i]);
  }

  // Every value is a string by default
  std::string const expected_default{
    R"({"message":"a {status} {ok} {ratio} {delta} {max}",)"
    R"("status":"200","ok":"true","ratio":"0.25","delta":"-5","max":"18446744073709551615"})"};

  std::vector<std::string> const untyped = testing::file_contents(default_filename);
  REQUIRE_EQ(untyped.size(), expected.size());
  REQUIRE_EQ(untyped[0], expected_default);

  testing::remove_file(typed_filename);
  testing::remove_file(default_filename);
}
