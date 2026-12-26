#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/Logger.h"
#include "quill/sinks/JsonSink.h"

#include <utility>

int main()
{
  quill::Backend::start();

  // The keys, the types, the level names and the timestamp that a log pipeline expects
  quill::JsonSinkConfig json_config;
  json_config.set_timestamp_key("ts");
  json_config.set_timestamp_format(quill::JsonSinkConfig::TimestampFormat::Rfc3339Utc);
  json_config.set_log_level_key("severity");
  json_config.set_log_level_description(quill::LogLevel::Warning, "WARN");
  json_config.set_thread_id_key("");  // leaves the field out
  json_config.set_typed_values(true); // numbers and bools without quotes

  // A JsonFileSink takes it after its FileSinkConfig
  auto json_sink = quill::Frontend::create_or_get_sink<quill::JsonConsoleSink>("json", json_config);

  quill::Logger* logger = quill::Frontend::create_or_get_logger("app", std::move(json_sink),
                                                                quill::PatternFormatterOptions{""});

  LOG_WARNING(logger, "Request {request_id} took {duration_ms} ms", 7, 1250);
}
