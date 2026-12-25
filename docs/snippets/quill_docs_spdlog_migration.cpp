#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/Logger.h"
#include "quill/sinks/ConsoleSink.h"

int main()
{
  quill::BackendOptions backend_options;

  // spdlog's level names, indexed by quill::LogLevel: TraceL3, TraceL2, TraceL1, Debug, Info,
  // Notice, Warning, Error, Critical, Backtrace, None
  backend_options.log_level_descriptions = {"trace",    "trace",     "trace",   "debug",
                                            "info",     "notice",    "warning", "error",
                                            "critical", "backtrace", "off"};
  backend_options.check_printable_char = {}; // spdlog writes bytes as they are
  quill::Backend::start(backend_options);

  // [2025-01-31 10:15:00.123] [net] [info] message
  quill::PatternFormatterOptions pattern{"[%(time)] [%(logger)] [%(log_level)] %(message)",
                                         "%Y-%m-%d %H:%M:%S.%Qms", quill::Timezone::LocalTime};
  pattern.add_metadata_to_multi_line_logs = false; // spdlog prefixes only the first line

  quill::ConsoleSinkConfig console_config;
  console_config.set_colour_log_level_only(true); // the default colours the whole line

  auto console_sink = quill::Frontend::create_or_get_sink<quill::ConsoleSink>("console", console_config);
  quill::Logger* net = quill::Frontend::create_or_get_logger("net", console_sink, pattern);

  LOG_INFO(net, "Connected to {}:{}", "example.org", 443);
}
