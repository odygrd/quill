#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/Logger.h"
#include "quill/sinks/CompactFileSink.h"
#include "quill/sinks/ConsoleSink.h"

#include <string>

int main()
{
  quill::Backend::start();

  // Every record goes to the compact file
  auto compact_sink = quill::Frontend::create_or_get_sink<quill::CompactFileSink>("app.qlog");

  // And the warnings and errors to the console, as text. The backend formats only their messages
  auto console_sink = quill::Frontend::create_or_get_sink<quill::ConsoleSink>("console");
  console_sink->set_log_level_filter(quill::LogLevel::Warning);

  quill::Logger* logger = quill::Frontend::create_or_get_logger("app", {compact_sink, console_sink});

  std::string const path = "/users";

  for (int i = 0; i < 1000; ++i)
  {
    LOG_INFO(logger, "GET {path} returned {status} in {duration_ms} ms", path, 200, 0.25 * i);
  }

  LOG_WARNING(logger, "Cache miss for {}", path);
}
