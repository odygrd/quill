#include <chrono>
#include <iostream>

#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/sinks/FileSink.h"

static constexpr size_t total_iterations = 4'000'000 / QUILL_BENCH_DIVISOR;

/**
 * The backend worker just spins, so we just measure the total time elapsed for total_iterations
 */
int main()
{
  // main thread affinity - pinning can legitimately fail (e.g. Apple Silicon does not support
  // the affinity policy); warn and continue instead of terminating the benchmark
#if defined(QUILL_NO_EXCEPTIONS)
  quill::detail::set_cpu_affinity({1});
#else
  try
  {
    quill::detail::set_cpu_affinity({1});
  }
  catch (std::exception const& e)
  {
    std::cerr << "Failed to set cpu affinity: " << e.what() << std::endl;
  }
#endif

  quill::BackendOptions backend_options;
  backend_options.cpu_affinity = {5};
  backend_options.sleep_duration = std::chrono::nanoseconds{0};
  backend_options.transit_events_hard_limit = 1;
  backend_options.transit_events_soft_limit = 1;
  backend_options.transit_event_buffer_initial_capacity = 1;
  backend_options.log_timestamp_ordering_grace_period = std::chrono::microseconds{1};

  // Start the logging backend thread and give it some time to init
  quill::Backend::start(backend_options);

  std::this_thread::sleep_for(std::chrono::milliseconds{100});

  // Create a file sink to write to a file
  std::shared_ptr<quill::Sink> file_sink = quill::Frontend::create_or_get_sink<quill::FileSink>(
    "quill_backend_total_time.log",
    []()
    {
      quill::FileSinkConfig cfg;
      cfg.set_open_mode('w');
      return cfg;
    }(),
    quill::FileEventNotifier{});

  quill::Logger* logger = quill::Frontend::create_or_get_logger(
    "bench_logger", std::move(file_sink),
    quill::PatternFormatterOptions{
      "%(time) [%(thread_id)] %(short_source_location) %(log_level) %(message)", "%H:%M:%S.%Qns",
      quill::Timezone::LocalTime, false});
  // Measure enabled logging regardless of the application environment.
  logger->set_log_level(quill::LogLevel::Info);

  quill::Frontend::preallocate();

  // start counting the time until backend worker finishes
  auto const start_time = std::chrono::steady_clock::now();
  for (size_t iteration = 0; iteration < total_iterations; ++iteration)
  {
    // Cycle between five log statements: an application does not repeat a single one
    switch (iteration % 5)
    {
    case 0:
      LOG_INFO(logger, "Iteration: {} int: {} double: {}", iteration, iteration * 2,
               static_cast<double>(iteration) / 2);
      break;
    case 1:
      LOG_INFO(logger, "Order: {} quantity: {} price: {}", iteration, iteration * 2,
               static_cast<double>(iteration) / 2);
      break;
    case 2:
      LOG_INFO(logger, "Request: {} bytes: {} elapsed: {}", iteration, iteration * 2,
               static_cast<double>(iteration) / 2);
      break;
    case 3:
      LOG_INFO(logger, "Session: {} sequence: {} latency: {}", iteration, iteration * 2,
               static_cast<double>(iteration) / 2);
      break;
    default:
      LOG_INFO(logger, "Worker: {} processed: {} load: {}", iteration, iteration * 2,
               static_cast<double>(iteration) / 2);
      break;
    }
  }

  // block until all messages are flushed
  logger->flush_log(0);

  auto const end_time = std::chrono::steady_clock::now();
  auto const delta = end_time - start_time;
  auto delta_d = std::chrono::duration_cast<std::chrono::duration<double>>(delta).count();

  std::cout << fmtquill::format(
                 "Throughput is {:.2f} million msgs/sec average, total time elapsed: {} ms for {} "
                 "log messages \n",
                 total_iterations / delta_d / 1e6,
                 std::chrono::duration_cast<std::chrono::milliseconds>(delta).count(), total_iterations)
            << std::endl;
}
