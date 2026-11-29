#include "doctest/doctest.h"

#include "misc/TestUtilities.h"
#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/sinks/FileSink.h"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <string>
#include <thread>
#include <vector>

using namespace quill;

/**
 * The backend reads the removal request of remove_logger_blocking() and stops before it removes
 * the logger. The call returns once a backend started later removes the logger.
 */
TEST_CASE("remove_logger_blocking_backend_restart")
{
  static constexpr char const* filename = "remove_logger_blocking_backend_restart.log";
  static std::string const logger_name = "restart_logger";

  auto file_sink = Frontend::create_or_get_sink<FileSink>(
    filename,
    []()
    {
      FileSinkConfig cfg;
      cfg.set_open_mode('w');
      return cfg;
    }(),
    FileEventNotifier{});

  Logger* logger = Frontend::create_or_get_logger(logger_name, std::move(file_sink));

  // Without the final drain the backend stops with records of the logger still cached
  BackendOptions backend_options;
  backend_options.wait_for_queues_to_empty_before_exit = false;
  backend_options.log_timestamp_ordering_grace_period = std::chrono::microseconds{0};

  ManualBackendWorker* manual_backend_worker = Backend::acquire_manual_backend_worker();
  manual_backend_worker->init(backend_options);

  std::atomic<bool> removal_returned{false};
  std::thread remover(
    [logger, &removal_returned]()
    {
      LOG_INFO(logger, "first record");
      LOG_INFO(logger, "second record");
      Frontend::remove_logger_blocking(logger);
      removal_returned.store(true);
    });

  // The logger is marked as removed once the removal request is queued
  while (Frontend::get_logger(logger_name))
  {
    std::this_thread::yield();
  }

  // Reads the two records and the removal request, writes the first record, and stops
  manual_backend_worker->poll_one();
  manual_backend_worker->shutdown();
  CHECK_EQ(Frontend::get_number_of_loggers(), 1);
  CHECK_FALSE(removal_returned.load());

  // A backend started later writes the second record and removes the logger
  manual_backend_worker->init(backend_options);
  manual_backend_worker->poll();
  manual_backend_worker->shutdown();
  CHECK_EQ(Frontend::get_number_of_loggers(), 0);

  for (uint32_t i = 0; (i < 10'000) && !removal_returned.load(); ++i)
  {
    std::this_thread::sleep_for(std::chrono::milliseconds{1});
  }

  // A call that does not return keeps the join waiting until the CTest TIMEOUT
  CHECK_MESSAGE(removal_returned.load(), "remove_logger_blocking() did not return");
  remover.join();

  std::vector<std::string> const file_contents = quill::testing::file_contents(filename);
  REQUIRE_EQ(file_contents.size(), 2);
  REQUIRE(quill::testing::file_contains(file_contents, logger_name + " first record"));
  REQUIRE(quill::testing::file_contains(file_contents, logger_name + " second record"));

  testing::remove_file(filename);
}
