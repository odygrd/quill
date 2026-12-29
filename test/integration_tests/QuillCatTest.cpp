#include "doctest/doctest.h"

#include "misc/TestUtilities.h"
#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/Logger.h"
#include "quill/UserClockSource.h"
#include "quill/core/PatternFormatterOptions.h"
#include "quill/sinks/CompactFileSink.h"

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

using namespace quill;

namespace
{
class TestClock : public UserClockSource
{
public:
  uint64_t now() const noexcept override { return timestamp; }

  uint64_t timestamp{1'798'450'200'000'000'000}; // 2026-12-28 09:30:00 GMT
};
} // namespace

/***/
TEST_CASE("quill_cat")
{
#if !defined(QUILL_CAT_PATH)
  // The program is not built, e.g. without exceptions
  return;
#else
  static constexpr char const* filename = "quill_cat.qlog";
  static constexpr char const* large_filename = "quill_cat_large.qlog";
  static constexpr char const* cut_filename = "quill_cat_cut.qlog";
  static constexpr char const* output_filename = "quill_cat_output.log";
  static constexpr int message_count{1000};

  // A terminal escape sequence, which is not printable, and Chinese text in UTF-8, which is
  static constexpr char const* control_text = "\x1B[31m\xE4\xB8\xAD\xE6\x96\x87";
  static constexpr char const* escaped_control_text = "\\x1B[31m\xE4\xB8\xAD\xE6\x96\x87";

  Backend::start();

  FileSinkConfig config;
  config.set_open_mode('w');

  Logger* logger = Frontend::create_or_get_logger(
    "quill_cat", Frontend::create_or_get_sink<CompactFileSink>(filename, config));

  LOG_INFO(logger, "{}", control_text);

  for (int i = 0; i < message_count; ++i)
  {
    LOG_INFO(logger, "message {}", i);
    if (i % 100 == 0)
    {
      LOG_WARNING(logger, "warning {number}", i);
    }
  }

  logger->flush_log();
  Frontend::remove_logger_blocking(logger);

  // A file of 30 MB, of which quill-cat reads only a part for a time range
  TestClock clock;
  Logger* large_logger = Frontend::create_or_get_logger(
    "quill_cat_large", Frontend::create_or_get_sink<CompactFileSink>(large_filename, config),
    PatternFormatterOptions{}, ClockSource::custom(clock));

  large_logger->init_backtrace(1, LogLevel::Error);
  uint64_t const start_time{clock.timestamp};

  std::string const large_text(100'000, 'x');
  for (int i = 0; i < 300; ++i)
  {
    LOG_INFO(large_logger, "{}", large_text);

    if (i >= 150 && i < 200)
    {
      // A record of the backtrace is written later than its time, here as the first record after
      // the large one, which is where a segment starts
      uint64_t const call_time = clock.timestamp;
      clock.timestamp = start_time;
      LOG_BACKTRACE(large_logger, "backtrace {}", i);
      clock.timestamp = call_time;
      large_logger->flush_backtrace();
    }

    LOG_WARNING(large_logger, "second {}", i);
    clock.timestamp += 1'000'000'000;
  }

  large_logger->flush_log();
  Frontend::remove_logger_blocking(large_logger);
  Backend::stop();

  auto const run_with_file = [](std::string const& options, char const* file)
  {
    std::string command = "\"" QUILL_CAT_PATH "\" " + options + " " + file + " > " + output_filename;
  #if defined(_WIN32)
    // cmd.exe removes the first and the last quote of the command
    command = "\"" + command + "\"";
  #endif
    REQUIRE_EQ(std::system(command.data()), 0);
    return testing::file_contents(output_filename);
  };

  auto const run = [&run_with_file](std::string const& options)
  { return run_with_file(options, filename); };

  std::vector<std::string> const lines = run("--pattern \"%(log_level) %(logger) %(message)\"");
  REQUIRE_EQ(lines.size(), message_count + 11);
  REQUIRE_EQ(lines[0], std::string{"INFO quill_cat "} + escaped_control_text);
  REQUIRE_EQ(lines[1], "INFO quill_cat message 0");
  REQUIRE_EQ(lines[2], "WARNING quill_cat warning 0");
  REQUIRE_EQ(lines.back(), "INFO quill_cat message 999");

  std::vector<std::string> const raw_lines = run("--raw -p \"%(message)\"");
  REQUIRE_EQ(raw_lines.size(), message_count + 11);
  REQUIRE_EQ(raw_lines[0], std::string{control_text});

  // From the standard input
  REQUIRE_EQ(run("--raw -p \"%(message)\" - <"), raw_lines);

  // Two runs, the first one without the last byte of its last record, as after a power cut. The
  // first 64 KiB that quill-cat reads end after one byte of the header of the second run
  {
    std::ifstream file{filename, std::ios::binary};
    std::string const bytes{std::istreambuf_iterator<char>{file}, std::istreambuf_iterator<char>{}};
    REQUIRE_LT(bytes.size(), 65536);

    std::ofstream cut_file{cut_filename, std::ios::binary};
    cut_file << std::string(65536 - bytes.size(), 'x') << bytes.substr(0, bytes.size() - 1) << bytes;
  }

  std::vector<std::string> two_runs{raw_lines.begin(), raw_lines.end() - 1};
  two_runs.insert(two_runs.end(), raw_lines.begin(), raw_lines.end());
  REQUIRE_EQ(run_with_file("--raw -p \"%(message)\" - <", cut_filename), two_runs);

  // The default pattern has the time, the thread and the source location too
  REQUIRE(testing::file_contains(run(""), std::string{"QuillCatTest.cpp:"}));

  std::vector<std::string> const last_lines = run("-n 2 -p \"%(message)\"");
  REQUIRE_EQ(last_lines, std::vector<std::string>{"message 998", "message 999"});

  std::vector<std::string> const last_warnings = run("--lines 3 --level warning -p \"%(message)\"");
  REQUIRE_EQ(last_warnings, std::vector<std::string>{"warning 700", "warning 800", "warning 900"});

  std::vector<std::string> const json = run("--json --level warning");
  REQUIRE_EQ(json.size(), 10);
  std::string const json_field{"\"number\":\"900\""};
  bool const has_json_field = json.back().find(json_field) != std::string::npos ||
    json.back().find("\"number\":900") != std::string::npos;
  REQUIRE(has_json_field);

  // A record for each second of the large file, from 09:30:00 to 09:34:59
  std::string const large_options{"--gmt --level warning -p \"%(message)\" "};
  std::vector<std::string> const range = run_with_file(
    large_options + "--since \"2026-12-28 09:34:10\" --until 2026-12-28T09:34:12.5Z", large_filename);
  REQUIRE_EQ(range, std::vector<std::string>{"second 250", "second 251", "second 252"});

  // The segment in the middle of the file starts with a record of the backtrace, which is old
  std::vector<std::string> const since_lines =
    run_with_file(large_options + "--since \"2026-12-28 09:32\"", large_filename);
  REQUIRE_EQ(since_lines.size(), 180);
  REQUIRE_EQ(since_lines.front(), "second 120");

  std::vector<std::string> const last_of_range =
    run_with_file(large_options + "--until \"2026-12-28 09:31\" --lines 2", large_filename);
  REQUIRE_EQ(last_of_range, std::vector<std::string>{"second 59", "second 60"});

  // Not a complete time
  std::string const invalid_command = std::string{"\"" QUILL_CAT_PATH "\" --since 10 "} + filename;
  REQUIRE_NE(std::system(invalid_command.data()), 0);

  // The first file was written now
  REQUIRE_EQ(run("--since 1d").size(), lines.size());
  REQUIRE_EQ(run("--until 1d").size(), 0);

  #if defined(__linux__)
  // Nothing can be written to this file, which is found when the output is flushed at the end
  std::string const full_command =
    std::string{"\"" QUILL_CAT_PATH "\" --lines 1 "} + filename + " > /dev/full 2> /dev/null";
  REQUIRE_NE(std::system(full_command.data()), 0);
  #endif

  testing::remove_file(filename);
  testing::remove_file(large_filename);
  testing::remove_file(cut_filename);
  testing::remove_file(output_filename);
#endif
}
