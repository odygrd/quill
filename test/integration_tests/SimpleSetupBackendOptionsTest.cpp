#include "doctest/doctest.h"

#include "misc/TestUtilities.h"
#include "quill/Backend.h"
#include "quill/LogMacros.h"
#include "quill/SimpleSetup.h"

#include <string>
#include <vector>

using namespace quill;

/***/
TEST_CASE("simple_setup_backend_options")
{
  static constexpr char const* filename = "simple_setup_backend_options.log";
  static constexpr char const* signal_handler_filename =
    "simple_setup_backend_options_signal_handler.log";

  BackendOptions backend_options;
  backend_options.synchronous = true;

  Logger* logger = simple_logger(filename, backend_options);
  REQUIRE(Backend::is_running());
  REQUIRE_EQ(Backend::get_thread_id(), 0u);

  // Without a backend thread the record is in the file when the call returns
  LOG_INFO(logger, "Synchronous {}", 1);
  std::vector<std::string> file_contents = quill::testing::file_contents(filename);
  REQUIRE(quill::testing::file_contains(file_contents, std::string{"Synchronous 1"}));

  // The backend already runs, so the options of this call are ignored
  REQUIRE_EQ(simple_logger(filename, BackendOptions{}), logger);
  REQUIRE_EQ(Backend::get_thread_id(), 0u);

  Backend::stop();

  logger = simple_logger_with_signal_handler(signal_handler_filename, SignalHandlerOptions{}, backend_options);
  REQUIRE_EQ(Backend::get_thread_id(), 0u);

  LOG_INFO(logger, "Synchronous {}", 2);
  file_contents = quill::testing::file_contents(signal_handler_filename);
  REQUIRE(quill::testing::file_contains(file_contents, std::string{"Synchronous 2"}));

  Backend::stop();

  // Without options the call starts a backend thread
  simple_logger(filename);
  REQUIRE_NE(Backend::get_thread_id(), 0u);

  Backend::stop();

  testing::remove_file(filename);
  testing::remove_file(signal_handler_filename);
}
