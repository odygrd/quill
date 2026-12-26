#include "doctest/doctest.h"

#include "misc/TestUtilities.h"
#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/core/QuillError.h"
#include "quill/sinks/FileSink.h"

#include <atomic>
#include <string>
#include <utility>
#include <vector>

using namespace quill;

namespace
{
std::atomic<bool> logged_on_thread_exit{false};
std::atomic<bool> stop_threw{false};

/** Logs from its destructor, which runs when the backend thread exits after its final drain */
struct LogsOnThreadExit
{
  ~LogsOnThreadExit()
  {
    LOG_INFO(logger, "logged on backend thread exit");
    logged_on_thread_exit.store(true);

#if !defined(QUILL_NO_EXCEPTIONS)
    try
    {
      // The thread that stops the backend waits for this one, which cannot wait for it
      Backend::stop();
    }
    catch (QuillError const&)
    {
      stop_threw.store(true);
    }
#endif
  }

  Logger* logger;
};
} // namespace

/**
 * A thread-local destructor of the backend thread that logs with immediate flush runs after the
 * final drain of Backend::stop(). Its flush returns at once, so stop() does not wait for it forever
 */
TEST_CASE("backend_thread_exit_immediate_flush")
{
  static constexpr char const* filename = "backend_thread_exit_immediate_flush.log";

  auto file_sink = Frontend::create_or_get_sink<FileSink>(
    filename,
    []()
    {
      FileSinkConfig cfg;
      cfg.set_open_mode('w');
      return cfg;
    }(),
    FileEventNotifier{});

  Logger* logger =
    Frontend::create_or_get_logger("backend_thread_exit_immediate_flush_logger", std::move(file_sink));
  logger->set_immediate_flush();

  BackendOptions backend_options;
  backend_options.backend_worker_on_poll_begin = [logger]()
  {
    // The thread context comes first, so it is destroyed after the object
    Frontend::preallocate();
    static thread_local LogsOnThreadExit const logs_on_thread_exit{logger};
    (void)logs_on_thread_exit;
  };

  Backend::start(backend_options);

  // Returns once the backend has polled, so the object exists
  LOG_INFO(logger, "logged with immediate flush");

  Backend::stop();
  REQUIRE(logged_on_thread_exit.load());
#if !defined(QUILL_NO_EXCEPTIONS)
  REQUIRE(stop_threw.load());
#endif

  // The record of the destructor stays queued until a backend runs
  Backend::start();
  Backend::stop();

  std::vector<std::string> const file_contents = testing::file_contents(filename);
  REQUIRE_EQ(file_contents.size(), 2);
  REQUIRE(testing::file_contains(file_contents, std::string{"logged with immediate flush"}));
  REQUIRE(testing::file_contains(file_contents, std::string{"logged on backend thread exit"}));

  testing::remove_file(filename);
}
