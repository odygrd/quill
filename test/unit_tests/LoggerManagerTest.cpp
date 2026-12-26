#include "doctest/doctest.h"

#include "quill/Logger.h"
#include "quill/core/LoggerManager.h"
#include "quill/sinks/ConsoleSink.h"

#include <new>

TEST_SUITE_BEGIN("LoggerManager");

using namespace quill;
using namespace quill::detail;

/***/
TEST_CASE("create_get_remove_logger")
{
  std::shared_ptr<ConsoleSink> sink = std::make_unique<ConsoleSink>();

  LoggerManager& lm = LoggerManager::instance();

  std::vector<std::shared_ptr<Sink>> sinks;
  sinks.push_back(sink);

  LoggerBase* logger_1 = lm.create_or_get_logger<Logger>(
    "logger_1", std::move(sinks),
    PatternFormatterOptions{"%(time) [%(thread_id)] %(short_source_location:<28) "
                            "LOG_%(log_level:<9) %(logger:<12) %(message)",
                            "%H:%M:%S.%Qns", quill::Timezone::GmtTime, false},
    ClockSourceType::Tsc, nullptr);

  LoggerBase* logger_2 = lm.create_or_get_logger<Logger>(
    "logger_2", std::initializer_list<std::shared_ptr<Sink>>{sink},
    PatternFormatterOptions{"[%(thread_id)] %(short_source_location:<28) "
                            "LOG_%(log_level:<9) %(logger:<12) %(message)",
                            "%H:%M:%S.%Qns", quill::Timezone::GmtTime, false},
    ClockSourceType::Tsc, nullptr);

  REQUIRE_EQ(logger_1->get_logger_name(), "logger_1");
  REQUIRE_EQ(logger_2->get_logger_name(), "logger_2");

  REQUIRE_EQ(lm.get_logger("logger_1")->get_logger_name(), "logger_1");
  REQUIRE_EQ(lm.get_logger("logger_2")->get_logger_name(), "logger_2");
  REQUIRE_EQ(lm.get_logger("logger_3"), nullptr);

  REQUIRE_EQ(lm.get_all_loggers().size(), 2);
  REQUIRE_EQ(lm.get_all_loggers()[0]->get_logger_name(), "logger_1");
  REQUIRE_EQ(lm.get_all_loggers()[1]->get_logger_name(), "logger_2");

  // try_remove_logger_1_queue_has_pending_messages
  {
    lm.remove_logger(logger_1);

    // Logger is only marked invalid at this stage
    REQUIRE_EQ(lm.get_all_loggers().size(), 1);
    REQUIRE_EQ(lm.get_all_loggers()[0]->get_logger_name(), "logger_2");

    // count will include also the invalidated loggers
    REQUIRE_EQ(lm.get_number_of_loggers(), 2);

    // Logger is not removed yet because we have pending records
    std::vector<std::string> removed_loggers;
    lm.cleanup_invalidated_loggers([](LoggerBase const*) { return false; }, removed_loggers);

    REQUIRE_EQ(removed_loggers.size(), 0);
    REQUIRE_EQ(lm.get_number_of_loggers(), 2);
  }

  // try_remove_logger_1_queue_is_empty
  {
    lm.remove_logger(logger_1);

    // Logger is only marked invalid at this stage
    REQUIRE_EQ(lm.get_all_loggers().size(), 1);
    REQUIRE_EQ(lm.get_all_loggers()[0]->get_logger_name(), "logger_2");

    // count will include also the invalidated loggers
    REQUIRE_EQ(lm.get_number_of_loggers(), 2);

    // Logger is removed since we pass true meaning the queue is empty
    std::vector<std::string> removed_loggers;
    lm.cleanup_invalidated_loggers([](LoggerBase const*) { return true; }, removed_loggers);

    REQUIRE_EQ(removed_loggers.size(), 1);
    REQUIRE_EQ(removed_loggers[0], "logger_1");

    REQUIRE_EQ(lm.get_all_loggers().size(), 1);
    REQUIRE_EQ(lm.get_all_loggers()[0]->get_logger_name(), "logger_2");

    // Number of loggers is also updated after removal
    REQUIRE_EQ(lm.get_number_of_loggers(), 1);
  }

  // try_remove_logger_2_queue_has_pending_messages
  {
    lm.remove_logger(logger_2);

    // Logger is only marked invalid at this stage
    REQUIRE_EQ(lm.get_all_loggers().size(), 0);

    // Logger is not removed yet because we have pending records
    std::vector<std::string> removed_loggers;
    lm.cleanup_invalidated_loggers([](LoggerBase const*) { return false; }, removed_loggers);

    REQUIRE_EQ(removed_loggers.size(), 0);

    REQUIRE_EQ(lm.get_all_loggers().size(), 0);
    REQUIRE_EQ(lm.get_number_of_loggers(), 1);
  }

  // try_remove_logger_2_queue_is_empty
  {
    lm.remove_logger(logger_2);

    // Logger is only marked invalid at this stage
    REQUIRE_EQ(lm.get_all_loggers().size(), 0);

    // Logger is removed since we pass true meaning the queue is empty
    std::vector<std::string> removed_loggers;
    lm.cleanup_invalidated_loggers([](LoggerBase const*) { return true; }, removed_loggers);

    REQUIRE_EQ(removed_loggers.size(), 1);
    REQUIRE_EQ(removed_loggers[0], "logger_2");

    REQUIRE_EQ(lm.get_all_loggers().size(), 0);
    REQUIRE_EQ(lm.get_number_of_loggers(), 0);
  }

  REQUIRE_EQ(lm.get_valid_logger(), nullptr);
}

