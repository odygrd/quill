#include "doctest/doctest.h"

#include "misc/TestUtilities.h"
#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/core/LoggerBase.h"
#include "quill/sinks/FileSink.h"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <string>
#include <thread>
#include <vector>

using namespace quill;

namespace
{
/**
 * Runs the function on another thread and reports it if it has not returned within a second. A
 * call that never returns keeps the join waiting until the CTest TIMEOUT ends the test
 */
template <typename TFunction>
void check_returns(char const* what, TFunction function)
{
  std::atomic<bool> returned{false};
  std::thread caller(
    [&returned, &function]()
    {
      function();
      returned.store(true);
    });

  for (uint32_t i = 0; i < 1000 && !returned.load(); ++i)
  {
    std::this_thread::sleep_for(std::chrono::milliseconds{1});
  }

  CHECK_MESSAGE(returned.load(), what);
  caller.join();
}
} // namespace

/***/
TEST_CASE("flush_without_running_backend")
{
  static constexpr char const* filename = "flush_without_running_backend.log";

  auto file_sink = Frontend::create_or_get_sink<FileSink>(
    filename,
    []()
    {
      FileSinkConfig cfg;
      cfg.set_open_mode('w');
      return cfg;
    }(),
    FileEventNotifier{});

  Logger* logger = Frontend::create_or_get_logger("logger", file_sink);
  Logger* removed_logger = Frontend::create_or_get_logger("removed_logger", file_sink);
  REQUIRE_FALSE(detail::LoggerBase::is_backend_running());

  // Before Backend::start() the records stay queued, and neither call waits for a backend
  LOG_INFO(logger, "logged before start");
  check_returns("flush_log() before start", [logger]() { logger->flush_log(); });
  check_returns("remove_logger_blocking() before start",
                [removed_logger]() { Frontend::remove_logger_blocking(removed_logger); });

  // The removal is only requested: the logger stays registered until a backend removes it
  REQUIRE_EQ(Frontend::get_number_of_loggers(), 2);

  // Immediate flush calls flush_log() from the log statement, which must not wait either
  logger->set_immediate_flush();
  check_returns("immediate flush before start",
                [logger]() { LOG_INFO(logger, "logged with immediate flush before start"); });
  logger->set_immediate_flush(0);

  Backend::start();
  REQUIRE(detail::LoggerBase::is_backend_running());

  LOG_INFO(logger, "logged after start");
  logger->flush_log();

  // The backend removes the logger whose removal was requested before start. get_logger()
  // returns nullptr as soon as the removal is requested, so count the registered loggers
  for (uint32_t i = 0; i < 1000 && (Frontend::get_number_of_loggers() != 1); ++i)
  {
    std::this_thread::sleep_for(std::chrono::milliseconds{1});
  }
  REQUIRE_EQ(Frontend::get_number_of_loggers(), 1);

  Backend::stop();
  REQUIRE_FALSE(detail::LoggerBase::is_backend_running());

  // After Backend::stop() neither call waits for a backend
  check_returns("flush_log() after stop", [logger]() { logger->flush_log(); });
  check_returns("remove_logger_blocking() after stop",
                [logger]() { Frontend::remove_logger_blocking(logger); });
  REQUIRE_EQ(Frontend::get_number_of_loggers(), 1);

  // A backend started later removes the logger, at the latest in the final drain of stop()
  Backend::start();
  Backend::stop();
  REQUIRE_EQ(Frontend::get_number_of_loggers(), 0);

  std::vector<std::string> const file_contents = quill::testing::file_contents(filename);
  REQUIRE_EQ(file_contents.size(), 3);
  REQUIRE(quill::testing::file_contains(file_contents, std::string{"logged before start"}));
  REQUIRE(quill::testing::file_contains(file_contents, std::string{"logged with immediate flush before start"}));
  REQUIRE(quill::testing::file_contains(file_contents, std::string{"logged after start"}));

  testing::remove_file(filename);
}
