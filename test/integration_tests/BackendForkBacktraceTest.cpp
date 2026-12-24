#include "doctest/doctest.h"

#include "misc/TestUtilities.h"
#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/Logger.h"
#include "quill/core/Attributes.h"
#include "quill/core/LogLevel.h"
#include "quill/core/PatternFormatterOptions.h"
#include "quill/sinks/FileSink.h"

#include <cstddef>
#include <cstdlib>
#include <string>
#include <vector>

#if !defined(_WIN32)
  #include <sys/wait.h>
  #include <unistd.h>
#endif

using namespace quill;

// The child process does not write the backtrace that its parent stored before fork(), and stores
// its own without another init_backtrace()
TEST_CASE("backend_fork_backtrace")
{
#if defined(_WIN32) || QUILL_HAS_FEATURE(address_sanitizer) || defined(__SANITIZE_ADDRESS__) ||    \
  QUILL_HAS_FEATURE(thread_sanitizer) || defined(__SANITIZE_THREAD__)
  // No fork(), or a sanitizer that does not support the copy of a process with several threads
  return;
#else
  static constexpr char const* filename = "backend_fork_backtrace.log";
  static std::string const logger_name = "logger_backend_fork_backtrace";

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

  logger->init_backtrace(4, LogLevel::Error);
  LOG_BACKTRACE(logger, "parent backtrace");

  pid_t const child_pid = fork();

  if (child_pid == 0)
  {
    // Ends a child that hangs
    alarm(30);

    Backend::start();
    LOG_BACKTRACE(logger, "child backtrace");
    LOG_ERROR(logger, "child error");
    std::exit(EXIT_SUCCESS);
  }

  int status{-1};
  CHECK_EQ(waitpid(child_pid, &status, 0), child_pid);
  CHECK(WIFEXITED(status));
  CHECK_EQ(WEXITSTATUS(status), EXIT_SUCCESS);

  LOG_ERROR(logger, "parent error");

  // Wait until the backend thread stops for test stability
  Backend::stop();
  Frontend::remove_logger(logger);

  std::vector<std::string> const file_contents = testing::file_contents(filename);
  std::vector<std::string> const expected{"child error", "child backtrace", "parent error",
                                          "parent backtrace"};

  REQUIRE_EQ(file_contents.size(), expected.size());

  for (size_t i = 0; i < expected.size(); ++i)
  {
    CHECK_EQ(file_contents[i], expected[i]);
  }

  testing::remove_file(filename);
#endif
}
