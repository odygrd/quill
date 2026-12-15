#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/Logger.h"
#include "quill/sinks/FileSink.h"

#include <csignal>

namespace
{
// Does not log: the backend thread writes the records queued before the signal, then the crash
// message, and flushes the sinks
void on_signal(int signal_number)
{
  quill::Backend::flush_from_signal_handler(signal_number);

  // Then the signal takes its default action, e.g. a core dump for SIGSEGV
  std::signal(signal_number, SIG_DFL);
  std::raise(signal_number);
}
} // namespace

int main()
{
  // Without SignalHandlerOptions, Quill installs no handlers of its own
  quill::Backend::start();

  int const signal_numbers[] = {SIGTERM, SIGINT, SIGABRT, SIGFPE, SIGILL, SIGSEGV, SIGBUS};
  for (int signal_number : signal_numbers)
  {
    std::signal(signal_number, on_signal);
  }

  quill::Logger* logger = quill::Frontend::create_or_get_logger(
    "root", quill::Frontend::create_or_get_sink<quill::FileSink>("custom_signal_handler.log"));

  LOG_INFO(logger, "Written even if the program crashes next");
}
