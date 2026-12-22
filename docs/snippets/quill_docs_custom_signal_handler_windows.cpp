#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/Logger.h"
#include "quill/sinks/FileSink.h"

#include <csignal>
#include <cstdint>
#include <windows.h>

namespace
{
// SIGABRT and SIGTERM. Does not log: the backend thread writes the records queued before the
// signal, then the crash message, and flushes the sinks
void on_signal(int signal_number)
{
  quill::Backend::flush_from_signal_handler(signal_number);

  if (signal_number == SIGTERM)
  {
    // Takes its default action, which ends the process
    std::signal(SIGTERM, SIG_DFL);
    std::raise(SIGTERM);
  }

  // abort() goes on after its signal, and Windows reports the crash
}

// Ctrl+C and Ctrl+Break
BOOL WINAPI on_console_event(DWORD event)
{
  if ((event == CTRL_C_EVENT) || (event == CTRL_BREAK_EVENT))
  {
    quill::Backend::flush_from_console_handler();
  }

  // The next handler, by default the one of Windows, ends the process
  return FALSE;
}

LPTOP_LEVEL_EXCEPTION_FILTER previous_exception_filter{nullptr};

// Crashes, e.g. an access violation
LONG WINAPI on_exception(EXCEPTION_POINTERS* exception)
{
  quill::Backend::flush_from_exception_filter(static_cast<uint32_t>(exception->ExceptionRecord->ExceptionCode));

  // The filter of the C runtime calls std::terminate() for an uncaught C++ exception
  return previous_exception_filter ? previous_exception_filter(exception) : EXCEPTION_CONTINUE_SEARCH;
}
} // namespace

int main()
{
  // Without SignalHandlerOptions, Quill installs no handlers of its own
  quill::Backend::start();

  previous_exception_filter = SetUnhandledExceptionFilter(on_exception);
  SetConsoleCtrlHandler(on_console_event, TRUE);
  std::signal(SIGABRT, on_signal);
  std::signal(SIGTERM, on_signal);

  quill::Logger* logger = quill::Frontend::create_or_get_logger(
    "root", quill::Frontend::create_or_get_sink<quill::FileSink>("custom_signal_handler.log"));

  LOG_INFO(logger, "Written even if the program crashes next");
}
