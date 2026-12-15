#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/backend/SignalHandler.h"
#include "quill/backend/SignalHandlerFlush.h"
#include "quill/sinks/FileSink.h"

#include <utility>

#include <windows.h>

/** The singletons of this DLL, in the order DllSharedSingletonsTest compares them */
QUILL_EXPORT void singletons_dll_instances(void const** instances)
{
  instances[0] = &quill::detail::LoggerManager::instance();
  instances[1] = &quill::detail::SinkManager::instance();
  instances[2] = &quill::detail::ThreadContextManager::instance();
  instances[3] = &quill::detail::MetricManager::instance();
  instances[4] = &quill::detail::BackendManager::instance();
  instances[5] = &quill::detail::SignalHandlerContext::instance();
  instances[6] = &quill::detail::RdtscClock::RdtscTicks::instance();
  instances[7] = &quill::detail::SignalHandlerFlushContext::instance();
}

QUILL_EXPORT void singletons_dll_start_backend()
{
  quill::Backend::start(quill::BackendOptions{}, quill::SignalHandlerOptions{});
}

/** @return true when the console handler of this DLL is not installed */
QUILL_EXPORT bool singletons_dll_console_handler_removed()
{
  // Removing a console handler that is not installed fails
  return !SetConsoleCtrlHandler(quill::detail::on_console_signal, FALSE);
}

/** Gets the sink of `filename` through its name and creates a logger that writes to it */
QUILL_EXPORT quill::Logger* singletons_dll_create_logger(char const* logger_name,
                                                         char const* filename, quill::Sink** sink)
{
  auto file_sink = quill::Frontend::create_or_get_sink<quill::FileSink>(filename);
  *sink = file_sink.get();
  return quill::Frontend::create_or_get_logger(logger_name, std::move(file_sink));
}

QUILL_EXPORT void singletons_dll_log(quill::Logger* logger, char const* message)
{
  LOG_INFO(logger, "{}", message);
}
