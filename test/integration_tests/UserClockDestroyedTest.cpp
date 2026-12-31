#include "doctest/doctest.h"

#include "misc/TestUtilities.h"
#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/sinks/FileSink.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

using namespace quill;

/***/
class FixedClock : public UserClockSource
{
public:
  uint64_t now() const noexcept override { return 1'655'007'309'000'000'000; }

  TimestampType timestamp_type() const noexcept override
  {
    return TimestampType::WallClockNanoseconds;
  }
};

/**
 * The backend writes records after the application has destroyed the clock of their logger, e.g. a
 * local variable of main() when the backend stops at exit
 */
TEST_CASE("user_clock_destroyed")
{
  static constexpr char const* filename = "user_clock_destroyed.log";
  static constexpr size_t number_of_messages = 10;

  FileSinkConfig file_sink_config;
  file_sink_config.set_open_mode('w');
  auto file_sink = Frontend::create_or_get_sink<FileSink>(filename, file_sink_config);

  auto clock = std::make_unique<FixedClock>();
  Logger* logger = Frontend::create_or_get_logger(
    "user_clock_destroyed", std::move(file_sink),
    PatternFormatterOptions{"%(time) %(message)", "%Y-%m-%d %H:%M:%S", Timezone::GmtTime},
    ClockSource::custom(*clock));

  for (size_t i = 0; i < number_of_messages; ++i)
  {
    LOG_INFO(logger, "Message {}", i);
  }

  clock.reset();

  // The records are still in the queue
  Backend::start();
  Frontend::remove_logger(logger);
  Backend::stop();

  std::vector<std::string> const file_contents = testing::file_contents(filename);
  REQUIRE_EQ(file_contents.size(), number_of_messages);

  for (size_t i = 0; i < number_of_messages; ++i)
  {
    CHECK_EQ(file_contents[i], "2022-06-12 04:15:09 Message " + std::to_string(i));
  }

  testing::remove_file(filename);
}