/***/
TEST_CASE("get_valid_logger_with_exclusions")
{
  std::shared_ptr<ConsoleSink> sink = std::make_unique<ConsoleSink>();

  LoggerManager& lm = LoggerManager::instance();

  std::vector<std::shared_ptr<Sink>> sinks;
  sinks.push_back(sink);

  // Create various loggers with different naming patterns
  // Note: Loggers are stored in alphabetical order
  LoggerBase* logger_normal = lm.create_or_get_logger<Logger>(
    "logger_normal", std::move(sinks),
    PatternFormatterOptions{"%(time) [%(thread_id)] %(short_source_location:<28) "
                            "LOG_%(log_level:<9) %(logger:<12) %(message)",
                            "%H:%M:%S.%Qns", quill::Timezone::GmtTime, false},
    ClockSourceType::Tsc, nullptr);

  sinks.clear();
  sinks.push_back(sink);
  LoggerBase* logger_csv = lm.create_or_get_logger<Logger>(
    "logger__csv__output", std::move(sinks),
    PatternFormatterOptions{"%(time) [%(thread_id)] %(short_source_location:<28) "
                            "LOG_%(log_level:<9) %(logger:<12) %(message)",
                            "%H:%M:%S.%Qns", quill::Timezone::GmtTime, false},
    ClockSourceType::Tsc, nullptr);

  sinks.clear();
  sinks.push_back(sink);
  LoggerBase* logger_binary = lm.create_or_get_logger<Logger>(
    "logger__binary__data", std::move(sinks),
    PatternFormatterOptions{"%(time) [%(thread_id)] %(short_source_location:<28) "
                            "LOG_%(log_level:<9) %(logger:<12) %(message)",
                            "%H:%M:%S.%Qns", quill::Timezone::GmtTime, false},
    ClockSourceType::Tsc, nullptr);

  sinks.clear();
  sinks.push_back(sink);
  LoggerBase* logger_debug = lm.create_or_get_logger<Logger>(
    "logger__debug__trace", std::move(sinks),
    PatternFormatterOptions{"%(time) [%(thread_id)] %(short_source_location:<28) "
                            "LOG_%(log_level:<9) %(logger:<12) %(message)",
                            "%H:%M:%S.%Qns", quill::Timezone::GmtTime, false},
    ClockSourceType::Tsc, nullptr);

  REQUIRE_EQ(lm.get_all_loggers().size(), 4);

  // Alphabetically sorted order: logger__binary__data, logger__csv__output, logger__debug__trace, logger_normal

  {
    LoggerBase* valid_logger = lm.get_valid_logger();
    REQUIRE_NE(valid_logger, nullptr);
    REQUIRE_EQ(valid_logger->get_logger_name(), "logger__binary__data");
  }

  {
    LoggerBase* valid_logger = lm.get_valid_logger("__binary__");
    REQUIRE_NE(valid_logger, nullptr);
    REQUIRE_EQ(valid_logger->get_logger_name(), "logger__csv__output");
  }

  {
    LoggerBase* valid_logger = lm.get_valid_logger("__csv__");
    REQUIRE_NE(valid_logger, nullptr);
    REQUIRE_EQ(valid_logger->get_logger_name(), "logger__binary__data");
  }

  {
    std::vector<std::string> exclusions{"__csv__", "__binary__"};
    LoggerBase* valid_logger = lm.get_valid_logger(exclusions);
    REQUIRE_NE(valid_logger, nullptr);
    REQUIRE_EQ(valid_logger->get_logger_name(), "logger__debug__trace");
  }

  {
    std::vector<std::string> exclusions{"normal", "__debug__"};
    LoggerBase* valid_logger = lm.get_valid_logger(exclusions);
    REQUIRE_NE(valid_logger, nullptr);
    REQUIRE_EQ(valid_logger->get_logger_name(), "logger__binary__data");
  }

  {
    std::vector<std::string> exclusions{"__csv__", "__binary__", "__debug__"};
    LoggerBase* valid_logger = lm.get_valid_logger(exclusions);
    REQUIRE_NE(valid_logger, nullptr);
    REQUIRE_EQ(valid_logger->get_logger_name(), "logger_normal");
  }

  {
    std::vector<std::string> exclusions{"logger"};
    LoggerBase* valid_logger = lm.get_valid_logger(exclusions);
    REQUIRE_EQ(valid_logger, nullptr);
  }

  {
    std::vector<std::string> exclusions;
    LoggerBase* valid_logger = lm.get_valid_logger(exclusions);
    REQUIRE_NE(valid_logger, nullptr);
    REQUIRE_EQ(valid_logger->get_logger_name(), "logger__binary__data");
  }

  {
    lm.remove_logger(logger_binary);
    std::vector<std::string> removed_loggers;
    lm.cleanup_invalidated_loggers([](LoggerBase const*) { return true; }, removed_loggers);

    REQUIRE_EQ(removed_loggers.size(), 1);
    REQUIRE_EQ(removed_loggers[0], "logger__binary__data");
    REQUIRE_EQ(lm.get_all_loggers().size(), 3);

    LoggerBase* valid_logger = lm.get_valid_logger();
    REQUIRE_NE(valid_logger, nullptr);
    REQUIRE_EQ(valid_logger->get_logger_name(), "logger__csv__output");

    valid_logger = lm.get_valid_logger("__csv__");
    REQUIRE_NE(valid_logger, nullptr);
    REQUIRE_EQ(valid_logger->get_logger_name(), "logger__debug__trace");

    std::vector<std::string> exclusions{"__csv__", "__debug__"};
    valid_logger = lm.get_valid_logger(exclusions);
    REQUIRE_NE(valid_logger, nullptr);
    REQUIRE_EQ(valid_logger->get_logger_name(), "logger_normal");
  }

  {
    std::vector<std::string> exclusions{"", "__csv__", "__debug__"};
    LoggerBase* valid_logger = lm.get_valid_logger(exclusions);
    REQUIRE_NE(valid_logger, nullptr);
    REQUIRE_EQ(valid_logger->get_logger_name(), "logger_normal");
  }

  {
    LoggerBase* valid_logger = lm.get_valid_logger("__debug__");
    REQUIRE_NE(valid_logger, nullptr);
    REQUIRE_EQ(valid_logger->get_logger_name(), "logger__csv__output");
  }

  lm.remove_logger(logger_csv);
  lm.remove_logger(logger_normal);
  lm.remove_logger(logger_debug);

  std::vector<std::string> removed_loggers;
  lm.cleanup_invalidated_loggers([](LoggerBase const*) { return true; }, removed_loggers);

  REQUIRE_EQ(removed_loggers.size(), 3);
  REQUIRE_EQ(lm.get_all_loggers().size(), 0);
  REQUIRE_EQ(lm.get_number_of_loggers(), 0);
  REQUIRE_EQ(lm.get_valid_logger(), nullptr);

  std::vector<std::string> exclusions{"__csv__"};
  REQUIRE_EQ(lm.get_valid_logger(exclusions), nullptr);
}

