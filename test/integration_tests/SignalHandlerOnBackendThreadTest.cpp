#include "doctest/doctest.h"

#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/core/Attributes.h"
#include "quill/sinks/Sink.h"

#include <chrono>
#include <csignal>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include <utility>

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

namespace
{
/** Raises `SignalNumber` on the backend thread while Backend::stop() waits for it */
template <int SignalNumber>
class SignalHandlerOnBackendThreadSink final : public Sink
{
public:
  void write_log(LogRecord const&) override
  {
    while (Backend::is_running())
    {
      std::this_thread::sleep_for(std::chrono::milliseconds{1});
    }

#if defined(_WIN32)
    // For SIGABRT, what abort() does when SIGABRT has a handler, without the dialog of debug builds
    std::raise(SignalNumber);
#else
    // Unblocks SIGABRT, which the backend thread blocks. Only SIGABRT is tested on POSIX
    std::abort();
#endif
  }

  void flush_sink(SinkFlushReason /* flush_reason */) override {}
};

/**
 * Exits while the backend thread writes a record, so that std::atexit runs Backend::stop(), and
 * the backend thread raises `SignalNumber`, which ends the process before this exit does
 */
template <int SignalNumber>
[[noreturn]] void run_signal_handler_on_backend_thread_child()
{
  SignalHandlerOptions signal_handler_options{};
  signal_handler_options.catchable_signals = {SignalNumber};
  signal_handler_options.timeout_seconds = 40;
  Backend::start(BackendOptions{}, signal_handler_options);

#if defined(_WIN32)
  // On Windows the start installs the CRT handler of SIGABRT only
  init_signal_handler({SignalNumber});
#endif

  auto sink = Frontend::create_or_get_sink<SignalHandlerOnBackendThreadSink<SignalNumber>>(
    "signal_handler_on_backend_thread_sink");
  Logger* logger =
    Frontend::create_or_get_logger("signal_handler_on_backend_thread_logger", std::move(sink));

  LOG_INFO(logger, "The backend thread raises a signal while writing this record");

  std::exit(EXIT_FAILURE);
}

#if defined(_WIN32)
/** Runs this test again in a child process, which runs `child_mode`, and returns its exit code */
DWORD run_child(char const* child_variable, char const* child_mode)
{
  char executable_path[MAX_PATH];
  DWORD const executable_path_size = ::GetModuleFileNameA(nullptr, executable_path, MAX_PATH);
  REQUIRE_GT(executable_path_size, 0u);
  REQUIRE_LT(executable_path_size, static_cast<DWORD>(MAX_PATH));

  REQUIRE_NE(::SetEnvironmentVariableA(child_variable, child_mode), 0);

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
  return exit_code;
}
#endif
} // namespace

/**
 * A signal on the backend thread, e.g. raised by a sink, takes its default action without waiting
 * for the handler, also while Backend::stop() waits for that thread at exit. On Windows the
 * default action of SIGABRT exits through the C runtime, which waits for the exit() that runs
 * Backend::stop(), unless Windows reports abort() as a crash, and a requested shutdown exits with
 * 0, as on any other thread
 */
TEST_CASE("signal_handler_on_backend_thread")
{
#if defined(_WIN32)
  static constexpr char const* child_variable = "QUILL_TEST_SIGNAL_HANDLER_ON_BACKEND_THREAD_CHILD";

  char child_mode[16]{};
  bool const is_child =
    ::GetEnvironmentVariableA(child_variable, child_mode, static_cast<DWORD>(sizeof(child_mode))) != 0;

  if (is_child)
  {
    if (std::strcmp(child_mode, "terminate") == 0)
    {
      run_signal_handler_on_backend_thread_child<SIGTERM>();
    }

  #if defined(_MSC_VER)
    // Doctest can turn the crash report of release builds off, and its own handler calls exit()
    bool const is_crash_reported = std::strcmp(child_mode, "report") == 0;
    _set_abort_behavior(is_crash_reported ? _CALL_REPORTFAULT : 0u, _CALL_REPORTFAULT);
    std::signal(SIGABRT, SIG_DFL);
  #endif

    run_signal_handler_on_backend_thread_child<SIGABRT>();
  }

  // The exit code of the default action of SIGABRT
  REQUIRE_EQ(run_child(child_variable, "abort"), 3u);

  #if defined(_MSC_VER)
  // The exit code of an abort() that Windows reports as a crash
  REQUIRE_EQ(run_child(child_variable, "report"), STATUS_STACK_BUFFER_OVERRUN);
  #endif

  // A requested shutdown
  REQUIRE_EQ(run_child(child_variable, "terminate"), 0u);
#elif !defined(QUILL_ENABLE_EXTENSIVE_TESTS) || QUILL_HAS_FEATURE(thread_sanitizer) || defined(__SANITIZE_THREAD__)
  // This fork-based signal test is opt-in and unsupported under TSan.
  return;
#else
  pid_t const child_pid = fork();
  REQUIRE_NE(child_pid, -1);

  if (child_pid == 0)
  {
    // Avoid leaving a core file in the test directory
    rlimit const core_limit{0, 0};
    setrlimit(RLIMIT_CORE, &core_limit);

    run_signal_handler_on_backend_thread_child<SIGABRT>();
  }

  int child_status{0};
  REQUIRE_EQ(waitpid(child_pid, &child_status, 0), child_pid);

  REQUIRE(WIFSIGNALED(child_status));
  REQUIRE_EQ(WTERMSIG(child_status), SIGABRT);
#endif
}
