#include "doctest/doctest.h"

#include "misc/TestUtilities.h"
#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogFunctions.h"
#include "quill/LogMacros.h"
#include "quill/core/Attributes.h"
#include "quill/sinks/FileSink.h"
#include "quill/std/Vector.h"

#include <chrono>
#include <cstddef>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

// Clang 20 and later compile this test with RealtimeSanitizer, see CMakeLists.txt. It ends the test
// when a function with this attribute allocates, locks or makes a system call that can block
#if QUILL_HAS_FEATURE(realtime_sanitizer)
  #define REALTIME [[clang::nonblocking]]
#else
  #define REALTIME
#endif

namespace
{
struct DroppingFrontendOptions : quill::FrontendOptions
{
  static constexpr quill::QueueType queue_type = quill::QueueType::BoundedDropping;
};

/** The log calls of an audio callback or a control loop, 10 of them written */
template <typename TLogger>
void log_from_callback(TLogger* logger, int frame, std::string const& device,
                       std::vector<float> const& levels) noexcept REALTIME
{
  LOG_INFO(logger, "Frame {} of {}", frame, device);
  LOG_WARNING(logger, "Frame {frame} took {duration_us} us", frame, 12.5);
  LOGJ_INFO(logger, "Named", frame, device);
  LOG_INFO(logger, "Levels {} {}", levels, std::string_view{"left"});
  LOG_INFO_TAGS(logger, TAGS("audio"), "Tagged {}", frame);
  LOG_DYNAMIC(logger, quill::LogLevel::Info, "Dynamic {}", frame);
  LOG_DEBUG(logger, "Below the log level {}", frame);
  LOG_INFO_LIMIT_EVERY_N(1, logger, "Limited {}", frame);
  LOG_BACKTRACE(logger, "Backtrace {}", frame);
  quill::info(logger, "Function {}", frame);

  logger->set_mdc("frame", frame);
  LOG_INFO(logger, "With an MDC field");
  logger->erase_mdc("frame");

  LOG_ERROR(logger, "Underrun, writes the backtrace");
}

template <typename TFrontendOptions>
void test_realtime_logging(std::string const& name)
{
  using RealtimeFrontend = quill::FrontendImpl<TFrontendOptions>;

  std::string const filename = name + ".log";
  static constexpr size_t frame_count{50};

  quill::FileSinkConfig config;
  config.set_open_mode('w');

  // Each thread uses one FrontendOptions only, so this one also does the setup and the flush
  std::thread realtime_thread{
    [&name, &config, &filename]()
    {
      auto* logger = RealtimeFrontend::create_or_get_logger(
        name, RealtimeFrontend::template create_or_get_sink<quill::FileSink>(filename, config));
      logger->init_backtrace(2, quill::LogLevel::Error);

      std::string const device{"a device name that needs an allocation"};
      std::vector<float> const levels{0.25f, 0.5f};

      // The first log call of a thread allocates its queue otherwise
      RealtimeFrontend::preallocate();

      for (size_t i = 0; i < frame_count; ++i)
      {
        log_from_callback(logger, static_cast<int>(i), device, levels);
        std::this_thread::sleep_for(std::chrono::microseconds{100});
      }

      logger->flush_log();
      RealtimeFrontend::remove_logger_blocking(logger);
    }};
  realtime_thread.join();

  // 10 records and the one of the backtrace
  std::vector<std::string> const file_contents = quill::testing::file_contents(filename);
  REQUIRE_EQ(file_contents.size(), frame_count * 11);
  REQUIRE(quill::testing::file_contains(file_contents,
                                        "Frame 49 of a device name that needs an allocation"));
  REQUIRE(quill::testing::file_contains(file_contents, "Backtrace 49"));

  quill::testing::remove_file(filename);
}
} // namespace

/***/
TEST_CASE("realtime_logging")
{
  quill::Backend::start();

  test_realtime_logging<quill::FrontendOptions>("realtime_logging");
  test_realtime_logging<DroppingFrontendOptions>("realtime_logging_dropping");

  quill::Backend::stop();
}
