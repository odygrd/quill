#include "quill/LogMacros.h"
#include "quill/SimpleSetup.h"

int main()
{
  // To enable the built-in signal handler, replace this first call to quill::simple_logger()
  // with quill::simple_logger_with_signal_handler(). Both log to the console by default.
  auto* logger = quill::simple_logger();
  LOG_INFO(logger, "Hello from {}!", "Quill");

  // log to a file
  auto* logger2 = quill::simple_logger("test.log");
  LOG_WARNING(logger2, "This message goes to a file");
}
