#include "doctest/doctest.h"

#include "misc/TestUtilities.h"
#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/Logger.h"
#include "quill/backend/SignalHandler.h"
#include "quill/core/Attributes.h"
#include "quill/core/PatternFormatterOptions.h"
#include "quill/sinks/FileSink.h"

#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <string>
#include <thread>
#include <vector>

#if !defined(_WIN32)
  #include <sys/wait.h>
  #include <unistd.h>
#endif

using namespace quill;

// The child process does not have the other threads of its parent: it must not wait for one that
// was starting the backend or was in the signal handler
TEST_CASE("backend_fork_other_thread")
{
#if defined(_WIN32) || QUILL_HAS_FEATURE(address_sanitizer) || defined(__SANITIZE_ADDRESS__) ||    \
  QUILL_HAS_FEATURE(thread_sanitizer) || defined(__SANITIZE_THREAD__)
  // No fork(), or a sanitizer that does not support the copy of a process with several threads
  return;
#else
  static constexpr char const* filename = "backend_fork_other_thread.log";
  static std::string const logger_name = "logger_backend_fork_other_thread";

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

  // Runs `function` in a child process. Returns the status of waitpid()
  auto const run_in_child = [](auto const& function)
  {
    pid_t const child_pid = fork();

    if (child_pid == 0)
    {
      // Ends a child that hangs
      alarm(10);
      function();
      std::exit(EXIT_SUCCESS);
    }

    int status{-1};
    waitpid(child_pid, &status, 0);
    return status;
  };

  // Another thread is starting the backend. The first start registers the handlers of fork()
  Backend::stop();

  std::atomic<bool> is_starting{false};
  BackendOptions backend_options;
  backend_options.check_printable_char = [&is_starting](char)
  {
    if (!is_starting.exchange(true))
    {
      std::this_thread::sleep_for(std::chrono::milliseconds{200});
    }
    return true;
  };

  std::thread start_thread{[&backend_options]() { Backend::start(backend_options); }};

  while (!is_starting.load())
  {
    std::this_thread::yield();
  }

  int const start_status = run_in_child(
    [logger]()
    {
      Backend::start();
      LOG_INFO(logger, "child");
    });

  start_thread.join();
  Backend::stop();

  CHECK(WIFEXITED(start_status));
  CHECK_EQ(WEXITSTATUS(start_status), EXIT_SUCCESS);

  // Another thread is in the signal handler
  Backend::start(BackendOptions{}, SignalHandlerOptions{});
  detail::SignalHandlerContext::instance().lock.store(1);

  int const signal_status = run_in_child([]() { std::raise(SIGTERM); });
  CHECK(WIFSIGNALED(signal_status));
  CHECK_EQ(WTERMSIG(signal_status), SIGTERM);

  detail::SignalHandlerContext::instance().lock.store(0);

  // Wait until the backend thread stops for test stability
  Backend::stop();
  Frontend::remove_logger(logger);

  std::vector<std::string> const file_contents = testing::file_contents(filename);
  REQUIRE_EQ(file_contents.size(), 1);
  CHECK_EQ(file_contents[0], "child");

  testing::remove_file(filename);
#endif
}
