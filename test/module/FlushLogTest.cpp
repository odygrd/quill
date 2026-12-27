// GCC/libstdc++ needs these declarations before the module import.
#include <cstdlib>
#include <new>
#include <ostream>
#include <typeinfo>
#include <utility>

import quill;

#ifndef QUILL_USE_MODULE
  #define QUILL_USE_MODULE
#endif
#include "quill/HelperMacros.h"
#include "quill/LogMacros.h"

/** A type with operator<<, logged through the macro of quill/HelperMacros.h */
struct Answer
{
  int value;
};

std::ostream& operator<<(std::ostream& stream, Answer const& answer)
{
  return stream << answer.value;
}

QUILL_LOGGABLE_DEFERRED_FORMAT(Answer)

/**
 * flush_log() called from a file that imports the module returns after the backend has written
 * the statement. The process then ends without Backend::stop() and without running the exit
 * handlers, so nothing else can write it.
 */
int main()
{
#if defined(_WIN32)
  // Exercise the exported initializer in an optimized MSVC module importer.
  quill::Backend::start(quill::BackendOptions{}, quill::SignalHandlerOptions{});
  quill::init_signal_handler();

  // The module also has the sinks that exist only on Windows
  auto debugger_sink =
    quill::Frontend::create_or_get_sink<quill::WindowsDebuggerSink>("module_debugger_sink");
  auto event_log_sink = quill::Frontend::create_or_get_sink<quill::WindowsEventLogSink>(
    "module_event_log_sink", "quill_module_test");
#else
  quill::Backend::start();
#endif

  auto console_sink =
    quill::Frontend::create_or_get_sink<quill::ConsoleSink>("module_flush_log_sink");
  quill::Logger* logger =
    quill::Frontend::create_or_get_logger("module_flush_log_logger", std::move(console_sink));

  LOG_INFO(logger, "Flushed through the Quill module: {}", Answer{42});
  logger->flush_log();

  std::_Exit(EXIT_SUCCESS);
}
