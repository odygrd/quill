#include "quill/backend/PatternFormatter.h"
#include "doctest/doctest.h"
#include "quill/LogMacros.h"
#include "quill/core/Common.h"
#include "quill/core/Filesystem.h"
#include "quill/core/MacroMetadata.h"
#include "quill/sinks/LogRecord.h"
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

TEST_SUITE_BEGIN("PatternFormatter");

using namespace quill::detail;
using namespace quill;

char const* thread_name = "test_thread";
std::string_view process_id = "123";

TEST_CASE("default_pattern_formatter")
{
  PatternFormatter default_pattern_formatter{PatternFormatterOptions{}};

  uint64_t const ts{1579815761000023021};
  char const* thread_id = "31341";
  std::string const logger_name = "test_logger";
  MacroMetadata macro_metadata{__FILE__ ":" QUILL_STRINGIFY(__LINE__),
                               __func__,
                               "This the {} formatter {}",
                               nullptr,
                               LogLevel::Info,
                               MacroMetadata::Event::Log};

  // Format to a buffer
  fmtquill::memory_buffer log_msg;
  fmtquill::format_to(std::back_inserter(log_msg),
                      fmtquill::runtime(macro_metadata.message_format()), "pattern", 1234);

  std::vector<std::pair<std::string, std::string>> named_args;

  auto const& formatted_buffer = default_pattern_formatter.format(
    ts, thread_id, thread_name, process_id, logger_name, "INFO", "I", macro_metadata, &named_args,
    std::string_view{log_msg.data(), log_msg.size()}, std::string_view{});

  // Convert the buffer to a string
  std::string const formatted_string = fmtquill::to_string(formatted_buffer);

  // Default pattern formatter is using local time to convert the timestamp to timezone, in this test we ignore the timestamp
  std::string const expected_string =
    "[31341] PatternFormatterTest.cpp:28  LOG_INFO      test_logger  This the pattern formatter "
    "1234\n";
  auto const found_expected = formatted_string.find(expected_string);
  REQUIRE_NE(found_expected, std::string::npos);
}

TEST_CASE("custom_pattern_message_only")
{
  // Message only
  PatternFormatter custom_pattern_formatter{PatternFormatterOptions{
    "%(log_level_short_code) %(message)", "%H:%M:%S.%Qns", Timezone::GmtTime, false}};

  uint64_t const ts{1579815761000023000};
  char const* thread_id = "31341";
  std::string const logger_name = "test_logger";
  MacroMetadata macro_metadata{__FILE__ ":" QUILL_STRINGIFY(__LINE__),
                               __func__,
                               "This the {1} formatter {0}",
                               nullptr,
                               LogLevel::Debug,
                               MacroMetadata::Event::Log};

  // Format to a buffer
  fmtquill::memory_buffer log_msg;
  fmtquill::format_to(std::back_inserter(log_msg),
                      fmtquill::runtime(macro_metadata.message_format()), "pattern", 12.34);

  std::vector<std::pair<std::string, std::string>> named_args;

  auto const& formatted_buffer = custom_pattern_formatter.format(
    ts, thread_id, thread_name, process_id, logger_name, "DEBUG", "D", macro_metadata, &named_args,
    std::string_view{log_msg.data(), log_msg.size()}, std::string_view{});

  // Convert the buffer to a string
  std::string const formatted_string = fmtquill::to_string(formatted_buffer);
  std::string const expected_string = "D This the 12.34 formatter pattern\n";

  REQUIRE_EQ(formatted_string, expected_string);
}

TEST_CASE("custom_pattern_timestamp_precision_nanoseconds")
{
  // Custom pattern with part 1 and part 3
  PatternFormatter custom_pattern_formatter{PatternFormatterOptions{
    "%(time) [%(thread_id)] %(file_name):%(line_number) LOG_%(log_level) %(logger) "
    "%(message) [%(caller_function)]",
    "%m-%d-%Y %H:%M:%S.%Qns", Timezone::GmtTime, false}};

  uint64_t const ts{1579815761000023000};
  char const* thread_id = "31341";
  std::string const logger_name = "test_logger";
  MacroMetadata macro_metadata{__FILE__ ":" QUILL_STRINGIFY(__LINE__),
                               __func__,
                               "This the {1} formatter {0}",
                               nullptr,
                               LogLevel::Debug,
                               MacroMetadata::Event::Log};
  std::string const caller_function{macro_metadata.caller_function()};
  // Format to a buffer
  fmtquill::memory_buffer log_msg;
  fmtquill::format_to(std::back_inserter(log_msg),
                      fmtquill::runtime(macro_metadata.message_format()), "pattern", 1234);

  std::vector<std::pair<std::string, std::string>> named_args;

  auto const& formatted_buffer = custom_pattern_formatter.format(
    ts, thread_id, thread_name, process_id, logger_name, "DEBUG", "D", macro_metadata, &named_args,
    std::string_view{log_msg.data(), log_msg.size()}, std::string_view{});

  // Convert the buffer to a string
  std::string const formatted_string = fmtquill::to_string(formatted_buffer);

  std::string const expected_string =
    "01-23-2020 21:42:41.000023000 [31341] PatternFormatterTest.cpp:102 LOG_DEBUG test_logger "
    "This the 1234 formatter pattern [" +
    caller_function + "]\n";
  REQUIRE_EQ(formatted_string, expected_string);
}

TEST_CASE("custom_pattern_timestamp_precision_microseconds")
{
  PatternFormatter custom_pattern_formatter{PatternFormatterOptions{
    "%(time) [%(thread_id)] %(file_name):%(line_number) LOG_%(log_level) %(logger) "
    "%(message) [%(caller_function)]",
    "%m-%d-%Y %H:%M:%S.%Qus", Timezone::GmtTime, false}};

  uint64_t const ts{1579815761020123000};
  char const* thread_id = "31341";
  std::string const logger_name = "test_logger";
  MacroMetadata macro_metadata{__FILE__ ":" QUILL_STRINGIFY(__LINE__),
                               __func__,
                               "This the {1} formatter {0}",
                               nullptr,
                               LogLevel::Debug,
                               MacroMetadata::Event::Log};
  std::string const caller_function{macro_metadata.caller_function()};
  // Format to a buffer
  fmtquill::memory_buffer log_msg;
  fmtquill::format_to(std::back_inserter(log_msg),
                      fmtquill::runtime(macro_metadata.message_format()), "pattern", 1234);

  std::vector<std::pair<std::string, std::string>> named_args;

  auto const& formatted_buffer = custom_pattern_formatter.format(
    ts, thread_id, thread_name, process_id, logger_name, "DEBUG", "D", macro_metadata, &named_args,
    std::string_view{log_msg.data(), log_msg.size()}, std::string_view{});

  // Convert the buffer to a string
  std::string const formatted_string = fmtquill::to_string(formatted_buffer);

  std::string const expected_string =
    "01-23-2020 21:42:41.020123 [31341] PatternFormatterTest.cpp:140 LOG_DEBUG test_logger "
    "This the 1234 formatter pattern [" +
    caller_function + "]\n";
  REQUIRE_EQ(formatted_string, expected_string);
}

TEST_CASE("custom_pattern_timestamp_precision_milliseconds")
{
  PatternFormatter custom_pattern_formatter{PatternFormatterOptions{
    "%(time) [%(thread_id)] %(file_name):%(line_number) LOG_%(log_level) %(logger) "
    "%(message) [%(caller_function)]",
    "%m-%d-%Y %H:%M:%S.%Qms", Timezone::GmtTime, false}};

  uint64_t const ts{1579815761099000000};
  char const* thread_id = "31341";
  std::string const logger_name = "test_logger";
  MacroMetadata macro_metadata{__FILE__ ":" QUILL_STRINGIFY(__LINE__),
                               __func__,
                               "This the {1} formatter {0}",
                               nullptr,
                               LogLevel::Debug,
                               MacroMetadata::Event::Log};
  std::string const caller_function{macro_metadata.caller_function()};
  // Format to a buffer
  fmtquill::memory_buffer log_msg;
  fmtquill::format_to(std::back_inserter(log_msg),
                      fmtquill::runtime(macro_metadata.message_format()), "pattern", 1234);

  std::vector<std::pair<std::string, std::string>> named_args;

  auto const& formatted_buffer = custom_pattern_formatter.format(
    ts, thread_id, thread_name, process_id, logger_name, "DEBUG", "D", macro_metadata, &named_args,
    std::string_view{log_msg.data(), log_msg.size()}, std::string_view{});

  // Convert the buffer to a string
  std::string const formatted_string = fmtquill::to_string(formatted_buffer);

  std::string const expected_string =
    "01-23-2020 21:42:41.099 [31341] PatternFormatterTest.cpp:178 LOG_DEBUG test_logger This "
    "the 1234 formatter pattern [" +
    caller_function + "]\n";
  REQUIRE_EQ(formatted_string, expected_string);
}

TEST_CASE("custom_pattern_timestamp_precision_none")
{
  PatternFormatter custom_pattern_formatter{PatternFormatterOptions{
    "%(time) [%(thread_id)] %(file_name):%(line_number) LOG_%(log_level) %(logger) "
    "%(message) [%(caller_function)]",
    "%m-%d-%Y %H:%M:%S", Timezone::GmtTime, false}};

  uint64_t const ts{1579815761099220000};
  char const* thread_id = "31341";
  std::string const logger_name = "test_logger";
  MacroMetadata macro_metadata{__FILE__ ":" QUILL_STRINGIFY(__LINE__),
                               __func__,
                               "This the {1} formatter {0}",
                               nullptr,
                               LogLevel::Debug,
                               MacroMetadata::Event::Log};
  std::string const caller_function{macro_metadata.caller_function()};
  // Format to a buffer
  fmtquill::memory_buffer log_msg;
  fmtquill::format_to(std::back_inserter(log_msg),
                      fmtquill::runtime(macro_metadata.message_format()), "pattern", 1234);

  std::vector<std::pair<std::string, std::string>> named_args;

  auto const& formatted_buffer = custom_pattern_formatter.format(
    ts, thread_id, thread_name, process_id, logger_name, "DEBUG", "D", macro_metadata, &named_args,
    std::string_view{log_msg.data(), log_msg.size()}, std::string_view{});

  // Convert the buffer to a string
  std::string const formatted_string = fmtquill::to_string(formatted_buffer);

  std::string const expected_string =
    "01-23-2020 21:42:41 [31341] PatternFormatterTest.cpp:216 LOG_DEBUG test_logger This the "
    "1234 formatter pattern [" +
    caller_function + "]\n";
  REQUIRE_EQ(formatted_string, expected_string);
}

