#include "doctest/doctest.h"

#include "misc/TestUtilities.h"
#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/Logger.h"
#include "quill/sinks/FileSink.h"
#include "quill/sinks/JsonSink.h"
#include "quill/sinks/LogRecord.h"

#include <chrono>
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

/**
 * Only the message has the values of arguments without names, so it is then the formatted message,
 * also for the messages that Quill writes for signals and exceptions
 */
TEST_CASE("json_message_has_the_values_of_arguments_without_names")
{
  static constexpr char const* filename = "json_message.json";
  static constexpr char const* configured_filename = "json_message_configured.json";

  quill::Backend::start();

  quill::FileSinkConfig config;
  config.set_open_mode('w');
  auto sink = quill::Frontend::create_or_get_sink<RecordingJsonFileSink>(filename, config);

  // With a key for the formatted message, the message is always the format string
  quill::JsonSinkConfig layout;
  layout.set_message_key("msg");
  layout.set_formatted_message_key("body");
  auto configured =
    quill::Frontend::create_or_get_sink<quill::JsonFileSink>(configured_filename, config, layout);

  auto* logger = quill::Frontend::create_logger("json_message", {sink, configured},
                                                quill::PatternFormatterOptions{""});

  int const status = 200;
  LOG_INFO(logger, "Request {} took {:.2f} ms", "\"/users\"", 1.5);
  LOG_INFO(logger, "{1}\nthen {0} {{}}", "b", "a");
  LOGV_INFO(logger, "Done", status);
  LOG_INFO(logger, "Closed");
  LOG_INFO(logger, "Request {path} done", "/users");
  LOG_INFO_LIMIT(std::chrono::nanoseconds{0}, logger, "Retry {}", 3);

  REQUIRE(quill::Backend::flush_from_signal_handler(SIGTERM));
#if defined(_WIN32)
  REQUIRE(quill::Backend::flush_from_console_handler());
  REQUIRE(quill::Backend::flush_from_exception_filter(0xc0000005u));
#endif
  quill::Frontend::remove_logger_blocking(logger);
  quill::Backend::stop();

  // A layout of the application still receives the format string
  REQUIRE_GE(sink->formats.size(), 6u);
  CHECK_EQ(sink->formats[0], "Request {} took {:.2f} ms");
  CHECK_EQ(sink->formats[4], "Request {path} done");
  sink.reset();
  configured.reset();

  std::vector<std::string> messages;
  messages.emplace_back(R"("Request \"/users\" took 1.50 ms"})");
  messages.emplace_back(R"("a\nthen b {}"})");
  messages.emplace_back(R"("Done [status: 200]"})");
  messages.emplace_back(R"("Closed"})");
  messages.emplace_back("\"Retry 3 (1x)\"}");
  messages.emplace_back("\"Received signal: SIGTERM (signum: " + std::to_string(SIGTERM) + ")\"}");
#if defined(_WIN32)
  messages.emplace_back("\"Program interrupted by Ctrl+C or Ctrl+Break signal\"}");
  messages.emplace_back("\"Received exception: EXCEPTION_ACCESS_VIOLATION (Code: 3221225477)\"}");
#endif

  std::vector<std::string> const records = quill::testing::file_contents(filename);
  std::vector<std::string> const configured_records = quill::testing::file_contents(configured_filename);
  for (std::string const& message : messages)
  {
    CHECK(quill::testing::file_contains(records, "\"message\":" + message));
    CHECK(quill::testing::file_contains(configured_records, "\"body\":" + message));
  }

  // The values of named arguments have fields of their own
  std::string const named = R"("message":"Request {path} done","path":"/users"})";
  CHECK(quill::testing::file_contains(records, named));

  std::string const configured_named = R"("msg":"Request {path} done","body":"Request /users done","path":"/users"})";
  std::string const configured_positional =
    R"("msg":"Request {} took {:.2f} ms","body":"Request \"/users\" took 1.50 ms"})";
  std::string const configured_rate_limited = "\"msg\":\"Retry {}\",\"body\":\"Retry 3 (1x)\"}";
  CHECK(quill::testing::file_contains(configured_records, configured_named));
  CHECK(quill::testing::file_contains(configured_records, configured_positional));
  CHECK(quill::testing::file_contains(configured_records, configured_rate_limited));

  quill::testing::remove_file(filename);
  quill::testing::remove_file(configured_filename);
}
