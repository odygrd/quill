/**
 * Copyright(c) 2020-present, Odysseas Georgoudis & quill contributors.
 * Distributed under the MIT License (http://opensource.org/licenses/MIT)
 */

/**
 * Setup of ../hot_path_latency/quill_hot_path_latency.cpp in synchronous mode.
 */

#include "../hot_path_latency/quill_hot_path_frontend_options.h"

#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/Logger.h"
#include "quill/sinks/FileSink.h"

#include <utility>

using frontend_t = quill::FrontendImpl<CustomFrontendOptions>;
using logger_t = quill::LoggerImpl<CustomFrontendOptions>;

/***/
logger_t* bench_setup()
{
  // No backend thread: each log call writes its message and flushes the sink
  quill::BackendOptions backend_options;
  backend_options.synchronous = true;
  quill::Backend::start(backend_options);

  quill::FileSinkConfig file_sink_config;
  file_sink_config.set_open_mode('w');
  auto file_sink = frontend_t::create_or_get_sink<quill::FileSink>(BENCH_LOG_FILENAME, file_sink_config);

  logger_t* logger = frontend_t::create_or_get_logger(
    "root", std::move(file_sink),
    quill::PatternFormatterOptions{
      "%(time) [%(thread_id)] %(short_source_location) %(log_level) %(message)", "%H:%M:%S.%Qns",
      quill::Timezone::GmtTime, false});

  // Measure enabled logging regardless of the application environment.
  logger->set_log_level(quill::LogLevel::Info);

  return logger;
}
