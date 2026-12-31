#include "doctest/doctest.h"

#include "misc/TestUtilities.h"
#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/sinks/FileSink.h"

#include <chrono>
#include <cstddef>
#include <string>
#include <thread>
#include <utility>
#include <vector>

using namespace quill;

/***/
TEST_CASE("backend_evict_queue_from_cpu_cache")
{
  static constexpr char const* filename = "backend_evict_queue_from_cpu_cache.log";
  static constexpr size_t number_of_threads = 4;
  static constexpr size_t messages_per_thread = 5'000;

  // The backend evicts the queue memory from the CPU caches each time it has caught up with a
  // thread, while the threads log. Every record must still reach the sink as it was logged
  BackendOptions backend_options;
  backend_options.sleep_duration = std::chrono::nanoseconds{0};
  backend_options.evict_queue_from_cpu_cache = true;
  Backend::start(backend_options);

  auto file_sink = Frontend::create_or_get_sink<FileSink>(
    filename,
    []()
    {
      FileSinkConfig cfg;
      cfg.set_open_mode('w');
      return cfg;
    }(),
    FileEventNotifier{});

  Logger* logger = Frontend::create_or_get_logger(
    "logger_backend_evict_queue_from_cpu_cache", std::move(file_sink),
    PatternFormatterOptions{"%(log_level) %(message)", "%H:%M:%S.%Qns", Timezone::GmtTime, false});

  std::vector<std::thread> threads;

  for (size_t thread_index = 0; thread_index < number_of_threads; ++thread_index)
  {
    threads.emplace_back(
      [logger, thread_index]()
      {
        for (size_t i = 0; i < messages_per_thread; ++i)
        {
          LOG_INFO(logger, "Thread {} message {}", thread_index, i);

          if ((i % 50) == 0)
          {
            std::this_thread::sleep_for(std::chrono::microseconds{100});
          }
        }
      });
  }

  for (auto& thread : threads)
  {
    thread.join();
  }

  logger->flush_log();
  Frontend::remove_logger_blocking(logger);
  Backend::stop();

  std::vector<std::string> const file_contents = quill::testing::file_contents(filename);
  REQUIRE_EQ(file_contents.size(), number_of_threads * messages_per_thread);

  // The records of each thread, in the order in which it logged them
  std::vector<size_t> next_message(number_of_threads, 0);
  for (std::string const& line : file_contents)
  {
    size_t const thread_index = std::stoul(line.substr(std::string{"INFO Thread "}.size()));
    REQUIRE_LT(thread_index, number_of_threads);
    REQUIRE_EQ(line,
               "INFO Thread " + std::to_string(thread_index) + " message " +
                 std::to_string(next_message[thread_index]));
    ++next_message[thread_index];
  }

  testing::remove_file(filename);
}
