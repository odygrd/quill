/**
 * Copyright(c) 2020-present, Odysseas Georgoudis & quill contributors.
 * Distributed under the MIT License (http://opensource.org/licenses/MIT)
 */

/**
 * Setup of quill_hot_path_latency.cpp and quill_hot_path_latency_macro_free.cpp, see
 * CMakeLists.txt.
 */

#include "hot_path_bench.h"
#include "quill_hot_path_frontend_options.h"

#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/Logger.h"
#include "quill/sinks/FileSink.h"

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <thread>
#include <utility>

using frontend_t = quill::FrontendImpl<CustomFrontendOptions>;
using logger_t = quill::LoggerImpl<CustomFrontendOptions>;

/***/
logger_t* bench_setup()
{
  std::remove(BENCH_LOG_FILENAME);

  quill::BackendOptions backend_options;
#if !defined(__APPLE__) || !defined(__aarch64__)
  backend_options.cpu_affinity = {static_cast<uint16_t>(bench_cpu(5))};
#endif
  // The backend never sleeps, the most responsive setting
  backend_options.sleep_duration = std::chrono::nanoseconds{0};
  quill::Backend::start(backend_options);

  // wait for the backend thread to start
  std::this_thread::sleep_for(std::chrono::seconds(1));

  // Frontend
  auto file_sink = frontend_t::create_or_get_sink<quill::FileSink>(
    BENCH_LOG_FILENAME,
    []()
    {
      quill::FileSinkConfig cfg;
      cfg.set_open_mode('w');
      cfg.set_filename_append_option(quill::FilenameAppendOption::None);
      return cfg;
    }(),
    quill::FileEventNotifier{});

#ifdef BENCH_QUILL_SYSTEM_CLOCK
  constexpr quill::ClockSource clock_source = quill::ClockSource::system();
#else
  // Quill's default clock source
  constexpr quill::ClockSource clock_source = quill::ClockSource::tsc();
#endif

  logger_t* logger = frontend_t::create_or_get_logger(
    "root", std::move(file_sink),
    quill::PatternFormatterOptions{"%(time) [%(thread_id)] %(short_source_location:<28) "
                                   "LOG_%(log_level:<9) %(logger:<12) %(message)",
                                   "%H:%M:%S.%Qns", quill::Timezone::GmtTime, false},
    clock_source);

  // Measure enabled logging regardless of the application environment.
  logger->set_log_level(quill::LogLevel::Info);

  return logger;
}
