#include "doctest/doctest.h"

#include "misc/TestUtilities.h"
#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/Logger.h"
#include "quill/backend/ThreadUtilities.h"
#include "quill/core/Attributes.h"
#include "quill/core/PatternFormatterOptions.h"
#include "quill/sinks/FileSink.h"

#include <chrono>
#include <cstddef>
#include <cstdlib>
#include <istream>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#if !defined(_WIN32)
  #include <sys/wait.h>
  #include <unistd.h>
#endif

using namespace quill;

#if !defined(_WIN32)
namespace
{
/** Runs `function` in a child process. Returns the exit code of it, or minus the signal that ended it */
template <typename TFunction>
int run_in_child(TFunction const& function)
{
  pid_t const child_pid = fork();

  if (child_pid == 0)
  {
    // Ends a child that hangs
    alarm(30);
    std::exit(function());
  }

  int status{0};

  if (waitpid(child_pid, &status, 0) != child_pid)
  {
    return EXIT_FAILURE;
  }

  return WIFEXITED(status) ? WEXITSTATUS(status) : -WTERMSIG(status);
}

/** Logs at the exit of the process */
struct StaticObject
{
  explicit StaticObject(Logger* logger) : _logger(logger) {}

  ~StaticObject()
  {
    // Meanwhile the backend frees the queues of the threads that have finished
    std::this_thread::sleep_for(std::chrono::milliseconds{100});

    LOG_INFO(_logger, "{} {} static object", getpid(), detail::get_thread_id());
  }

  Logger* _logger;
};
} // namespace
#endif

/***/
TEST_CASE("backend_fork")
{
#if defined(_WIN32) || QUILL_HAS_FEATURE(address_sanitizer) || defined(__SANITIZE_ADDRESS__) ||    \
  QUILL_HAS_FEATURE(thread_sanitizer) || defined(__SANITIZE_THREAD__)
  // No fork(), or a sanitizer that does not support the copy of a process with several threads
  return;
#else
  static constexpr char const* filename = "backend_fork.log";
  static std::string const logger_name = "logger_backend_fork";

  Backend::start();

  auto file_sink = Frontend::create_or_get_sink<FileSink>(filename,
                                                          []()
                                                          {
                                                            FileSinkConfig cfg;
                                                            cfg.set_open_mode('w');
                                                            return cfg;
                                                          }());

  Logger* logger = Frontend::create_or_get_logger(
    logger_name, file_sink, PatternFormatterOptions{"%(process_id) %(thread_id) %(message)"});

  auto const log = [logger](char const* text)
  { LOG_INFO(logger, "{} {} {}", getpid(), detail::get_thread_id(), text); };

  // Nothing flushes the logger before a fork: the child must not write the message once more
  log("parent 1");

  // A child with its own backend logs like the parent. Any thread can start the backend
  CHECK_EQ(run_in_child(
             [&log]()
             {
               std::thread{[]() { Backend::start(); }}.join();
               log("child");
               return EXIT_SUCCESS;
             }),
           EXIT_SUCCESS);

  // A daemon: only the process at the end of two forks starts a backend
  CHECK_EQ(run_in_child(
             [&log]()
             {
               return run_in_child(
                 [&log]()
                 {
                   Backend::start();
                   log("daemon");
                   return EXIT_SUCCESS;
                 });
             }),
           EXIT_SUCCESS);

  std::vector<std::string> expected{"parent 1", "child", "daemon"};

  #if !defined(__OpenBSD__)
  // A child with a backend can fork as well, except on OpenBSD: a fork() with pthread_atfork()
  // handlers leaves a mutex of its libc locked in the child, for which the fork() of the child waits
  CHECK_EQ(run_in_child(
             [&log]()
             {
               Backend::start();
               log("child 1");

               int const exit_code = run_in_child(
                 [&log]()
                 {
                   Backend::start();
                   log("grandchild");
                   return EXIT_SUCCESS;
                 });

               log("child 2");
               return exit_code;
             }),
           EXIT_SUCCESS);

  expected.insert(expected.end(), {"child 1", "grandchild", "child 2"});
  #endif

  log("parent 2");
  expected.push_back("parent 2");

  // Wait until the backend thread stops for test stability
  Backend::stop();

  // The thread that forks is the main thread of the child, which destroys the static objects. The
  // backend does not have to run
  std::thread{[logger, &log]()
              {
                CHECK_EQ(run_in_child(
                           [logger, &log]()
                           {
                             Backend::start();
                             static StaticObject const static_object{logger};
                             log("child of a thread");
                             return EXIT_SUCCESS;
                           }),
                         EXIT_SUCCESS);
              }}
    .join();

  expected.insert(expected.end(), {"child of a thread", "static object"});

  Frontend::remove_logger(logger);

  std::vector<std::string> const file_contents = testing::file_contents(filename);

  REQUIRE_EQ(file_contents.size(), expected.size());

  for (size_t i = 0; i < expected.size(); ++i)
  {
    // The ids of the pattern are those of the process that logged
    std::istringstream line{file_contents[i]};
    std::string process_id, thread_id, logged_process_id, logged_thread_id, text;
    line >> process_id >> thread_id >> logged_process_id >> logged_thread_id >> std::ws;
    std::getline(line, text);

    CHECK_EQ(process_id, logged_process_id);
    CHECK_EQ(thread_id, logged_thread_id);
    CHECK_EQ(text, expected[i]);
  }

  testing::remove_file(filename);
#endif
}
