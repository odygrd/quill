#include "quill/LogMacros.h"
#include "quill/SimpleSetup.h"

int main()
{
  quill::BackendOptions backend_options;
  backend_options.synchronous = true;

  // The first call starts the backend with these options, and later calls ignore theirs
  quill::Logger* logger = quill::simple_logger("stdout", backend_options);

  LOG_INFO(logger, "Converted {} files", 3);
}
