#define QUILL_COMPILE_ACTIVE_LOG_LEVEL QUILL_COMPILE_ACTIVE_LOG_LEVEL_INFO

#include "doctest/doctest.h"

#include "quill/Backend.h"
#include "quill/BinaryWriter.h"
#include "quill/CsvWriter.h"
#include "quill/Frontend.h"
#include "quill/LogFunctions.h"
#include "quill/LogMacros.h"
#include "quill/sinks/Sink.h"

#include <string>
#include <vector>

namespace
{
struct UnfilteredFrontendOptions : quill::FrontendOptions
{
  static constexpr bool check_runtime_log_level = false;
};

struct ValueCsvSchema
{
  static constexpr char const* header = "value";
  static constexpr char const* format = "{}";
};

struct RecordingSink final : quill::Sink
{
  void write_log(quill::LogRecord const& record) override
  {
    messages.emplace_back(record.log_message);
  }
  void write_binary(quill::BinaryRecord const& record) override
  {
    binary_records.emplace_back(reinterpret_cast<char const*>(record.data), record.size);
  }
  void flush_sink(quill::SinkFlushReason) override {}

  std::vector<std::string> messages;
  std::vector<std::string> binary_records;
};

// A logger handle of an application, which has operator-> and no operator*
struct LoggerHandle
{
  quill::LoggerImpl<UnfilteredFrontendOptions>* operator->() const noexcept { return logger; }

  quill::LoggerImpl<UnfilteredFrontendOptions>* logger;
};
} // namespace

TEST_CASE("runtime_log_level_filtering_disabled")
{
  using Frontend = quill::FrontendImpl<UnfilteredFrontendOptions>;
  auto sink = Frontend::create_sink<RecordingSink>("runtime_log_level_filtering_disabled_sink");
  auto const* capture = static_cast<RecordingSink const*>(sink.get());
  auto* logger = Frontend::create_logger("runtime_log_level_filtering_disabled_logger", sink);
  LoggerHandle const logger_handle{logger};
  logger->init_backtrace(8);
  logger->set_log_level(quill::LogLevel::None);

  CHECK_EQ(logger->get_log_level(), quill::LogLevel::None);
  // Ordinary fixed-severity macros bypass this threshold. The functions still honor it.
  CHECK_FALSE(logger->should_log_statement<quill::LogLevel::Info>());
  CHECK_FALSE(logger->should_log_statement(quill::LogLevel::Debug));
  CHECK_FALSE(logger->should_log_statement<quill::LogLevel::None>());

  unsigned arguments_evaluated{0};
  LOG_DEBUG(logger, "compiled out {}", ++arguments_evaluated);
  LOG_INFO(logger_handle, "retained {}", ++arguments_evaluated);
  quill::info(logger, "muted info function");
  LOG_INFO_LIMIT_AT(0, 1, logger_handle, "timed");
  LOG_INFO_LIMIT_EVERY_N(1, logger_handle, "counted");

  quill::LogLevel level{quill::LogLevel::Critical};
  LOG_DYNAMIC(logger, level, "muted dynamic {}", ++arguments_evaluated);
  quill::log(logger, level, "muted dynamic function");
  LOG_BACKTRACE(logger, "muted backtrace {}", ++arguments_evaluated);
  quill::backtrace(logger, "muted backtrace function");
  CHECK_EQ(arguments_evaluated, 1u);

  LOG_BINARY(logger_handle, "one", 3);
  static constexpr quill::MacroMetadata metadata{
    "", "", "", nullptr, quill::LogLevel::None, quill::MacroMetadata::Event::Binary};
  REQUIRE(logger->log_binary(&metadata, "t", 1, "wo", 2));

  // At Critical, backtrace records are buffered and lower dynamic severities are filtered.
  logger->set_log_level(quill::LogLevel::Critical);
  level = quill::LogLevel::Info;
  LOG_DYNAMIC(logger, level, "below threshold {}", ++arguments_evaluated);
  quill::log(logger, level, "below threshold function");
  quill::info(logger, "below threshold info function");
  LOG_DYNAMIC(logger, quill::LogLevel::None, "invalid {}", ++arguments_evaluated);
  quill::log(logger, static_cast<quill::LogLevel>(255), "invalid function");
  CHECK_EQ(arguments_evaluated, 1u);
  LOG_BACKTRACE(logger, "backtrace");
  quill::backtrace(logger, "backtrace function");

  // The compile-time Info cutoff applies only to macros. The runtime threshold now admits Debug.
  logger->set_log_level(quill::LogLevel::Debug);
  level = quill::LogLevel::Debug;
  LOG_DYNAMIC(logger, level, "dynamic");
  quill::log(logger, level, "dynamic function");
  quill::debug(logger, "debug function");
  logger->flush_backtrace();

  quill::BinaryWriterImpl<UnfilteredFrontendOptions> writer{
    "runtime_log_level_filtering_disabled_writer", sink};
#if !defined(QUILL_NO_EXCEPTIONS)
  CHECK_THROWS_AS(writer.disable(), quill::QuillError);
#endif
  REQUIRE(writer.write("three", 5));

  quill::CsvWriter<ValueCsvSchema, UnfilteredFrontendOptions> csv_writer{
    "runtime_log_level_filtering_disabled_csv", sink, false};
#if !defined(QUILL_NO_EXCEPTIONS)
  CHECK_THROWS_AS(csv_writer.disable(), quill::QuillError);
#endif
  csv_writer.append_row("csv row");

  quill::Backend::start();
  writer.close();
  csv_writer.close();
  Frontend::remove_logger_blocking(logger);
  quill::Backend::stop();

  std::vector<std::string> const expected_messages{
    "retained 1", "timed (1x)",         "counted", "dynamic", "dynamic function", "debug function",
    "backtrace",  "backtrace function", "csv row"};
  std::vector<std::string> const expected_binary{"one", "two", "three"};
  CHECK(capture->messages == expected_messages);
  CHECK(capture->binary_records == expected_binary);
}
