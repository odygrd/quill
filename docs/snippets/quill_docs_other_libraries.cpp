#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/Logger.h"
#include "quill/core/LogLevel.h"
#include "quill/sinks/ConsoleSink.h"

#include <string_view>
#include <utility>

// Stands for a library that hands its messages to a callback, with the file and line they come from
enum class EngineLogLevel
{
  Debug,
  Warning,
  Error
};

using EngineLogCallback = void (*)(EngineLogLevel level, char const* file, int line,
                                   char const* text, void* user_data);

void run_engine(EngineLogCallback log_callback, void* user_data)
{
  log_callback(EngineLogLevel::Debug, "engine/model.cpp", 112, "loading model {base}\n", user_data);
  log_callback(EngineLogLevel::Warning, "engine/device.cpp", 48, "no GPU found, using the CPU\n", user_data);
}

quill::LogLevel to_quill_level(EngineLogLevel level)
{
  switch (level)
  {
  case EngineLogLevel::Debug:
    return quill::LogLevel::Debug;
  case EngineLogLevel::Warning:
    return quill::LogLevel::Warning;
  case EngineLogLevel::Error:
    return quill::LogLevel::Error;
  }

  return quill::LogLevel::Info;
}

// The callback that this program gives to the library
void log_engine_message(EngineLogLevel level, char const* file, int line, char const* text, void* user_data)
{
  auto* const logger = static_cast<quill::Logger*>(user_data);
  std::string_view message{text};

  // Quill ends the line itself
  if (!message.empty() && message.back() == '\n')
  {
    message.remove_suffix(1);
  }

  // Writes the file and line that the library gives, where LOG_INFO writes the ones of this
  // callback. This library does not give the function. The text is an argument and not the format
  // string, as it can contain braces
  QUILL_LOG_RUNTIME_METADATA(logger, to_quill_level(level), file, static_cast<uint32_t>(line), "",
                             "{}", message);
}

int main()
{
  quill::Backend::start();

  auto console_sink = quill::Frontend::create_or_get_sink<quill::ConsoleSink>("console");
  quill::Logger* logger = quill::Frontend::create_or_get_logger("app", console_sink);

  // A logger of its own shows where a message comes from and has its own log level
  quill::Logger* engine_logger = quill::Frontend::create_or_get_logger("engine", std::move(console_sink));
  engine_logger->set_log_level(quill::LogLevel::Debug);

  LOG_INFO(logger, "Starting the engine");
  run_engine(&log_engine_message, engine_logger);
  LOG_INFO(logger, "The engine has stopped");
}