/***/
TEST_CASE("get_valid_logger_skips_writer_loggers")
{
  std::shared_ptr<ConsoleSink> sink = std::make_unique<ConsoleSink>();

  LoggerManager& lm = LoggerManager::instance();

  // The names that a BinaryWriter and a CsvWriter give their loggers
  LoggerBase* binary_writer_logger =
    lm.create_or_get_logger<Logger>("__binary__records.bin_0", std::vector<std::shared_ptr<Sink>>{sink},
                                    PatternFormatterOptions{}, ClockSourceType::Tsc, nullptr);

  LoggerBase* csv_writer_logger =
    lm.create_or_get_logger<Logger>("__csv__rows.csv_1", std::vector<std::shared_ptr<Sink>>{sink},
                                    PatternFormatterOptions{}, ClockSourceType::Tsc, nullptr);

  // With writers only there is no logger for log statements
  REQUIRE_EQ(lm.get_all_loggers().size(), 2);
  REQUIRE_EQ(lm.get_valid_logger(), nullptr);
  REQUIRE_EQ(lm.get_valid_logger(std::vector<std::string>{}), nullptr);

  // A logger of the application is returned, although the loggers of the writers sort before it
  LoggerBase* text_logger = lm.create_or_get_logger<Logger>(
    "root", std::vector<std::shared_ptr<Sink>>{sink}, PatternFormatterOptions{}, ClockSourceType::Tsc, nullptr);

  REQUIRE_EQ(lm.get_all_loggers().size(), 3);
  REQUIRE_EQ(lm.get_all_loggers()[0], binary_writer_logger);
  REQUIRE_EQ(lm.get_all_loggers()[1], csv_writer_logger);
  REQUIRE_EQ(lm.get_valid_logger(), text_logger);
  REQUIRE_EQ(lm.get_valid_logger(std::vector<std::string>{}), text_logger);
  REQUIRE_EQ(lm.get_valid_logger("root"), nullptr);

  lm.remove_logger(binary_writer_logger);
  lm.remove_logger(csv_writer_logger);
  lm.remove_logger(text_logger);

  std::vector<std::string> removed_loggers;
  lm.cleanup_invalidated_loggers([](LoggerBase const*) { return true; }, removed_loggers);

  REQUIRE_EQ(removed_loggers.size(), 3);
  REQUIRE_EQ(lm.get_number_of_loggers(), 0);
}

