#include "doctest/doctest.h"

#include "misc/TestUtilities.h"
#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/Logger.h"
#include "quill/sinks/FileSink.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <thread>
#include <vector>

using namespace quill;

namespace
{
constexpr char const* filename = "static_object_logging.log";

/** Constructed before Quill, so its destructor runs last and reads the complete log file */
struct LogFileCheck
{
  ~LogFileCheck()
  {
    std::vector<std::string> const file_contents = quill::testing::file_contents(filename);
    quill::testing::remove_file(filename);

    // The test case did not run, e.g. when CTest lists the test cases
    if (!enabled)
    {
      return;
    }

    // The message of the first object is lost, as the backend has stopped
    std::vector<std::string> const expected{"Third destroyed", "Second destroyed"};

    if (file_contents != expected)
    {
      std::fprintf(stderr, "Unexpected log file with %zu lines:\n", file_contents.size());

      for (std::string const& line : file_contents)
      {
        std::fprintf(stderr, "%s\n", line.data());
      }

      // The result of the test case is already reported, so the exit code has to fail the test
      std::_Exit(EXIT_FAILURE);
    }
  }

  bool enabled{false};
};

struct StaticObject
{
  StaticObject(Logger* logger, char const* name) : _logger(logger), _name(name) {}

  ~StaticObject()
  {
    // Meanwhile the backend frees the queues of the threads that have finished
    std::this_thread::sleep_for(std::chrono::milliseconds{100});

    LOG_INFO(_logger, "{} destroyed", _name);
    _logger->flush_log();
  }

  Logger* _logger;
  char const* _name;
};

Logger* create_logger()
{
  return Frontend::create_or_get_logger("static_object_logging",
                                        Frontend::create_or_get_sink<FileSink>(
                                          filename,
                                          []()
                                          {
                                            FileSinkConfig cfg;
                                            cfg.set_open_mode('w');
                                            return cfg;
                                          }(),
                                          FileEventNotifier{}),
                                        PatternFormatterOptions{"%(message)"});
}

Logger* start_backend_and_create_logger()
{
  Backend::start();
  return create_logger();
}

LogFileCheck log_file_check;

// Constructed before the backend starts, so its destructor runs after the backend has stopped
StaticObject first_object{create_logger(), "First"};

// Starts the backend before it is constructed, as a global object of any source file can
StaticObject second_object{start_backend_and_create_logger(), "Second"};
} // namespace

/***/
TEST_CASE("static_object_logging")
{
  REQUIRE(Backend::is_running());

  static StaticObject const third_object{create_logger(), "Third"};

  // Creates the queue of the main thread, which first logs at exit
  Frontend::preallocate();

  // The destructors of the static objects run, and log, after the test case
  log_file_check.enabled = true;
}
