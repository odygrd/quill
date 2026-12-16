#include "doctest/doctest.h"

#include "misc/TestUtilities.h"
#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/core/Attributes.h"
#include "quill/core/QuillError.h"
#include "quill/sinks/FileSink.h"

#include <string>
#include <thread>
#include <vector>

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

// The values of FrontendOptions in another type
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
  using BoundedFrontend = FrontendImpl<BoundedDroppingFrontendOptions>;
  using RenamedFrontend = FrontendImpl<RenamedFrontendOptions>;

  static constexpr char const* filename = "frontend_options_queue_mismatch.log";
  static std::string const bounded_logger_name = "frontend_options_queue_mismatch_bounded";
  static std::string const default_logger_name = "frontend_options_queue_mismatch_default";

  // Querying the capacity creates this thread's queue with the default FrontendOptions
  REQUIRE_EQ(Frontend::get_thread_local_queue_capacity(), FrontendOptions::initial_queue_capacity);

  Backend::start();

  auto file_sink = Frontend::create_or_get_sink<FileSink>(
    filename,
    []()
    {
      FileSinkConfig cfg;
      cfg.set_open_mode('w');
      return cfg;
    }(),
    FileEventNotifier{});

  PatternFormatterOptions const pattern_formatter_options{"%(logger) %(message)"};

  // A logger of other FrontendOptions can be created and used by a thread of its options
  BoundedFrontend::logger_t* bounded_logger =
    BoundedFrontend::create_or_get_logger(bounded_logger_name, file_sink, pattern_formatter_options);
  Logger* default_logger =
    Frontend::create_or_get_logger(default_logger_name, file_sink, pattern_formatter_options);

  std::thread bounded_thread{[bounded_logger]()
                             {
                               LOG_INFO(bounded_logger, "logged by a thread of its options");
                               bounded_logger->flush_log();
                             }};
  bounded_thread.join();

  LOG_INFO(default_logger, "logged before the rejected calls");

  // This thread's queue has the default options, so it rejects other options, also for a logger
  // that already logged on another thread and for values that do not change the queue
  auto const log_rejected_message = [bounded_logger]() { LOG_INFO(bounded_logger, "rejected"); };
  REQUIRE_THROWS_AS(log_rejected_message(), QuillError);
  REQUIRE_THROWS_AS(bounded_logger->flush_log(), QuillError);
  REQUIRE_THROWS_AS(BoundedFrontend::preallocate(), QuillError);
  REQUIRE_THROWS_AS(FrontendImpl<UnfilteredFrontendOptions>::preallocate(), QuillError);

  // Options with the same values share the queue
  RenamedFrontend::preallocate();

  LOG_INFO(default_logger, "logged after the rejected calls");
  default_logger->flush_log();

  #if QUILL_USE_RTTI
  // A logger is not returned as the logger type of other options
  REQUIRE_THROWS_AS((void)RenamedFrontend::get_logger(default_logger_name), QuillError);
  REQUIRE_THROWS_AS((void)BoundedFrontend::get_logger(default_logger_name), QuillError);

  // Each frontend returns only the loggers of its options. The bounded logger sorts first
  std::vector<Logger*> const default_loggers = Frontend::get_all_loggers();
  REQUIRE_EQ(default_loggers.size(), 1u);
  REQUIRE_EQ(default_loggers.front(), default_logger);
  REQUIRE_EQ(Frontend::get_valid_logger(), default_logger);

  std::vector<BoundedFrontend::logger_t*> const bounded_loggers = BoundedFrontend::get_all_loggers();
  REQUIRE_EQ(bounded_loggers.size(), 1u);
  REQUIRE_EQ(bounded_loggers.front(), bounded_logger);
  REQUIRE_EQ(BoundedFrontend::get_valid_logger(), bounded_logger);

  REQUIRE(RenamedFrontend::get_all_loggers().empty());
  REQUIRE_EQ(RenamedFrontend::get_valid_logger(), nullptr);
  #endif

  // Neither function uses the queue of the calling thread, so they accept loggers of any options
  Frontend::remove_logger(bounded_logger);
  Frontend::remove_logger(default_logger);
  Backend::stop();

  std::vector<std::string> const file_contents = testing::file_contents(filename);
  REQUIRE_EQ(file_contents.size(), 3u);
  REQUIRE(testing::file_contains(file_contents, bounded_logger_name + " logged by a thread of its options"));
  REQUIRE(testing::file_contains(file_contents, default_logger_name + " logged before the rejected calls"));
  REQUIRE(testing::file_contains(file_contents, default_logger_name + " logged after the rejected calls"));

  testing::remove_file(filename);
#endif
}