TEST_CASE("custom_pattern_timestamp_strftime_reallocation_on_format_string_2")
{
  // set a timestamp_format that will cause timestamp _formatted_date to re-allocate.
  PatternFormatter custom_pattern_formatter{PatternFormatterOptions{
    "%(time) [%(thread_id)] %(file_name):%(line_number) LOG_%(log_level) %(logger) "
    "%(message) [%(caller_function)]",
    "%Y-%m-%dT%T.%Qus%Y-%m-%dT%T", Timezone::GmtTime, false}};

  uint64_t const ts{1579815761099220000};
  char const* thread_id = "31341";
  std::string const logger_name = "test_logger";
  MacroMetadata macro_metadata{__FILE__ ":" QUILL_STRINGIFY(__LINE__),
                               __func__,
                               "This the {1} formatter {0}",
                               nullptr,
                               LogLevel::Debug,
                               MacroMetadata::Event::Log};
  std::string const caller_function{macro_metadata.caller_function()};
  for (size_t i = 0; i < 5; ++i)
  {
    // Format to a buffer
    fmtquill::memory_buffer log_msg;
    fmtquill::format_to(std::back_inserter(log_msg),
                        fmtquill::runtime(macro_metadata.message_format()), "pattern", 1234);

    std::vector<std::pair<std::string, std::string>> named_args;

    auto const& formatted_buffer = custom_pattern_formatter.format(
      ts, thread_id, thread_name, process_id, logger_name, "DEBUG", "D", macro_metadata,
      &named_args, std::string_view{log_msg.data(), log_msg.size()}, std::string_view{});

    // Convert the buffer to a string
    std::string const formatted_string = fmtquill::to_string(formatted_buffer);

    std::string const expected_string =
      "2020-01-23T21:42:41.0992202020-01-23T21:42:41 [31341] PatternFormatterTest.cpp:255 "
      "LOG_DEBUG test_logger This the 1234 formatter pattern [" +
      caller_function + "]\n";
    REQUIRE_EQ(formatted_string, expected_string);
  }
}

TEST_CASE("custom_pattern_timestamp_strftime_reallocation_when_adding_fractional_seconds")
{
  // set a timestamp_format that will cause timestamp _formatted_date to re-allocate.
  PatternFormatter custom_pattern_formatter{PatternFormatterOptions{
    "%(time) [%(thread_id)] %(file_name):%(line_number) LOG_%(log_level) %(logger) "
    "%(message) [%(caller_function)]",
    "%Y-%m-%dT%T.%T.%Qus%Y-%m-%dT%T", Timezone::GmtTime, false}};

  uint64_t const ts{1579815761099220000};
  char const* thread_id = "31341";
  std::string const logger_name = "test_logger";
  MacroMetadata macro_metadata{__FILE__ ":" QUILL_STRINGIFY(__LINE__),
                               __func__,
                               "This the {1} formatter {0}",
                               nullptr,
                               LogLevel::Debug,
                               MacroMetadata::Event::Log};
  std::string const caller_function{macro_metadata.caller_function()};
  for (size_t i = 0; i < 5; ++i)
  {
    // Format to a buffer
    fmtquill::memory_buffer log_msg;
    fmtquill::format_to(std::back_inserter(log_msg),
                        fmtquill::runtime(macro_metadata.message_format()), "pattern", 1234);

    std::vector<std::pair<std::string, std::string>> named_args;

    auto const& formatted_buffer = custom_pattern_formatter.format(
      ts, thread_id, thread_name, process_id, logger_name, "DEBUG", "D", macro_metadata,
      &named_args, std::string_view{log_msg.data(), log_msg.size()}, std::string_view{});

    // Convert the buffer to a string
    std::string const formatted_string = fmtquill::to_string(formatted_buffer);

    std::string const expected_string =
      "2020-01-23T21:42:41.21:42:41.0992202020-01-23T21:42:41 [31341] PatternFormatterTest.cpp:297 "
      "LOG_DEBUG test_logger This the 1234 formatter pattern [" +
      caller_function + "]\n";
    REQUIRE_EQ(formatted_string, expected_string);
  }
}

TEST_CASE("invalid_pattern")
{
  // missing %)
#if !defined(QUILL_NO_EXCEPTIONS)
  REQUIRE_THROWS_AS(PatternFormatter(PatternFormatterOptions{
                      "%(time [%(thread_id)] %(file_name):%(line_number) %(log_level) %(logger) "
                      "%(message) [%(caller_function)]",
                      "%H:%M:%S.%Qns", Timezone::GmtTime, false}),
                    quill::QuillError);

  // invalid attribute %(invalid)
  REQUIRE_THROWS_AS(
    PatternFormatter(PatternFormatterOptions{
      "%(invalid) [%(thread_id)] %(file_name):%(line_number) %(log_level) %(logger) "
      "%(message) [%(caller_function)]",
      "%H:%M:%S.%Qns", Timezone::GmtTime, false}),
    quill::QuillError);

  // duplicate attribute would otherwise bind one placeholder to an unset fmt argument
  REQUIRE_THROWS_AS(
    PatternFormatter(PatternFormatterOptions{"%(time) [%(thread_id)] %(message) %(message)",
                                             "%H:%M:%S.%Qns", Timezone::GmtTime, false}),
    quill::QuillError);
#endif
}

TEST_CASE("pattern_with_percent_not_followed_by_paren_is_literal")
{
  // A stray '%' not followed by '(' must be treated as a literal character, not crash the parser
  // (verifies the short-circuit guard in the pattern-parse loop against an npos underflow when
  // find_first_of('(', ...) finds no subsequent '(' in the remainder of the pattern).
  // Quill does not do %% escaping; a bare '%' stays literal.
  PatternFormatter formatter{
    PatternFormatterOptions{"progress 50% | %(message)", "%H:%M:%S.%Qns", Timezone::GmtTime, false}};

  uint64_t const ts{1579815761000023000};
  char const* thread_id = "31341";
  std::string const logger_name = "test_logger";
  MacroMetadata macro_metadata{
    __FILE__ ":" QUILL_STRINGIFY(__LINE__), __func__, "hello", nullptr, LogLevel::Info, MacroMetadata::Event::Log};

  fmtquill::memory_buffer log_msg;
  fmtquill::format_to(std::back_inserter(log_msg), fmtquill::runtime(macro_metadata.message_format()));

  std::vector<std::pair<std::string, std::string>> named_args;
  auto const& formatted_buffer =
    formatter.format(ts, thread_id, thread_name, process_id, logger_name, "INFO", "I", macro_metadata,
                     &named_args, std::string_view{log_msg.data(), log_msg.size()}, std::string_view{});

  std::string const formatted_string = fmtquill::to_string(formatted_buffer);
  REQUIRE_EQ(formatted_string, "progress 50% | hello\n");
}

TEST_CASE("pattern_trailing_percent_is_literal")
{
  // Edge case: '%' at the very end of the pattern, with no following character at all.
  // If find_first_of('(', pos) returned npos without a short-circuit guard this would underflow.
  PatternFormatter formatter{
    PatternFormatterOptions{"%(message) done%", "%H:%M:%S.%Qns", Timezone::GmtTime, false}};

  uint64_t const ts{1579815761000023000};
  char const* thread_id = "31341";
  std::string const logger_name = "test_logger";
  MacroMetadata macro_metadata{
    __FILE__ ":" QUILL_STRINGIFY(__LINE__), __func__, "hello", nullptr, LogLevel::Info, MacroMetadata::Event::Log};

  fmtquill::memory_buffer log_msg;
  fmtquill::format_to(std::back_inserter(log_msg), fmtquill::runtime(macro_metadata.message_format()));

  std::vector<std::pair<std::string, std::string>> named_args;
  auto const& formatted_buffer =
    formatter.format(ts, thread_id, thread_name, process_id, logger_name, "INFO", "I", macro_metadata,
                     &named_args, std::string_view{log_msg.data(), log_msg.size()}, std::string_view{});

  std::string const formatted_string = fmtquill::to_string(formatted_buffer);
  REQUIRE_EQ(formatted_string, "hello done%\n");
}

TEST_CASE("pattern_with_empty_paren_attribute_throws")
{
  // "%()" -> attr_name becomes empty; should reject cleanly rather than crash
  // (verifies attr.substr(2, attr.size()) is safe when attr is just "%(").
#if !defined(QUILL_NO_EXCEPTIONS)
  REQUIRE_THROWS_AS(
    PatternFormatter(PatternFormatterOptions{"%() %(message)", "%H:%M:%S.%Qns", Timezone::GmtTime, false}),
    quill::QuillError);
#endif
}

TEST_CASE("custom_pattern")
{
  // Custom pattern with part 1 and part 2
  PatternFormatter custom_pattern_formatter{PatternFormatterOptions{
    "%(time) [%(thread_id)] %(file_name):%(line_number) LOG_%(log_level) %(logger) %(message)",
    "%m-%d-%Y %H:%M:%S.%Qns", Timezone::GmtTime, false}};

  uint64_t const ts{1579815761000023000};
  char const* thread_id = "31341";
  std::string const logger_name = "test_logger";
  MacroMetadata macro_metadata{__FILE__ ":" QUILL_STRINGIFY(__LINE__),
                               __func__,
                               "This the {1} formatter {0}",
                               nullptr,
                               LogLevel::Debug,
                               MacroMetadata::Event::Log};

  // Format to a buffer
  fmtquill::memory_buffer log_msg;
  fmtquill::format_to(std::back_inserter(log_msg),
                      fmtquill::runtime(macro_metadata.message_format()), "pattern", 1234);

  std::vector<std::pair<std::string, std::string>> named_args;

  auto const& formatted_buffer = custom_pattern_formatter.format(
    ts, thread_id, thread_name, process_id, logger_name, "DEBUG", "D", macro_metadata, &named_args,
    std::string_view{log_msg.data(), log_msg.size()}, std::string_view{});

  // Convert the buffer to a string
  std::string const formatted_string = fmtquill::to_string(formatted_buffer);

  std::string const expected_string =
    "01-23-2020 21:42:41.000023000 [31341] PatternFormatterTest.cpp:427 LOG_DEBUG test_logger "
    "This the 1234 formatter pattern\n";

  REQUIRE_EQ(formatted_string, expected_string);
}

TEST_CASE("custom_pattern_part_3_no_format_specifiers")
{
  // Custom pattern with a part 3 that has no format specifiers:
  //   Part 1 - "|{}|{}|"
  //   Part 3 - "|EOM|"
  PatternFormatter custom_pattern_formatter{PatternFormatterOptions{
    "|LOG_%(log_level)|%(logger)|%(message)|EOM|", "%H:%M:%S", Timezone::GmtTime, false}};

  uint64_t const ts{1579815761000023000};
  char const* thread_id = "31341";
  std::string const logger_name = "test_logger";
  MacroMetadata macro_metadata{__FILE__ ":" QUILL_STRINGIFY(__LINE__),
                               __func__,
                               "This the {1} formatter {0}",
                               nullptr,
                               LogLevel::Debug,
                               MacroMetadata::Event::Log};

  // Format to a buffer
  fmtquill::memory_buffer log_msg;
  fmtquill::format_to(std::back_inserter(log_msg),
                      fmtquill::runtime(macro_metadata.message_format()), "pattern", 1234);

  std::vector<std::pair<std::string, std::string>> named_args;

  auto const& formatted_buffer = custom_pattern_formatter.format(
    ts, thread_id, thread_name, process_id, logger_name, "DEBUG", "D", macro_metadata, &named_args,
    std::string_view{log_msg.data(), log_msg.size()}, std::string_view{});

  // Convert the buffer to a string
  std::string const formatted_string = fmtquill::to_string(formatted_buffer);

  std::string const expected_string =
    "|LOG_DEBUG|test_logger|This the 1234 formatter pattern|EOM|\n";

  REQUIRE_EQ(formatted_string, expected_string);
}

