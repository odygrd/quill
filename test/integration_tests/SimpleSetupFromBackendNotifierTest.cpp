#include "doctest/doctest.h"

#include "misc/TestUtilities.h"
#include "quill/Backend.h"
#include "quill/LogMacros.h"
#include "quill/SimpleSetup.h"

#include <atomic>
#include <cstdint>
#include <limits>
#include <string>
#include <vector>

using namespace quill;

/**
 * An error_notifier that logs through simple_logger() while the backend starts must not start the
 * backend again from the backend thread, where Backend::start() would wait for itself.
 */
TEST_CASE("simple_setup_from_backend_notifier")
{
  static constexpr char const* filename = "simple_setup_from_backend_notifier.log";

  BackendOptions backend_options;
  backend_options.check_printable_char = [](char byte)
  {
    if (byte == '!')
    {
      LOG_INFO(simple_logger_with_signal_handler(filename), "Early startup callback");
    }
    return (byte >= ' ') && (byte <= '~');
  };

#if !defined(QUILL_NO_EXCEPTIONS) && (defined(__linux__) || defined(_WIN32))
  // An invalid CPU id raises a startup warning on Linux and Windows.
  std::atomic<bool> notifier_returned{false};
  backend_options.cpu_affinity = {static_cast<uint16_t>(std::numeric_limits<uint16_t>::max() - 1)};
  backend_options.error_notifier = [&notifier_returned](std::string const& error_message)
  {
    Logger* logger = simple_logger(filename);
    LOG_WARNING(logger, "Notifier: {}", error_message);
    notifier_returned.store(true);
  };

#endif

  Backend::start(backend_options);
#if !defined(QUILL_NO_EXCEPTIONS) && (defined(__linux__) || defined(_WIN32))
  REQUIRE(notifier_returned.load());
#endif

  Logger* logger = simple_logger(filename);
  LOG_INFO(logger, "After start");
  logger->flush_log();

  Backend::stop();

  std::vector<std::string> const file_contents = quill::testing::file_contents(filename);
#if !defined(QUILL_NO_EXCEPTIONS) && (defined(__linux__) || defined(_WIN32))
  REQUIRE(quill::testing::file_contains(file_contents, std::string{"Notifier: "}));
#endif
  REQUIRE(quill::testing::file_contains(file_contents, std::string{"Early startup callback"}));
  REQUIRE(quill::testing::file_contains(file_contents, std::string{"After start"}));

  testing::remove_file(filename);
}
