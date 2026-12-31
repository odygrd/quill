#include "doctest/doctest.h"

#include "misc/TestUtilities.h"
#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/core/Attributes.h"
#include "quill/sinks/FileSink.h"
#include "quill/sinks/Sink.h"

#include <csignal>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

#if !defined(_WIN32)
  #include <signal.h>
  #include <sys/mman.h>
  #include <sys/resource.h>
  #include <sys/wait.h>
  #include <unistd.h>
#endif

using namespace quill;

#if !defined(_WIN32) && !QUILL_HAS_FEATURE(thread_sanitizer) && !defined(__SANITIZE_THREAD__)
namespace
{
constexpr char const* filename = "signal_handler_previous_handler.log";

void* protected_page{nullptr};
void* volatile* reported_address{nullptr}; // In memory that the child shares with its parent
bool hang_in_report{false};
bool handle_only_sigterm{false};

/**
 * The handler of a crash reporter, which reports the address of the crash. The crash happens again
 * when it returns, and then ends the program. macOS leaves SA_RESETHAND out of the action that
 * sigaction() returns, so the flag is lost when Quill puts this handler back
 */
void report_crash(int signal_number, siginfo_t* info, void* context)
{
  std::signal(signal_number, SIG_DFL);
  *reported_address = (context != nullptr) ? info->si_addr : nullptr;

  while (hang_in_report)
  {
    ::pause();
  }
}

/**
 * A handler like that of backward-cpp, installed with SA_RESETHAND and SA_NODEFER: raise() ends the
 * program with the signal of the crash
 */
void report_crash_and_raise(int signal_number, siginfo_t* info, void* context)
{
  *reported_address = (context != nullptr) ? info->si_addr : nullptr;
  std::raise(signal_number);
  std::_Exit(EXIT_FAILURE);
}

void crash() { *static_cast<char volatile*>(protected_page) = 1; }

class CrashingSink final : public Sink
{
public:
  void write_log(LogRecord const&) override { crash(); }
  void flush_sink(SinkFlushReason) override {}
};

/** Starts the backend, also when the parent process has started its own, and crashes */
[[noreturn]] void run_child(bool crash_on_backend_thread)
{
  // Avoid leaving a core file in the test directory
  rlimit const core_limit{0, 0};
  setrlimit(RLIMIT_CORE, &core_limit);

  SignalHandlerOptions signal_handler_options{};
  if (hang_in_report)
  {
    signal_handler_options.timeout_seconds = 1;
  }

  if (handle_only_sigterm)
  {
    signal_handler_options.catchable_signals = std::vector<int>{SIGTERM};
  }

  Backend::start(BackendOptions{}, signal_handler_options);

  if (crash_on_backend_thread)
  {
    Logger* logger = Frontend::create_or_get_logger(
      "previous_handler_crashing_logger", Frontend::create_or_get_sink<CrashingSink>("crashing_sink"));
    LOG_INFO(logger, "The sink crashes");
    logger->flush_log();
  }
  else
  {
    FileSinkConfig config;
    config.set_open_mode('w');

    Logger* logger = Frontend::create_or_get_logger(
      "previous_handler_logger", Frontend::create_or_get_sink<FileSink>(filename, config));
    LOG_INFO(logger, "Before the crash");
    crash();
  }

  std::_Exit(EXIT_FAILURE);
}

/** Runs a child that crashes, and checks its report and its status */
void check_crash_is_reported(bool crash_on_backend_thread)
{
  *reported_address = nullptr;

  pid_t const child_pid = fork();
  REQUIRE_NE(child_pid, -1);

  if (child_pid == 0)
  {
    run_child(crash_on_backend_thread);
  }

  int child_status{0};
  REQUIRE_EQ(waitpid(child_pid, &child_status, 0), child_pid);

  void* const address = *reported_address;
  REQUIRE_EQ(address, protected_page);

  // macOS sends SIGBUS for a protected page
  REQUIRE(WIFSIGNALED(child_status));
  bool const is_fault = (WTERMSIG(child_status) == SIGSEGV) || (WTERMSIG(child_status) == SIGBUS);
  REQUIRE(is_fault);
}

/** The records before the crash are in the file too */
void check_log_file()
{
  std::vector<std::string> const file_contents = quill::testing::file_contents(filename);
  REQUIRE(quill::testing::file_contains(file_contents, "Before the crash"));
  REQUIRE(quill::testing::file_contains(file_contents, "Received signal: SIG"));

  quill::testing::remove_file(filename);
}
} // namespace
#endif

