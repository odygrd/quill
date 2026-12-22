#include "doctest/doctest.h"

#include "misc/TestUtilities.h"
#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogFunctions.h"
#include "quill/LogMacros.h"
#include "quill/core/Codec.h"
#include "quill/core/DynamicFormatArgStore.h"
#include "quill/sinks/FileSink.h"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace
{
/** Numbers what a log call does in the order it does it */
uint64_t next_step()
{
  static std::atomic<uint64_t> step{0};
  return step.fetch_add(1, std::memory_order_relaxed) + 1;
}

/** A clock whose timestamp is the step at which it is read, in nanoseconds since epoch */
struct StepClock : quill::UserClockSource
{
  uint64_t now() const noexcept override { return next_step(); }
};

struct RuntimeClockOptions : quill::FrontendOptions
{
  using clock_type = quill::ClockSource;
  static constexpr quill::QueueType queue_type = quill::QueueType::BoundedDropping;
};
} // namespace

/** An argument that is queued and formatted as the step at which it is encoded */
struct RuntimeEncodeStep
{
};

template <>
struct quill::Codec<RuntimeEncodeStep>
{
  static size_t compute_encoded_size(SizeCacheVector& /* conditional_arg_size_cache */,
                                     ::RuntimeEncodeStep const& /* arg */) noexcept
  {
    return sizeof(uint64_t);
  }

  static void encode(std::byte*& buffer, SizeCacheVector const& /* conditional_arg_size_cache */,
                     uint32_t& /* conditional_arg_size_cache_index */, ::RuntimeEncodeStep const& /* arg */) noexcept
  {
    uint64_t const step = next_step();
    std::memcpy(buffer, &step, sizeof(step));
    buffer += sizeof(step);
  }

  static uint64_t decode_arg(std::byte*& buffer)
  {
    uint64_t step;
    std::memcpy(&step, buffer, sizeof(step));
    buffer += sizeof(step);
    return step;
  }

  static void decode_and_store_arg(std::byte*& buffer, DynamicFormatArgStore* args_store)
  {
    args_store->push_back(decode_arg(buffer));
  }
};

/***/
TEST_CASE("runtime_clock_timestamp_at_commit")
{
  static constexpr char const* filename = "runtime_clock_timestamp_at_commit.log";
  using RuntimeFrontend = quill::FrontendImpl<RuntimeClockOptions>;

  StepClock clock;

  quill::FileSinkConfig config;
  config.set_open_mode('w');
  auto sink = RuntimeFrontend::create_or_get_sink<quill::FileSink>(filename, config);

  RuntimeFrontend::logger_t* logger = RuntimeFrontend::create_or_get_logger(
    "runtime_clock_timestamp_at_commit_logger", sink,
    quill::PatternFormatterOptions{"%(time) %(message)", "%Y-%m-%d %H:%M:%S.%Qns", quill::Timezone::GmtTime},
    quill::ClockSource::custom(clock));

  // The clock is read after the argument is encoded, just before the record is committed to the
  // queue, so each RuntimeEncodeStep timestamp is one step after its argument.

  // The first call initializes the thread queue and reads the runtime-selected clock.
  LOG_INFO(logger, "encoded at step {}", RuntimeEncodeStep{});

  // Both APIs drop oversized records before reading the clock. The next record still starts at step 3.
  std::string const oversized(RuntimeClockOptions::initial_queue_capacity, 'x');
  LOG_INFO(logger, "{}", oversized);
  quill::info(logger, "{}", oversized);

  // The next record fits and uses the same runtime-selected clock.
  LOG_INFO(logger, "encoded at step {}", RuntimeEncodeStep{});

  // The macro-free API observes the same encode-then-timestamp order.
  quill::info(logger, "encoded at step {}", RuntimeEncodeStep{});

  // Built-in strings take a different path from custom codecs on MSVC.
  std::string const accepted{"accepted"};
  LOG_INFO(logger, "macro {}", accepted);
  quill::info(logger, "function {}", accepted);

  quill::Backend::start();
  logger->flush_log();
  RuntimeFrontend::remove_logger(logger);
  quill::Backend::stop();

  std::vector<std::string> const file_contents = quill::testing::file_contents(filename);
  REQUIRE_EQ(file_contents.size(), 5);
  REQUIRE_EQ(file_contents[0], "1970-01-01 00:00:00.000000002 encoded at step 1");
  REQUIRE_EQ(file_contents[1], "1970-01-01 00:00:00.000000004 encoded at step 3");
  REQUIRE_EQ(file_contents[2], "1970-01-01 00:00:00.000000006 encoded at step 5");
  REQUIRE_EQ(file_contents[3], "1970-01-01 00:00:00.000000007 macro accepted");
  REQUIRE_EQ(file_contents[4], "1970-01-01 00:00:00.000000008 function accepted");

  quill::testing::remove_file(filename);
}
