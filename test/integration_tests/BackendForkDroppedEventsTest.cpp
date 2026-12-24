#include "doctest/doctest.h"

#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/core/Attributes.h"
#include "quill/core/Common.h"
#include "quill/core/FrontendOptions.h"
#include "quill/sinks/NullSink.h"

#include <atomic>
#include <cstddef>
#include <cstdlib>
#include <string>
#include <thread>

#if !defined(_WIN32)
  #include <sys/wait.h>
  #include <unistd.h>
#endif

using namespace quill;

struct ForkDroppedEventsFrontendOptions : FrontendOptions
{
  static constexpr QueueType queue_type = QueueType::BoundedDropping;
  static constexpr size_t initial_queue_capacity = 4096;
};

// The parent process reports the events that it dropped before fork(), and the child does not
TEST_CASE("backend_fork_dropped_events")
{
#if defined(_WIN32) || QUILL_HAS_FEATURE(address_sanitizer) || defined(__SANITIZE_ADDRESS__) ||    \
  QUILL_HAS_FEATURE(thread_sanitizer) || defined(__SANITIZE_THREAD__)
  // No fork(), or a sanitizer that does not support the copy of a process with several threads
  return;
#else
  using CustomFrontend = FrontendImpl<ForkDroppedEventsFrontendOptions>;
  static std::string const logger_name = "logger_backend_fork_dropped_events";

  std::atomic<int> reports{0};

  BackendOptions backend_options;
  backend_options.error_notifier = [&reports](std::string const& error_message)
  {
    if (error_message.find("Dropped 1 events") != std::string::npos)
    {
      ++reports;
    }
  };

  Backend::start(backend_options);

  auto* logger = CustomFrontend::create_or_get_logger(
    logger_name, CustomFrontend::create_or_get_sink<NullSink>("backend_fork_dropped_events_sink"));

  // Returns the number of reports in a child process that logs nothing
  auto const get_reports_of_child = [&reports, &backend_options]()
  {
    pid_t const child_pid = fork();

    if (child_pid == 0)
    {
      // Ends a child that hangs
      alarm(30);

      reports.store(0);
      Backend::start(backend_options);
      Backend::stop();
      std::exit(reports.load());
    }

    int status{-1};
    waitpid(child_pid, &status, 0);
    return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
  };

  std::string const too_large_message(8192, 'x');
  LOG_INFO(logger, "{}", too_large_message);

  while (reports.load() == 0)
  {
    std::this_thread::yield();
  }

  // Without the fork, the backend waits a second for the next report
  LOG_INFO(logger, "{}", too_large_message);
  CHECK_EQ(get_reports_of_child(), 0);

  Backend::stop();
  CHECK_EQ(reports.load(), 2);

  // The child does not report them either when the parent has no error_notifier
  BackendOptions options_without_notifier;
  options_without_notifier.error_notifier = {};
  Backend::start(options_without_notifier);

  LOG_INFO(logger, "{}", too_large_message);
  CHECK_EQ(get_reports_of_child(), 0);

  // Wait until the backend thread stops for test stability
  Backend::stop();
  CustomFrontend::remove_logger(logger);
#endif
}