TEST_CASE("empty_format_pattern")
{
  PatternFormatter empty_formatter{PatternFormatterOptions{"", "%H:%M:%S", Timezone::GmtTime, false}};

  uint64_t const ts{1579815761000023000};
  char const* thread_id = "31341";
  std::string const logger_name = "test_logger";
  MacroMetadata macro_metadata{__FILE__ ":" QUILL_STRINGIFY(__LINE__),
                               __func__,
                               "This the {1} formatter {0}",
                               nullptr,
                               LogLevel::Debug,
                               MacroMetadata::Event::Log};

  // Format to a buffer
  fmtquill::memory_buffer log_msg;
  fmtquill::format_to(std::back_inserter(log_msg),
                      fmtquill::runtime(macro_metadata.message_format()), "pattern", 1234);

  std::vector<std::pair<std::string, std::string>> named_args;

  auto const& formatted_buffer = empty_formatter.format(
    ts, thread_id, thread_name, process_id, logger_name, "DEBUG", "D", macro_metadata, &named_args,
    std::string_view{log_msg.data(), log_msg.size()}, std::string_view{});

  // Convert the buffer to a string
  std::string const formatted_string = fmtquill::to_string(formatted_buffer);

  std::string const expected_string = {};

  REQUIRE_EQ(formatted_string, expected_string);
}

TEST_CASE("pattern_timestamp_move_constructor")
{
  // Custom pattern with part 1 and part 3
  PatternFormatter pattern_formatter{PatternFormatterOptions{
    "%(time) [%(thread_id)] %(file_name):%(line_number) LOG_%(log_level) %(logger) "
    "%(message) [%(caller_function)]",
    "%m-%d-%Y %H:%M:%S.%Qns", Timezone::GmtTime, false}};

  PatternFormatter pattern_formatter_move{std::move(pattern_formatter)};

  uint64_t const ts{1579815761000023000};
  char const* thread_id = "31341";
  std::string const logger_name = "test_logger";
  MacroMetadata macro_metadata{__FILE__ ":" QUILL_STRINGIFY(__LINE__),
                               __func__,
                               "This the {1} formatter {0}",
                               nullptr,
                               LogLevel::Debug,
                               MacroMetadata::Event::Log};
  std::string const caller_function{macro_metadata.caller_function()};
  // Format to a buffer
  fmtquill::memory_buffer log_msg;
  fmtquill::format_to(std::back_inserter(log_msg),
                      fmtquill::runtime(macro_metadata.message_format()), "pattern", 1234);

  std::vector<std::pair<std::string, std::string>> named_args;

  auto const& formatted_buffer = pattern_formatter_move.format(
    ts, thread_id, thread_name, process_id, logger_name, "DEBUG", "D", macro_metadata, &named_args,
    std::string_view{log_msg.data(), log_msg.size()}, std::string_view{});

  // Convert the buffer to a string
  std::string const formatted_string = fmtquill::to_string(formatted_buffer);

  std::string const expected_string =
    "01-23-2020 21:42:41.000023000 [31341] PatternFormatterTest.cpp:539 LOG_DEBUG test_logger "
    "This the 1234 formatter pattern [" +
    caller_function + "]\n";
  REQUIRE_EQ(formatted_string, expected_string);
}

TEST_CASE("pattern_formatter_source_location_prefix")
{
  std::vector<std::pair<std::string, std::string>> named_args;
  uint64_t const ts{1579815761000023021};
  char const* thread_id = "31341";
  std::string const logger_name = "test_logger";
  MacroMetadata macro_metadata{
    __FILE__ ":" QUILL_STRINGIFY(__LINE__), __func__, "{}}", nullptr, LogLevel::Info, MacroMetadata::Event::Log};

  PatternFormatterOptions po;
  po.format_pattern = "%(source_location)";

  // Find the parent directory that contains the "test" directory
  fs::path repo_root = __FILE__;
  while (repo_root.has_parent_path() && repo_root != repo_root.parent_path() &&
         repo_root.filename() != "test")
  {
    // Extract the repository name (e.g., "quill", "quill-10.0.0") dynamically from the path
    // This ensures the correct prefix stripping regardless of the repository's actual name
    repo_root = repo_root.parent_path();
  }
  repo_root = repo_root.parent_path();

  {
    po.source_location_path_strip_prefix = repo_root.filename().string();
    PatternFormatter pattern_formatter{po};

    auto const& formatted_buffer =
      pattern_formatter.format(ts, thread_id, thread_name, process_id, logger_name, "INFO", "I",
                               macro_metadata, &named_args, std::string_view{}, std::string_view{});

    std::string const formatted_string = fmtquill::to_string(formatted_buffer);

#if defined(_WIN32) && defined(_MSC_VER) && !defined(__GNUC__)
    std::string const expected_string = "test\\unit_tests\\PatternFormatterTest.cpp:574\n";
#else
    std::string const expected_string = "test/unit_tests/PatternFormatterTest.cpp:574\n";
#endif

    REQUIRE_EQ(formatted_string, expected_string);
  }

  {
#if defined(_WIN32) && defined(_MSC_VER) && !defined(__GNUC__)
    char const source_path_separator{'\\'};
#else
    char const source_path_separator{'/'};
#endif
    po.source_location_path_strip_prefix = repo_root.filename().string() + source_path_separator;
    PatternFormatter pattern_formatter{po};

    auto const& formatted_buffer =
      pattern_formatter.format(ts, thread_id, thread_name, process_id, logger_name, "INFO", "I",
                               macro_metadata, &named_args, std::string_view{}, std::string_view{});

    std::string const formatted_string = fmtquill::to_string(formatted_buffer);

#if defined(_WIN32) && defined(_MSC_VER) && !defined(__GNUC__)
    std::string const expected_string = "test\\unit_tests\\PatternFormatterTest.cpp:574\n";
#else
    std::string const expected_string = "test/unit_tests/PatternFormatterTest.cpp:574\n";
#endif

    REQUIRE_EQ(formatted_string, expected_string);
  }
}

TEST_CASE("pattern_formatter_process_function_name")
{
  std::vector<std::pair<std::string, std::string>> named_args;
  uint64_t const ts{1579815761000023021};
  char const* thread_id = "31341";
  std::string const logger_name = "test_logger";
  MacroMetadata macro_metadata{
    __FILE__ ":" QUILL_STRINGIFY(__LINE__), "test_function_42", "{}}", nullptr, LogLevel::Info, MacroMetadata::Event::Log};

  PatternFormatterOptions po;
  po.format_pattern = "%(caller_function)";
  po.process_function_name = [](char const* function_name)
  {
    std::string_view sv{function_name};
    // Check if the string ends with a number after an underscore
    size_t pos = sv.rfind('_');
    if (pos != std::string_view::npos && pos < sv.length() - 1)
    {
      // Check if the characters after the underscore are all digits
      bool all_digits = true;
      for (size_t i = pos + 1; i < sv.length(); ++i)
      {
        if ((sv[i] < '0') || (sv[i] > '9'))
        {
          all_digits = false;
          break;
        }
      }

      // If they are all digits, remove the underscore and the digits
      if (all_digits)
      {
        return sv.substr(0, pos);
      }
    }
    return sv;
  };

  PatternFormatter pattern_formatter{po};

  auto const& formatted_buffer =
    pattern_formatter.format(ts, thread_id, thread_name, process_id, logger_name, "INFO", "I",
                             macro_metadata, &named_args, std::string_view{}, std::string_view{});

  // In this test we remove _42 from the function name with process_function_name.
  std::string const formatted_string = fmtquill::to_string(formatted_buffer);
  std::string const expected_string = "test_function\n";
  REQUIRE_EQ(formatted_string, expected_string);
}

struct PatternFormatterMock : public PatternFormatter
{
  PatternFormatterMock() : PatternFormatter(PatternFormatterOptions{}) {}

  std::string process_source_location_path(std::string_view source_location,
                                           std::string const& strip_prefix, bool remove_relative_paths) const
  {
    // windows complains for REQUIRE_EQ(std::string, std::string_view)
    return std::string{PatternFormatter::_process_source_location_path(
      source_location, strip_prefix, remove_relative_paths)};
  }
};

TEST_CASE("process_source_location_path_uses_last_occurrence")
{
  PatternFormatterMock formatter;

  // The last relative path is removed, whichever separator it uses
  REQUIRE_EQ(formatter.process_source_location_path("/a/../b/..\\c/../d/file.cpp:12", "", true),
             std::string{"d/file.cpp:12"});
  REQUIRE_EQ(formatter.process_source_location_path("/a/../b/../c/..\\d/file.cpp:12", "", true),
             std::string{"d/file.cpp:12"});

  // The path is stripped after the last occurrence of the prefix, which can overlap an earlier one
  REQUIRE_EQ(formatter.process_source_location_path("/src/app/src/lib/file.cpp:7", "src", false),
             std::string{"lib/file.cpp:7"});
  REQUIRE_EQ(formatter.process_source_location_path("/x/aaa/file.cpp:7", "aa", false), std::string{"file.cpp:7"});
}

