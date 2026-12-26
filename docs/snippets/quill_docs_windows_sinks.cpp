#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/Logger.h"
#include "quill/core/LogLevel.h"
#include "quill/core/PatternFormatterOptions.h"
#include "quill/sinks/WindowsDebuggerSink.h"
#include "quill/sinks/WindowsEventLogSink.h"

int main()
{
  quill::Backend::start();

  // A double click on a line in the Output window of Visual Studio opens its source
  quill::WindowsDebuggerSinkConfig debugger_config;
  debugger_config.set_override_pattern_formatter_options(
    quill::PatternFormatterOptions{"%(full_path)(%(line_number)): %(log_level) %(message)"});
  auto debugger_sink =
    quill::Frontend::create_or_get_sink<quill::WindowsDebuggerSink>("debugger", debugger_config);

  // MyService is the event source
  auto event_log_sink =
    quill::Frontend::create_or_get_sink<quill::WindowsEventLogSink>("event_log", "MyService");
  event_log_sink->set_log_level_filter(quill::LogLevel::Warning);

  quill::Logger* logger = quill::Frontend::create_or_get_logger("root", {debugger_sink, event_log_sink});

  LOG_INFO(logger, "Service started");
  LOG_ERROR(logger, "Cannot read {}", "settings.json");
}
