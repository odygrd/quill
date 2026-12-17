#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/Logger.h"
#include "quill/sinks/JsonSink.h"
#include <string>
#include <utility>

int main()
{
  quill::Backend::start();

  auto json_sink = quill::Frontend::create_or_get_sink<quill::JsonFileSink>(
    "example_json.log", quill::FileSinkConfig{});

  // A JSON-only logger can skip formatting the text line.
  quill::Logger* logger = quill::Frontend::create_or_get_logger("json_logger", std::move(json_sink),
                                                                quill::PatternFormatterOptions{""});

  int var_a = 123;
  std::string var_b = "test";

  // Log via the convenient LOGJ_ macros
  LOGJ_INFO(logger, "A json message", var_a, var_b);

  // Or manually specify the desired names of each variable
  LOG_INFO(logger, "A json message with {var_1} and {var_2}", var_a, var_b);
}