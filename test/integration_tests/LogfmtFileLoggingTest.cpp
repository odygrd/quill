#include "doctest/doctest.h"

#include "misc/TestUtilities.h"
#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/sinks/LogfmtSink.h"

#include <cctype>
#include <chrono>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

using namespace quill;

/**
 * Checks that the line starts with a time in RFC 3339 in UTC with nanoseconds, e.g.
 * time=2026-12-02T09:30:15.123456789Z, and that it has a thread id, and replaces them by T and N
 */
std::string normalize_logfmt_line(std::string const& line)
{
  std::string const time_format{"time=dddd-dd-ddTdd:dd:dd.dddddddddZ "};
  REQUIRE_GE(line.size(), time_format.size());

  for (size_t i = 0; i < time_format.size(); ++i)
  {
    bool const matches = (time_format[i] == 'd') ? (std::isdigit(static_cast<unsigned char>(line[i])) != 0)
                                                 : (line[i] == time_format[i]);
    REQUIRE_MESSAGE(matches, line);
  }

  std::string normalized = "time=T " + line.substr(time_format.size());

  size_t const thread_begin = normalized.find(" thread=") + 8;
  size_t const thread_end = normalized.find(' ', thread_begin);
  REQUIRE_LT(thread_begin, thread_end);
  normalized.replace(thread_begin, thread_end - thread_begin, "N");

  return normalized;
}

/***/
TEST_CASE("logfmt_file_logging")
{
  static constexpr char const* filename = "logfmt_file_logging.log";
  static std::string const logger_name = "logfmt_logger";

  // Start the logging backend thread
  Backend::start();

  auto logfmt_sink = Frontend::create_or_get_sink<LogfmtFileSink>(filename,
                                                                  []()
                                                                  {
                                                                    FileSinkConfig cfg;
                                                                    cfg.set_open_mode('w');
                                                                    return cfg;
                                                                  }());

  // The sink writes no pattern, so the logger formats none
  Logger* logger =
    Frontend::create_or_get_logger(logger_name, std::move(logfmt_sink), PatternFormatterOptions{""});

  int const request_id = 7;
  std::string const user = "alice";

  size_t const positional_line = __LINE__ + 1;
  LOG_INFO(logger, "Request {} from {} done", request_id, user);

  size_t const named_line = __LINE__ + 1;
  LOG_WARNING(logger, "Request {request_id} from {user} took {duration_ms:.1f} ms", request_id, user, 3.5);

  size_t const logj_line = __LINE__ + 1;
  LOGJ_INFO(logger, "Request done", request_id, user);

  size_t const multi_line = __LINE__ + 1;
  LOG_INFO(logger, "First line\nsecond line {value}", "two words");

  size_t const quotes_line = __LINE__ + 1;
  LOG_INFO(logger, "Say \"hi\" to {name} in {path}", "Bob \"B\"", "C:\\dir");

  size_t const reserved_line = __LINE__ + 1;
  LOG_INFO(logger, "Echo {msg} at {level}", "hello", 3);

  // Two labels that are the same once the space becomes '_' keep a key each
  size_t const labels_line = __LINE__ + 1;
  LOG_INFO(logger, "Record {user id} {user_id}", 12, 34);

  size_t const named_rate_line = __LINE__ + 1;
  LOG_INFO_LIMIT(std::chrono::nanoseconds{0}, logger, "Retry {attempt}", 1);

  size_t const positional_rate_line = __LINE__ + 1;
  LOG_INFO_LIMIT(std::chrono::nanoseconds{0}, logger, "Retry {} of {}", 1, 3);

  // The MDC fields of the thread follow the arguments, also when an argument has the same name
  logger->set_mdc("request_id", 42, "session", "mobile app");

  size_t const mdc_line = __LINE__ + 1;
  LOG_INFO(logger, "Connected");

  size_t const mdc_named_line = __LINE__ + 1;
  LOG_INFO(logger, "Retry request {request_id}", request_id);

  logger->clear_mdc();

  size_t const cleared_mdc_line = __LINE__ + 1;
  LOG_INFO(logger, "Disconnected");

  logger->flush_log();
  Frontend::remove_logger(logger);

  // Wait until the backend thread stops for test stability
  Backend::stop();

#if defined(QUILL_DISABLE_FILE_INFO)
  // The source location is compiled out, and the caller is an empty value
  auto const caller = [](size_t) { return std::string{"caller=\"\""}; };
#else
  auto const caller = [](size_t line_number)
  { return "caller=LogfmtFileLoggingTest.cpp:" + std::to_string(line_number); };
#endif

  std::string const prefix = "time=T level=INFO logger=logfmt_logger ";

  std::vector<std::string> const expected_lines{
    prefix + caller(positional_line) + " thread=N msg=\"Request 7 from alice done\"",
    "time=T level=WARNING logger=logfmt_logger " + caller(named_line) +
      " thread=N msg=\"Request 7 from alice took 3.5 ms\" request_id=7 user=alice duration_ms=3.5",
    prefix + caller(logj_line) + " thread=N msg=\"Request done 7, alice\" request_id=7 user=alice",
    prefix + caller(multi_line) +
      " thread=N msg=\"First line\\nsecond line two words\" value=\"two words\"",
    prefix + caller(quotes_line) +
      " thread=N msg=\"Say \\\"hi\\\" to Bob \\\"B\\\" in C:\\\\dir\" name=\"Bob \\\"B\\\"\" "
      "path=C:\\dir",
    prefix + caller(reserved_line) + " thread=N msg=\"Echo hello at 3\" msg_1=hello level_1=3",
    prefix + caller(labels_line) + " thread=N msg=\"Record 12 34\" user_id_1=12 user_id=34",
    prefix + caller(named_rate_line) + " thread=N msg=\"Retry 1 (1x)\" attempt=1 occurred=1",
    prefix + caller(positional_rate_line) + " thread=N msg=\"Retry 1 of 3 (1x)\"",
    prefix + caller(mdc_line) + " thread=N msg=Connected request_id=42 session=\"mobile app\"",
    prefix + caller(mdc_named_line) +
      " thread=N msg=\"Retry request 7\" request_id=7 request_id_1=42 session=\"mobile app\"",
    prefix + caller(cleared_mdc_line) + " thread=N msg=Disconnected"};

  std::vector<std::string> const file_contents = testing::file_contents(filename);
  REQUIRE_EQ(file_contents.size(), expected_lines.size());

  for (size_t i = 0; i < expected_lines.size(); ++i)
  {
    REQUIRE_EQ(normalize_logfmt_line(file_contents[i]), expected_lines[i]);
  }

  testing::remove_file(filename);
}
