#include "doctest/doctest.h"

#include "misc/TestUtilities.h"
#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/Logger.h"
#include "quill/sinks/FileSink.h"
#include "quill/sinks/JsonSink.h"

#include <string>

TEST_CASE("json_mdc_retains_the_fields_of_each_record")
{
  static constexpr char const* filename = "json_mdc_snapshots.json";
  quill::JsonSinkConfig config;
  config.set_timestamp_key("");
  config.set_file_name_key("");
  config.set_line_key("");
  config.set_thread_id_key("");
  config.set_log_level_key("");
  config.set_logger_key("");
  config.set_formatted_message_key("body");
  config.set_mdc_key("context");

  quill::FileSinkConfig file;
  file.set_open_mode('w');
  auto sink = quill::Frontend::create_or_get_sink<quill::JsonFileSink>(filename, file, config);
  auto* logger =
    quill::Frontend::create_logger("json_mdc_snapshots", sink, quill::PatternFormatterOptions{""});
  logger->init_backtrace(2);
  logger->set_mdc("user", "alice");
  {
    auto request = logger->scoped_mdc("user", "b\"ob", "id", 7);
    LOG_BACKTRACE(logger, "Order {context}", 42);
  }
  LOG_INFO(logger, "returned");
  logger->clear_mdc();
  logger->flush_backtrace();
  LOG_INFO(logger, "done");

  // Two invalid keys become the same key after UTF-8 repair.
  logger->set_mdc("\xFE", 1, "\xFF", 2);
  LOG_INFO(logger, "repaired");
  logger->clear_mdc();

  // Process the entire sequence after the scope ended. The text format is deliberately ambiguous.
  quill::BackendOptions options;
  options.mdc_format = {"", "", "", ""};
  quill::Backend::start(options);
  quill::Frontend::remove_logger_blocking(logger);
  quill::Backend::stop();
  sink.reset();

  auto const records = quill::testing::file_contents(filename);
  quill::testing::remove_file(filename);
  REQUIRE_EQ(records.size(), 4u);
  CHECK_EQ(records[0], R"({"message":"returned","body":"returned","context":{"user":"alice"}})");
  std::string const stored =
    R"({"message":"Order {context}","body":"Order 42","context":{"id":"7","user":"b\"ob"},"context_1":"42"})";
  CHECK_EQ(records[1], stored);
  CHECK_EQ(records[2], R"({"message":"done","body":"done"})");
  CHECK_EQ(records[3],
           "{\"message\":\"repaired\",\"body\":\"repaired\",\"context\":{"
           "\"\xEF\xBF\xBD\":\"1\",\"\xEF\xBF\xBD_1\":\"2\"}}");
}
