#include "doctest/doctest.h"

#include "misc/TestUtilities.h"
#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/SimpleSetup.h"
#include "quill/sinks/FileSink.h"

#include <cstdio>
#include <string>
#include <thread>
#include <vector>

using namespace quill;

/***/
TEST_CASE("mdc_logging")
{
  static constexpr char const* filename = "mdc_logging.log";
  static std::string const logger_name_a = "logger_a";
  static std::string const logger_name_b = "logger_b";

  BackendOptions backend_options;
  backend_options.mdc_format = {" <", " = ", " | ", ">"};

  Backend::start(backend_options);

  auto file_sink = Frontend::create_or_get_sink<FileSink>(
    filename,
    []()
    {
      FileSinkConfig cfg;
      cfg.set_open_mode('w');
      return cfg;
    }(),
    FileEventNotifier{});

  Logger* logger_a = Frontend::create_or_get_logger(
    logger_name_a, std::move(file_sink), PatternFormatterOptions{"[%(logger)] %(message)%(mdc)"});
  Logger* logger_b = Frontend::create_or_get_logger(logger_name_b, logger_a);
  Logger* simple = simple_logger(filename);

  logger_a->set_mdc("request_id", 10, "user", "alice");
  LOG_INFO(logger_a, "main before replace");
  LOG_INFO(logger_b, "main shared");

  logger_a->set_mdc("request_id", 11);
  LOG_INFO(logger_a, "main replaced");

  logger_b->erase_mdc("missing", "user");
  LOG_INFO(logger_b, "main erased");

  {
    auto request = logger_a->scoped_mdc("request_id", 12, "user", "bob");
    {
      auto nested = logger_b->scoped_mdc("request_id", 13);
      LOG_INFO(logger_a, "nested");
      logger_a->clear_mdc();
      LOG_INFO(logger_b, "cleared inside");
    }
    LOG_INFO(logger_b, "outer");
    LOG_INFO(simple, "simple scoped");
    logger_b->erase_mdc("user", "request_id");
  }
  LOG_INFO(logger_a, "restored");

  std::thread worker{[logger_a, logger_b]()
                     {
                       LOG_INFO(logger_a, "worker before mdc");

                       logger_b->set_mdc("worker_id", 7);
                       LOG_INFO(logger_a, "worker set");

                       // Erasing the last field leaves the thread without MDC, where the next
                       // erase finds nothing
                       logger_a->erase_mdc("worker_id");
                       LOG_INFO(logger_b, "worker erased");
                       logger_b->erase_mdc("worker_id");

                       logger_a->set_mdc("worker_id", 8);
                       logger_a->clear_mdc();
                       LOG_INFO(logger_b, "worker cleared");
                     }};

  worker.join();

  LOG_INFO(logger_a, "main still there");

  Backend::stop();
  backend_options.mdc_format = {};
  Backend::start(backend_options);
  LOG_INFO(logger_a, "main after restart");
  logger_a->set_mdc("user", "bob");
  LOG_INFO(logger_b, "main updated after restart");

  // The values are checked for non-printable characters like the arguments of a message
  logger_a->set_mdc("user", "\x1B[31mbob");
  LOG_INFO(logger_b, "main non-printable");

  logger_a->clear_mdc();
  LOG_INFO(logger_b, "main cleared");

  logger_a->flush_log();
  Frontend::remove_logger(logger_a);
  Frontend::remove_logger(logger_b);
  Frontend::remove_logger(simple);
  Backend::stop();

  std::vector<std::string> const file_contents = quill::testing::file_contents(filename);
  REQUIRE_EQ(file_contents.size(), 18);
  REQUIRE_EQ(file_contents[4], "[logger_a] nested <request_id = 13 | user = bob>");
  REQUIRE_EQ(file_contents[5], "[logger_b] cleared inside");
  REQUIRE_EQ(file_contents[6], "[logger_b] outer <request_id = 12 | user = bob>");
  REQUIRE_NE(file_contents[7].find("simple scoped <request_id = 12 | user = bob>"), std::string::npos);
  REQUIRE_EQ(file_contents[8], "[logger_a] restored <request_id = 11>");

  REQUIRE(quill::testing::file_contains(
    file_contents, "[logger_a] main before replace <request_id = 10 | user = alice>"));
  REQUIRE(quill::testing::file_contains(file_contents,
                                        "[logger_b] main shared <request_id = 10 | user = alice>"));
  REQUIRE(quill::testing::file_contains(
    file_contents, "[logger_a] main replaced <request_id = 11 | user = alice>"));
  REQUIRE(quill::testing::file_contains(file_contents, "[logger_b] main erased <request_id = 11>"));
  REQUIRE(quill::testing::file_contains(file_contents, "[logger_a] worker before mdc"));
  REQUIRE(quill::testing::file_contains(file_contents, "[logger_a] worker set <worker_id = 7>"));
  REQUIRE(quill::testing::file_contains(file_contents, "[logger_b] worker erased"));
  REQUIRE_FALSE(quill::testing::file_contains(file_contents, "worker erased <"));
  REQUIRE(quill::testing::file_contains(file_contents, "[logger_b] worker cleared"));
  REQUIRE_FALSE(quill::testing::file_contains(file_contents, "worker cleared <"));
  REQUIRE(
    quill::testing::file_contains(file_contents, "[logger_a] main still there <request_id = 11>"));
  REQUIRE(
    quill::testing::file_contains(file_contents, "[logger_a] main after restart [request_id: 11]"));
  REQUIRE(quill::testing::file_contains(
    file_contents, "[logger_b] main updated after restart [request_id: 11, user: bob]"));
  REQUIRE(quill::testing::file_contains(
    file_contents, "[logger_b] main non-printable [request_id: 11, user: \\x1B[31mbob]"));
  REQUIRE(quill::testing::file_contains(file_contents, "[logger_b] main cleared"));

  testing::remove_file(filename);
}
