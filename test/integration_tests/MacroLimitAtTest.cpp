#include "doctest/doctest.h"

#include "misc/TestUtilities.h"
#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/sinks/FileSink.h"

#include <cstdint>
#include <string>
#include <vector>

using namespace quill;

TEST_CASE("macro_limit_at")
{
  static constexpr char const* filename = "macro_limit_at.log";
  Backend::start();

  FileSinkConfig config;
  config.set_open_mode('w');
  auto sink = Frontend::create_or_get_sink<FileSink>(filename, config);
  Logger* logger =
    Frontend::create_or_get_logger("macro_limit_at_logger", sink, PatternFormatterOptions{"%(message)"});

  unsigned clock_reads{0};
  auto read_clock = [&](uint64_t timestamp)
  {
    ++clock_reads;
    return timestamp;
  };

  unsigned payload_reads{0};
  auto log_event = [&](uint64_t timestamp)
  {
    LOG_INFO_LIMIT_AT(10, read_clock(timestamp), logger, "event {} at {}", ++payload_reads, timestamp);
  };

  logger->set_log_level(LogLevel::Warning);
  log_event(0);
  CHECK_EQ(clock_reads, 0);
  CHECK_EQ(payload_reads, 0);

  logger->set_log_level(LogLevel::Info);
  // The clock starts at zero, pauses, reaches the deadline, then jumps past the 32-bit range.
  uint64_t const timestamps[]{0, 0, 9, 10, 4'294'967'296, 4'294'967'305, 4'294'967'306};
  for (uint64_t timestamp : timestamps)
  {
    log_event(timestamp);
  }
  CHECK_EQ(clock_reads, 7);
  CHECK_EQ(payload_reads, 4);

  for (unsigned tick{0}; tick < 3; ++tick)
  {
    LOGV_INFO_LIMIT_AT(0, tick, logger, "value", tick);
    QUILL_LOGJ_INFO_LIMIT_AT(2, tick, logger, "named", tick);
  }

  logger->flush_log();
  Frontend::remove_logger(logger);
  Backend::stop();

  std::vector<std::string> const expected{
    "event 1 at 0 (1x)",          "event 2 at 10 (3x)",   "event 3 at 4294967296 (1x)",
    "event 4 at 4294967306 (2x)", "value [tick: 0] (1x)", "named 0 (1x)",
    "value [tick: 1] (1x)",       "value [tick: 2] (1x)", "named 2 (2x)"};
  CHECK_EQ(testing::file_contents(filename), expected);

  testing::remove_file(filename);
}
