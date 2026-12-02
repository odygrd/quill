#include "doctest/doctest.h"

#include "quill/Logger.h"
#include "quill/core/LoggerManager.h"

#include "quill/sinks/ConsoleSink.h"

TEST_SUITE_BEGIN("Logger");

using namespace quill;
using namespace quill::detail;

/***/
TEST_CASE("check_logger")
{
  std::shared_ptr<ConsoleSink> sink = std::make_unique<ConsoleSink>();

  LoggerManager& lm = LoggerManager::instance();

  std::vector<std::shared_ptr<Sink>> sinks;
  sinks.push_back(sink);

  Logger* logger_1 = static_cast<Logger*>(lm.create_or_get_logger<Logger>(
    "logger_1", std::move(sinks),
    PatternFormatterOptions{"%(time) [%(thread_id)] %(short_source_location:<28) "
                            "LOG_%(log_level:<9) %(logger:<12) %(message)",
                            "%H:%M:%S.%Qns", quill::Timezone::GmtTime, false},
    ClockSourceType::Tsc, nullptr));

  // Check default log level
  REQUIRE_EQ(logger_1->get_log_level(), LogLevel::Info);
  REQUIRE_EQ(logger_1->get_logger_name(), "logger_1");
  REQUIRE_EQ(logger_1->get_pattern_formatter_options().add_metadata_to_multi_line_logs, false);
  REQUIRE_EQ(logger_1->get_pattern_formatter_options().format_pattern,
             "%(time) [%(thread_id)] %(short_source_location:<28) "
             "LOG_%(log_level:<9) %(logger:<12) %(message)");
  REQUIRE_EQ(logger_1->get_pattern_formatter_options().timestamp_pattern, "%H:%M:%S.%Qns");
  REQUIRE_EQ(logger_1->get_pattern_formatter_options().timestamp_timezone, quill::Timezone::GmtTime);
  REQUIRE_EQ(logger_1->get_clock_source_type(), ClockSourceType::Tsc);
  REQUIRE_EQ(logger_1->get_user_clock_source(), nullptr);
  REQUIRE_EQ(logger_1->get_sinks().size(), 1);
  REQUIRE_EQ(logger_1->get_sinks().front().get(), sink.get());

#if !defined(QUILL_NO_EXCEPTIONS)
  // throw if backtrace log level is used
  REQUIRE_THROWS_AS(logger_1->set_log_level(LogLevel::Backtrace), quill::QuillError);
#endif
}

/***/
TEST_CASE("logger_should_log")
{
  std::shared_ptr<ConsoleSink> sink = std::make_unique<ConsoleSink>();

  LoggerManager& lm = LoggerManager::instance();

  std::vector<std::shared_ptr<Sink>> sinks;
  sinks.push_back(std::move(sink));

  Logger* logger_1 = static_cast<Logger*>(lm.create_or_get_logger<Logger>(
    "logger_1", std::move(sinks),
    PatternFormatterOptions{"%(time) [%(thread_id)] %(short_source_location:<28) "
                            "LOG_%(log_level:<9) %(logger:<12) %(message)",
                            "%H:%M:%S.%Qns", quill::Timezone::GmtTime, false},
    ClockSourceType::Tsc, nullptr));

  REQUIRE_UNARY_FALSE(logger_1->should_log_statement<LogLevel::Debug>());
  REQUIRE(logger_1->should_log_statement<LogLevel::Info>());
  REQUIRE(logger_1->should_log_statement<LogLevel::Error>());

  // change log level
  logger_1->set_log_level(LogLevel::TraceL3);
  REQUIRE(logger_1->should_log_statement<LogLevel::TraceL3>());
  REQUIRE(logger_1->should_log_statement<LogLevel::Critical>());
  REQUIRE(logger_1->should_log_statement(LogLevel::Critical));

  // A statement with LogLevel::None is never logged
  REQUIRE_UNARY_FALSE(logger_1->should_log_statement<LogLevel::None>());
  REQUIRE_UNARY_FALSE(logger_1->should_log_statement(LogLevel::None));

  // change log level
  logger_1->set_log_level(LogLevel::None);
  REQUIRE_UNARY_FALSE(logger_1->should_log_statement<LogLevel::TraceL3>());
  REQUIRE_UNARY_FALSE(logger_1->should_log_statement<LogLevel::Critical>());
  REQUIRE_UNARY_FALSE(logger_1->should_log_statement<LogLevel::None>());
  REQUIRE_UNARY_FALSE(logger_1->should_log_statement(LogLevel::None));
}

TEST_SUITE_END();
