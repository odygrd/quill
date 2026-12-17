#include "doctest/doctest.h"

#include "misc/TestUtilities.h"
#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/Logger.h"
#include "quill/sinks/FileSink.h"
#include "quill/sinks/JsonSink.h"
#include "quill/sinks/LogRecord.h"

#include <csignal>
#include <string>
#include <vector>

class RecordingJsonFileSink final : public quill::JsonFileSink
{
public:
  using JsonFileSink::JsonFileSink;

  void generate_json_message(quill::LogRecord const& record, char const* message_format) override
  {
    formats.emplace_back(message_format);
    JsonFileSink::generate_json_message(record, message_format);
  }

  std::vector<std::string> formats;
};

TEST_CASE("json_handler_messages_include_diagnostic_values")
{
  static constexpr char const* filename = "json_handler_messages.json";
  static constexpr char const* configured_filename = "json_configured_handler_messages.json";

  quill::Backend::start();
  quill::FileSinkConfig config;
  config.set_open_mode('w');
  quill::JsonSinkConfig layout;
  layout.set_message_key("msg");
  layout.set_formatted_message_key("body");
  auto sink = quill::Frontend::create_or_get_sink<RecordingJsonFileSink>(filename, config);
  auto configured =
    quill::Frontend::create_or_get_sink<quill::JsonFileSink>(configured_filename, config, layout);
  auto* logger = quill::Frontend::create_logger("json_handler_messages", {sink, configured},
                                                quill::PatternFormatterOptions{""});

  // The same positional template from the application stays a template.
  LOG_INFO(logger, "Received signal: {} (signum: {})", "\"test\"", 1);
  REQUIRE(quill::Backend::flush_from_signal_handler(SIGTERM));
#if defined(_WIN32)
  REQUIRE(quill::Backend::flush_from_console_handler());
  REQUIRE(quill::Backend::flush_from_exception_filter(0xc0000005u));
#endif
  quill::Frontend::remove_logger_blocking(logger);
  quill::Backend::stop();

  REQUIRE_GE(sink->formats.size(), 2u);
  CHECK_EQ(sink->formats[0], "Received signal: {} (signum: {})");
  CHECK_EQ(sink->formats[1], sink->formats[0]);
  sink.reset();
  configured.reset();

  auto check_messages = [](char const* path, std::string const& key)
  {
    auto records = quill::testing::file_contents(path);
    std::string const prefix = "\"" + key + "\":\"";
    CHECK(quill::testing::file_contains(records, prefix + "Received signal: {} (signum: {})\""));
    CHECK(quill::testing::file_contains(
      records, prefix + "Received signal: SIGTERM (signum: " + std::to_string(SIGTERM) + ")\""));
#if defined(_WIN32)
    CHECK(quill::testing::file_contains(records, prefix + "Program interrupted by Ctrl+C or Ctrl+Break signal\""));
    CHECK(quill::testing::file_contains(
      records, prefix + "Received exception: EXCEPTION_ACCESS_VIOLATION (Code: 3221225477)\""));
#endif
    quill::testing::remove_file(path);
    return records;
  };
  auto const records = check_messages(filename, "message");
  CHECK_FALSE(quill::testing::file_contains(records, "\"body\":"));
  auto const configured_records = check_messages(configured_filename, "msg");
  std::string const body = R"json("body":"Received signal: \"test\" (signum: 1)")json";
  CHECK(quill::testing::file_contains(configured_records, body));
  CHECK(quill::testing::file_contains(configured_records,
                                      "\"body\":\"Received signal: SIGTERM (signum: "));
}