TEST_CASE("process_source_location_path")
{
  PatternFormatterMock formatter;

  // Test with basic prefix
  {
#if defined(_WIN32) && defined(_MSC_VER) && !defined(__GNUC__)
    char const* path = "\\home\\user\\quill\\test\\unit_tests\\file.cpp";
#else
    char const* path = "/home/user/quill/test/unit_tests/file.cpp";
#endif

    std::string prefix = "quill";
    bool remove_relative = false;

    auto result = formatter.process_source_location_path(path, prefix, remove_relative);

#if defined(_WIN32) && defined(_MSC_VER) && !defined(__GNUC__)
    std::string const expected = "test\\unit_tests\\file.cpp";
#else
    std::string const expected = "test/unit_tests/file.cpp";
#endif

    REQUIRE_EQ(result, expected);
  }

  // Test with relative paths before prefix
  {
#if defined(_WIN32) && defined(_MSC_VER) && !defined(__GNUC__)
    char const* path = "\\..\\..\\quill\\test\\unit_tests\\file.cpp";
#else
    char const* path = "/../../quill/test/unit_tests/file.cpp";
#endif

    std::string prefix = "quill";
    bool remove_relative = true;

    auto result = formatter.process_source_location_path(path, prefix, remove_relative);

#if defined(_WIN32) && defined(_MSC_VER) && !defined(__GNUC__)
    std::string const expected = "test\\unit_tests\\file.cpp";
#else
    std::string const expected = "test/unit_tests/file.cpp";
#endif

    REQUIRE_EQ(result, expected);
  }

  // Test with relative paths before prefix, but without removing relative paths
  {
#if defined(_WIN32) && defined(_MSC_VER) && !defined(__GNUC__)
    char const* path = "\\..\\..\\quill\\test\\unit_tests\\file.cpp";
#else
    char const* path = "/../../quill/test/unit_tests/file.cpp";
#endif

    std::string prefix = "quill";
    bool remove_relative = false;

    auto result = formatter.process_source_location_path(path, prefix, remove_relative);

#if defined(_WIN32) && defined(_MSC_VER) && !defined(__GNUC__)
    std::string const expected = "test\\unit_tests\\file.cpp";
#else
    std::string const expected = "test/unit_tests/file.cpp";
#endif

    REQUIRE_EQ(result, expected);
  }

  // Test with prefix including separator
  {
#if defined(_WIN32) && defined(_MSC_VER) && !defined(__GNUC__)
    char const* path = "\\home\\user\\quill\\test\\unit_tests\\file.cpp";
#else
    char const* path = "/home/user/quill/test/unit_tests/file.cpp";
#endif

#if defined(_WIN32) && defined(_MSC_VER) && !defined(__GNUC__)
    char const source_path_separator{'\\'};
#else
    char const source_path_separator{'/'};
#endif
    std::string prefix = std::string{"quill"} + source_path_separator;
    bool remove_relative = false;

    auto result = formatter.process_source_location_path(path, prefix, remove_relative);

#if defined(_WIN32) && defined(_MSC_VER) && !defined(__GNUC__)
    std::string const expected = "test\\unit_tests\\file.cpp";
#else
    std::string const expected = "test/unit_tests/file.cpp";
#endif

    REQUIRE_EQ(result, expected);
  }

  // Test with prefix not found
  {
#if defined(_WIN32) && defined(_MSC_VER) && !defined(__GNUC__)
    char const* path = "\\home\\user\\quill\\test\\unit_tests\\file.cpp";
#else
    char const* path = "/home/user/quill/test/unit_tests/file.cpp";
#endif

    std::string prefix = "notfound";
    bool remove_relative = false;

    auto result = formatter.process_source_location_path(path, prefix, remove_relative);
    REQUIRE_EQ(result, path);
  }

  // Test with empty prefix
  {
#if defined(_WIN32) && defined(_MSC_VER) && !defined(__GNUC__)
    char const* path = "\\home\\user\\quill\\test\\unit_tests\\file.cpp";
#else
    char const* path = "/home/user/quill/test/unit_tests/file.cpp";
#endif

    std::string prefix{};
    bool remove_relative = false;

    auto result = formatter.process_source_location_path(path, prefix, remove_relative);
    REQUIRE_EQ(result, path);
  }

  // Test with relative path
  {
#if defined(_WIN32) && defined(_MSC_VER) && !defined(__GNUC__)
    char const* path = "..\\..\\..\\test\\unit_tests\\file.cpp";
#else
    char const* path = "../../../test/unit_tests/file.cpp";
#endif

    std::string prefix{};
    bool remove_relative = true;

    auto result = formatter.process_source_location_path(path, prefix, remove_relative);

#if defined(_WIN32) && defined(_MSC_VER) && !defined(__GNUC__)
    std::string const expected = "test\\unit_tests\\file.cpp";
#else
    std::string const expected = "test/unit_tests/file.cpp";
#endif

    REQUIRE_EQ(result, expected);
  }

  // Test with relative path in the middle
  {
#if defined(_WIN32) && defined(_MSC_VER) && !defined(__GNUC__)
    char const* path = "\\home\\user\\..\\test\\unit_tests\\file.cpp";
#else
    char const* path = "/home/user/../test/unit_tests/file.cpp";
#endif

    std::string prefix{};
    bool remove_relative = true;

    auto result = formatter.process_source_location_path(path, prefix, remove_relative);

#if defined(_WIN32) && defined(_MSC_VER) && !defined(__GNUC__)
    std::string const expected = "test\\unit_tests\\file.cpp";
#else
    std::string const expected = "test/unit_tests/file.cpp";
#endif

    REQUIRE_EQ(result, expected);
  }

  // Test with no relative path
  {
#if defined(_WIN32) && defined(_MSC_VER) && !defined(__GNUC__)
    char const* path = "\\home\\user\\test\\unit_tests\\file.cpp";
#else
    char const* path = "/home/user/test/unit_tests/file.cpp";
#endif

    std::string prefix{};
    bool remove_relative = true;

    auto result = formatter.process_source_location_path(path, prefix, remove_relative);
    REQUIRE_EQ(result, path);
  }

  // Test with both prefix and relative path
  {
#if defined(_WIN32) && defined(_MSC_VER) && !defined(__GNUC__)
    char const* path = "\\home\\user\\quill\\..\\..\\..\\test\\unit_tests\\file.cpp";
#else
    char const* path = "/home/user/quill/../../../test/unit_tests/file.cpp";
#endif

    std::string prefix = "quill";
    bool remove_relative = true;

    auto result = formatter.process_source_location_path(path, prefix, remove_relative);

#if defined(_WIN32) && defined(_MSC_VER) && !defined(__GNUC__)
    std::string const expected = "test\\unit_tests\\file.cpp";
#else
    std::string const expected = "test/unit_tests/file.cpp";
#endif

    REQUIRE_EQ(result, expected);
  }

  // Test with both prefix and relative path false
  {
#if defined(_WIN32) && defined(_MSC_VER) && !defined(__GNUC__)
    char const* path = "\\home\\user\\quill\\..\\..\\..\\test\\unit_tests\\file.cpp";
#else
    char const* path = "/home/user/quill/../../../test/unit_tests/file.cpp";
#endif

    std::string prefix = "quill";
    bool remove_relative = false;

    auto result = formatter.process_source_location_path(path, prefix, remove_relative);

#if defined(_WIN32) && defined(_MSC_VER) && !defined(__GNUC__)
    std::string const expected = "..\\..\\..\\test\\unit_tests\\file.cpp";
#else
    std::string const expected = "../../../test/unit_tests/file.cpp";
#endif

    REQUIRE_EQ(result, expected);
  }

  // Paths can use either separator regardless of the host compiler (for example, MinGW builds
  // and source paths supplied by a build system).
  REQUIRE_EQ(formatter.process_source_location_path("C:/repo/quill/../src/file.cpp", "", true),
             "src/file.cpp");
  REQUIRE_EQ(formatter.process_source_location_path("C:\\repo\\quill\\..\\src\\file.cpp", "", true),
             "src\\file.cpp");
  REQUIRE_EQ(formatter.process_source_location_path("C:/repo/quill/src/file.cpp", "quill", false),
             "src/file.cpp");
  REQUIRE_EQ(formatter.process_source_location_path("C:\\repo\\quill\\src\\file.cpp", "quill", false),
             "src\\file.cpp");
}

TEST_CASE("pattern_suffix_nullopt")
{
  PatternFormatterOptions options{"%(message)", "%H:%M:%S", Timezone::GmtTime, false,
                                  PatternFormatterOptions::NO_SUFFIX};
  PatternFormatter custom_pattern_formatter{options};

  uint64_t const ts{1579815761000023000};
  char const* thread_id = "31341";
  std::string const logger_name = "test_logger";
  MacroMetadata macro_metadata{__FILE__ ":" QUILL_STRINGIFY(__LINE__),
                               __func__,
                               "Test message without newline",
                               nullptr,
                               LogLevel::Info,
                               MacroMetadata::Event::Log};

  // Format to a buffer
  fmtquill::memory_buffer log_msg;
  fmtquill::format_to(std::back_inserter(log_msg), fmtquill::runtime(macro_metadata.message_format()));

  std::vector<std::pair<std::string, std::string>> named_args;

  auto const& formatted_buffer = custom_pattern_formatter.format(
    ts, thread_id, thread_name, process_id, logger_name, "INFO", "I", macro_metadata, &named_args,
    std::string_view{log_msg.data(), log_msg.size()}, std::string_view{});

  // Convert the buffer to a string
  std::string const formatted_string = fmtquill::to_string(formatted_buffer);

  // Should have no pattern suffix
  std::string const expected_string = "Test message without newline";
  REQUIRE_EQ(formatted_string, expected_string);
}

TEST_CASE("pattern_suffix_custom_char")
{
  // Test with custom pattern suffix
  PatternFormatterOptions options{"%(message)", "%H:%M:%S", Timezone::GmtTime, false, '|'};
  PatternFormatter custom_pattern_formatter{options};

  uint64_t const ts{1579815761000023000};
  char const* thread_id = "31341";
  std::string const logger_name = "test_logger";
  MacroMetadata macro_metadata{__FILE__ ":" QUILL_STRINGIFY(__LINE__),
                               __func__,
                               "Test message with custom suffix",
                               nullptr,
                               LogLevel::Info,
                               MacroMetadata::Event::Log};

  // Format to a buffer
  fmtquill::memory_buffer log_msg;
  fmtquill::format_to(std::back_inserter(log_msg), fmtquill::runtime(macro_metadata.message_format()));

  std::vector<std::pair<std::string, std::string>> named_args;

  auto const& formatted_buffer = custom_pattern_formatter.format(
    ts, thread_id, thread_name, process_id, logger_name, "INFO", "I", macro_metadata, &named_args,
    std::string_view{log_msg.data(), log_msg.size()}, std::string_view{});

  // Convert the buffer to a string
  std::string const formatted_string = fmtquill::to_string(formatted_buffer);

  // Should have custom '|' suffix
  std::string const expected_string = "Test message with custom suffix|";
  REQUIRE_EQ(formatted_string, expected_string);
}

TEST_CASE("pattern_suffix_newline_trimming")
{
  // Test newline trimming behavior - should only trim when using newline suffix
  PatternFormatterOptions options_newline{"%(message)", "%H:%M:%S", Timezone::GmtTime, false, '\n'};
  PatternFormatter formatter_newline{options_newline};

  PatternFormatterOptions options_custom{"%(message)", "%H:%M:%S", Timezone::GmtTime, false, '|'};
  PatternFormatter formatter_custom{options_custom};

  uint64_t const ts{1579815761000023000};
  char const* thread_id = "31341";
  std::string const logger_name = "test_logger";
  MacroMetadata macro_metadata{__FILE__ ":" QUILL_STRINGIFY(__LINE__),
                               __func__,
                               "Message with trailing newline{}",
                               nullptr,
                               LogLevel::Info,
                               MacroMetadata::Event::Log};

  // Create message with trailing newline
  fmtquill::memory_buffer log_msg;
  fmtquill::format_to(std::back_inserter(log_msg),
                      fmtquill::runtime(macro_metadata.message_format()), "\n");

  std::vector<std::pair<std::string, std::string>> named_args;

  // Test with newline suffix - should trim trailing newline from message
  auto const& formatted_buffer_newline = formatter_newline.format(
    ts, thread_id, thread_name, process_id, logger_name, "INFO", "I", macro_metadata, &named_args,
    std::string_view{log_msg.data(), log_msg.size()}, std::string_view{});

  std::string const formatted_string_newline = fmtquill::to_string(formatted_buffer_newline);
  std::string const expected_string_newline =
    "Message with trailing newline\n"; // Original \n trimmed, pattern \n added

  REQUIRE_EQ(formatted_string_newline, expected_string_newline);

  // Test with custom suffix - should NOT trim trailing newline from message
  auto const& formatted_buffer_custom = formatter_custom.format(
    ts, thread_id, thread_name, process_id, logger_name, "INFO", "I", macro_metadata, &named_args,
    std::string_view{log_msg.data(), log_msg.size()}, std::string_view{});

  std::string const formatted_string_custom = fmtquill::to_string(formatted_buffer_custom);
  std::string const expected_string_custom =
    "Message with trailing newline\n|"; // Original \n preserved, custom | added

  REQUIRE_EQ(formatted_string_custom, expected_string_custom);

  // An empty message is a new line, and a message that ends with new lines keeps them, also with
  // named args and an MDC, which a pattern of %(message) alone does not write
  REQUIRE_EQ(fmtquill::to_string(formatter_newline.format(
               ts, thread_id, thread_name, process_id, logger_name, "INFO", "I", macro_metadata,
               &named_args, std::string_view{}, std::string_view{})),
             std::string{"\n"});

  std::vector<std::pair<std::string, std::string>> const populated_named_args{{"key", "value"}};
  REQUIRE_EQ(fmtquill::to_string(formatter_newline.format(
               ts, thread_id, thread_name, process_id, logger_name, "INFO", "I", macro_metadata,
               &populated_named_args, std::string_view{"a\n\n"}, std::string_view{" [request_id: 7]"})),
             std::string{"a\n\n"});
}

