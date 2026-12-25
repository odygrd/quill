#include "doctest/doctest.h"

#include "misc/TestUtilities.h"
#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/sinks/FileSink.h"
#include "quill/std/ThreadId.h"
#include "quill/std/Vector.h"

#include <cstdio>
#include <sstream>
#include <string>
#include <thread>
#include <utility>
#include <vector>

using namespace quill;

/***/
TEST_CASE("std_thread_id_logging")
{
  static constexpr char const* filename = "std_thread_id_logging.log";
  static std::string const logger_name = "std_thread_id_logger";

  Backend::start();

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

  std::thread::id const id = std::this_thread::get_id();
  std::vector<std::thread::id> const ids{id, id};

  LOG_INFO(logger, "id {}", id);
  LOG_INFO(logger, "no thread {}", std::thread::id{});
  LOG_INFO(logger, "ids {}", ids);

  logger->flush_log();
  Frontend::remove_logger(logger);
  Backend::stop();

  auto const to_string = [](std::thread::id thread_id)
  {
    std::ostringstream stream;
    stream << thread_id;
    return stream.str();
  };

  std::vector<std::string> const file_contents = quill::testing::file_contents(filename);

  REQUIRE(quill::testing::file_contains(file_contents, logger_name + " id " + to_string(id)));
  REQUIRE(quill::testing::file_contains(
    file_contents, logger_name + " no thread " + to_string(std::thread::id{})));
  REQUIRE(quill::testing::file_contains(
    file_contents, logger_name + " ids [" + to_string(id) + ", " + to_string(id) + "]"));

  testing::remove_file(filename);
}
