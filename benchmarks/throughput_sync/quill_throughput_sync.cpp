#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <thread>
#include <utility>
#include <vector>

#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/sinks/FileSink.h"

static constexpr size_t iterations_per_producer = 4'000'000 / QUILL_BENCH_PRODUCERS / QUILL_BENCH_DIVISOR;
static constexpr size_t total_iterations = iterations_per_producer * QUILL_BENCH_PRODUCERS;

/***/
void pin_to_cpu(uint16_t cpu)
{
  // Pinning can legitimately fail (e.g. Apple Silicon does not support the affinity policy); warn
  // and continue instead of terminating the benchmark
#if defined(QUILL_NO_EXCEPTIONS)
  quill::detail::set_cpu_affinity({cpu});
#else
  try
  {
    quill::detail::set_cpu_affinity({cpu});
  }
  catch (std::exception const& e)
  {
    std::cerr << "Failed to set cpu affinity: " << e.what() << std::endl;
  }
#endif
}

/***/
void log_messages(quill::Logger* logger)
{
  for (size_t iteration = 0; iteration < iterations_per_producer; ++iteration)
  {
    double const number = static_cast<double>(iteration) / 2;

    // Cycle between five log statements: an application does not repeat a single one
    switch (iteration % 5)
    {
    case 0:
      LOG_INFO(logger, "Iteration: {} int: {} double: {}", iteration, iteration * 2, number);
      break;
    case 1:
      LOG_INFO(logger, "Request: {} status: {} elapsed: {}", iteration, "completed", number);
      break;
    case 2:
      LOG_INFO(logger, "Connection: {} bytes: {}", iteration, iteration * 2);
      break;
    case 3:
      LOG_INFO(logger, "Session: {} user: {} sequence: {}", iteration, "guest", iteration * 2);
      break;
    default:
      LOG_INFO(logger, "Worker: {} processed: {} load: {}", iteration, iteration * 2, number);
      break;
    }
  }
}

/**
 * The throughput of synchronous logging: there is no backend thread, and each log call writes its
 * message to the file before it returns.
 */
int main()
{
  quill::BackendOptions backend_options;
  backend_options.synchronous = true;
  quill::Backend::start(backend_options);

  quill::FileSinkConfig file_sink_config;
  file_sink_config.set_open_mode('w');
  auto file_sink =
    quill::Frontend::create_or_get_sink<quill::FileSink>("quill_throughput_sync.log", file_sink_config);

  quill::Logger* logger = quill::Frontend::create_or_get_logger(
    "bench_logger", std::move(file_sink),
    quill::PatternFormatterOptions{
      "%(time) [%(thread_id)] %(short_source_location) %(log_level) %(message)", "%H:%M:%S.%Qns",
      quill::Timezone::LocalTime, false});

  // Measure enabled logging regardless of the application environment.
  logger->set_log_level(quill::LogLevel::Info);

  std::atomic<size_t> ready_producers{0};
  std::atomic<bool> start{false};
  std::vector<std::thread> producers;

  for (uint16_t producer = 0; producer < QUILL_BENCH_PRODUCERS; ++producer)
  {
    producers.emplace_back(
      [logger, producer, &ready_producers, &start]()
      {
        pin_to_cpu(static_cast<uint16_t>(producer + 1));
        LOG_INFO(logger, "Warm up");

        ready_producers.fetch_add(1);
        while (!start.load())
        {
        }

        log_messages(logger);
      });
  }

  while (ready_producers.load() != QUILL_BENCH_PRODUCERS)
  {
  }

  auto const start_time = std::chrono::steady_clock::now();
  start.store(true);

  for (std::thread& producer : producers)
  {
    producer.join();
  }

  auto const elapsed = std::chrono::steady_clock::now() - start_time;
  double const elapsed_seconds = std::chrono::duration<double>(elapsed).count();

  std::cout << fmtquill::format(
                 "Throughput is {:.2f} million msgs/sec average, total time elapsed: {} ms for {} "
                 "log messages \n",
                 static_cast<double>(total_iterations) / elapsed_seconds / 1e6,
                 std::chrono::duration_cast<std::chrono::milliseconds>(elapsed).count(), total_iterations)
            << std::endl;
}
