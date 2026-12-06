#include "doctest/doctest.h"

#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/sinks/NullSink.h"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <thread>

#if defined(_WIN32)
  #if !defined(WIN32_LEAN_AND_MEAN)
    #define WIN32_LEAN_AND_MEAN
  #endif
  #if !defined(NOMINMAX)
    #define NOMINMAX
  #endif
  #include <windows.h>
#endif

struct ControlEventWaitOptions : quill::FrontendOptions
{
  static constexpr quill::QueueType queue_type = quill::QueueType::BoundedDropping;
  static constexpr size_t initial_queue_capacity = 4096;
};

#if defined(_WIN32)
/***/
uint64_t current_thread_cpu_time_ns()
{
  FILETIME creation_time;
  FILETIME exit_time;
  FILETIME kernel_time;
  FILETIME user_time;
  REQUIRE_NE(::GetThreadTimes(::GetCurrentThread(), &creation_time, &exit_time, &kernel_time, &user_time), 0);

  auto const to_ns = [](FILETIME const& time)
  {
    // FILETIME counts 100 ns intervals
    return ((static_cast<uint64_t>(time.dwHighDateTime) << 32u) | time.dwLowDateTime) * 100u;
  };

  return to_ns(kernel_time) + to_ns(user_time);
}
#endif

/***/
TEST_CASE("control_event_wait_cpu_time")
{
#if !defined(_WIN32)
  // The thread's CPU time is read with GetThreadTimes(). On Windows sleep_for_ns() yields for a
  // wait below 1 ms, which a control event must not use to wait for room in a dropping queue
  return;
#else
  using Frontend = quill::FrontendImpl<ControlEventWaitOptions>;
  static constexpr size_t number_of_waits = 5;

  // The backend is never notified, so a control event on a full queue waits for the rest of its
  // 200 ms sleep
  quill::BackendOptions backend_options;
  backend_options.sleep_duration = std::chrono::milliseconds{200};
  backend_options.error_notifier = {};
  quill::Backend::start(backend_options);

  auto sink = Frontend::create_or_get_sink<quill::NullSink>("control_event_wait_cpu_time_sink");
  auto* logger = Frontend::create_or_get_logger("control_event_wait_cpu_time_logger", sink);

  static constexpr quill::MacroMetadata metadata{
    "", "", "message", nullptr, quill::LogLevel::Info, quill::MacroMetadata::Event::Log};

  uint64_t cpu_time_ns{0};
  uint64_t wall_time_ns{0};

  for (size_t i = 0; i < number_of_waits; ++i)
  {
    // Fill the queue once the backend has written the previous records and sleeps again
    std::this_thread::sleep_for(std::chrono::milliseconds{20});
    while (logger->log_statement(&metadata))
    {
    }

    auto const wall_start = std::chrono::steady_clock::now();
    uint64_t const cpu_start_ns = current_thread_cpu_time_ns();

    logger->set_mdc("request", "42");

    cpu_time_ns += current_thread_cpu_time_ns() - cpu_start_ns;
    wall_time_ns += static_cast<uint64_t>(
      std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - wall_start)
        .count());
  }

  // A thread that yields while it waits uses about as much CPU time as the waits last. One that
  // sleeps a timer tick between its checks uses a few milliseconds
  REQUIRE_LT(cpu_time_ns, wall_time_ns / 2);

  Frontend::remove_logger(logger);
  quill::Backend::stop();
#endif
}