void set_env(char const* name, char const* value)
{
#if defined(_WIN32)
  std::string env_entry = std::string(name) + "=" + value;
  _putenv(env_entry.c_str());
#else
  setenv(name, value, 1); // 1 to overwrite
#endif
}

/***/
TEST_CASE("parse_log_level_from_env")
{
  LoggerManager& lm = LoggerManager::instance();

  // no env
  REQUIRE_EQ(lm.create_or_get_logger<Logger>("lg1", std::vector<std::shared_ptr<Sink>>{},
                                             PatternFormatterOptions{}, ClockSourceType::Tsc, nullptr)
               ->get_log_level(),
             quill::LogLevel::Info);

  set_env("QUILL_LOG_LEVEL", "tracel3");
  lm.parse_log_level_from_env();
  REQUIRE_EQ(lm.create_or_get_logger<Logger>("lg2", std::vector<std::shared_ptr<Sink>>{},
                                             PatternFormatterOptions{}, ClockSourceType::Tsc, nullptr)
               ->get_log_level(),
             quill::LogLevel::TraceL3);

  set_env("QUILL_LOG_LEVEL", "debug");
  lm.parse_log_level_from_env();
  REQUIRE_EQ(lm.create_or_get_logger<Logger>("lg3", std::vector<std::shared_ptr<Sink>>{},
                                             PatternFormatterOptions{}, ClockSourceType::Tsc, nullptr)
               ->get_log_level(),
             quill::LogLevel::Debug);

  set_env("QUILL_LOG_LEVEL", "critical");
  lm.parse_log_level_from_env();
  REQUIRE_EQ(lm.create_or_get_logger<Logger>("lg4", std::vector<std::shared_ptr<Sink>>{},
                                             PatternFormatterOptions{}, ClockSourceType::Tsc, nullptr)
               ->get_log_level(),
             quill::LogLevel::Critical);

  set_env("QUILL_LOG_LEVEL", "warn");
  lm.parse_log_level_from_env();
  REQUIRE_EQ(lm.create_or_get_logger<Logger>("lg6", std::vector<std::shared_ptr<Sink>>{},
                                             PatternFormatterOptions{}, ClockSourceType::Tsc, nullptr)
               ->get_log_level(),
             quill::LogLevel::Warning);

#if !defined(QUILL_NO_EXCEPTIONS)
  // An invalid value must fail with an error message that names the environment variable
  set_env("QUILL_LOG_LEVEL", "invalid_level");
  bool exception_thrown{false};
  try
  {
    lm.parse_log_level_from_env();
  }
  catch (quill::QuillError const& e)
  {
    exception_thrown = true;
    REQUIRE_NE(std::string{e.what()}.find("QUILL_LOG_LEVEL"), std::string::npos);
  }
  REQUIRE(exception_thrown);

  std::string const oversized_level(128, 'x');
  set_env("QUILL_LOG_LEVEL", oversized_level.c_str());
  REQUIRE_THROWS_AS(lm.parse_log_level_from_env(), quill::QuillError);

  // "backtrace" parses as a LogLevel but is internal-only; it must be rejected here with the
  // environment variable named in the error, instead of set_log_level() throwing later after
  // the logger has already been registered
  set_env("QUILL_LOG_LEVEL", "backtrace");
  exception_thrown = false;
  try
  {
    lm.parse_log_level_from_env();
  }
  catch (quill::QuillError const& e)
  {
    exception_thrown = true;
    REQUIRE_NE(std::string{e.what()}.find("QUILL_LOG_LEVEL"), std::string::npos);
  }
  REQUIRE(exception_thrown);
#endif

  set_env("QUILL_LOG_LEVEL", "none");
  lm.parse_log_level_from_env();
  REQUIRE_EQ(lm.create_or_get_logger<Logger>("lg5", std::vector<std::shared_ptr<Sink>>{},
                                             PatternFormatterOptions{}, ClockSourceType::Tsc, nullptr)
               ->get_log_level(),
             quill::LogLevel::None);
}

