#include "doctest/doctest.h"

#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/core/Attributes.h"
#include "quill/core/QuillError.h"
#include "quill/sinks/NullSink.h"

using namespace quill;

#if !defined(QUILL_NO_EXCEPTIONS)
// GCC 8 can warn about the defaulted LoggerImpl destructor when the options type has internal
// linkage and the specialization is used only for RTTI.
namespace frontend_options_queue_mismatch_test
{
struct BoundedDroppingFrontendOptions : FrontendOptions
{
  static constexpr QueueType queue_type = QueueType::BoundedDropping;
};

struct UnfilteredFrontendOptions : FrontendOptions
{
  static constexpr bool check_runtime_log_level = false;
};

// The values of FrontendOptions, so that its loggers can be created next to the default ones
struct RenamedFrontendOptions : FrontendOptions
{
};
} // namespace frontend_options_queue_mismatch_test
#endif

/***/
TEST_CASE("frontend_options_queue_mismatch")
{
#if !defined(QUILL_NO_EXCEPTIONS)
  using namespace frontend_options_queue_mismatch_test;

  // Querying the capacity creates this thread's queue with the default FrontendOptions, before
  // any logger exists. A logger with another queue type would reinterpret that queue.
  REQUIRE_EQ(Frontend::get_thread_local_queue_capacity(), FrontendOptions::initial_queue_capacity);

  using BoundedFrontend = FrontendImpl<BoundedDroppingFrontendOptions>;
  auto sink = Frontend::create_or_get_sink<NullSink>("frontend_options_queue_mismatch_sink");

  REQUIRE_THROWS_AS(
    BoundedFrontend::create_or_get_logger("frontend_options_queue_mismatch_logger", sink), QuillError);
  REQUIRE_THROWS_AS(BoundedFrontend::preallocate(), QuillError);
  REQUIRE_THROWS_AS(FrontendImpl<UnfilteredFrontendOptions>::preallocate(), QuillError);

  // The signal handler logs with the FrontendOptions given to Backend::start()
  REQUIRE_THROWS_AS(
    Backend::start<BoundedDroppingFrontendOptions>(BackendOptions{}, SignalHandlerOptions{}), QuillError);
  REQUIRE_FALSE(Backend::is_running());

  #if defined(_WIN32)
  // So does the per-thread CRT signal handler
  REQUIRE_THROWS_AS(init_signal_handler<BoundedDroppingFrontendOptions>({SIGTERM}), QuillError);
  #endif

  #if QUILL_USE_RTTI
  // A logger is not returned as the logger type of another frontend
  using RenamedFrontend = FrontendImpl<RenamedFrontendOptions>;
  Logger* logger = Frontend::create_or_get_logger("frontend_options_queue_mismatch_default", sink);

  REQUIRE_THROWS_AS((void)RenamedFrontend::get_logger("frontend_options_queue_mismatch_default"), QuillError);
  REQUIRE_THROWS_AS((void)RenamedFrontend::get_valid_logger(), QuillError);
  REQUIRE_EQ(Frontend::get_valid_logger(), logger);

  Frontend::remove_logger(logger);
  #endif
#endif
}
