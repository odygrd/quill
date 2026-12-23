#include "doctest/doctest.h"

#include "misc/TestUtilities.h"
#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/Logger.h"
#include "quill/core/PatternFormatterOptions.h"
#include "quill/sinks/FileSink.h"

#include <csignal>
#include <cstdlib>
#include <string>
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
} // namespace
#endif

/***/
TEST_CASE("backend_fork_child_without_backend")
{
#if defined(_WIN32)
  // No fork()
  return;
#else
  static constexpr char const* filename = "backend_fork_child_without_backend.log";
  static std::string const logger_name = "logger_backend_fork_child_without_backend";

  // Also installs the signal handler
  Backend::start(BackendOptions{}, SignalHandlerOptions{});

  auto file_sink = Frontend::create_or_get_sink<FileSink>(filename,
                                                          []()
                                                          {
                                                            FileSinkConfig cfg;
                                                            cfg.set_open_mode('w');
                                                            return cfg;
                                                          }());

  Logger* logger =
    Frontend::create_or_get_logger(logger_name, file_sink, PatternFormatterOptions{"%(message)"});

  LOG_INFO(logger, "parent {}", 1);

  // The child writes nothing, and nothing that it calls waits for a backend. The leak check of
  // AddressSanitizer changes the exit code if the child loses what the backend had allocated
  CHECK_EQ(run_in_child(
             [logger]()
             {
               if (Backend::is_running())
               {
                 return EXIT_FAILURE;
               }

               LOG_INFO(logger, "not written");
               logger->flush_log();
               return EXIT_SUCCESS;
             }),
           EXIT_SUCCESS);

  // The signal handler of the parent does not wait for a backend either
  CHECK_EQ(run_in_child(
             []()
             {
               std::raise(SIGTERM);
               return EXIT_SUCCESS;
             }),
           -SIGTERM);

  LOG_INFO(logger, "parent {}", 2);

  // Wait until the backend thread stops for test stability
  Backend::stop();
  Frontend::remove_logger(logger);

  std::vector<std::string> const file_contents = testing::file_contents(filename);

  REQUIRE_EQ(file_contents.size(), 2);
  CHECK_EQ(file_contents[0], "parent 1");
  CHECK_EQ(file_contents[1], "parent 2");

  testing::remove_file(filename);
#endif
}
