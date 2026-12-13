#include <chrono>
#include <iostream>

#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/sinks/JsonSink.h"

static constexpr size_t total_iterations = 1'000'000 / QUILL_BENCH_DIVISOR;
static constexpr char request_endpoint[] =
  "https://service.example.com/v1/resources/0123456789abcdef";
static constexpr char payload[] = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";

/**
 * Measures JSON throughput with named arguments, including the backend's reusable named-argument
 * storage. The longer field values make allocation and capacity-reuse regressions visible.
 */
int main()
{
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

  quill::Backend::start(backend_options);

  std::shared_ptr<quill::Sink> file_sink = quill::Frontend::create_or_get_sink<quill::JsonFileSink>(
    "quill_backend_throughput_json_named_args.log",
    []()
    {
      quill::FileSinkConfig cfg;
      cfg.set_open_mode('w');
      return cfg;
    }(),
    quill::FileEventNotifier{});

  quill::Logger* logger = quill::Frontend::create_or_get_logger(
    "bench_logger", std::move(file_sink),
    quill::PatternFormatterOptions{"", "%H:%M:%S.%Qns", quill::Timezone::LocalTime, false});
  // Measure enabled logging regardless of the application environment.
  logger->set_log_level(quill::LogLevel::Info);

  LOG_INFO(logger, "preallocate {value}", 0);
  logger->flush_log(0);

  auto const start_time = std::chrono::steady_clock::now();
  for (size_t iteration = 0; iteration < total_iterations; ++iteration)
  {
    // Cycle between five log statements: an application does not repeat a single one
    switch (iteration % 5)
    {
    case 0:
      LOG_INFO(logger,
               "Iteration: {iteration_identifier} endpoint: {request_endpoint} payload: {payload}",
               iteration, request_endpoint, payload);
      break;
    case 1:
      LOG_INFO(logger, "Order: {order_identifier} venue: {venue_endpoint} details: {details}",
               iteration, request_endpoint, payload);
      break;
    case 2:
      LOG_INFO(logger, "Request: {request_identifier} target: {target_endpoint} body: {body}",
               iteration, request_endpoint, payload);
      break;
    case 3:
      LOG_INFO(logger, "Session: {session_identifier} peer: {peer_endpoint} state: {state}",
               iteration, request_endpoint, payload);
      break;
    default:
      LOG_INFO(logger, "Worker: {worker_identifier} queue: {queue_endpoint} task: {task}",
               iteration, request_endpoint, payload);
      break;
    }
  }

  logger->flush_log(0);

  auto const end_time = std::chrono::steady_clock::now();
  auto const delta = end_time - start_time;
  auto const delta_d = std::chrono::duration_cast<std::chrono::duration<double>>(delta).count();

  std::cout << fmtquill::format(
                 "Throughput is {:.2f} million msgs/sec average, total time elapsed: {} ms for {} "
                 "log messages \n",
                 total_iterations / delta_d / 1e6,
                 std::chrono::duration_cast<std::chrono::milliseconds>(delta).count(), total_iterations)
            << std::endl;
}
