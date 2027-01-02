#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/c/c_api_impl.h"
#include "quill/sinks/ConsoleSink.h"
#include "quill/sinks/JsonSink.h"

/** Creates the logger "app", which writes text to the console and JSON to a file */
extern "C" void init_logging(char const* json_file)
{
  quill::Backend::start();

  auto console_sink = quill::Frontend::create_or_get_sink<quill::ConsoleSink>("console");
  auto json_sink =
    quill::Frontend::create_or_get_sink<quill::JsonFileSink>(json_file, quill::FileSinkConfig{});

  quill::Frontend::create_or_get_logger("app", {console_sink, json_sink});
}
