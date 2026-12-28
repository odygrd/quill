#include "doctest/doctest.h"

#include "misc/TestUtilities.h"
#include "quill/Backend.h"
#include "quill/CompactLogReader.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/Logger.h"
#include "quill/filters/Filter.h"
#include "quill/sinks/CompactFileSink.h"
#include "quill/sinks/FileSink.h"

#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace quill;

namespace compact_file_sink_filters_test
{
/** Reads the formatted message, which the arguments of a compact sink do not have */
class MessageFilter : public Filter
{
public:
  MessageFilter(std::string const& name, std::string text) : Filter(name), _text(std::move(text)) {}

  bool filter(LogRecord const& record) noexcept override
  {
    return record.log_message.find(_text) != std::string_view::npos;
  }

private:
  std::string _text;
};

std::vector<std::string> read_messages(std::string const& filename)
{
  std::vector<std::string> messages;
  CompactLogReader reader{filename};

  while (LogRecord const* record = reader.next())
  {
    messages.emplace_back(record->log_message);
  }

  REQUIRE_EQ(reader.skipped_bytes(), 0);
  REQUIRE_EQ(reader.incomplete_bytes(), 0);
  return messages;
}
} // namespace compact_file_sink_filters_test

/***/
TEST_CASE("compact_file_sink_filters")
{
  using namespace compact_file_sink_filters_test;

  static constexpr char const* filtered_filename = "compact_file_sink_filters.qlog";
  static constexpr char const* warning_filename = "compact_file_sink_filters_warning.qlog";
  static constexpr char const* late_filename = "compact_file_sink_filters_late.qlog";
  static constexpr char const* text_filename = "compact_file_sink_filters_error.log";
  static constexpr char const* backtrace_filename = "compact_file_sink_filters_backtrace.log";

  Backend::start();

  FileSinkConfig file_config;
  file_config.set_open_mode('w');

  auto filtered_sink = Frontend::create_or_get_sink<CompactFileSink>(filtered_filename, file_config);
  filtered_sink->add_filter(std::make_unique<MessageFilter>("keep_seven", "value 7"));

  auto warning_sink = Frontend::create_or_get_sink<CompactFileSink>(warning_filename, file_config);
  warning_sink->set_log_level_filter(LogLevel::Warning);

  auto late_sink = Frontend::create_or_get_sink<CompactFileSink>(late_filename, file_config);

  // Needs the message of the errors only
  FileSinkConfig text_config{file_config};
  text_config.set_override_pattern_formatter_options(
    PatternFormatterOptions{"%(log_level) %(message)"});
  auto text_sink = Frontend::create_or_get_sink<FileSink>(text_filename, text_config);
  text_sink->set_log_level_filter(LogLevel::Error);

  auto backtrace_sink = Frontend::create_or_get_sink<FileSink>(backtrace_filename, text_config);

  Logger* logger = Frontend::create_or_get_logger(
    "compact_file_sink_filters", {filtered_sink, warning_sink, text_sink, late_sink});
  Logger* backtrace_logger = Frontend::create_or_get_logger("compact_file_sink_filters_backtrace",
                                                            {filtered_sink, backtrace_sink});

  std::vector<std::string> all_messages;
  std::vector<std::string> warnings;

  // An empty message that is formatted before any other one, so the backend has no memory for
  // messages yet. The one of LOG_ERROR(logger, "") is not formatted
  QUILL_LOG_RUNTIME_METADATA_DEEP(logger, LogLevel::Error, "filters.cpp", 1u, "function", "", "");
  all_messages.emplace_back();
  warnings.emplace_back();

  for (int i = 0; i < 10; ++i)
  {
    LOG_INFO(logger, "info value {}", i);
    LOG_WARNING(logger, "warning value {}", i);
    LOG_ERROR(logger, "error value {name}", i);
    LOG_ERROR(logger, "error without arguments");

    std::string const number = std::to_string(i);
    all_messages.insert(all_messages.end(),
                        {"info value " + number, "warning value " + number, "error value " + number,
                         "error without arguments"});
    warnings.insert(warnings.end(),
                    {"warning value " + number, "error value " + number, "error without arguments"});
  }
  logger->flush_log();

  // Its sinks are turned on after the record was stored
  filtered_sink->set_log_level_filter(LogLevel::None);
  backtrace_sink->set_log_level_filter(LogLevel::None);
  backtrace_logger->init_backtrace(1);
  LOG_BACKTRACE(backtrace_logger, "stored {}", 1);
  backtrace_logger->flush_log();

  filtered_sink->set_log_level_filter(LogLevel::TraceL3);
  backtrace_sink->set_log_level_filter(LogLevel::TraceL3);
  backtrace_logger->flush_backtrace();
  backtrace_logger->flush_log();

  // The records after this one need their message
  late_sink->add_filter(std::make_unique<MessageFilter>("keep_late", "late"));
  LOG_INFO(logger, "late {}", 1);
  LOG_INFO(logger, "filtered {}", 2);
  logger->flush_log();

  Backend::stop();
  Frontend::remove_logger(logger);
  Frontend::remove_logger(backtrace_logger);

  REQUIRE_EQ(read_messages(filtered_filename),
             std::vector<std::string>{"info value 7", "warning value 7", "error value 7"});
  REQUIRE_EQ(read_messages(warning_filename), warnings);

  all_messages.push_back("late 1");
  REQUIRE_EQ(read_messages(late_filename), all_messages);

  std::vector<std::string> const text = testing::file_contents(text_filename);
  REQUIRE_EQ(text.size(), 21);
  REQUIRE_EQ(text[0], "ERROR ");
  REQUIRE_EQ(text[15], "ERROR error value 7");
  REQUIRE_EQ(text[16], "ERROR error without arguments");
  REQUIRE_EQ(testing::file_contents(backtrace_filename), std::vector<std::string>{"BACKTRACE stored 1"});

  for (char const* filename : {filtered_filename, warning_filename, late_filename, text_filename, backtrace_filename})
  {
    testing::remove_file(filename);
  }
}
