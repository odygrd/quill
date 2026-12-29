#include "doctest/doctest.h"

#include "misc/DocTestExtensions.h"
#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/sinks/JsonSink.h"
#include "quill/sinks/LogfmtSink.h"

#include <cstdio>
#include <string>

using namespace quill;

/***/
TEST_CASE("structured_console_sinks_stderr")
{
  BackendOptions backend_options;

  // The test reads stderr, where the messages of the backend would also go
  backend_options.error_notifier = [](std::string const&) {};
  Backend::start(backend_options);

  JsonSinkConfig json_config;
  json_config.set_message_key("text");

  quill::testing::CaptureStdout();
  quill::testing::CaptureStderr();

  Logger* logger = Frontend::create_or_get_logger(
    "structured_stderr",
    {Frontend::create_or_get_sink<JsonConsoleSink>("structured_stderr_json", "stderr"),
     Frontend::create_or_get_sink<JsonConsoleSink>("structured_stderr_json_config", json_config,
                                                   "stderr"),
     Frontend::create_or_get_sink<LogfmtConsoleSink>("structured_stderr_logfmt", "stderr")});

  LOG_INFO(logger, "Listening on port {port}", 8080);
  logger->flush_log();

  // The result of the program
  std::fputs("result", stdout);

  std::string const captured_stdout = quill::testing::GetCapturedStdout();
  std::string const captured_stderr = quill::testing::GetCapturedStderr();

  Frontend::remove_logger(logger);
  Backend::stop();

  REQUIRE_EQ(captured_stdout, "result");
  REQUIRE_NE(captured_stderr.find("\"message\":\"Listening on port 8080\",\"port\":8080}\n"), std::string::npos);
  REQUIRE_NE(captured_stderr.find("\"text\":\"Listening on port 8080\",\"port\":8080}\n"), std::string::npos);
  REQUIRE_NE(captured_stderr.find("msg=\"Listening on port 8080\" port=8080\n"), std::string::npos);
}