TEST_CASE("pattern_formatter_preserves_crlf_after_trailing_metadata")
{
  LogRecord record;
  record.mdc = " [id: 42]";
  record.log_message = "OK\r\n\r\nReady\r\n";

  PatternFormatterOptions options{"%(message)%(mdc)"};
  PatternFormatter repeated{options};
  CHECK_EQ(repeated.format(record), "OK [id: 42]\r\n [id: 42]\r\nReady [id: 42]\r\n");

  options.add_metadata_to_multi_line_logs = false;
  PatternFormatter once{options};
  CHECK_EQ(once.format(record), "OK\r\n\r\nReady [id: 42]\r\n");

  record.log_message = "one\rtwo\nthree";
  CHECK_EQ(repeated.format(record), "one\rtwo [id: 42]\nthree [id: 42]\n");
  CHECK_EQ(once.format(record), "one\rtwo\nthree [id: 42]\n");
}

TEST_CASE("pattern_formatter_empty_message_and_empty_lines_with_metadata")
{
  LogRecord record;
  record.mdc = " [id: 42]";
  PatternFormatter formatter{PatternFormatterOptions{"%(message)%(mdc)"}};

  CHECK_EQ(formatter.format(record), " [id: 42]\n");

  record.log_message = "\n\n";
  CHECK_EQ(formatter.format(record), " [id: 42]\n [id: 42]\n");

  record.log_message = "\nend";
  CHECK_EQ(formatter.format(record), " [id: 42]\nend [id: 42]\n");
}

TEST_CASE("pattern_suffix_multiline_with_custom_suffix")
{
  // Test multi-line formatting with custom suffix and trailing newline
  PatternFormatterOptions options_custom{"%(message)", "%H:%M:%S", Timezone::GmtTime, true, '|'};
  PatternFormatter formatter_custom{options_custom};

  PatternFormatterOptions options_newline{"%(message)", "%H:%M:%S", Timezone::GmtTime, true, '\n'};
  PatternFormatter formatter_newline{options_newline};

  uint64_t const ts{1579815761000023000};
  char const* thread_id = "31341";
  std::string const logger_name = "test_logger";
  MacroMetadata macro_metadata{__FILE__ ":" QUILL_STRINGIFY(__LINE__),
                               __func__,
                               "Line 1{}Line 2{}Line 3{}",
                               nullptr,
                               LogLevel::Info,
                               MacroMetadata::Event::Log};

  std::vector<std::pair<std::string, std::string>> named_args;

  // Test case 1: Multi-line message ending with newline (demonstrates different behavior)
  {
    fmtquill::memory_buffer log_msg;
    fmtquill::format_to(std::back_inserter(log_msg),
                        fmtquill::runtime(macro_metadata.message_format()), "\n", "\n", "\n");

    auto const& formatted_buffer_custom = formatter_custom.format(
      ts, thread_id, thread_name, process_id, logger_name, "INFO", "I", macro_metadata, &named_args,
      std::string_view{log_msg.data(), log_msg.size()}, std::string_view{});

    std::string const formatted_string_custom = fmtquill::to_string(formatted_buffer_custom);
    // Multi-line processing: finds \n in message to split lines, applies custom suffix to each
    // With non-newline suffix: trailing \n creates empty line that gets custom suffix
    std::string const expected_string_custom = "Line 1\n|Line 2\n|Line 3\n|";
    REQUIRE_EQ(formatted_string_custom, expected_string_custom);

    auto const& formatted_buffer_newline = formatter_newline.format(
      ts, thread_id, thread_name, process_id, logger_name, "INFO", "I", macro_metadata, &named_args,
      std::string_view{log_msg.data(), log_msg.size()}, std::string_view{});

    std::string const formatted_string_newline = fmtquill::to_string(formatted_buffer_newline);
    // With \n suffix: trailing \n in message is automatically skipped in multi-line loop
    std::string const expected_string_newline = "Line 1\nLine 2\nLine 3\n";
    REQUIRE_EQ(formatted_string_newline, expected_string_newline);
  }

  // Test case 2: Multi-line message NOT ending with newline
  {
    MacroMetadata macro_metadata_no_trailing{__FILE__ ":" QUILL_STRINGIFY(__LINE__),
                                             __func__,
                                             "Line 1{}Line 2{}Line 3",
                                             nullptr,
                                             LogLevel::Info,
                                             MacroMetadata::Event::Log};

    fmtquill::memory_buffer log_msg;
    fmtquill::format_to(std::back_inserter(log_msg),
                        fmtquill::runtime(macro_metadata_no_trailing.message_format()), "\n", "\n");

    auto const& formatted_buffer_custom = formatter_custom.format(
      ts, thread_id, thread_name, process_id, logger_name, "INFO", "I", macro_metadata_no_trailing,
      &named_args, std::string_view{log_msg.data(), log_msg.size()}, std::string_view{});

    std::string const formatted_string_custom = fmtquill::to_string(formatted_buffer_custom);
    // Should process each line with custom suffix, last line is "Line 3"
    std::string const expected_string_custom = "Line 1\n|Line 2\n|Line 3|";
    REQUIRE_EQ(formatted_string_custom, expected_string_custom);

    auto const& formatted_buffer_newline = formatter_newline.format(
      ts, thread_id, thread_name, process_id, logger_name, "INFO", "I", macro_metadata, &named_args,
      std::string_view{log_msg.data(), log_msg.size()}, std::string_view{});

    std::string const formatted_string_newline = fmtquill::to_string(formatted_buffer_newline);
    // Should process each line with newline suffix, last line is "Line 3"
    std::string const expected_string_newline = "Line 1\nLine 2\nLine 3\n";
    REQUIRE_EQ(formatted_string_newline, expected_string_newline);
  }

  // Test case 3: Single line with trailing newline (tests the loop exit behavior)
  {
    MacroMetadata macro_metadata_single{
      __FILE__ ":" QUILL_STRINGIFY(__LINE__), __func__, "Single line{}", nullptr, LogLevel::Info, MacroMetadata::Event::Log};

    fmtquill::memory_buffer log_msg;
    fmtquill::format_to(std::back_inserter(log_msg),
                        fmtquill::runtime(macro_metadata_single.message_format()), "\n");

    auto const& formatted_buffer_custom = formatter_custom.format(
      ts, thread_id, thread_name, process_id, logger_name, "INFO", "I", macro_metadata_single,
      &named_args, std::string_view{log_msg.data(), log_msg.size()}, std::string_view{});

    std::string const formatted_string_custom = fmtquill::to_string(formatted_buffer_custom);
    // Should process the line and the loop exits before processing the trailing \n
    std::string const expected_string_custom = "Single line\n|";
    REQUIRE_EQ(formatted_string_custom, expected_string_custom);

    auto const& formatted_buffer_newline = formatter_newline.format(
      ts, thread_id, thread_name, process_id, logger_name, "INFO", "I", macro_metadata, &named_args,
      std::string_view{log_msg.data(), log_msg.size()}, std::string_view{});

    std::string const formatted_string_newline = fmtquill::to_string(formatted_buffer_newline);
    // Should process each line with newline suffix, last line is "Line 3"
    std::string const expected_string_newline = "Single line\n";
    REQUIRE_EQ(formatted_string_newline, expected_string_newline);
  }
}

TEST_CASE("pattern_suffix_binary_data_preservation")
{
  // Test case similar to the user's binary data example
  PatternFormatterOptions options_nullopt{"%(message)", "%H:%M:%S", Timezone::GmtTime, false,
                                          PatternFormatterOptions::NO_SUFFIX};
  PatternFormatter formatter_nullopt{options_nullopt};

  PatternFormatterOptions options_newline{"%(message)", "%H:%M:%S", Timezone::GmtTime, false, '\n'};
  PatternFormatter formatter_newline{options_newline};

  uint64_t const ts{1579815761000023000};
  char const* thread_id = "31341";
  std::string const logger_name = "test_logger";
  MacroMetadata macro_metadata{
    __FILE__ ":" QUILL_STRINGIFY(__LINE__), __func__, "{}", nullptr, LogLevel::Critical, MacroMetadata::Event::Log};

  // Create binary-like data ending with 0x0a (\n)
  char const buffer[5] = {'\x0b', '\x0c', '\x0d', '\x0e', '\x0a'};
  std::string_view binary_data{buffer, 5};

  // Format to a buffer
  fmtquill::memory_buffer log_msg;
  fmtquill::format_to(std::back_inserter(log_msg), fmtquill::runtime(macro_metadata.message_format()), binary_data);

  std::vector<std::pair<std::string, std::string>> named_args;

  // Test with nullopt suffix - should preserve all 5 bytes
  auto const& formatted_buffer_nullopt = formatter_nullopt.format(
    ts, thread_id, thread_name, process_id, logger_name, "CRITICAL", "C", macro_metadata,
    &named_args, std::string_view{log_msg.data(), log_msg.size()}, std::string_view{});

  std::string const formatted_string_nullopt = fmtquill::to_string(formatted_buffer_nullopt);
  REQUIRE_EQ(formatted_string_nullopt.size(), 5); // All 5 bytes preserved
  REQUIRE_EQ(formatted_string_nullopt, std::string(buffer, 5));

  // Test with newline suffix - should trim trailing \n from message and add pattern \n
  auto const& formatted_buffer_newline = formatter_newline.format(
    ts, thread_id, thread_name, process_id, logger_name, "CRITICAL", "C", macro_metadata,
    &named_args, std::string_view{log_msg.data(), log_msg.size()}, std::string_view{});

  std::string const formatted_string_newline = fmtquill::to_string(formatted_buffer_newline);
  REQUIRE_EQ(formatted_string_newline.size(), 5); // 4 bytes + 1 pattern newline

  // First 4 bytes should be preserved, last byte should be pattern newline
  std::string expected_newline_result{buffer, 4};
  expected_newline_result += '\n';
  REQUIRE_EQ(formatted_string_newline, expected_newline_result);
}

