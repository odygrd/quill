#include "doctest/doctest.h"

#include "misc/TestUtilities.h"
#include "quill/Backend.h"
#include "quill/CompactLogReader.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/Logger.h"
#include "quill/core/Filesystem.h"
#include "quill/sinks/RotatingCompactFileSink.h"

#include "quill/bundled/fmt/format.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <thread>
#include <vector>

using namespace quill;

/***/
TEST_CASE("rotating_compact_file_sink")
{
  static constexpr char const* filename = "rotating_compact_file_sink.qlog";
  static constexpr size_t max_file_size{32 * 1024};
  static constexpr size_t thread_count{3};
  static constexpr int message_count{5000};

  // A thread can be preempted for longer than the grace period between reading the clock and
  // committing its record. The backend has then already written newer records of other threads.
  BackendOptions backend_options;
  backend_options.ensure_monotonic_output_timestamps = true;
  Backend::start(backend_options);

  RotatingFileSinkConfig config;
  config.set_open_mode('w');
  config.set_rotation_max_file_size(max_file_size);

  Logger* logger = Frontend::create_or_get_logger(
    "rotating_compact_file_sink", Frontend::create_or_get_sink<RotatingCompactFileSink>(filename, config));

  std::vector<std::thread> threads;

  for (size_t thread_index = 0; thread_index < thread_count; ++thread_index)
  {
    threads.emplace_back(
      [logger, thread_index]()
      {
        for (int i = 0; i < message_count; ++i)
        {
          LOG_INFO(logger, "thread {} message {} {}", thread_index, i, 0.1 * i);
          LOG_DEBUG(logger, "not logged {}", i);
        }
      });
  }

  for (std::thread& thread : threads)
  {
    thread.join();
  }

  logger->flush_log();
  Frontend::remove_logger_blocking(logger);
  Backend::stop();

  // The oldest file has the highest index
  std::vector<std::string> filenames{filename};
  for (size_t i = 1; fs::exists("rotating_compact_file_sink." + std::to_string(i) + ".qlog"); ++i)
  {
    filenames.insert(filenames.begin(), "rotating_compact_file_sink." + std::to_string(i) + ".qlog");
  }
  REQUIRE_GT(filenames.size(), 4);

  std::array<int, thread_count> next_message{};
  uint64_t last_timestamp{0};

  for (std::string const& rotated_filename : filenames)
  {
    REQUIRE_LE(fs::file_size(rotated_filename), max_file_size);

    // Each file has the format strings, threads and logger that its records need
    CompactLogReader reader{rotated_filename};
    size_t record_count{0};

    while (LogRecord const* record = reader.next())
    {
      REQUIRE_GE(record->log_timestamp, last_timestamp);
      last_timestamp = record->log_timestamp;
      REQUIRE_EQ(std::string{record->logger_name}, "rotating_compact_file_sink");

      std::string const message{record->log_message};
      auto const thread_index = static_cast<size_t>(message.at(7) - '0');
      REQUIRE_LT(thread_index, thread_count);

      int const i = next_message[thread_index]++;
      REQUIRE_EQ(message, fmtquill::format("thread {} message {} {}", thread_index, i, 0.1 * i));
      ++record_count;
    }

    REQUIRE_GT(record_count, 0);
    REQUIRE_EQ(reader.skipped_bytes(), 0);
    REQUIRE_EQ(reader.incomplete_bytes(), 0);
  }

  for (int const count : next_message)
  {
    REQUIRE_EQ(count, message_count);
  }

  for (std::string const& rotated_filename : filenames)
  {
    testing::remove_file(rotated_filename);
  }
}
