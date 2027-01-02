#pragma once

#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/Logger.h"
#include "quill/backend/BackendOptions.h"
#include "quill/core/FrontendOptions.h"
#include "quill/core/LogLevel.h"
#include "quill/core/PatternFormatterOptions.h"
#include "quill/sinks/FileSink.h"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>

#ifndef FUZZER_FRONTEND_OPTIONS
  #define FUZZER_FRONTEND_OPTIONS quill::FrontendOptions
#endif

using FuzzerFrontend = quill::FrontendImpl<FUZZER_FRONTEND_OPTIONS>;

// Global logger instance
static quill::LoggerImpl<FUZZER_FRONTEND_OPTIONS>* g_logger{nullptr};

/** Each fuzzer that includes this file defines it */
static int fuzz_one_input(uint8_t const* data, size_t size);

static void start_quill()
{
  // Lower the limits for additional testing
  quill::BackendOptions backend_options;
  backend_options.transit_event_buffer_initial_capacity = 2;

  // The default one prints hundreds of times a second when a queue grows. With an empty one, Quill
  // does not check for dropped messages
  backend_options.error_notifier = [](std::string const&) {};

#ifdef FUZZER_BACKEND_THREAD
  // Each input waits for this thread, so it does not sleep
  backend_options.sleep_duration = std::chrono::nanoseconds{0};
  backend_options.enable_yield_when_idle = true;
#else
  // Faster, for the fuzzers that do not test threads or queues
  backend_options.synchronous = true;
#endif

  quill::PatternFormatterOptions pattern_options;

#ifdef FUZZER_USE_BINARY_MODE
  // Raw binary data: no printable char check and no suffix
  backend_options.check_printable_char = {};
  pattern_options.format_pattern = "%(message)";
  pattern_options.add_metadata_to_multi_line_logs = false;
  pattern_options.pattern_suffix = quill::PatternFormatterOptions::NO_SUFFIX;
#endif

  quill::Backend::start(backend_options);

  // A file would fill the disk in a run of hours
  auto file_sink = FuzzerFrontend::create_or_get_sink<quill::FileSink>("/dev/null");

  g_logger = FuzzerFrontend::create_or_get_logger("root", std::move(file_sink), pattern_options);
  g_logger->set_log_level(quill::LogLevel::TraceL3);
}

extern "C" int LLVMFuzzerTestOneInput(uint8_t const* data, size_t size)
{
  // OSS-Fuzz allows 25 seconds for an input, and a larger one can take longer. The limit is not
  // lower because some fuzzers log messages of 64 KiB
  if (size > 128 * 1024)
  {
    return 0;
  }

  // Not in LLVMFuzzerInitialize(): AFL++ forks after it, and the new process would have no backend thread
  if (!g_logger)
  {
    start_quill();
  }

  int const result = fuzz_one_input(data, size);

  // The backend finishes with this input, so that an error belongs to the input that is saved
  g_logger->flush_log();

  return result;
}