TEST_CASE("pattern_suffix_multiline_metadata_with_no_suffix")
{
  // Test multi-line formatting with metadata enabled and NO_SUFFIX
  // This documents the ACTUAL BEHAVIOR: NO_SUFFIX changes multi-line processing significantly
  PatternFormatterOptions options_no_suffix{"%(message)", "%H:%M:%S", Timezone::GmtTime, true,
                                            PatternFormatterOptions::NO_SUFFIX};
  PatternFormatter formatter_no_suffix{options_no_suffix};

  uint64_t const ts{1579815761000023000};
  char const* thread_id = "31341";
  std::string const logger_name = "test_logger";
  MacroMetadata macro_metadata{
    __FILE__ ":" QUILL_STRINGIFY(__LINE__), __func__, "{}", nullptr, LogLevel::Info, MacroMetadata::Event::Log};

  std::vector<std::pair<std::string, std::string>> named_args;

  {
    fmtquill::memory_buffer log_msg;
    fmtquill::format_to(std::back_inserter(log_msg),
                        fmtquill::runtime(macro_metadata.message_format()), "Line1\nLine2\nLine3\n");

    auto const& formatted_buffer_no_suffix = formatter_no_suffix.format(
      ts, thread_id, thread_name, process_id, logger_name, "INFO", "I", macro_metadata, &named_args,
      std::string_view{log_msg.data(), log_msg.size()}, std::string_view{});

    std::string const formatted_string_no_suffix = fmtquill::to_string(formatted_buffer_no_suffix);

    // CORRECTED BEHAVIOR: With NO_SUFFIX, multi-line processing works but no suffix is added
    // Lines are processed separately but concatenated without newlines (NO_SUFFIX means no suffix)
    std::string const expected_no_suffix = "Line1\nLine2\nLine3\n";

    REQUIRE_EQ(formatted_string_no_suffix, expected_no_suffix);
  }

  {
    fmtquill::memory_buffer log_msg;
    fmtquill::format_to(std::back_inserter(log_msg),
                        fmtquill::runtime(macro_metadata.message_format()), "Line1Line2\nLine3\n");

    auto const& formatted_buffer_no_suffix = formatter_no_suffix.format(
      ts, thread_id, thread_name, process_id, logger_name, "INFO", "I", macro_metadata, &named_args,
      std::string_view{log_msg.data(), log_msg.size()}, std::string_view{});

    std::string const formatted_string_no_suffix = fmtquill::to_string(formatted_buffer_no_suffix);

    // CORRECTED BEHAVIOR: With NO_SUFFIX, multi-line processing works but no suffix is added
    // Lines are processed separately but concatenated without newlines (NO_SUFFIX means no suffix)
    std::string const expected_no_suffix = "Line1Line2\nLine3\n";

    REQUIRE_EQ(formatted_string_no_suffix, expected_no_suffix);
  }

  {
    fmtquill::memory_buffer log_msg;
    fmtquill::format_to(std::back_inserter(log_msg),
                        fmtquill::runtime(macro_metadata.message_format()), "Line1Line2Line3");

    auto const& formatted_buffer_no_suffix = formatter_no_suffix.format(
      ts, thread_id, thread_name, process_id, logger_name, "INFO", "I", macro_metadata, &named_args,
      std::string_view{log_msg.data(), log_msg.size()}, std::string_view{});

    std::string const formatted_string_no_suffix = fmtquill::to_string(formatted_buffer_no_suffix);

    // CORRECTED BEHAVIOR: With NO_SUFFIX, multi-line processing works but no suffix is added
    // Lines are processed separately but concatenated without newlines (NO_SUFFIX means no suffix)
    std::string const expected_no_suffix = "Line1Line2Line3";

    REQUIRE_EQ(formatted_string_no_suffix, expected_no_suffix);
  }
}

TEST_CASE("pattern_format_specifiers")
{
  PatternFormatter formatter{
    PatternFormatterOptions{"|%(logger:>13)|%(log_level:^10)|%(thread_name:*^15)|%(message:.5)|",
                            "%H:%M:%S.%Qns", Timezone::GmtTime, false}};

  uint64_t const ts{1579815761000023000};
  char const* thread_id = "31341";
  std::string const logger_name = "test_logger";
  MacroMetadata macro_metadata{
    __FILE__ ":" QUILL_STRINGIFY(__LINE__), __func__, "hello world", nullptr, LogLevel::Info, MacroMetadata::Event::Log};

  fmtquill::memory_buffer log_msg;
  fmtquill::format_to(std::back_inserter(log_msg), fmtquill::runtime(macro_metadata.message_format()));

  std::vector<std::pair<std::string, std::string>> named_args;
  auto const& formatted_buffer =
    formatter.format(ts, thread_id, thread_name, process_id, logger_name, "INFO", "I", macro_metadata,
                     &named_args, std::string_view{log_msg.data(), log_msg.size()}, std::string_view{});

  REQUIRE_EQ(fmtquill::to_string(formatted_buffer),
             "|  test_logger|   INFO   |**test_thread**|hello|\n");
}

TEST_CASE("pattern_format_specifiers_pad_non_ascii_values_by_display_width")
{
  // Padded ASCII values are padded without fmt; a padded value with other characters still goes
  // through fmt, which pads it by its display width
  PatternFormatter formatter{PatternFormatterOptions{"|%(logger:<9)|%(thread_name:*^9)|%(message)|",
                                                     "%H:%M:%S.%Qns", Timezone::GmtTime, false}};

  uint64_t const ts{1579815761000023000};
  char const* thread_id = "31341";
  MacroMetadata macro_metadata{
    __FILE__ ":" QUILL_STRINGIFY(__LINE__), __func__, "hello", nullptr, LogLevel::Info, MacroMetadata::Event::Log};
  std::vector<std::pair<std::string, std::string>> named_args;

  std::string const ascii_logger = "cafe";
  auto const& ascii_buffer =
    formatter.format(ts, thread_id, "main", process_id, ascii_logger, "INFO", "I", macro_metadata,
                     &named_args, "hello", std::string_view{});
  REQUIRE_EQ(fmtquill::to_string(ascii_buffer), "|cafe     |**main***|hello|\n");

  std::string const non_ascii_logger = "123456\xc3\xa9";
  auto const& non_ascii_buffer =
    formatter.format(ts, thread_id, "\xe4\xb8\xad", process_id, non_ascii_logger, "INFO", "I",
                     macro_metadata, &named_args, "hello", std::string_view{});
  REQUIRE_EQ(fmtquill::to_string(non_ascii_buffer),
             fmtquill::format("|{:<9}|{:*^9}|hello|\n", non_ascii_logger, "\xe4\xb8\xad"));
}

TEST_CASE("pattern_format_specifiers_pad_empty_and_wide_values")
{
  // An empty value is all fill, and a value as wide as the width or wider gets no padding
  PatternFormatter formatter{PatternFormatterOptions{
    "|%(logger:*<4)|%(thread_name:>4)|%(log_level:^4)|%(message)|", "%H:%M:%S.%Qns", Timezone::GmtTime, false}};

  uint64_t const ts{1579815761000023000};
  char const* thread_id = "31341";
  MacroMetadata macro_metadata{
    __FILE__ ":" QUILL_STRINGIFY(__LINE__), __func__, "hello", nullptr, LogLevel::Warning, MacroMetadata::Event::Log};
  std::vector<std::pair<std::string, std::string>> named_args;

  auto const& formatted_buffer =
    formatter.format(ts, thread_id, "main", process_id, std::string_view{}, "WARNING", "W",
                     macro_metadata, &named_args, "hello", std::string_view{});

  REQUIRE_EQ(fmtquill::to_string(formatted_buffer), "|****|main|WARNING|hello|\n");
  REQUIRE_EQ(fmtquill::to_string(formatted_buffer),
             fmtquill::format("|{:*<4}|{:>4}|{:^4}|hello|\n", "", "main", "WARNING"));
}

TEST_CASE("pattern_format_specifiers_pad_past_the_buffer_capacity")
{
  // The padding is wider than the formatter's inline buffer, which has to grow
  PatternFormatter formatter{PatternFormatterOptions{"%(logger:>600)|%(message:_<700)|",
                                                     "%H:%M:%S.%Qns", Timezone::GmtTime, false}};

  uint64_t const ts{1579815761000023000};
  char const* thread_id = "31341";
  std::string const logger_name = "test_logger";
  MacroMetadata macro_metadata{
    __FILE__ ":" QUILL_STRINGIFY(__LINE__), __func__, "hello", nullptr, LogLevel::Info, MacroMetadata::Event::Log};
  std::vector<std::pair<std::string, std::string>> named_args;

  auto const& formatted_buffer =
    formatter.format(ts, thread_id, thread_name, process_id, logger_name, "INFO", "I",
                     macro_metadata, &named_args, "hello", std::string_view{});

  REQUIRE_EQ(fmtquill::to_string(formatted_buffer),
             std::string(589, ' ') + "test_logger|hello" + std::string(695, '_') + "|\n");
}

TEST_CASE("pattern_format_specifiers_fmt_grows_the_buffer_before_a_field")
{
  // A fill of more than one byte is written by fmt, which grows the buffer past its inline size,
  // and the literal and the message after it are written in the grown buffer
  PatternFormatter formatter{PatternFormatterOptions{"%(logger:\xe7\x95\x8c^600)|%(message)",
                                                     "%H:%M:%S.%Qns", Timezone::GmtTime, false}};

  uint64_t const ts{1579815761000023000};
  char const* thread_id = "31341";
  std::string const logger_name = "test_logger";
  MacroMetadata macro_metadata{
    __FILE__ ":" QUILL_STRINGIFY(__LINE__), __func__, "{}", nullptr, LogLevel::Info, MacroMetadata::Event::Log};
  std::vector<std::pair<std::string, std::string>> named_args;
  std::string const message(700, 'm');

  auto const& formatted_buffer =
    formatter.format(ts, thread_id, thread_name, process_id, logger_name, "INFO", "I",
                     macro_metadata, &named_args, message, std::string_view{});

  REQUIRE_EQ(fmtquill::to_string(formatted_buffer),
             fmtquill::format("{:\xe7\x95\x8c^600}|", logger_name) + message + "\n");
}

TEST_CASE("pattern_message_left_out_takes_no_room")
{
  // A large message that the pattern leaves out does not make the formatter grow its buffer: the
  // statement stays in the formatter's inline buffer
  PatternFormatter formatter{PatternFormatterOptions{"%(log_level)", "%H:%M:%S.%Qns", Timezone::GmtTime, false}};

  uint64_t const ts{1579815761000023000};
  char const* thread_id = "31341";
  std::string const logger_name = "test_logger";
  MacroMetadata macro_metadata{
    __FILE__ ":" QUILL_STRINGIFY(__LINE__), __func__, "{}", nullptr, LogLevel::Info, MacroMetadata::Event::Log};
  std::vector<std::pair<std::string, std::string>> named_args;
  std::string const message(1024 * 1024, 'x');

  auto const& formatted_buffer =
    formatter.format(ts, thread_id, thread_name, process_id, logger_name, "INFO", "I",
                     macro_metadata, &named_args, message, std::string_view{});

  REQUIRE_EQ(fmtquill::to_string(formatted_buffer), "INFO\n");

  auto const formatter_begin = reinterpret_cast<uintptr_t>(&formatter);
  auto const statement_begin = reinterpret_cast<uintptr_t>(formatted_buffer.data());
  REQUIRE_GE(statement_begin, formatter_begin);
  REQUIRE_LT(statement_begin, formatter_begin + sizeof(formatter));
}

