/**
 * Copyright(c) 2020-present, Odysseas Georgoudis & quill contributors.
 * Distributed under the MIT License (http://opensource.org/licenses/MIT)
 */

/**
 * The hot path latency of the macro-free functions (quill::info() etc.) with the default unbounded
 * queue. Built once per payload and scenario, see hot_path_bench_config.h and CMakeLists.txt.
 * Setup in quill_hot_path_latency_setup.cpp.
 */

#include "hot_path_bench.h"
#include "quill_hot_path_frontend_options.h"

#include "quill/LogFunctions.h"
#include "quill/Logger.h"
#include "quill/std/Vector.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

using logger_t = quill::LoggerImpl<CustomFrontendOptions>;

// Starts the backend and creates the logger
logger_t* bench_setup();

/***/
void quill_benchmark(std::vector<int32_t> const& thread_count_array, size_t num_iterations_per_thread)
{
  logger_t* logger = bench_setup();

  // Define a logging lambda
#if defined(BENCH_MANY_SITES)
  char const* benchmark_type = "[benchmark_type: many_sites]";
  #define BENCH_LOG(...) quill::info(logger, __VA_ARGS__)
  #include "many_sites.inc"
  #undef BENCH_LOG
#elif defined(BENCH_SCENARIO_DISABLED)
  // A statement below the logger's level
  char const* benchmark_type = "[benchmark_type: int_int_double]";

  auto log_func = [logger](uint64_t i, uint64_t j, double const& d)
  { quill::debug(logger, "Logging int: {}, int: {}, double: {}", i, j, BENCH_DISABLED_ARG(d)); };
#elif defined(BENCH_INT_INT_DOUBLE)
  char const* benchmark_type = "[benchmark_type: int_int_double]";

  auto log_func = [logger](uint64_t i, uint64_t j, double d)
  { quill::info(logger, "Logging int: {}, int: {}, double: {}", i, j, d); };
#elif defined(BENCH_INT_INT_LARGESTR)
  char const* benchmark_type = "[benchmark_type: int_int_largestr]";

  auto log_func = [logger](uint64_t i, uint64_t j, std::string const& s)
  { quill::info(logger, "Logging int: {}, int: {}, string: {}", i, j, s); };
#elif defined(BENCH_VECTOR_LARGESTR)
  char const* benchmark_type = "[benchmark_type: vector_largestr]";

  auto log_func = [logger](uint64_t i, uint64_t j, std::vector<std::string> const& s)
  { quill::info(logger, "Logging int: {}, int: {}, vector: {}", i, j, s); };
#elif defined(BENCH_MULTI_STR)
  char const* benchmark_type = "[benchmark_type: multi_str]";

  auto log_func = [logger](uint64_t i, uint64_t j, BenchMultiStr const& ev)
  {
    quill::info(logger, "req={} latency={:.3f}ms endpoint={} trace={} region={} status={}", ev.req_id + i + j,
                ev.latency_ms, ev.endpoint, ev.trace_id, std::string_view{ev.region_owner}, ev.status);
  };
#else
  static_assert(false,
                "define BENCH_INT_INT_DOUBLE, BENCH_INT_INT_LARGESTR, BENCH_VECTOR_LARGESTR, "
                "BENCH_MULTI_STR, or BENCH_MANY_SITES");
#endif

  auto on_start = [logger]()
  {
    quill::info(logger, "Warm up");
    logger->flush_log(0);
  };

  // Block until the backend has written everything, so the next run starts with an idle backend
  auto on_exit = [logger]() { logger->flush_log(); };

  // Run the benchmark for n threads
  std::string benchmark_name = "Logger: Quill - Benchmark: Caller Thread Latency, Macro Free Mode";
  benchmark_name += " - ";
  benchmark_name += benchmark_type;

  for (auto thread_count : thread_count_array)
  {
    run_benchmark(benchmark_name.c_str(), thread_count, num_iterations_per_thread,
                  MESSAGES_PER_ITERATION, on_start, log_func, on_exit);
  }
}

/***/
int main()
{
  // The main thread shares the first caller's CPU, and creates the logger on it
  set_thread_affinity(1);
  quill_benchmark(THREAD_LIST_COUNT, ITERATIONS);
}
