#include "doctest/doctest.h"

#include "misc/TestUtilities.h"
#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/Logger.h"
#include "quill/core/Attributes.h"
#include "quill/core/PatternFormatterOptions.h"
#include "quill/sinks/FileSink.h"

#include <algorithm>
#include <atomic>
#include <csignal>
#include <cstddef>
#include <cstdlib>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#if !defined(_WIN32)
  #include <sys/wait.h>
  #include <unistd.h>
#endif

using namespace quill;

// Forks without a backend thread while another thread logs. Every message must be in the file
// once, and no child may wait for a lock that the other thread held
TEST_CASE("synchronous_backend_fork")
{
#if defined(_WIN32) || QUILL_HAS_FEATURE(address_sanitizer) || defined(__SANITIZE_ADDRESS__) ||    \
  QUILL_HAS_FEATURE(thread_sanitizer) || defined(__SANITIZE_THREAD__)
  // No fork(), or a sanitizer that does not support the copy of a process with several threads
  return;
#else
  static constexpr char const* filename = "synchronous_backend_fork.log";
  static std::string const logger_name_prefix = "synchronous_backend_fork_logger_";
  static constexpr size_t number_of_forks = 10;

  BackendOptions backend_options;
  backend_options.synchronous = true;
  Backend::start(backend_options);

  // Forks in the sink, like a program that is started for a rotated file
  std::atomic<int> number_of_programs{0};
  FileEventNotifier file_event_notifier;
  file_event_notifier.before_write = [&number_of_programs](std::string_view message)
  {
    // As a helper does that starts the backend on its first use. fork() waits for this function
    Backend::start();

    if (message == "interrupted\n")
    {
      std::raise(SIGINT);
    }

    if (message == "start a program\n")
    {
      pid_t const child_pid = fork();

      if (child_pid == 0)
      {
        std::_Exit(EXIT_SUCCESS);
      }

      if (waitpid(child_pid, nullptr, 0) == child_pid)
      {
        ++number_of_programs;
      }
    }

    return std::string{message};
  };

  auto file_sink = Frontend::create_or_get_sink<FileSink>(
    filename,
    []()
    {
      FileSinkConfig cfg;
      cfg.set_open_mode('w');
      return cfg;
    }(),
    file_event_notifier);

  auto const create_logger = [&file_sink](std::string const& name)
  {
    return Frontend::create_or_get_logger(logger_name_prefix + name, file_sink,
                                          PatternFormatterOptions{"%(message)"});
  };

  Logger* logger = create_logger("main");
  LOG_INFO(logger, "start a program");
  CHECK_EQ(number_of_programs.load(), 1);

  std::vector<std::string> expected{"start a program"};
  std::atomic<bool> stop{false};
  size_t number_of_thread_messages{0};

  std::thread logging_thread{[logger, &stop, &number_of_thread_messages]()
                             {
                               while (!stop.load())
                               {
                                 LOG_INFO(logger, "thread {}", number_of_thread_messages);
                                 ++number_of_thread_messages;
                               }
                             }};

  for (size_t i = 0; i < number_of_forks; ++i)
  {
    pid_t const child_pid = fork();

    if (child_pid == 0)
    {
      // Ends a child that hangs
      alarm(30);

      // The child has no backend. It can start one with a thread too
      backend_options.synchronous = (i % 2) == 0;
      Backend::start(backend_options);
      Logger* child_logger = create_logger("child");
      LOG_INFO(child_logger, "child {}", i);

      if (backend_options.synchronous)
      {
        // Ctrl+C during a log call, in a program with its own handler
        std::signal(SIGINT, [](int) { std::exit(EXIT_SUCCESS); });
        LOG_INFO(child_logger, "interrupted");
        std::_Exit(EXIT_FAILURE);
      }

      std::exit(EXIT_SUCCESS);
    }

    LOG_INFO(logger, "parent {}", i);

    expected.push_back("child " + std::to_string(i));
    expected.push_back("parent " + std::to_string(i));

    // Last, so that the next fork() finds the other thread anywhere in its log call
    int status{0};
    CHECK_EQ(waitpid(child_pid, &status, 0), child_pid);
    CHECK(WIFEXITED(status));
    CHECK_EQ(WEXITSTATUS(status), EXIT_SUCCESS);
  }

  stop.store(true);
  logging_thread.join();

  Backend::stop();
  Frontend::remove_logger(logger);

  for (size_t i = 0; i < number_of_thread_messages; ++i)
  {
    expected.push_back("thread " + std::to_string(i));
  }

  std::vector<std::string> file_contents = testing::file_contents(filename);
  std::sort(file_contents.begin(), file_contents.end());
  std::sort(expected.begin(), expected.end());
  CHECK(file_contents == expected);

  testing::remove_file(filename);
#endif
}