TEST_CASE("pattern_truncated_message_takes_no_room")
{
  // A large message that the pattern truncates does not make the formatter grow its buffer: fmt
  // writes the truncated message nearly up to the capacity of the formatter's inline buffer, and
  // the statement stays there
  PatternFormatter formatter{PatternFormatterOptions{"%(message:.500)", "%H:%M:%S.%Qns", Timezone::GmtTime, false}};

  uint64_t const ts{1579815761000023000};
  char const* thread_id = "31341";
  std::string const logger_name = "test_logger";
  MacroMetadata macro_metadata{
    __FILE__ ":" QUILL_STRINGIFY(__LINE__), __func__, "{}", nullptr, LogLevel::Info, MacroMetadata::Event::Log};
  std::vector<std::pair<std::string, std::string>> named_args;
  std::string const message(1024 * 1024, 'x');

  auto const& formatted_buffer =
    formatter.format(ts, thread_id, thread_name, process_id, logger_name, "INFO", "I",
                     macro_metadata, &named_args, message, std::string_view{});

  REQUIRE_EQ(fmtquill::to_string(formatted_buffer), std::string(500, 'x') + "\n");

  auto const formatter_begin = reinterpret_cast<uintptr_t>(&formatter);
  auto const statement_begin = reinterpret_cast<uintptr_t>(formatted_buffer.data());
  REQUIRE_GE(statement_begin, formatter_begin);
  REQUIRE_LT(statement_begin, formatter_begin + sizeof(formatter));

  // A message that the pattern truncates and pads takes only the room of what is left of it, also
  // in the room that is reserved again after fmt wrote a value
  PatternFormatter padded_formatter{PatternFormatterOptions{
    "%(logger:.4)|%(message:<12.10)|%(thread_id)", "%H:%M:%S.%Qns", Timezone::GmtTime, false}};

  auto const& padded_buffer =
    padded_formatter.format(ts, thread_id, thread_name, process_id, logger_name, "INFO", "I",
                            macro_metadata, &named_args, message, std::string_view{});

  REQUIRE_EQ(fmtquill::to_string(padded_buffer), "test|" + std::string(10, 'x') + "  |31341\n");

  auto const padded_formatter_begin = reinterpret_cast<uintptr_t>(&padded_formatter);
  auto const padded_statement_begin = reinterpret_cast<uintptr_t>(padded_buffer.data());
  REQUIRE_GE(padded_statement_begin, padded_formatter_begin);
  REQUIRE_LT(padded_statement_begin, padded_formatter_begin + sizeof(padded_formatter));
}

TEST_CASE("pattern_literals_longer_than_a_fixed_size_copy")
{
  // Literals of up to 16 bytes are copied with one move of a fixed size, longer ones with memcpy
  PatternFormatter formatter{PatternFormatterOptions{
    "%(log_level)|%(logger)0123456789abcdef%(thread_id)0123456789abcdefg%(message) and a trailing "
    "literal longer than sixteen bytes",
    "%H:%M:%S.%Qns", Timezone::GmtTime, false}};

  uint64_t const ts{1579815761000023000};
  char const* thread_id = "31341";
  std::string const logger_name = "test_logger";
  MacroMetadata macro_metadata{
    __FILE__ ":" QUILL_STRINGIFY(__LINE__), __func__, "hello", nullptr, LogLevel::Info, MacroMetadata::Event::Log};
  std::vector<std::pair<std::string, std::string>> named_args;

  auto const& formatted_buffer =
    formatter.format(ts, thread_id, thread_name, process_id, logger_name, "INFO", "I",
                     macro_metadata, &named_args, "hello", std::string_view{});

  REQUIRE_EQ(fmtquill::to_string(formatted_buffer),
             "INFO|test_logger0123456789abcdef313410123456789abcdefghello and a trailing literal "
             "longer than sixteen bytes\n");
}

TEST_CASE("pattern_multi_line_message_past_the_buffer_capacity")
{
  // Each line of the message is formatted after the lines before it, and the buffer grows while
  // it holds them
  PatternFormatter formatter{PatternFormatterOptions{
    "%(time) [%(thread_id)] %(logger:<14) %(message)", "%H:%M:%S.%Qns", Timezone::GmtTime, true}};

  uint64_t const ts{1579815761000023000};
  char const* thread_id = "31341";
  std::string const logger_name = "test_logger";
  MacroMetadata macro_metadata{
    __FILE__ ":" QUILL_STRINGIFY(__LINE__), __func__, "{}", nullptr, LogLevel::Info, MacroMetadata::Event::Log};
  std::vector<std::pair<std::string, std::string>> named_args;

  std::string message;
  std::string expected_string;

  for (size_t line = 0; line < 40; ++line)
  {
    std::string const text =
      "line " + std::to_string(line) + " of a request that is logged in parts";
    message += text + "\n";
    expected_string += "21:42:41.000023000 [31341] test_logger    " + text + "\n";
  }

  auto const& formatted_buffer =
    formatter.format(ts, thread_id, thread_name, process_id, logger_name, "INFO", "I",
                     macro_metadata, &named_args, message, std::string_view{});

  REQUIRE_GT(expected_string.size(), size_t{512});
  REQUIRE_EQ(fmtquill::to_string(formatted_buffer), expected_string);
}

TEST_CASE("pattern_format_specifiers_truncate_to_precision")
{
  // ASCII values are truncated to the precision without fmt; a value with other characters in its
  // truncated part still goes through fmt, which counts the precision in display columns
  PatternFormatter formatter{PatternFormatterOptions{
    "|%(logger:<6.4)|%(thread_name:.3)|%(message:*^7.5)|", "%H:%M:%S.%Qns", Timezone::GmtTime, false}};

  uint64_t const ts{1579815761000023000};
  char const* thread_id = "31341";
  MacroMetadata macro_metadata{
    __FILE__ ":" QUILL_STRINGIFY(__LINE__), __func__, "hello", nullptr, LogLevel::Info, MacroMetadata::Event::Log};
  std::vector<std::pair<std::string, std::string>> named_args;

  std::string const ascii_logger = "test_logger";
  auto const& ascii_buffer =
    formatter.format(ts, thread_id, "main_thread", process_id, ascii_logger, "INFO", "I",
                     macro_metadata, &named_args, "hello world", std::string_view{});
  REQUIRE_EQ(fmtquill::to_string(ascii_buffer), std::string{"|test  |mai|*hello*|\n"});

  // Non-ASCII within the precision of the logger and the thread name, and after it in the message
  std::string const non_ascii_logger = "ab\xc3\xa9wxyz";
  std::string const non_ascii_thread_name = "\xe4\xb8\xad\xe6\x96\x87";
  std::string const non_ascii_message = "hello\xc3\xa9";
  auto const& non_ascii_buffer =
    formatter.format(ts, thread_id, non_ascii_thread_name, process_id, non_ascii_logger, "INFO",
                     "I", macro_metadata, &named_args, non_ascii_message, std::string_view{});
  REQUIRE_EQ(fmtquill::to_string(non_ascii_buffer),
             fmtquill::format("|{:<6.4}|{:.3}|{:*^7.5}|\n", non_ascii_logger, non_ascii_thread_name,
                              non_ascii_message));
  REQUIRE_EQ(fmtquill::to_string(non_ascii_buffer), std::string{"|ab\xc3\xa9w  |\xe4\xb8\xad|*hello*|\n"});
}

TEST_CASE("pattern_with_literal_braces")
{
  // Literal '{' and '}' in the format pattern must appear verbatim in the output. Previously
  // they were passed unescaped into the fmt format string, silently swallowing attributes
  // (adjacent braces formed '{{...}}' escapes and the leftover '{}' consumed the next
  // attribute) or making every format call throw for unpaired braces
  PatternFormatter custom_pattern_formatter{PatternFormatterOptions{
    "{%(log_level_short_code)} { %(message) } trailing {", "%H:%M:%S.%Qns", Timezone::GmtTime, false}};

  uint64_t const ts{1579815761000023000};
  char const* thread_id = "31341";
  std::string const logger_name = "test_logger";
  MacroMetadata macro_metadata{
    __FILE__ ":" QUILL_STRINGIFY(__LINE__), __func__, "hello {}", nullptr, LogLevel::Debug, MacroMetadata::Event::Log};

  fmtquill::memory_buffer log_msg;
  fmtquill::format_to(std::back_inserter(log_msg),
                      fmtquill::runtime(macro_metadata.message_format()), "world");

  std::vector<std::pair<std::string, std::string>> named_args;

  auto const& formatted_buffer = custom_pattern_formatter.format(
    ts, thread_id, thread_name, process_id, logger_name, "DEBUG", "D", macro_metadata, &named_args,
    std::string_view{log_msg.data(), log_msg.size()}, std::string_view{});

  std::string const formatted_string = fmtquill::to_string(formatted_buffer);
  std::string const expected_string = "{D} { hello world } trailing {\n";

  REQUIRE_EQ(formatted_string, expected_string);

  // Keep compatibility with the traditional fmt spelling for literal braces.
  PatternFormatter doubled_brace_formatter{
    PatternFormatterOptions{"{{%(message)}}", "%H:%M:%S.%Qns", Timezone::GmtTime, false}};
  auto const& doubled_brace_buffer = doubled_brace_formatter.format(
    ts, thread_id, thread_name, process_id, logger_name, "DEBUG", "D", macro_metadata, &named_args,
    std::string_view{log_msg.data(), log_msg.size()}, std::string_view{});
  REQUIRE_EQ(fmtquill::to_string(doubled_brace_buffer), "{hello world}\n");

#if !defined(QUILL_NO_EXCEPTIONS)
  // Invalid fmt specifications must fail during construction, not later on the backend thread.
  REQUIRE_THROWS_AS(PatternFormatter(PatternFormatterOptions{"%(message:invalid)", "%H:%M:%S.%Qns",
                                                             Timezone::GmtTime, false}),
                    quill::QuillError);
#endif
}

TEST_CASE("pattern_padded_timestamp")
{
  // A timestamp with format specs is formatted on its own and then padded, while one without them
  // is written straight into the statement
  PatternFormatter formatter{
    PatternFormatterOptions{"%(time:*>22)|%(message)", "%H:%M:%S.%Qns", Timezone::GmtTime, false}};

  uint64_t const ts{1579815761000023000};
  char const* thread_id = "31341";
  std::string const logger_name = "test_logger";
  MacroMetadata macro_metadata{
    __FILE__ ":" QUILL_STRINGIFY(__LINE__), __func__, "hello", nullptr, LogLevel::Info, MacroMetadata::Event::Log};
  std::vector<std::pair<std::string, std::string>> named_args;

  auto const& formatted_buffer =
    formatter.format(ts, thread_id, thread_name, process_id, logger_name, "INFO", "I",
                     macro_metadata, &named_args, "hello", std::string_view{});

  REQUIRE_EQ(fmtquill::to_string(formatted_buffer), "****21:42:41.000023000|hello\n");
}

