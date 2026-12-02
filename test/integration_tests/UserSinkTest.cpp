#include "doctest/doctest.h"

#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/sinks/Sink.h"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <string>
#include <thread>

using namespace quill;

struct UserSink final : public quill::Sink
{
  UserSink() = default;

  /***/
  void write_log(LogRecord const& /* record */) override { log_statement_cnt.fetch_add(1); }

  /***/
  void flush_sink(SinkFlushReason) noexcept override { flush_sink_cnt.fetch_add(1); }

  /***/
  void run_periodic_tasks() noexcept override { periodic_tasks_cnt.fetch_add(1); }

  std::atomic<uint64_t> log_statement_cnt{0};
  std::atomic<uint64_t> flush_sink_cnt{0};
  std::atomic<uint64_t> periodic_tasks_cnt{0};
};

/***/
TEST_CASE("user_sink")
{
  static constexpr size_t number_of_messages = 10;
  static std::string const logger_name_a = "logger_a";
  static std::string const logger_name_b = "logger_b";
  static std::string const logger_name_c = "logger_c";

  auto user_sink_a = Frontend::create_or_get_sink<UserSink>("sink_a");
  Logger* logger_a = Frontend::create_or_get_logger(logger_name_a, user_sink_a);

  auto user_sink_b = Frontend::create_or_get_sink<UserSink>("sink_b");
  Logger* logger_b = Frontend::create_or_get_logger(logger_name_b, user_sink_b);

  // logger c is using user_sink_b
  auto user_sink_b_ref = Frontend::get_sink("sink_b");
  Logger* logger_c = Frontend::create_or_get_logger(logger_name_c, user_sink_b_ref);

  // Register both sinks before the first backend poll so they start receiving callbacks together.
  Backend::start();

  for (size_t i = 0; i < number_of_messages; ++i)
  {
    LOG_INFO(logger_a, "Lorem ipsum dolor sit amet, consectetur adipiscing elit {}", i);
  }

  for (size_t i = 0; i < number_of_messages; ++i)
  {
    LOG_ERROR(logger_b, "Nulla tempus, libero at dignissim viverra, lectus libero finibus ante {}", i);
  }

  for (size_t i = 0; i < number_of_messages; ++i)
  {
    LOG_ERROR(logger_c, "Nulla tempus, libero at dignissim viverra, lectus libero finibus ante {}", i);
  }

  UserSink const& sink_a = static_cast<UserSink const&>(*user_sink_a);
  UserSink const& sink_b = static_cast<UserSink const&>(*user_sink_b);

  constexpr uint64_t min_flushes{20};
  while (sink_b.flush_sink_cnt.load() < min_flushes)
  {
    std::this_thread::sleep_for(std::chrono::milliseconds{100});
  }

  // Wait until the backend thread stops for test stability
  Backend::stop();

  // user_sink_b will have twice the messages since logger_c is also logging there
  REQUIRE_EQ(sink_a.log_statement_cnt.load(), number_of_messages);
  REQUIRE_EQ(sink_b.log_statement_cnt.load(), number_of_messages * 2);

  REQUIRE_GE(sink_b.periodic_tasks_cnt.load(), min_flushes);
  REQUIRE_EQ(sink_a.flush_sink_cnt.load(), sink_b.flush_sink_cnt.load());
  REQUIRE_EQ(sink_a.periodic_tasks_cnt.load(), sink_b.periodic_tasks_cnt.load());
}
