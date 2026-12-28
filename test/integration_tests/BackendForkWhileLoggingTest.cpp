#include "doctest/doctest.h"

#include "misc/TestUtilities.h"
#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/Logger.h"
#include "quill/core/Attributes.h"
#include "quill/core/LoggerBase.h"
#include "quill/core/LoggerManager.h"
#include "quill/core/PatternFormatterOptions.h"
#include "quill/sinks/FileSink.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdlib>
#include <string>
#include <thread>
#include <vector>

#if !defined(_WIN32)
  #include <sys/wait.h>
  #include <unistd.h>
#endif

using namespace quill;

// Forks while other threads log and use the loggers. Every message must be in the file once, and no
// child may wait for a lock that one of these threads held.
TEST_CASE("backend_fork_while_logging")
{
#if defined(_WIN32) || QUILL_HAS_FEATURE(address_sanitizer) || defined(__SANITIZE_ADDRESS__) ||    \
  QUILL_HAS_FEATURE(thread_sanitizer) || defined(__SANITIZE_THREAD__)
  // No fork(), or a sanitizer that does not support the copy of a process with several threads
  return;
#else
  static constexpr char const* filename = "backend_fork_while_logging.log";
  static std::string const logger_name_prefix = "logger_backend_fork_while_logging_";
  static constexpr size_t number_of_forks = 5;
  static constexpr size_t number_of_logging_threads = 3;
  static constexpr size_t max_messages_per_thread = 20'000;

  Backend::start();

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

  Logger* logger = create_logger("main");

  std::atomic<bool> stop{false};
  std::vector<size_t> message_counts(number_of_logging_threads);
  std::vector<std::thread> threads;

  for (size_t i = 0; i < number_of_logging_threads; ++i)
  {
    threads.emplace_back(
      [logger, i, &stop, &message_counts]()
      {
        size_t count{0};

        while (!stop.load() && (count < max_messages_per_thread))
        {
          LOG_INFO(logger, "thread {} message {}", i, count);
          ++count;

          // fork() waits for the queued messages for 5 seconds at most: keep them few, so that the
          // test also passes on a slow machine. The default sleep of flush_log() is a busy wait on
          // DragonFlyBSD, which takes the CPU from the backend
          if ((count % 100) == 0)
          {
            logger->flush_log(1'000'000);
          }
        }

        message_counts[i] = count;
      });
  }

  // Holds the lock of the loggers half of the time. It sleeps, to leave the CPU to the backend
  threads.emplace_back(
    [&stop]()
    {
      while (!stop.load())
      {
        detail::LoggerManager::instance().for_each_logger(
          [](detail::LoggerBase const*)
          {
            std::this_thread::sleep_for(std::chrono::milliseconds{1});
            return true;
          });

        std::this_thread::sleep_for(std::chrono::milliseconds{1});
      }
    });

  std::vector<std::string> expected;

  for (size_t i = 0; i < number_of_forks; ++i)
  {
    LOG_INFO(logger, "fork {}", i);
    expected.push_back("fork " + std::to_string(i));

    pid_t const child_pid = fork();

    if (child_pid == 0)
    {
      // Ends a child that hangs
      alarm(30);

      Backend::start();
      LOG_INFO(create_logger("child"), "child {}", i);
      std::exit(EXIT_SUCCESS);
    }

    expected.push_back("child " + std::to_string(i));

    int status{0};
    CHECK_EQ(waitpid(child_pid, &status, 0), child_pid);
    CHECK(WIFEXITED(status));
    CHECK_EQ(WEXITSTATUS(status), EXIT_SUCCESS);
  }

  stop.store(true);

  for (std::thread& thread : threads)
  {
    thread.join();
  }

  // Wait until the backend thread stops for test stability
  Backend::stop();
  Frontend::remove_logger(logger);

  for (size_t i = 0; i < number_of_logging_threads; ++i)
  {
    for (size_t j = 0; j < message_counts[i]; ++j)
    {
      expected.push_back("thread " + std::to_string(i) + " message " + std::to_string(j));
    }
  }

  std::vector<std::string> file_contents = testing::file_contents(filename);

  std::sort(expected.begin(), expected.end());
  std::sort(file_contents.begin(), file_contents.end());

  for (size_t i = 0; i < (std::min)(expected.size(), file_contents.size()); ++i)
  {
    REQUIRE_EQ(file_contents[i], expected[i]);
  }

  REQUIRE_EQ(file_contents.size(), expected.size());

  testing::remove_file(filename);
#endif
}
