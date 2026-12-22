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
#include <thread>
#include <utility>
#include <vector>

#if defined(_WIN32)
  #if !defined(WIN32_LEAN_AND_MEAN)
    #define WIN32_LEAN_AND_MEAN
  #endif
  #if !defined(NOMINMAX)
    #define NOMINMAX
  #endif
  #include <windows.h>
#else
  #include <sys/resource.h>
  #include <sys/wait.h>
  #include <unistd.h>
#endif

using namespace quill;

/**
 * abort() with the built-in signal handler: the backend writes the queued records and the messages
 * of the handler, then the process ends as it does without Quill. On Windows, where abort() raises
 * no exception, that is with the handler that the application installed for SIGABRT
 */
TEST_CASE("signal_handler_abort")
{
#if !defined(_WIN32) &&                                                                            \
  (!defined(QUILL_ENABLE_EXTENSIVE_TESTS) || QUILL_HAS_FEATURE(thread_sanitizer) || defined(__SANITIZE_THREAD__))
  // This fork-based signal test is opt-in and unsupported under TSan.
  return;
#else
  static constexpr char const* filename = "signal_handler_abort.log";
  static constexpr size_t number_of_messages = 100;

  auto const run_child = []()
  {
    // Nothing else has to be called for abort()
    Backend::start(BackendOptions{}, SignalHandlerOptions{});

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
      "signal_handler_abort_logger", std::move(file_sink), PatternFormatterOptions{"%(message)"});

    for (size_t i = 0; i < number_of_messages; ++i)
    {
      LOG_INFO(logger, "Logged before the abort {}", i);
    }

    // As std::terminate() does when an exception leaves a thread
    std::thread aborting_thread{[]() { std::abort(); }};
    aborting_thread.join();

    std::_Exit(EXIT_FAILURE);
  };

  #if defined(_WIN32)
  static constexpr char const* child_variable = "QUILL_TEST_SIGNAL_HANDLER_ABORT_CHILD";
  static constexpr int application_exit_code = 42;

  if (::GetEnvironmentVariableA(child_variable, nullptr, 0) != 0)
  {
    std::signal(SIGABRT, [](int) { std::_Exit(application_exit_code); });
    run_child();
  }

  // Run this test again in a child process
  char executable_path[MAX_PATH];
  DWORD const executable_path_size = ::GetModuleFileNameA(nullptr, executable_path, MAX_PATH);
  REQUIRE_GT(executable_path_size, 0u);
  REQUIRE_LT(executable_path_size, static_cast<DWORD>(MAX_PATH));

  REQUIRE_NE(::SetEnvironmentVariableA(child_variable, "1"), 0);

  STARTUPINFOA startup_info{};
  startup_info.cb = sizeof(startup_info);

  PROCESS_INFORMATION process_information{};
  std::string command_line = std::string{"\""} + executable_path + "\" --dt-no-colors=true";

  BOOL const created = ::CreateProcessA(nullptr, command_line.data(), nullptr, nullptr, FALSE, 0,
                                        nullptr, nullptr, &startup_info, &process_information);

  ::SetEnvironmentVariableA(child_variable, nullptr);
  REQUIRE_NE(created, 0);

  bool const has_exited = ::WaitForSingleObject(process_information.hProcess, 60'000) == WAIT_OBJECT_0;

  DWORD exit_code{0};
  if (has_exited)
  {
    CHECK_NE(::GetExitCodeProcess(process_information.hProcess, &exit_code), 0);
  }
  else
  {
    ::TerminateProcess(process_information.hProcess, 1);
  }

  ::CloseHandle(process_information.hThread);
  ::CloseHandle(process_information.hProcess);

  REQUIRE(has_exited);
  REQUIRE_EQ(exit_code, static_cast<DWORD>(application_exit_code));
  #else
  pid_t const child_pid = fork();
  REQUIRE_NE(child_pid, -1);

  if (child_pid == 0)
  {
    // Avoid leaving a core file in the test directory
    rlimit const core_limit{0, 0};
    setrlimit(RLIMIT_CORE, &core_limit);

    run_child();
  }

  int child_status{0};
  REQUIRE_EQ(waitpid(child_pid, &child_status, 0), child_pid);

  REQUIRE(WIFSIGNALED(child_status));
  REQUIRE_EQ(WTERMSIG(child_status), SIGABRT);
  #endif

  std::vector<std::string> const file_contents = testing::file_contents(filename);
  testing::remove_file(filename);

  REQUIRE_EQ(file_contents.size(), number_of_messages + 2);

  for (size_t i = 0; i < number_of_messages; ++i)
  {
    std::string const expected_message = "Logged before the abort " + std::to_string(i);
    REQUIRE_EQ(file_contents[i], expected_message);
  }

  std::string const signal_description = "SIGABRT (signum: " + std::to_string(SIGABRT) + ")";
  std::string const expected_signal_message = "Received signal: " + signal_description;
  std::string const expected_crash_message = "Program terminated unexpectedly due to signal: " + signal_description;

  REQUIRE_EQ(file_contents[number_of_messages], expected_signal_message);
  REQUIRE_EQ(file_contents[number_of_messages + 1], expected_crash_message);
#endif
}
