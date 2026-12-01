#include "doctest/doctest.h"

#include "misc/TestUtilities.h"
#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/sinks/FileSink.h"

#include <string>
#include <string_view>
#include <vector>

using namespace quill;

/***/
TEST_CASE("custom_printable_char_newline_check")
{
  static constexpr char const* filename = "custom_printable_char_newline_check.log";
  static std::string const logger_name = "nonewline";

  // A check that accepts printable ASCII but rejects a new line, so that a record stays on one line
  BackendOptions backend_options;
  backend_options.check_printable_char = [](char c) { return (c >= ' ') && (c <= '~'); };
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

  Logger* logger = Frontend::create_or_get_logger(logger_name, std::move(file_sink));

  // A new line in the format string or in a string argument is escaped
  LOG_INFO(logger, "first\nsecond [{}]", std::string_view{"ok"});
  LOG_INFO(logger, "value [{}]", std::string_view{"first\nsecond"});

  // A printable message is written as it is
  LOG_INFO(logger, "value [{}]", std::string_view{"ok"});

  logger->flush_log();
  Frontend::remove_logger(logger);
  Backend::stop();

  std::vector<std::string> const file_contents = quill::testing::file_contents(filename);
  REQUIRE_EQ(file_contents.size(), 3);

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "    first\\x0Asecond [ok]"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "    value [first\\x0Asecond]"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "    value [ok]"}));

  testing::remove_file(filename);
}
