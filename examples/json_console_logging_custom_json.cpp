#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/Logger.h"
#include "quill/bundled/fmt/format.h"
#include "quill/sinks/JsonSink.h"

#include <string>

/**
 * This example shows how to customize the JSON payload emitted by
 * `JsonConsoleSink`.
 */
class MyJsonConsoleSink : public quill::JsonConsoleSink
{
  void generate_json_message(quill::LogRecord const& record, char const* message_format) override
  {
    // format json as desired; escape any text that can contain quotes, backslashes or control characters
    _json_message.append(fmtquill::format(R"({{"timestamp":"{}","log_level":"{}","message":")",
                                          std::to_string(record.log_timestamp), record.log_level_description));
    // the values of named arguments are added below, the values of {} arguments are only in the formatted message
    append_json_escaped(_json_message, record.named_args ? std::string_view{message_format} : record.log_message);
    _json_message.append(std::string_view{"\""});

    // add log statement arguments as key-values to the json
    if (record.named_args)
    {
      for (auto const& [key, value] : *record.named_args)
      {
        _json_message.append(std::string_view{",\""});
        append_json_escaped(_json_message, key);
        _json_message.append(std::string_view{"\":\""});
        append_json_escaped(_json_message, value);
        _json_message.append(std::string_view{"\""});
      }
    }
  }
};

int main()
{
  // Start the backend thread
  quill::BackendOptions backend_options;
  quill::Backend::start(backend_options);

  // Frontend

  // Create a json sink
  auto json_sink = quill::Frontend::create_or_get_sink<MyJsonConsoleSink>("json_sink_1");

  // PatternFormatter is only used for non-structured logs formatting
  // When logging only json, it is ideal to set the logging pattern to empty to avoid unnecessary message formatting.
  quill::Logger* logger = quill::Frontend::create_or_get_logger(
    "json_logger", std::move(json_sink),
    quill::PatternFormatterOptions{"", "%H:%M:%S.%Qns", quill::Timezone::GmtTime});

  int var_a = 123;
  std::string var_b = "test";

  // Log via the convenient LOGJ_ macros
  LOGJ_INFO(logger, "A json message", var_a, var_b);

  // Or manually specify the desired names of each variable
  LOG_INFO(logger, "A json message with {var_1} and {var_2}", var_a, var_b);
}