TEST_CASE("pattern_truncated_timestamp")
{
  // A timestamp truncated to a precision is written by fmt
  PatternFormatter formatter{
    PatternFormatterOptions{"%(time:.8)|%(message)", "%H:%M:%S.%Qns", Timezone::GmtTime, false}};

  uint64_t const ts{1579815761000023000};
  char const* thread_id = "31341";
  std::string const logger_name = "test_logger";
  MacroMetadata macro_metadata{
    __FILE__ ":" QUILL_STRINGIFY(__LINE__), __func__, "hello", nullptr, LogLevel::Info, MacroMetadata::Event::Log};
  std::vector<std::pair<std::string, std::string>> named_args;

  auto const& formatted_buffer =
    formatter.format(ts, thread_id, thread_name, process_id, logger_name, "INFO", "I",
                     macro_metadata, &named_args, "hello", std::string_view{});

  REQUIRE_EQ(fmtquill::to_string(formatted_buffer), "21:42:41|hello\n");
}

TEST_CASE("pattern_timestamp_after_a_truncated_message")
{
  // fmt writes the truncated message nearly up to the capacity of the formatter's inline buffer,
  // and the timestamp after it, which is written straight into the statement, gets its room again
  PatternFormatter formatter{PatternFormatterOptions{
    "%(message:.490)|%(time)", "%Y-%m-%dT%H:%M:%S.%QnsZ", Timezone::GmtTime, false}};

  uint64_t const ts{1579815761000023000};
  char const* thread_id = "31341";
  std::string const logger_name = "test_logger";
  MacroMetadata macro_metadata{
    __FILE__ ":" QUILL_STRINGIFY(__LINE__), __func__, "{}", nullptr, LogLevel::Info, MacroMetadata::Event::Log};
  std::vector<std::pair<std::string, std::string>> named_args;
  std::string const message(1000, 'x');

  auto const& formatted_buffer =
    formatter.format(ts, thread_id, thread_name, process_id, logger_name, "INFO", "I",
                     macro_metadata, &named_args, message, std::string_view{});

  REQUIRE_EQ(fmtquill::to_string(formatted_buffer),
             std::string(490, 'x') + "|2020-01-23T21:42:41.000023000Z\n");
}

TEST_CASE("pattern_format_specifiers_pad_values_with_non_ascii_last_bytes")
{
  // The bytes after the last whole word of a value are checked in one word, which can overlap the
  // word before it, and a value shorter than 4 bytes is checked byte by byte. A value of 8 bytes or
  // more, 4 to 7 or fewer than 4 whose only non-ASCII bytes are at its end still goes through fmt
  PatternFormatter formatter{PatternFormatterOptions{
    "|%(logger:<12)|%(thread_name:*^9)|%(log_level:<5)|%(message)|", "%H:%M:%S.%Qns", Timezone::GmtTime, false}};

  uint64_t const ts{1579815761000023000};
  char const* thread_id = "31341";
  MacroMetadata macro_metadata{
    __FILE__ ":" QUILL_STRINGIFY(__LINE__), __func__, "hello", nullptr, LogLevel::Info, MacroMetadata::Event::Log};
  std::vector<std::pair<std::string, std::string>> named_args;

  std::string const logger_name = "abcdefgh\xc3\xa9";
  std::string const thread_name_short = "abcd\xc3\xa9";
  std::string const log_level = "a\xc3\xa9";
  auto const& formatted_buffer =
    formatter.format(ts, thread_id, thread_name_short, process_id, logger_name, log_level, "I",
                     macro_metadata, &named_args, "hello", std::string_view{});

  REQUIRE_EQ(fmtquill::to_string(formatted_buffer),
             fmtquill::format("|{:<12}|{:*^9}|{:<5}|hello|\n", logger_name, thread_name_short, log_level));
  REQUIRE_EQ(fmtquill::to_string(formatted_buffer),
             std::string{"|abcdefgh\xc3\xa9   |**abcd\xc3\xa9**|a\xc3\xa9   |hello|\n"});
}

TEST_CASE("pattern_starting_with_time_and_ending_with_message")
{
  // A leading %(time) and a trailing %(message) are written before and after the other parts
  uint64_t const ts{1579815761000023000};
  char const* thread_id = "31341";
  std::string const logger_name = "test_logger";
  MacroMetadata macro_metadata{
    __FILE__ ":" QUILL_STRINGIFY(__LINE__), __func__, "{}", nullptr, LogLevel::Info, MacroMetadata::Event::Log};
  std::vector<std::pair<std::string, std::string>> named_args;

  auto format = [&](char const* pattern, std::string_view message, std::string_view mdc = {})
  {
    PatternFormatter formatter{PatternFormatterOptions{pattern, "%H:%M:%S.%Qns", Timezone::GmtTime, false}};
    auto const& formatted_buffer = formatter.format(ts, thread_id, thread_name, process_id, logger_name,
                                                    "INFO", "I", macro_metadata, &named_args, message, mdc);
    return fmtquill::to_string(formatted_buffer);
  };

  REQUIRE_EQ(format("%(time)%(message)", "hello"), std::string{"21:42:41.000023000hello\n"});
  REQUIRE_EQ(format("%(time)%(message)", ""), std::string{"21:42:41.000023000\n"});
  REQUIRE_EQ(format("%(time) [%(logger)] %(message)", "hello"),
             std::string{"21:42:41.000023000 [test_logger] hello\n"});
  REQUIRE_EQ(format("%(time)", "hello"), std::string{"21:42:41.000023000\n"});
  REQUIRE_EQ(format("%(message)", "hello"), std::string{"hello\n"});
  REQUIRE_EQ(format("%(message)", ""), std::string{"\n"});

  // A trailing %(message)%(mdc), as in the default pattern, is written after the other parts too
  REQUIRE_EQ(format("%(time) %(message)%(mdc)", "hello", " [request_id: 7]"),
             std::string{"21:42:41.000023000 hello [request_id: 7]\n"});
  REQUIRE_EQ(format("%(time) %(message)%(mdc)", "hello"), std::string{"21:42:41.000023000 hello\n"});
  REQUIRE_EQ(format("%(message)%(mdc)|", "", " [request_id: 7]"), std::string{" [request_id: 7]|\n"});
  REQUIRE_EQ(format("%(message) %(mdc)", "hello", "[request_id: 7]"), std::string{"hello [request_id: 7]\n"});
  REQUIRE_EQ(format("%(message:<7)%(mdc)", "hello", "[request_id: 7]"), std::string{"hello  [request_id: 7]\n"});
  REQUIRE_EQ(format("%(message)%(mdc:>5.2)", "M", "abcd"), std::string{"M   ab\n"});

  // A literal before %(time), format specs, or another attribute at an end keep the part in the loop
  REQUIRE_EQ(format("[%(time)] %(message)", "hello"), std::string{"[21:42:41.000023000] hello\n"});
  REQUIRE_EQ(format("%(time:>20) %(message:<7)|", "hello"), std::string{"  21:42:41.000023000 hello  |\n"});
  REQUIRE_EQ(format("%(message) %(logger)", "hello"), std::string{"hello test_logger\n"});

  // A message longer than the formatter's initial buffer, after a value that fmt writes
  std::string const long_message(2000, 'x');
  REQUIRE_EQ(format("%(time) %(logger:*^15.11) %(message)", long_message),
             "21:42:41.000023000 **test_logger** " + long_message + "\n");
  REQUIRE_EQ(format("%(time) %(logger:*^15.11) %(message)%(mdc)", long_message, long_message),
             "21:42:41.000023000 **test_logger** " + long_message + long_message + "\n");
}

TEST_CASE("format_record_without_metadata")
{
  // A record built outside the backend, e.g. in a sink test, has no metadata. A pattern without
  // the attributes of the log statement does not read it
  PatternFormatter pattern_formatter{PatternFormatterOptions{"%(logger) %(log_level) %(message)"}};

  LogRecord record;
  record.logger_name = "app";
  record.log_level_description = "INFO";
  record.log_message = "ready";

  REQUIRE_EQ(std::string{pattern_formatter.format(record)}, std::string{"app INFO ready\n"});
}

TEST_CASE("pattern_formatter_options_is_an_aggregate")
{
  // Allows designated initializers in C++20
  static_assert(std::is_aggregate_v<PatternFormatterOptions>);

  PatternFormatterOptions const options{"%(message)"};
  REQUIRE_EQ(options.format_pattern, "%(message)");
  // The members after the one given keep their defaults
  REQUIRE_EQ(options.timestamp_pattern, "%Y-%m-%d %H:%M:%S.%Qns");
  REQUIRE_EQ(options.pattern_suffix, '\n');
}

TEST_CASE("default_line")
{
  PatternFormatterOptions options;
  options.timestamp_timezone = Timezone::GmtTime;
  PatternFormatter formatter{options};

  static constexpr MacroMetadata metadata{
    "src/request.cpp:42", "handle", "ready", nullptr, LogLevel::Info, MacroMetadata::Event::Log};
  LogRecord record;
  record.log_metadata = &metadata;
  record.log_timestamp = 1579815761000023000;
  record.thread_id = "7";
  record.logger_name = "app";
  record.log_level = LogLevel::Info;
  record.log_level_description = "INFO";
  record.log_message = "ready";

  REQUIRE_EQ(std::string{formatter.format(record)},
             std::string{"2020-01-23 21:42:41.000023000 [7] request.cpp:42               "
                         "LOG_INFO      app          ready\n"});
}

TEST_CASE("plain_pattern_reads_each_record_and_each_line")
{
  PatternFormatter formatter{
    PatternFormatterOptions{"%(time) %(thread_name)/%(thread_id) %(process_id) %(logger) "
                            "%(log_level)/%(log_level_short_code) %(message)%(mdc)",
                            "%H:%M:%S.%Qns", Timezone::GmtTime, true}};
  LogRecord record;
  record.log_timestamp = 1579815761000023000;
  record.thread_name = "producer";
  record.thread_id = "12";
  record.process_id = "7";
  record.logger_name = "orders";
  record.log_level_description = "INFO";
  record.log_level_short_code = "I";
  record.log_message = "line one\nline two";
  record.mdc = " [id=1]";
  REQUIRE_EQ(std::string{formatter.format(record)},
             "21:42:41.000023000 producer/12 7 orders INFO/I line one [id=1]\n"
             "21:42:41.000023000 producer/12 7 orders INFO/I line two [id=1]\n");

  record.thread_name = "worker";
  record.thread_id = "23";
  record.logger_name = "audit";
  record.mdc = {};
  std::string message;
  for (size_t i = 0; i <= 65; ++i)
  {
    record.log_message = message;
    REQUIRE_EQ(std::string{formatter.format(record)},
               "21:42:41.000023000 worker/23 7 audit INFO/I " + message + "\n");
    message += static_cast<char>('A' + i % 26);
  }
}

TEST_SUITE_END();
