#include "doctest/doctest.h"

#include "misc/TestUtilities.h"
#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/backend/SignalHandlerFlush.h"
#include "quill/sinks/FileSink.h"

#include <array>
#include <string>
#include <vector>

#include <windows.h>

QUILL_EXPORT void singletons_dll_instances(void const** instances);
QUILL_EXPORT void singletons_dll_start_backend();
QUILL_EXPORT bool singletons_dll_console_handler_removed();
QUILL_EXPORT quill::Logger* singletons_dll_create_logger(char const* logger_name,
                                                         char const* filename, quill::Sink** sink);
QUILL_EXPORT void singletons_dll_log(quill::Logger* logger, char const* message);

using namespace quill;

namespace
{
/** The exception filter of the application, which stopping the backend restores */
LONG WINAPI dll_shared_singletons_application_filter(EXCEPTION_POINTERS* /* exception_p */)
{
  return EXCEPTION_CONTINUE_SEARCH;
}
} // namespace

/***/
TEST_CASE("dll_shared_singletons")
{
  // An executable built with QUILL_DLL_IMPORT must use the singletons of the DLL built with
  // QUILL_DLL_EXPORT instead of copies of its own
  std::array<void const*, 8> dll_instances{};
  singletons_dll_instances(dll_instances.data());

  CHECK_EQ(dll_instances[0], static_cast<void const*>(&detail::LoggerManager::instance()));
  CHECK_EQ(dll_instances[1], static_cast<void const*>(&detail::SinkManager::instance()));
  CHECK_EQ(dll_instances[2], static_cast<void const*>(&detail::ThreadContextManager::instance()));
  CHECK_EQ(dll_instances[3], static_cast<void const*>(&detail::MetricManager::instance()));
  CHECK_EQ(dll_instances[4], static_cast<void const*>(&detail::BackendManager::instance()));
  CHECK_EQ(dll_instances[5], static_cast<void const*>(&detail::SignalHandlerContext::instance()));
  CHECK_EQ(dll_instances[6], static_cast<void const*>(&detail::RdtscClock::RdtscTicks::instance()));
  CHECK_EQ(dll_instances[7], static_cast<void const*>(&detail::SignalHandlerFlushContext::instance()));

  // The DLL runs the backend and installs its signal handlers. A sink created by path in the
  // executable is the sink the DLL gets by name, and the logger the DLL creates is found from the
  // executable
  static constexpr char const* filename = "dll_shared_singletons.log";
  LPTOP_LEVEL_EXCEPTION_FILTER const original_filter =
    SetUnhandledExceptionFilter(dll_shared_singletons_application_filter);
  singletons_dll_start_backend();

  // The flag of the running backend is shared as well, so flush_log() below waits for the backend
  REQUIRE(detail::LoggerBase::is_backend_running());

  FileSinkConfig config;
  config.set_open_mode('w');
  auto file_sink = Frontend::create_or_get_sink<FileSink>(fs::path{filename}, config);

  Sink* dll_sink{nullptr};
  Logger* logger = singletons_dll_create_logger("dll_shared_singletons", filename, &dll_sink);
  REQUIRE_EQ(dll_sink, static_cast<Sink*>(file_sink.get()));
  REQUIRE_EQ(Frontend::get_logger("dll_shared_singletons"), logger);

  LOG_INFO(logger, "Logged from the executable");
  singletons_dll_log(logger, "Logged from the DLL");
  logger->flush_log();
  Frontend::remove_logger(logger);
  Backend::stop();

  // Stopped from the executable, whose copies of the handlers have other addresses
  bool const is_application_filter_restored =
    (SetUnhandledExceptionFilter(original_filter) == &dll_shared_singletons_application_filter);
  CHECK(is_application_filter_restored);
  CHECK(singletons_dll_console_handler_removed());

  std::vector<std::string> const file_contents = testing::file_contents(filename);
  REQUIRE_EQ(file_contents.size(), 2);
  REQUIRE(testing::file_contains(file_contents, "Logged from the executable"));
  REQUIRE(testing::file_contains(file_contents, "Logged from the DLL"));

  testing::remove_file(filename);
}
