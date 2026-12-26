#include "doctest/doctest.h"

#include "misc/TestUtilities.h"
#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogFunctions.h"
#include "quill/LogMacros.h"
#include "quill/Logger.h"
#include "quill/sinks/FileSink.h"
#include "quill/sinks/JsonSink.h"
#include "quill/sinks/LogfmtSink.h"

#include <string>
#include <vector>

/***/
TEST_CASE("tags_json_logfmt_logging")
{
  static constexpr char const* json_filename = "tags_json_logfmt_logging.json";
  static constexpr char const* renamed_filename = "tags_json_logfmt_logging_renamed.json";
  static constexpr char const* no_tags_filename = "tags_json_logfmt_logging_no_tags.json";
  static constexpr char const* logfmt_filename = "tags_json_logfmt_logging.logfmt";

  quill::FileSinkConfig file;
  file.set_open_mode('w');

  quill::JsonSinkConfig config;
  config.set_timestamp_key("");
  config.set_file_name_key("");
  config.set_line_key("");
  config.set_thread_id_key("");
  config.set_logger_key("");
  config.set_log_level_key("");
  config.set_tags_key("labels");

  quill::JsonSinkConfig no_tags_config{config};
  no_tags_config.set_tags_key("");

  quill::Logger* logger = quill::Frontend::create_or_get_logger(
    "tags_json_logfmt_logging",
    {quill::Frontend::create_or_get_sink<quill::JsonFileSink>(json_filename, file),
     quill::Frontend::create_or_get_sink<quill::JsonFileSink>(renamed_filename, file, config),
     quill::Frontend::create_or_get_sink<quill::JsonFileSink>(no_tags_filename, file, no_tags_config),
     quill::Frontend::create_or_get_sink<quill::LogfmtFileSink>(logfmt_filename, file)},
    quill::PatternFormatterOptions{""});

  LOG_INFO_TAGS(logger, TAGS("net", "tls \"1.3\""), "Connected to {}", "db1");

  // The key of the tags is reserved, also when the statement has none
  quill::info(logger, quill::Tags{"net"}, "Tagged {tags}", "a");
  LOG_INFO(logger, "Untagged {tags}", "b");

  // Tags of another library, without the # of TAGS()
  QUILL_LOG_RUNTIME_METADATA_DEEP(logger, quill::LogLevel::Info, "server.cpp", 5, "run",
                                  "free text", "Forwarded");

  logger->set_mdc("tags", "c");
  LOG_INFO_TAGS(logger, TAGS("net"), "Done");
  logger->clear_mdc();

  quill::Backend::start();
  quill::Frontend::remove_logger_blocking(logger);
  quill::Backend::stop();

  std::vector<std::string> const json = quill::testing::file_contents(json_filename);
  std::vector<std::string> const renamed = quill::testing::file_contents(renamed_filename);
  std::vector<std::string> const no_tags = quill::testing::file_contents(no_tags_filename);
  std::vector<std::string> const logfmt = quill::testing::file_contents(logfmt_filename);
  quill::testing::remove_file(json_filename);
  quill::testing::remove_file(renamed_filename);
  quill::testing::remove_file(no_tags_filename);
  quill::testing::remove_file(logfmt_filename);

  std::vector<std::string> const expected_json{
    R"("message":"Connected to db1","tags":["net","tls \"1.3\""]})",
    R"("message":"Tagged {tags}","tags":["net"],"tags_1":"a"})",
    R"("message":"Untagged {tags}","tags_1":"b"})", R"("message":"Forwarded","tags":["free text"]})",
    R"("message":"Done","mdc":{"tags":"c"},"tags":["net"]})"};

  std::vector<std::string> const expected_renamed{
    R"({"message":"Connected to db1","labels":["net","tls \"1.3\""]})",
    R"({"message":"Tagged {tags}","labels":["net"],"tags":"a"})",
    R"({"message":"Untagged {tags}","tags":"b"})", R"({"message":"Forwarded","labels":["free text"]})",
    R"({"message":"Done","mdc":{"tags":"c"},"labels":["net"]})"};

  std::vector<std::string> const expected_no_tags{
    R"({"message":"Connected to db1"})", R"({"message":"Tagged {tags}","tags":"a"})",
    R"({"message":"Untagged {tags}","tags":"b"})", R"({"message":"Forwarded"})",
    R"({"message":"Done","mdc":{"tags":"c"}})"};

  std::vector<std::string> const expected_logfmt{
    R"( msg="Connected to db1" tags="net,tls \"1.3\"")", R"( msg="Tagged a" tags=net tags_1=a)",
    R"( msg="Untagged b" tags_1=b)", R"( msg=Forwarded tags="free text")", R"( msg=Done tags=net tags_1=c)"};

  REQUIRE_EQ(json.size(), expected_json.size());
  REQUIRE_EQ(logfmt.size(), expected_logfmt.size());

  for (size_t i = 0; i < expected_json.size(); ++i)
  {
    CAPTURE(json[i]);
    CAPTURE(logfmt[i]);
    REQUIRE_NE(json[i].find("," + expected_json[i]), std::string::npos);
    REQUIRE_NE(logfmt[i].find(expected_logfmt[i]), std::string::npos);
  }

  REQUIRE(renamed == expected_renamed);
  REQUIRE(no_tags == expected_no_tags);
}
