#include "doctest/doctest.h"

#include "misc/TestUtilities.h"
#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/filters/Filter.h"
#include "quill/sinks/FileSink.h"

#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace quill;

#if !defined(QUILL_NO_EXCEPTIONS)
/** Keeps the records of an error status code, and throws for a message that is not a number */
class ErrorStatusFilter : public Filter
{
public:
  ErrorStatusFilter() : Filter("ErrorStatusFilter") {}

  bool filter(LogRecord const& record) override
  {
    std::string_view const status = record.log_message;

    if (status.empty() || (status.find_first_not_of("0123456789") != std::string_view::npos))
    {
      throw std::invalid_argument{"not a status code: " + std::string{status}};
    }

    return std::stoi(std::string{status}) >= 400;
  }
};
#endif

/***/
TEST_CASE("sink_filter_throws")
{
#if defined(QUILL_NO_EXCEPTIONS)
  return;
#else
  static constexpr char const* filtered_filename = "sink_filter_throws_filtered.log";
  static constexpr char const* all_filename = "sink_filter_throws_all.log";

  std::mutex errors_mutex;
  std::vector<std::string> errors;

  BackendOptions backend_options;
  backend_options.error_notifier = [&errors_mutex, &errors](std::string const& error_message)
  {
    std::lock_guard<std::mutex> const lock{errors_mutex};
    errors.push_back(error_message);
  };

  Backend::start(backend_options);

  FileSinkConfig file_sink_config;
  file_sink_config.set_open_mode('w');

  auto filtered_sink =
    Frontend::create_or_get_sink<FileSink>(filtered_filename, file_sink_config, FileEventNotifier{});
  filtered_sink->add_filter(std::make_unique<ErrorStatusFilter>());

  auto all_sink =
    Frontend::create_or_get_sink<FileSink>(all_filename, file_sink_config, FileEventNotifier{});

  Logger* logger = Frontend::create_or_get_logger("logger_sink_filter_throws",
                                                  {std::move(filtered_sink), std::move(all_sink)},
                                                  PatternFormatterOptions{"%(message)"});

  LOG_INFO(logger, "200");
  LOG_INFO(logger, "unknown");
  LOG_INFO(logger, "404");

  logger->flush_log();
  Frontend::remove_logger_blocking(logger);
  Backend::stop();

  // The filter that throws skips the record for its sink only, and the backend reports the exception
  std::vector<std::string> const filtered_contents = quill::testing::file_contents(filtered_filename);
  REQUIRE_EQ(filtered_contents, std::vector<std::string>{"404"});

  std::vector<std::string> const all_contents = quill::testing::file_contents(all_filename);
  REQUIRE_EQ(all_contents, std::vector<std::string>{"200", "unknown", "404"});

  {
    std::lock_guard<std::mutex> const lock{errors_mutex};
    REQUIRE_EQ(errors.size(), 1);
    REQUIRE_NE(errors.front().find("not a status code: unknown"), std::string::npos);
  }

  testing::remove_file(filtered_filename);
  testing::remove_file(all_filename);
#endif
}
