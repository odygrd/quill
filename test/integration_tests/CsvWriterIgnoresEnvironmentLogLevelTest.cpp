#include "doctest/doctest.h"

#include "misc/TestUtilities.h"
#include "quill/Backend.h"
#include "quill/CsvWriter.h"
#include "quill/core/FrontendOptions.h"

#include <cstdlib>
#include <string>
#include <vector>

using namespace quill;

struct RequestCsvSchema
{
  static constexpr char const* header = "request_id,stage";
  static constexpr char const* format = "{},{}";
};

/***/
TEST_CASE("csv_writer_ignores_environment_log_level")
{
  static constexpr char const* filename = "csv_writer_ignores_environment_log_level.csv";

  // The writer appends by default, so the file of a run that did not finish is removed first
  testing::remove_file(filename);

  // This test has its own executable, so the variable is set before the first logger is created
#if defined(_WIN32)
  _putenv_s("QUILL_LOG_LEVEL", "none");
#else
  setenv("QUILL_LOG_LEVEL", "none", 1);
#endif

  Backend::start();

  {
    // A CsvWriter starts enabled, whatever level QUILL_LOG_LEVEL sets for new loggers
    CsvWriter<RequestCsvSchema, FrontendOptions> csv_writer{filename};
    csv_writer.append_row(1001, "parse");
    csv_writer.close();
  }

  Backend::stop();

  std::vector<std::string> const file_contents = testing::file_contents(filename);
  REQUIRE_EQ(file_contents.size(), 2);
  REQUIRE_EQ(file_contents[0], std::string{"request_id,stage"});
  REQUIRE_EQ(file_contents[1], std::string{"1001,parse"});

  testing::remove_file(filename);
}
