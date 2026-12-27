#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/Logger.h"
#include "quill/sinks/FileSink.h"
#include "quill/sinks/JsonSink.h"
#include "quill/sinks/Sink.h"

#include <memory>
#include <utility>
#include <vector>

int main(int argc, char* argv[])
{
  quill::Backend::start();

  // The log that people read
  std::vector<std::shared_ptr<quill::Sink>> sinks;
  sinks.push_back(quill::Frontend::create_or_get_sink<quill::FileSink>("app.log", quill::FileSinkConfig{}));

  // The same records for a log collector, only when a file name is given, e.g. `./app app.json`
  if (argc > 1)
  {
    sinks.push_back(quill::Frontend::create_or_get_sink<quill::JsonFileSink>(argv[1], quill::FileSinkConfig{}));
  }

  quill::Logger* logger = quill::Frontend::create_or_get_logger("app", std::move(sinks));

  // One statement writes to every sink
  LOG_INFO(logger, "{method} {path} returned {status} in {duration_ms} ms", "GET", "/users", 200, 12.5);
  LOG_WARNING(logger, "Cache miss for {key}", "session:42");
}