/**
 * With SignalHandlerOptions, a crash also runs the handler that was installed before
 * Backend::start(), e.g. by AddressSanitizer or a crash reporter, with the address of the crash
 */
TEST_CASE("signal_handler_previous_handler")
{
#if defined(_WIN32) || QUILL_HAS_FEATURE(thread_sanitizer) || defined(__SANITIZE_THREAD__)
  // This fork-based signal test is unsupported under TSan
  return;
#else
  size_t const page_size = static_cast<size_t>(sysconf(_SC_PAGESIZE));
  protected_page = mmap(nullptr, page_size, PROT_NONE, MAP_PRIVATE | MAP_ANON, -1, 0);
  REQUIRE_NE(protected_page, MAP_FAILED);

  void* const shared_page = mmap(nullptr, page_size, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANON, -1, 0);
  REQUIRE_NE(shared_page, MAP_FAILED);
  reported_address = static_cast<void* volatile*>(shared_page);

  struct sigaction reporter{};
  reporter.sa_sigaction = report_crash;
  sigemptyset(&reporter.sa_mask);
  reporter.sa_flags = SA_SIGINFO;

  struct sigaction original_sigsegv_action{};
  struct sigaction original_sigbus_action{};
  REQUIRE_EQ(sigaction(SIGSEGV, &reporter, &original_sigsegv_action), 0);
  REQUIRE_EQ(sigaction(SIGBUS, &reporter, &original_sigbus_action), 0);

  check_crash_is_reported(false);
  check_log_file();

  // Nothing is written after a crash on the backend thread, but it is reported
  check_crash_is_reported(true);

  // The timeout ends the program, with the signal of the crash, when the handler does not return
  hang_in_report = true;
  check_crash_is_reported(false);
  check_log_file();
  check_crash_is_reported(true);
  hang_in_report = false;

  struct sigaction one_shot_reporter{};
  one_shot_reporter.sa_sigaction = report_crash_and_raise;
  sigemptyset(&one_shot_reporter.sa_mask);
  one_shot_reporter.sa_flags = SA_SIGINFO | SA_NODEFER | static_cast<int>(SA_RESETHAND);
  REQUIRE_EQ(sigaction(SIGSEGV, &one_shot_reporter, nullptr), 0);
  REQUIRE_EQ(sigaction(SIGBUS, &one_shot_reporter, nullptr), 0);

  struct sigaction returned_action{};
  REQUIRE_EQ(sigaction(SIGSEGV, nullptr, &returned_action), 0);

  // Not on macOS, where Quill cannot see that the handler has this flag
  if ((returned_action.sa_flags & static_cast<int>(SA_RESETHAND)) != 0)
  {
    check_crash_is_reported(false);
    check_log_file();
    check_crash_is_reported(true);
  }

  REQUIRE_EQ(sigaction(SIGSEGV, &reporter, nullptr), 0);
  REQUIRE_EQ(sigaction(SIGBUS, &reporter, nullptr), 0);

  #if !QUILL_HAS_FEATURE(address_sanitizer) && !defined(__SANITIZE_ADDRESS__)
  // The child starts its backend while the signals still have the handlers of the parent's backend,
  // which has one of them twice. AddressSanitizer does not support the copy of a process with
  // several threads
  SignalHandlerOptions parent_signal_handler_options{};
  parent_signal_handler_options.catchable_signals.push_back(SIGSEGV);
  parent_signal_handler_options.catchable_signals.push_back(SIGBUS);
  Backend::start(BackendOptions{}, parent_signal_handler_options);
  check_crash_is_reported(false);
  check_log_file();

  // A crash is no longer Quill's when the child leaves it out of its own signals
  handle_only_sigterm = true;
  check_crash_is_reported(false);
  quill::testing::remove_file(filename);
  Backend::stop();
  #endif

  sigaction(SIGSEGV, &original_sigsegv_action, nullptr);
  sigaction(SIGBUS, &original_sigbus_action, nullptr);
  munmap(shared_page, page_size);
  munmap(protected_page, page_size);
#endif
}