/***/
TEST_CASE("parse_log_levels_of_single_loggers_from_env")
{
  LoggerManager& lm = LoggerManager::instance();

  auto const log_level_of_new_logger = [&lm](std::string const& logger_name)
  {
    return lm
      .create_or_get_logger<Logger>(logger_name, std::vector<std::shared_ptr<Sink>>{},
                                    PatternFormatterOptions{}, ClockSourceType::Tsc, nullptr)
      ->get_log_level();
  };

  // The level of the other loggers can come at any place
  set_env("QUILL_LOG_LEVEL", "env_net=debug,warning, env_db=trace");
  lm.parse_log_level_from_env();
  REQUIRE_EQ(log_level_of_new_logger("env_net"), quill::LogLevel::Debug);
  REQUIRE_EQ(log_level_of_new_logger("env_db"), quill::LogLevel::TraceL3);
  REQUIRE_EQ(log_level_of_new_logger("env_net_http"), quill::LogLevel::Warning);

  // Without one they keep the default
  set_env("QUILL_LOG_LEVEL", "env_cache=off");
  lm.parse_log_level_from_env();
  REQUIRE_EQ(log_level_of_new_logger("env_cache"), quill::LogLevel::None);
  REQUIRE_EQ(log_level_of_new_logger("env_other"), quill::LogLevel::Info);

#if !defined(QUILL_NO_EXCEPTIONS)
  set_env("QUILL_LOG_LEVEL", "info,env_net=loud");
  REQUIRE_THROWS_AS(lm.parse_log_level_from_env(), quill::QuillError);

  set_env("QUILL_LOG_LEVEL", "info,env_net=backtrace");
  REQUIRE_THROWS_AS(lm.parse_log_level_from_env(), quill::QuillError);
#endif

  set_env("QUILL_LOG_LEVEL", "info");
  lm.parse_log_level_from_env();
}

