#include "doctest/doctest.h"

#include "misc/TestUtilities.h"
#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/sinks/FileSink.h"

#include <cstddef>
#include <string>
#include <thread>
#include <vector>

using namespace quill;

struct PerThreadBoundedFrontendOptions : FrontendOptions
{
  static constexpr QueueType queue_type = QueueType::BoundedBlocking;
  static constexpr size_t initial_queue_capacity = 64u * 1024u;
};

using BoundedFrontend = FrontendImpl<PerThreadBoundedFrontendOptions>;
using BoundedLogger = LoggerImpl<PerThreadBoundedFrontendOptions>;

namespace
{
/**
 * Checks that the messages of `logger_name` are all in `file_contents`, in the order they were
 * logged. The pattern writes each line as "<logger> <message>"
 */
void check_logger_messages(std::vector<std::string> const& file_contents,
                           std::string const& logger_name, size_t number_of_messages)
{
  std::string const line_prefix = logger_name + " ";
  size_t next_message{0};

  for (std::string const& line : file_contents)
  {
    if (line.rfind(line_prefix, 0) != 0)
    {
      continue;
    }

    std::string const expected_line = line_prefix + "message " + std::to_string(next_message);
    REQUIRE_EQ(line, expected_line);
    ++next_message;
  }

  REQUIRE_EQ(next_message, number_of_messages);
}
} // namespace

/***/
TEST_CASE("frontend_options_per_thread")
{
  static constexpr size_t number_of_messages = 2000;
  static constexpr char const* filename = "frontend_options_per_thread.log";
  static std::string const bounded_logger_name_1 = "frontend_options_per_thread_bounded_1";
  static std::string const bounded_logger_name_2 = "frontend_options_per_thread_bounded_2";
  static std::string const default_logger_name = "frontend_options_per_thread_default";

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

  // Loggers of different FrontendOptions coexist, each used by threads of its own options
  BoundedLogger* bounded_logger_1 =
    BoundedFrontend::create_or_get_logger(bounded_logger_name_1, file_sink, pattern_formatter_options);
  BoundedLogger* bounded_logger_2 =
    BoundedFrontend::create_or_get_logger(bounded_logger_name_2, file_sink, pattern_formatter_options);
  Logger* default_logger =
    Frontend::create_or_get_logger(default_logger_name, file_sink, pattern_formatter_options);

  size_t bounded_queue_capacity{0};
  std::thread bounded_thread{[&bounded_queue_capacity, bounded_logger_1, bounded_logger_2]()
                             {
                               bounded_queue_capacity = BoundedFrontend::get_thread_local_queue_capacity();

                               for (size_t i = 0; i < number_of_messages; ++i)
                               {
                                 LOG_INFO(bounded_logger_1, "message {}", i);
                                 LOG_INFO(bounded_logger_2, "message {}", i);
                               }

                               bounded_logger_1->flush_log();
                             }};

  size_t default_queue_capacity{0};
  std::thread default_thread{[&default_queue_capacity, default_logger]()
                             {
                               default_queue_capacity = Frontend::get_thread_local_queue_capacity();

                               for (size_t i = 0; i < number_of_messages; ++i)
                               {
                                 LOG_INFO(default_logger, "message {}", i);
                               }

                               default_logger->flush_log();
                             }};

  bounded_thread.join();
  default_thread.join();

  REQUIRE_EQ(bounded_queue_capacity, PerThreadBoundedFrontendOptions::initial_queue_capacity);
  REQUIRE_EQ(default_queue_capacity, FrontendOptions::initial_queue_capacity);

  // Neither function uses the queue of the calling thread, so they accept loggers of any options
  Frontend::remove_logger(bounded_logger_1);
  Frontend::remove_logger(bounded_logger_2);
  Frontend::remove_logger(default_logger);
  Backend::stop();

  std::vector<std::string> const file_contents = testing::file_contents(filename);
  REQUIRE_EQ(file_contents.size(), 3 * number_of_messages);

  check_logger_messages(file_contents, bounded_logger_name_1, number_of_messages);
  check_logger_messages(file_contents, bounded_logger_name_2, number_of_messages);
  check_logger_messages(file_contents, default_logger_name, number_of_messages);

  testing::remove_file(filename);
}
