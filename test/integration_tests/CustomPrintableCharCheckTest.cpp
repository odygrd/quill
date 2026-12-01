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
TEST_CASE("custom_printable_char_check")
{
  static constexpr char const* filename = "custom_printable_char_check.log";
  static std::string const logger_name = "printable";

  // A check that also rejects a printable ASCII character
  BackendOptions backend_options;
  backend_options.check_printable_char = [](char c)
  { return (((c >= ' ') && (c <= '~')) || (c == '\n')) && (c != 'x'); };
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

  // A message with a string or a character argument is checked, its format string too
  LOG_INFO(logger, "max [{}]", std::string_view{"ok"});
  LOG_INFO(logger, "value [{}]", std::string_view{"box"});
  LOG_INFO(logger, "char [{}]", 'x');

  // A message without one is not
  LOG_INFO(logger, "index [{}]", 1);

  logger->flush_log();
  Frontend::remove_logger(logger);
  Backend::stop();

  std::vector<std::string> const file_contents = quill::testing::file_contents(filename);
  REQUIRE_EQ(file_contents.size(), 4);

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "    ma\\x78 [ok]"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "    value [bo\\x78]"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "    char [\\x78]"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "    index [1]"}));

  testing::remove_file(filename);
}