/***/
TEST_CASE("recreating_pending_removal_logger_throws")
{
  std::shared_ptr<ConsoleSink> sink = std::make_unique<ConsoleSink>();

  LoggerManager& lm = LoggerManager::instance();

  std::vector<std::shared_ptr<Sink>> sinks;
  sinks.push_back(sink);

  LoggerBase* logger = lm.create_or_get_logger<Logger>(
    "logger_pending_removal", std::move(sinks),
    PatternFormatterOptions{"%(time) [%(thread_id)] %(short_source_location:<28) "
                            "LOG_%(log_level:<9) %(logger:<12) %(message)",
                            "%H:%M:%S.%Qns", quill::Timezone::GmtTime, false},
    ClockSourceType::Tsc, nullptr);

  lm.remove_logger(logger);

  std::vector<std::shared_ptr<Sink>> recreated_sinks;
  recreated_sinks.push_back(sink);

#if !defined(QUILL_NO_EXCEPTIONS)
  REQUIRE_THROWS_AS(lm.create_or_get_logger<Logger>(
                      "logger_pending_removal", std::move(recreated_sinks),
                      PatternFormatterOptions{"%(message)", "%H:%M:%S.%Qns", quill::Timezone::GmtTime, false},
                      ClockSourceType::Tsc, nullptr),
                    QuillError);

  std::vector<std::shared_ptr<Sink>> created_sinks;
  created_sinks.push_back(sink);

  REQUIRE_THROWS_AS(lm.create_logger<Logger>("logger_pending_removal", std::move(created_sinks),
                                             PatternFormatterOptions{"%(message)", "%H:%M:%S.%Qns",
                                                                     quill::Timezone::GmtTime, false},
                                             ClockSourceType::Tsc, nullptr),
                    QuillError);
#else
  (void)recreated_sinks;
#endif

  std::vector<std::string> removed_loggers;
  lm.cleanup_invalidated_loggers([](LoggerBase const*) { return true; }, removed_loggers);

  std::vector<std::shared_ptr<Sink>> sinks_after_cleanup;
  sinks_after_cleanup.push_back(sink);

  LoggerBase* recreated_logger = lm.create_or_get_logger<Logger>(
    "logger_pending_removal", std::move(sinks_after_cleanup),
    PatternFormatterOptions{"%(message)", "%H:%M:%S.%Qns", quill::Timezone::GmtTime, false},
    ClockSourceType::Tsc, nullptr);

  REQUIRE_NE(recreated_logger, nullptr);
  REQUIRE_EQ(recreated_logger->get_logger_name(), "logger_pending_removal");

  lm.remove_logger(recreated_logger);
  removed_loggers.clear();
  lm.cleanup_invalidated_loggers([](LoggerBase const*) { return true; }, removed_loggers);
}

