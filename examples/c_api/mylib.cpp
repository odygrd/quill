#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/Logger.h"
#include "quill/c/c_api_impl.h"
#include "quill/sinks/ConsoleSink.h"

/**
 * This example is a shared library that logs with Quill and exposes only C functions. It includes
 * quill/c/c_api_impl.h, so it exports the C API too: its callers log through it, and do not set up
 * Quill themselves.
 */

static quill::Logger* logger = nullptr;

extern "C" QUILL_EXPORT void mylib_init()
{
  quill::Backend::start();

  auto console_sink = quill::Frontend::create_or_get_sink<quill::ConsoleSink>("console");
  logger = quill::Frontend::create_or_get_logger("mylib", console_sink);
}

extern "C" QUILL_EXPORT void mylib_run(int job) { LOG_INFO(logger, "Running job {}", job); }
