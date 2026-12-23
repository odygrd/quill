#include "doctest/doctest.h"

#include "misc/TestUtilities.h"
#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/Logger.h"
#include "quill/core/Attributes.h"
#include "quill/core/PatternFormatterOptions.h"
#include "quill/sinks/FileSink.h"

#include <csignal>
#include <cstddef>
#include <cstdlib>
#include <string>
#include <vector>

#if !defined(_WIN32)
  #include <pthread.h>
  #include <sys/wait.h>
  #include <unistd.h>
#endif

using namespace quill;

// fork() calls the handlers that an application registered before the first Backend::start() while
// Quill has paused the backend.
TEST_CASE("backend_fork_application_handlers")
{
#if defined(_WIN32) || QUILL_HAS_FEATURE(address_sanitizer) || defined(__SANITIZE_ADDRESS__) ||    \
  QUILL_HAS_FEATURE(thread_sanitizer) || defined(__SANITIZE_THREAD__)
  // No fork(), or a sanitizer that does not support the copy of a process with several threads
  return;
#else
  static constexpr char const* filename = "backend_fork_application_handlers.log";
  static std::string const logger_name = "logger_backend_fork_application_handlers";
  static bool restart_backend{false};
  static std::sig_atomic_t volatile signals_flushed{0};

  // Ends the test if fork() hangs
  alarm(50);

  std::signal(SIGUSR1,
              [](int)
              {
                if (Backend::flush_from_signal_handler())
                {
                  signals_flushed = signals_flushed + 1;
                }
              });

  auto const before_fork = []()
  {
    if (restart_backend)
    {
      Backend::stop();
    }
    else
    {
      std::raise(SIGUSR1);
    }
  };

  auto const after_fork = []()
  {
    if (restart_backend)
    {
      Backend::start();
    }
  };

  REQUIRE_EQ(pthread_atfork(before_fork, after_fork, after_fork), 0);

  Backend::start();

  auto file_sink = Frontend::create_or_get_sink<FileSink>(filename,
                                                          []()
                                                          {
                                                            FileSinkConfig cfg;
                                                            cfg.set_open_mode('w');
                                                            return cfg;
                                                          }());

  Logger* logger =
    Frontend::create_or_get_logger(logger_name, file_sink, PatternFormatterOptions{"%(message)"});

  // Forks a child that logs. Returns true if it ends without an error
  auto const log_in_child = [logger](char const* message)
  {
    pid_t const child_pid = fork();

    if (child_pid == 0)
    {
      // Ends a child that hangs
      alarm(30);

      if (!restart_backend)
      {
        Backend::start();
      }

      LOG_INFO(logger, "{}", message);
      std::exit(EXIT_SUCCESS);
    }

    int status{0};
    return (waitpid(child_pid, &status, 0) == child_pid) && WIFEXITED(status) &&
      (WEXITSTATUS(status) == EXIT_SUCCESS);
  };

  // A signal that arrives in fork(), with a handler that waits for the backend, is handled once
  // the backend runs again
  LOG_INFO(logger, "before the signal");
  CHECK(log_in_child("child with a signal"));
  CHECK_EQ(signals_flushed, 1);

  // Handlers that stop the backend before fork() and start it in both processes keep working
  restart_backend = true;
  LOG_INFO(logger, "before the restart");
  CHECK(log_in_child("child with a restart"));
  CHECK(Backend::is_running());

  LOG_INFO(logger, "end");

  // Wait until the backend thread stops for test stability
  Backend::stop();
  Frontend::remove_logger(logger);

  alarm(0);

  std::vector<std::string> const file_contents = testing::file_contents(filename);
  std::vector<std::string> const expected{"before the signal", "child with a signal",
                                          "before the restart", "child with a restart", "end"};

  REQUIRE_EQ(file_contents.size(), expected.size());

  for (size_t i = 0; i < expected.size(); ++i)
  {
    CHECK_EQ(file_contents[i], expected[i]);
  }

  testing::remove_file(filename);
#endif
}