/***/
TEST_CASE("creating_logger_with_null_sink_throws")
{
  LoggerManager& lm = LoggerManager::instance();

  std::vector<std::shared_ptr<Sink>> sinks;
  sinks.emplace_back();

#if !defined(QUILL_NO_EXCEPTIONS)
  REQUIRE_THROWS_AS(lm.create_or_get_logger<Logger>(
                      "logger_with_null_sink", std::move(sinks),
                      PatternFormatterOptions{"%(message)", "%H:%M:%S.%Qns", quill::Timezone::GmtTime, false},
                      ClockSourceType::Tsc, nullptr),
                    QuillError);
#else
  (void)lm;
  (void)sinks;
#endif
}

/***/
TEST_CASE("create_logger_succeeds_and_rejects_duplicate")
{
  std::shared_ptr<ConsoleSink> sink = std::make_unique<ConsoleSink>();
  LoggerManager& lm = LoggerManager::instance();

  std::vector<std::shared_ptr<Sink>> sinks;
  sinks.push_back(sink);

  LoggerBase* logger = lm.create_logger<Logger>(
    "create_logger_test", std::move(sinks),
    PatternFormatterOptions{"%(message)", "%H:%M:%S.%Qns", quill::Timezone::GmtTime, false},
    ClockSourceType::Tsc, nullptr);

  REQUIRE_NE(logger, nullptr);
  REQUIRE_EQ(logger->get_logger_name(), "create_logger_test");

  // Attempting to create again with the same name should throw
  std::vector<std::shared_ptr<Sink>> sinks2;
  sinks2.push_back(sink);

#if !defined(QUILL_NO_EXCEPTIONS)
  REQUIRE_THROWS_AS(lm.create_logger<Logger>("create_logger_test", std::move(sinks2),
                                             PatternFormatterOptions{"%(message)", "%H:%M:%S.%Qns",
                                                                     quill::Timezone::GmtTime, false},
                                             ClockSourceType::Tsc, nullptr),
                    QuillError);
#else
  (void)sinks2;
#endif

  // create_or_get_logger should still return the existing one without throwing
  std::vector<std::shared_ptr<Sink>> sinks3;
  sinks3.push_back(sink);

  LoggerBase* same_logger = lm.create_or_get_logger<Logger>(
    "create_logger_test", std::move(sinks3),
    PatternFormatterOptions{"%(message)", "%H:%M:%S.%Qns", quill::Timezone::GmtTime, false},
    ClockSourceType::Tsc, nullptr);

  REQUIRE_EQ(logger, same_logger);

  lm.remove_logger(logger);
  std::vector<std::string> removed_loggers;
  lm.cleanup_invalidated_loggers([](LoggerBase const*) { return true; }, removed_loggers);
}

/***/
struct BoundedDroppingFrontendOptions : quill::FrontendOptions
{
  static constexpr quill::QueueType queue_type = quill::QueueType::BoundedDropping;
};

/***/
struct LargerQueueFrontendOptions : quill::FrontendOptions
{
  static constexpr size_t initial_queue_capacity = 2u * quill::FrontendOptions::initial_queue_capacity;
};

