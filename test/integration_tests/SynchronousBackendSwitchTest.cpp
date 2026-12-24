#include "doctest/doctest.h"

#include "misc/TestUtilities.h"
#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/Logger.h"
#include "quill/core/PatternFormatterOptions.h"
#include "quill/sinks/FileSink.h"

#include <atomic>
#include <chrono>
#include <cstddef>
#include <string>
#include <thread>
#include <vector>

using namespace quill;

// The program changes between a backend with a thread and one without while other threads log.
// Every message must be in the file once, and in the order of its thread
TEST_CASE("synchronous_backend_switch")
{
  static constexpr char const* filename = "synchronous_backend_switch.log";
  static std::string const logger_name_prefix = "synchronous_backend_switch_logger_";
  static constexpr size_t number_of_threads = 3;
  static constexpr size_t number_of_switches = 20;
  static constexpr size_t max_messages_per_thread = 100'000;

  auto const start_backend = [](bool synchronous)
  {
    BackendOptions backend_options;
    backend_options.synchronous = synchronous;
    Backend::start(backend_options);
  };

  start_backend(true);

  auto file_sink = Frontend::create_or_get_sink<FileSink>(filename,
                                                          []()
                                                          {
                                                            FileSinkConfig cfg;
                                                            cfg.set_open_mode('w');
                                                            return cfg;
                                                          }());

  auto const create_logger = [&file_sink](std::string const& name)
  {
    return Frontend::create_or_get_logger(logger_name_prefix + name, file_sink,
                                          PatternFormatterOptions{"%(message)"});
  };

  std::atomic<bool> stop{false};
  std::vector<size_t> message_counts(number_of_threads);
  std::vector<std::thread> threads;

  for (size_t i = 0; i < number_of_threads; ++i)
  {
    threads.emplace_back(
      [i, &create_logger, &stop, &message_counts]()
      {
        Logger* logger = create_logger(std::to_string(i));
        size_t count{0};

        while (!stop.load() && (count < max_messages_per_thread))
        {
          LOG_INFO(logger, "{} {}", i, count);
          ++count;

          if ((count % 100) == 0)
          {
            logger->flush_log();
          }
        }

        message_counts[i] = count;
      });
  }

  for (size_t i = 0; i < number_of_switches; ++i)
  {
    std::this_thread::sleep_for(std::chrono::milliseconds{2});
    Backend::stop();
    start_backend((i % 2) != 0);
  }

  stop.store(true);

  for (std::thread& thread : threads)
  {
    thread.join();
  }

  // Kept for the backend thread, although every message is flushed until then
  Logger* logger = create_logger("immediate_flush");
  logger->set_immediate_flush();

  Backend::stop();

  {
    std::vector<std::string> const file_contents = testing::file_contents(filename);
    std::vector<size_t> next_messages(number_of_threads);
    size_t unexpected_messages{0};

    for (std::string const& line : file_contents)
    {
      size_t const thread_index = static_cast<size_t>(line[0] - '0');

      if (line != std::to_string(thread_index) + " " + std::to_string(next_messages[thread_index]))
      {
        ++unexpected_messages;
      }

      ++next_messages[thread_index];
    }

    CHECK_EQ(unexpected_messages, 0);
    CHECK(next_messages == message_counts);
  }

  start_backend(false);
  CHECK_NE(Backend::get_thread_id(), 0u);

  LOG_INFO(logger, "immediate flush");
  CHECK(testing::file_contains(testing::file_contents(filename), "immediate flush"));

  // Wait until the backend thread stops for test stability
  Backend::stop();

  for (Logger* logger_to_remove : Frontend::get_all_loggers())
  {
    Frontend::remove_logger(logger_to_remove);
  }

  testing::remove_file(filename);
}
