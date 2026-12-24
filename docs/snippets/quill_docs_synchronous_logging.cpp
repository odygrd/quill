#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/Logger.h"
#include "quill/sinks/ConsoleSink.h"

#include <string_view>

int main(int argc, char** argv)
{
  // With --sync there is no backend thread: each log call writes its message before it returns
  quill::BackendOptions backend_options;
  backend_options.synchronous = (argc > 1) && (std::string_view{argv[1]} == "--sync");
  quill::Backend::start(backend_options);

  quill::Logger* logger = quill::Frontend::create_or_get_logger(
    "root", quill::Frontend::create_or_get_sink<quill::ConsoleSink>("console"));

  LOG_INFO(logger, "The same code logs in both modes");
}