/***/
TEST_CASE("create_logger_accepts_different_frontend_options")
{
  std::shared_ptr<ConsoleSink> sink = std::make_unique<ConsoleSink>();
  LoggerManager& lm = LoggerManager::instance();

  // Each thread checks the FrontendOptions of the loggers it uses, not the LoggerManager
  LoggerBase* default_logger =
    lm.create_logger<Logger>("frontend_options_default_logger", std::vector<std::shared_ptr<Sink>>{sink},
                             PatternFormatterOptions{}, ClockSourceType::Tsc, nullptr);
  LoggerBase* bounded_logger = lm.create_logger<LoggerImpl<BoundedDroppingFrontendOptions>>(
    "frontend_options_bounded_logger", std::vector<std::shared_ptr<Sink>>{sink},
    PatternFormatterOptions{}, ClockSourceType::Tsc, nullptr);
  LoggerBase* larger_queue_logger = lm.create_or_get_logger<LoggerImpl<LargerQueueFrontendOptions>>(
    "frontend_options_larger_queue_logger", std::vector<std::shared_ptr<Sink>>{sink},
    PatternFormatterOptions{}, ClockSourceType::Tsc, nullptr);

  REQUIRE_EQ(lm.get_logger("frontend_options_default_logger"), default_logger);
  REQUIRE_EQ(lm.get_logger("frontend_options_bounded_logger"), bounded_logger);
  REQUIRE_EQ(lm.get_logger("frontend_options_larger_queue_logger"), larger_queue_logger);

  lm.remove_logger(default_logger);
  lm.remove_logger(bounded_logger);
  lm.remove_logger(larger_queue_logger);
  std::vector<std::string> removed_loggers;
  lm.cleanup_invalidated_loggers([](LoggerBase const*) { return true; }, removed_loggers);
}

/***/
TEST_CASE("cleanup_removes_no_logger_when_it_throws")
{
#if defined(QUILL_NO_EXCEPTIONS)
  return;
#else
  std::shared_ptr<ConsoleSink> sink = std::make_unique<ConsoleSink>();
  LoggerManager& lm = LoggerManager::instance();
  size_t const number_of_loggers = lm.get_number_of_loggers();

  LoggerBase* first_logger =
    lm.create_or_get_logger<Logger>("cleanup_throws_logger_1", std::vector<std::shared_ptr<Sink>>{sink},
                                    PatternFormatterOptions{}, ClockSourceType::Tsc, nullptr);
  LoggerBase* second_logger =
    lm.create_or_get_logger<Logger>("cleanup_throws_logger_2", std::vector<std::shared_ptr<Sink>>{sink},
                                    PatternFormatterOptions{}, ClockSourceType::Tsc, nullptr);

  lm.remove_logger(first_logger);
  lm.remove_logger(second_logger);

  // The cleanup fails at the second logger, as it does when the name of that logger cannot be
  // copied. The first logger must still be in the manager: a logger that leaves it and is not
  // returned to the backend is destroyed without its sinks being flushed
  size_t checked_loggers{0};
  auto const fail_at_second_logger = [&checked_loggers](LoggerBase const*)
  {
    ++checked_loggers;

    if (checked_loggers == 2)
    {
      throw std::bad_alloc{};
    }

    return true;
  };

  std::vector<std::string> removed_loggers;
  REQUIRE_THROWS_AS(lm.cleanup_invalidated_loggers(fail_at_second_logger, removed_loggers), std::bad_alloc);

  REQUIRE_EQ(checked_loggers, 2);
  REQUIRE(removed_loggers.empty());
  REQUIRE_EQ(lm.get_number_of_loggers(), number_of_loggers + 2);

  // A later call removes both
  lm.cleanup_invalidated_loggers([](LoggerBase const*) { return true; }, removed_loggers);

  REQUIRE_EQ(removed_loggers.size(), 2);
  REQUIRE_EQ(removed_loggers[0], "cleanup_throws_logger_1");
  REQUIRE_EQ(removed_loggers[1], "cleanup_throws_logger_2");
  REQUIRE_EQ(lm.get_number_of_loggers(), number_of_loggers);
#endif
}

TEST_SUITE_END();
