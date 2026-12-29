#include "doctest/doctest.h"

#include "misc/TestUtilities.h"
#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/core/Attributes.h"
#include "quill/sinks/FileSink.h"

#include <csignal>
#include <cstddef>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

#if !defined(_WIN32)
  #include <sys/resource.h>
  #include <sys/wait.h>
  #include <unistd.h>
#endif

using namespace quill;

/**
 * A crash while the process exits, in a function that runs after the thread-local objects of the
 * main thread were destroyed. The handler does not use the queue of its thread: the backend thread
 * writes the messages of the handler after the records that the thread logged.
 */
TEST_CASE("signal_handler_crash_during_exit")
{
#if defined(_WIN32) || !defined(QUILL_ENABLE_EXTENSIVE_TESTS) ||                                   \
  QUILL_HAS_FEATURE(thread_sanitizer) || defined(__SANITIZE_THREAD__)
  // This fork-based signal test is opt-in and unsupported under TSan.
  return;
#else
  static constexpr char const* filename = "signal_handler_crash_during_exit.log";
  static constexpr size_t number_of_messages = 100;

  pid_t const child_pid = fork();
  REQUIRE_NE(child_pid, -1);

  if (child_pid == 0)
  {
    // Avoid leaving a core file in the test directory
    rlimit const core_limit{0, 0};
    setrlimit(RLIMIT_CORE, &core_limit);

    SignalHandlerOptions signal_handler_options{};
    signal_handler_options.catchable_signals = {SIGSEGV};
    signal_handler_options.timeout_seconds = 40;
    Backend::start(BackendOptions{}, signal_handler_options);

    // Registered after Backend::start(), so it runs while the backend is still running
    std::atexit([]() { std::raise(SIGSEGV); });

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
      "signal_handler_crash_during_exit_logger", std::move(file_sink), PatternFormatterOptions{"%(message)"});

    for (size_t i = 0; i < number_of_messages; ++i)
    {
      LOG_INFO(logger, "Logged before the exit {}", i);
    }

    std::exit(EXIT_SUCCESS);
  }

  int child_status{0};
  REQUIRE_EQ(waitpid(child_pid, &child_status, 0), child_pid);

  std::vector<std::string> const file_contents = testing::file_contents(filename);
  testing::remove_file(filename);

  // The handler raised the signal again with its default action
  REQUIRE(WIFSIGNALED(child_status));
  REQUIRE_EQ(WTERMSIG(child_status), SIGSEGV);

  std::string const signal_description = "SIGSEGV (signum: " + std::to_string(SIGSEGV) + ")";
  std::string const expected_signal_message = "Received signal: " + signal_description;
  std::string const expected_crash_message = "Program terminated unexpectedly due to signal: " + signal_description;

  REQUIRE_EQ(file_contents.size(), number_of_messages + 2);

  for (size_t i = 0; i < number_of_messages; ++i)
  {
    std::string const expected_message = "Logged before the exit " + std::to_string(i);
    REQUIRE_EQ(file_contents[i], expected_message);
  }

  REQUIRE_EQ(file_contents[number_of_messages], expected_signal_message);
  REQUIRE_EQ(file_contents[number_of_messages + 1], expected_crash_message);
#endif
}
