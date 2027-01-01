#include "doctest/doctest.h"

#include "misc/TestUtilities.h"
#include "quill/core/Common.h"
#include "quill/sinks/RotatingFileSink.h"
#include "quill/sinks/RotatingJsonFileSink.h"

#include <chrono>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <iterator>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#if defined(_WIN32)
  #include <winioctl.h>
#else
  #include <fcntl.h>
  #include <sys/resource.h>
  #include <sys/stat.h>
  #include <sys/wait.h>
  #include <unistd.h>
#endif

TEST_SUITE_BEGIN("RotatingFileSink");

using namespace quill;
using namespace quill::detail;

namespace
{
class FailingRenameRotatingFileSink : public RotatingFileSink
{
public:
  using RotatingFileSink::RotatingFileSink;

protected:
  bool rename_file(fs::path const&, fs::path const&) noexcept override { return false; }
};

class TrackedSizeRotatingFileSink : public RotatingFileSink
{
public:
  using RotatingFileSink::RotatingFileSink;

  void set_tracked_file_size(size_t value) { _file_size = value; }
};

class PartialFailingRenameRotatingFileSink : public RotatingFileSink
{
public:
  using RotatingFileSink::RotatingFileSink;

  void set_fail_on_call(uint32_t n, uint32_t count = 1)
  {
    _fail_on_call = n;
    _failure_count = count;
  }

  void reset_rename_count() { _rename_call_count = 0; }
  void expire_rotation_retry_interval() { _rotation_retry.reset(); }

  auto const& created_files() const { return _created_files; }

protected:
  bool rename_file(fs::path const& previous_file, fs::path const& new_file) noexcept override
  {
    ++_rename_call_count;
    if ((_rename_call_count >= _fail_on_call) && (_rename_call_count - _fail_on_call < _failure_count))
    {
      return false;
    }
    return RotatingFileSink::rename_file(previous_file, new_file);
  }

private:
  uint32_t _rename_call_count{0};
  uint32_t _fail_on_call{0};
  uint32_t _failure_count{0};
};

class BackupTrackingRotatingFileSink : public RotatingFileSink
{
public:
  using RotatingFileSink::RotatingFileSink;

  auto const& created_files() const { return _created_files; }
};

/** A file name, and the backup that a sink recovers from it in append mode */
struct BackupNameCase
{
  char const* name;
  bool is_backup;
  uint32_t index;
  char const* date_time;
};

/**
 * Starts a sink in append mode next to each file of `cases` on its own, and checks which of them
 * it recovers as its backups. Recovery and the removal of old files recognise the same names
 */
void check_recovered_backup_names(fs::path const& dir, fs::path const& base_filename,
                                  RotatingFileSinkConfig::RotationNamingScheme naming_scheme,
                                  std::vector<BackupNameCase> const& cases)
{
  RotatingFileSinkConfig cfg;
  cfg.set_rotation_naming_scheme(naming_scheme);
  cfg.set_open_mode('a');

  std::error_code ec;

  for (BackupNameCase const& backup_name_case : cases)
  {
    std::string const name{backup_name_case.name};
    CAPTURE(name);

    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    REQUIRE_FALSE(ec);

    testing::create_file(dir / name, "backup\n");
    REQUIRE(fs::is_regular_file(dir / name));

    {
      BackupTrackingRotatingFileSink sink{dir / base_filename, cfg};

      // The active file comes first
      auto const& created_files = sink.created_files();
      size_t const expected_size = backup_name_case.is_backup ? size_t{2} : size_t{1};
      CHECK_EQ(created_files.size(), expected_size);

      if (backup_name_case.is_backup && (created_files.size() == 2))
      {
        CHECK_EQ(created_files[1].index, backup_name_case.index);
        CHECK_EQ(created_files[1].date_time, std::string{backup_name_case.date_time});
      }
    }
  }

  fs::remove_all(dir, ec);
}

/** The bytes of a file, without the newline translation of a text stream */
std::string read_file_bytes(fs::path const& filename)
{
  std::ifstream file{filename, std::ios::binary};
  return std::string{std::istreambuf_iterator<char>{file}, std::istreambuf_iterator<char>{}};
}

void write_log_statement(RotatingFileSink& sink, uint64_t timestamp, std::string_view log_statement)
{
  sink.write_log(LogRecord{nullptr,
                           timestamp,
                           std::string_view{},
                           std::string_view{},
                           std::string{},
                           std::string_view{},
                           LogLevel::Info,
                           "INFO",
                           "I",
                           nullptr,
                           "",
                           log_statement,
                           {}});
}

void check_deadline_saturation(char const* filename_stem, RotatingFileSinkConfig const& cfg)
{
  fs::path const filename = std::string{filename_stem} + ".log";
  fs::path const filename_1 = std::string{filename_stem} + ".1.log";
  fs::path const filename_2 = std::string{filename_stem} + ".2.log";

  testing::remove_file(filename);
  testing::remove_file(filename_1);
  testing::remove_file(filename_2);

  std::chrono::system_clock::time_point const start_time{
    std::chrono::duration_cast<std::chrono::system_clock::duration>(std::chrono::seconds{1'672'531'200})};

  {
    RotatingFileSink sink{filename, cfg, FileEventNotifier{}, start_time};
    sink.write_log(LogRecord{nullptr,
                             1'672'531'200'000'000'000ull,
                             {},
                             {},
                             {},
                             {},
                             LogLevel::Info,
                             "INFO",
                             "I",
                             nullptr,
                             {},
                             "first\n",
                             {}});
    sink.write_log(LogRecord{nullptr,
                             (std::numeric_limits<uint64_t>::max)() - 10'000'000'000ull,
                             {},
                             {},
                             {},
                             {},
                             LogLevel::Info,
                             "INFO",
                             "I",
                             nullptr,
                             {},
                             "near max\n",
                             {}});
    sink.write_log(LogRecord{nullptr,
                             (std::numeric_limits<uint64_t>::max)() - 5'000'000'000ull,
                             {},
                             {},
                             {},
                             {},
                             LogLevel::Info,
                             "INFO",
                             "I",
                             nullptr,
                             {},
                             "still near max\n",
                             {}});
  }

  std::vector<std::string> const current_contents = testing::file_contents(filename);
  REQUIRE_EQ(current_contents.size(), 2u);
  REQUIRE_EQ(current_contents[0], "near max");
  REQUIRE_EQ(current_contents[1], "still near max");
  REQUIRE(testing::file_contains(testing::file_contents(filename_1), "first"));
  REQUIRE_FALSE(fs::exists(filename_2));

  testing::remove_file(filename);
  testing::remove_file(filename_1);
  testing::remove_file(filename_2);
}

/**
 * Keeps what it is given until it has a block of 512 bytes, as a sink that compresses or encrypts
 * its file does. What is left is written to the file when the sink is flushed
 */
class BlockFileSink : public FileSink
{
public:
  using FileSink::FileSink;

  void write_log(LogRecord const& record) override
  {
    _pending.append(record.log_statement);

    while (_pending.size() >= block_size)
    {
      _write_pending(block_size);
    }
  }

  void flush_sink(SinkFlushReason flush_reason) override
  {
    if (!_pending.empty())
    {
      _write_pending(_pending.size());
    }

    FileSink::flush_sink(flush_reason);
  }

private:
  void _write_pending(size_t size)
  {
    FileSink::write_log(LogRecord{nullptr,
                                  0,
                                  {},
                                  {},
                                  {},
                                  {},
                                  LogLevel::Info,
                                  "INFO",
                                  "I",
                                  nullptr,
                                  {},
                                  std::string_view{_pending.data(), size},
                                  {}});
    _pending.erase(0, size);
  }

  static constexpr size_t block_size{512};
  std::string _pending;
};
} // namespace

/***/
TEST_CASE("rotating_file_sink_config_rejects_invalid_daily_rotation_time")
{
#if !defined(QUILL_NO_EXCEPTIONS)
  RotatingFileSinkConfig cfg;

  cfg.set_rotation_frequency_and_interval('H', 3);
  REQUIRE_THROWS_AS(cfg.set_rotation_time_daily("25:00"), QuillError);
  REQUIRE_EQ(cfg.rotation_frequency(), RotatingFileSinkConfig::RotationFrequency::Hourly);
  REQUIRE_EQ(cfg.rotation_interval(), 3u);

  REQUIRE_NOTHROW(cfg.set_rotation_time_daily("08:30"));
  REQUIRE_EQ(cfg.daily_rotation_time().first, std::chrono::hours{8});
  REQUIRE_EQ(cfg.daily_rotation_time().second, std::chrono::minutes{30});

  REQUIRE_THROWS_AS(cfg.set_rotation_time_daily("-1:00"), QuillError);
  REQUIRE_THROWS_AS(cfg.set_rotation_time_daily("ab:cd"), QuillError);
  REQUIRE_THROWS_AS(cfg.set_rotation_time_daily("24:00"), QuillError);
  REQUIRE_THROWS_AS(cfg.set_rotation_time_daily("23:60"), QuillError);
  REQUIRE_THROWS_AS(cfg.set_rotation_time_daily(""), QuillError);
  REQUIRE_THROWS_AS(cfg.set_rotation_time_daily("8:30"), QuillError);
  REQUIRE_THROWS_AS(cfg.set_rotation_time_daily("0830"), QuillError);
  REQUIRE_THROWS_AS(cfg.set_rotation_time_daily("08:300"), QuillError);
#else
  return;
#endif
}

TEST_CASE("rotating_file_sink_config_rejects_unrepresentable_intervals")
{
#if !defined(QUILL_NO_EXCEPTIONS)
  RotatingFileSinkConfig cfg;
  cfg.set_rotation_frequency_and_interval('M', 1);

  REQUIRE_THROWS_AS(
    cfg.set_rotation_frequency_and_interval('H', (std::numeric_limits<uint32_t>::max)()), QuillError);
  REQUIRE_EQ(cfg.rotation_frequency(), RotatingFileSinkConfig::RotationFrequency::Minutely);
  REQUIRE_EQ(cfg.rotation_interval(), 1);

  REQUIRE_THROWS_AS(
    cfg.set_rotation_frequency_and_interval('M', (std::numeric_limits<uint32_t>::max)()), QuillError);
#endif
}

/***/
TEST_CASE("rotating_file_sink_rejects_unrepresentable_start_timestamp")
{
#if !defined(QUILL_NO_EXCEPTIONS)
  if constexpr (sizeof(time_t) < sizeof(uint64_t))
  {
    fs::path const filename = "rotating_file_sink_rejects_unrepresentable_start_timestamp.log";
    testing::remove_file(filename);

    RotatingFileSinkConfig cfg;
    cfg.set_rotation_time_daily("00:00");
    cfg.set_open_mode('w');

    auto const out_of_range_seconds = static_cast<std::chrono::seconds::rep>(
      static_cast<uint64_t>((std::numeric_limits<time_t>::max)()) + 1u);
    std::chrono::system_clock::time_point const start_time{
      std::chrono::duration_cast<std::chrono::system_clock::duration>(std::chrono::seconds{out_of_range_seconds})};

    REQUIRE_THROWS_AS(
      [&]() { RotatingFileSink sink(filename, cfg, FileEventNotifier{}, start_time); }(), QuillError);

    testing::remove_file(filename);
  }
#else
  return;
#endif
}

/***/
TEST_CASE("rotating_file_sink_index_no_backup_limit")
{
  fs::path const filename = "rotating_file_sink_index_no_backup_limit.log";
  fs::path const filename_1 = "rotating_file_sink_index_no_backup_limit.1.log";
  fs::path const filename_2 = "rotating_file_sink_index_no_backup_limit.2.log";
  fs::path const filename_3 = "rotating_file_sink_index_no_backup_limit.3.log";

  {
    auto rfh = RotatingFileSink{filename,
                                []()
                                {
                                  RotatingFileSinkConfig cfg;
                                  cfg.set_rotation_max_file_size(1024);
                                  cfg.set_open_mode('w');
                                  return cfg;
                                }(),
                                FileEventNotifier{}};

    // write some records to the file
    for (size_t i = 0; i < 4; ++i)
    {
      std::string s{"Record [" + std::to_string(i) + "]"};
      std::string formatted_log_statement;
      formatted_log_statement.append(s.data(), s.data() + s.size());

      // Add a big string to rotate the file
      std::string f;
      f.resize(1024);
      formatted_log_statement.append(f.data(), f.data() + f.size());

      rfh.write_log(LogRecord{nullptr,
                              0,
                              std::string_view{},
                              std::string_view{},
                              std::string{},
                              std::string_view{},
                              LogLevel::Info,
                              "INFO",
                              "I",
                              nullptr,
                              "",
                              formatted_log_statement,
                              {}});
    }
  }

  REQUIRE(fs::exists(filename));
  REQUIRE(fs::exists(filename_1));
  REQUIRE(fs::exists(filename_2));
  REQUIRE(fs::exists(filename_3));

  // Read file and check
  std::vector<std::string> const file_contents = testing::file_contents(filename);
  REQUIRE_EQ(testing::file_contains(file_contents, "Record [3]"), true);

  std::vector<std::string> const file_contents_1 = testing::file_contents(filename_1);
  REQUIRE_EQ(testing::file_contains(file_contents_1, "Record [2]"), true);

  std::vector<std::string> const file_contents_2 = testing::file_contents(filename_2);
  REQUIRE_EQ(testing::file_contains(file_contents_2, "Record [1]"), true);

  std::vector<std::string> const file_contents_3 = testing::file_contents(filename_3);
  REQUIRE_EQ(testing::file_contains(file_contents_3, "Record [0]"), true);

  testing::remove_file(filename);
  testing::remove_file(filename_1);
  testing::remove_file(filename_2);
  testing::remove_file(filename_3);
}

/***/
TEST_CASE("rotating_file_sink_index_with_backup_limit_overwrite_rolled_files")
{
  // we expect to have only 2 backup files and to overwrite the rolled files
  fs::path const filename = "rotating_file_sink_index_with_backup_limit_overwrite_rolled_files.log";
  fs::path const filename_1 =
    "rotating_file_sink_index_with_backup_limit_overwrite_rolled_files.1.log";
  fs::path const filename_2 =
    "rotating_file_sink_index_with_backup_limit_overwrite_rolled_files.2.log";

  {
    auto rfh = RotatingFileSink{filename,
                                []()
                                {
                                  RotatingFileSinkConfig cfg;
                                  cfg.set_rotation_max_file_size(1024);
                                  cfg.set_max_backup_files(2);
                                  cfg.set_overwrite_rolled_files(true);
                                  cfg.set_open_mode('w');
                                  return cfg;
                                }(),
                                FileEventNotifier{}};

    // write some records to the file
    for (size_t i = 0; i < 12; ++i)
    {
      std::string s{"Record [" + std::to_string(i) + "]"};
      std::string formatted_log_statement;
      formatted_log_statement.append(s.data(), s.data() + s.size());

      // Add a big string to rotate the file
      std::string f;
      f.resize(1024);
      formatted_log_statement.append(f.data(), f.data() + f.size());

      rfh.write_log(LogRecord{nullptr,
                              0,
                              std::string_view{},
                              std::string_view{},
                              std::string{},
                              std::string_view{},
                              LogLevel::Info,
                              "INFO",
                              "I",
                              nullptr,
                              "",
                              formatted_log_statement,
                              {}});
    }
  }

  REQUIRE(fs::exists(filename));
  REQUIRE(fs::exists(filename_1));
  REQUIRE(fs::exists(filename_2));

  // Read file and check
  std::vector<std::string> const file_contents = testing::file_contents(filename);
  REQUIRE_EQ(testing::file_contains(file_contents, "Record [11]"), true);

  std::vector<std::string> const file_contents_1 = testing::file_contents(filename_1);
  REQUIRE_EQ(testing::file_contains(file_contents_1, "Record [10]"), true);

  std::vector<std::string> const file_contents_2 = testing::file_contents(filename_2);
  REQUIRE_EQ(testing::file_contains(file_contents_2, "Record [9]"), true);

  testing::remove_file(filename);
  testing::remove_file(filename_1);
  testing::remove_file(filename_2);
}

/***/
TEST_CASE("rotating_file_sink_index_with_backup_limit_dont_overwrite_rolled_files")
{
  // we expect to have only 2 backup files and then the rotation will stop and all the
  // remaining messages will be written to the last file
  fs::path const filename =
    "rotating_file_sink_index_with_backup_limit_dont_overwrite_rolled_files.log";
  fs::path const filename_1 =
    "rotating_file_sink_index_with_backup_limit_dont_overwrite_rolled_files.1.log";
  fs::path const filename_2 =
    "rotating_file_sink_index_with_backup_limit_dont_overwrite_rolled_files.2.log";

  {
    auto rfh = RotatingFileSink{filename,
                                []()
                                {
                                  RotatingFileSinkConfig cfg;
                                  cfg.set_rotation_max_file_size(1024);
                                  cfg.set_max_backup_files(2);
                                  cfg.set_overwrite_rolled_files(false);
                                  cfg.set_open_mode('w');
                                  return cfg;
                                }(),
                                FileEventNotifier{}};

    // write some records to the file
    for (size_t i = 0; i < 12; ++i)
    {
      std::string s{"Record [" + std::to_string(i) + "]"};
      std::string formatted_log_statement;
      formatted_log_statement.append(s.data(), s.data() + s.size());

      // Add a big string to rotate the file
      std::string f;
      f.resize(1024);
      formatted_log_statement.append(f.data(), f.data() + f.size());

      rfh.write_log(LogRecord{nullptr,
                              0,
                              std::string_view{},
                              std::string_view{},
                              std::string{},
                              std::string_view{},
                              LogLevel::Info,
                              "INFO",
                              "I",
                              nullptr,
                              "",
                              formatted_log_statement,
                              {}});
    }
  }

  REQUIRE(fs::exists(filename));
  REQUIRE(fs::exists(filename_1));
  REQUIRE(fs::exists(filename_2));

  // Read file and check
  std::vector<std::string> const file_contents = testing::file_contents(filename);
  REQUIRE_EQ(testing::file_contains(file_contents, "Record [2]"), true);
  REQUIRE_EQ(testing::file_contains(file_contents, "Record [3]"), true);
  REQUIRE_EQ(testing::file_contains(file_contents, "Record [4]"), true);
  REQUIRE_EQ(testing::file_contains(file_contents, "Record [5]"), true);
  REQUIRE_EQ(testing::file_contains(file_contents, "Record [6]"), true);
  REQUIRE_EQ(testing::file_contains(file_contents, "Record [7]"), true);
  REQUIRE_EQ(testing::file_contains(file_contents, "Record [8]"), true);
  REQUIRE_EQ(testing::file_contains(file_contents, "Record [9]"), true);
  REQUIRE_EQ(testing::file_contains(file_contents, "Record [10]"), true);
  REQUIRE_EQ(testing::file_contains(file_contents, "Record [11]"), true);

  std::vector<std::string> const file_contents_1 = testing::file_contents(filename_1);
  REQUIRE_EQ(testing::file_contains(file_contents_1, "Record [1]"), true);

  std::vector<std::string> const file_contents_2 = testing::file_contents(filename_2);
  REQUIRE_EQ(testing::file_contains(file_contents_2, "Record [0]"), true);

  testing::remove_file(filename);
  testing::remove_file(filename_1);
  testing::remove_file(filename_2);
}

TEST_CASE("rotating_file_sink_rename_failure_preserves_current_file_and_state")
{
  fs::path const filename =
    "rotating_file_sink_rename_failure_preserves_current_file_and_state.log";
  fs::path const filename_1 =
    "rotating_file_sink_rename_failure_preserves_current_file_and_state.1.log";

  {
    auto rfh = FailingRenameRotatingFileSink{filename,
                                             []()
                                             {
                                               RotatingFileSinkConfig cfg;
                                               cfg.set_rotation_max_file_size(1024);
                                               cfg.set_open_mode('w');
                                               return cfg;
                                             }(),
                                             FileEventNotifier{}};

    for (size_t i = 0; i < 2; ++i)
    {
      std::string s{"Record [" + std::to_string(i) + "]"};
      std::string formatted_log_statement;
      formatted_log_statement.append(s.data(), s.data() + s.size());

      std::string f;
      f.resize(1024);
      formatted_log_statement.append(f.data(), f.data() + f.size());

      rfh.write_log(LogRecord{nullptr,
                              0,
                              std::string_view{},
                              std::string_view{},
                              std::string{},
                              std::string_view{},
                              LogLevel::Info,
                              "INFO",
                              "I",
                              nullptr,
                              "",
                              formatted_log_statement,
                              {}});
    }
  }

  REQUIRE(fs::exists(filename));
  REQUIRE_FALSE(fs::exists(filename_1));

  std::vector<std::string> const file_contents = testing::file_contents(filename);
  REQUIRE_EQ(testing::file_contains(file_contents, "Record [0]"), true);
  REQUIRE_EQ(testing::file_contains(file_contents, "Record [1]"), true);

  testing::remove_file(filename);
  testing::remove_file(filename_1);
}

TEST_CASE("rotating_file_sink_reports_a_rename_failure_on_the_next_flush")
{
#if defined(QUILL_NO_EXCEPTIONS)
  return;
#else
  fs::path const filename = "rotating_file_sink_reports_a_rename_failure_on_the_next_flush.log";
  fs::path const filename_1 = "rotating_file_sink_reports_a_rename_failure_on_the_next_flush.1.log";

  testing::remove_file(filename);

  // A file cannot be renamed to the name of a directory
  fs::create_directory(filename_1);

  {
    RotatingFileSinkConfig cfg;
    cfg.set_rotation_max_file_size(512);
    cfg.set_open_mode('a');

    RotatingFileSink sink{filename, cfg};
    write_log_statement(sink, 0, std::string(300, 'a') + "\n");
    REQUIRE_NOTHROW(sink.flush_sink(SinkFlushReason::Explicit));

    // The rotation that is due for this record fails, and the record is in the file
    REQUIRE_NOTHROW(write_log_statement(sink, 0, std::string(300, 'b') + "\n"));
    REQUIRE_THROWS_AS(sink.flush_sink(SinkFlushReason::Explicit), QuillError);
    REQUIRE_EQ(fs::file_size(filename), 602);

    // Reported once per failed rotation
    REQUIRE_NOTHROW(sink.flush_sink(SinkFlushReason::Explicit));
  }

  testing::remove_file(filename);
  fs::remove(filename_1);
#endif
}

TEST_CASE("rotating_file_sink_keeps_a_file_that_it_cannot_open_again")
{
#if defined(_WIN32) || defined(QUILL_NO_EXCEPTIONS) || QUILL_HAS_FEATURE(thread_sanitizer) ||      \
  defined(__SANITIZE_THREAD__)
  // The check needs the limits of a POSIX process and a fork, which is unsupported under TSan
  return;
#else
  fs::path const filename = "rotating_file_sink_keeps_a_file_that_it_cannot_open_again.log";
  testing::remove_file(filename);

  // In a child, so that the rest of the tests can open files
  std::fflush(nullptr);
  pid_t const child = fork();
  REQUIRE_NE(child, -1);

  if (child == 0)
  {
    bool reported{false};

    {
      RotatingFileSinkConfig cfg;
      cfg.set_rotation_max_file_size(512);

      RotatingFileSink sink{filename, cfg};
      write_log_statement(sink, 0, std::string(300, 'a') + "\n");

      // Use all file descriptors, as the connections of an application can do. The hard limit
      // stays, because Valgrind rejects a change of it
      rlimit file_limit{};
      ::getrlimit(RLIMIT_NOFILE, &file_limit);
      rlim_t const previous_limit{file_limit.rlim_cur};
      file_limit.rlim_cur = 64;
      ::setrlimit(RLIMIT_NOFILE, &file_limit);

      while (::dup(STDERR_FILENO) != -1)
      {
      }

      // The second record is due for a rotation, which cannot be done
      write_log_statement(sink, 0, std::string(300, 'b') + "\n");
      write_log_statement(sink, 0, std::string(300, 'c') + "\n");

      // UBSan needs free file descriptors to check the objects that the report of the error uses
      file_limit.rlim_cur = previous_limit;
      ::setrlimit(RLIMIT_NOFILE, &file_limit);

      try
      {
        sink.flush_sink(SinkFlushReason::Explicit);
      }
      catch (QuillError const&)
      {
        reported = true;
      }
    }

    std::_Exit(reported ? EXIT_SUCCESS : EXIT_FAILURE);
  }

  int status{0};
  REQUIRE_EQ(waitpid(child, &status, 0), child);
  REQUIRE(WIFEXITED(status));
  REQUIRE_EQ(WEXITSTATUS(status), EXIT_SUCCESS);
  REQUIRE_EQ(fs::file_size(filename), 903);

  testing::remove_file(filename);
#endif
}

TEST_CASE("rotating_file_sink_keeps_a_file_in_a_directory_that_it_cannot_search")
{
#if defined(_WIN32) || defined(QUILL_NO_EXCEPTIONS)
  return;
#else
  if (::geteuid() == 0)
  {
    // The permissions of a directory do not apply to root
    return;
  }

  fs::path const directory = "rotating_file_sink_keeps_a_file_in_a_directory_that_it_cannot_search";
  fs::path const filename = directory / "app.log";
  fs::remove_all(directory);
  fs::create_directory(directory);

  {
    RotatingFileSinkConfig cfg;
    cfg.set_rotation_max_file_size(512);

    RotatingFileSink sink{filename, cfg};
    write_log_statement(sink, 0, std::string(300, 'a') + "\n");

    // As after chmod -R 660
    fs::permissions(directory, fs::perms::owner_read | fs::perms::owner_write);

    // The second record is due for a rotation, which cannot be done
    write_log_statement(sink, 0, std::string(300, 'b') + "\n");
    write_log_statement(sink, 0, std::string(300, 'c') + "\n");
    REQUIRE_THROWS_AS(sink.flush_sink(SinkFlushReason::Explicit), QuillError);

    fs::permissions(directory, fs::perms::owner_all);
  }

  REQUIRE_EQ(fs::file_size(filename), 903);
  fs::remove_all(directory);
#endif
}

TEST_CASE("time_rotation_retries_failed_rename_before_next_rotation_time")
{
  // A time rotation whose rename failed stays due, so it is retried once the retry interval has
  // passed instead of at the next scheduled rotation
  fs::path const filename = "time_rotation_retries_failed_rename_before_next_rotation_time.log";
  fs::path const filename_1 = "time_rotation_retries_failed_rename_before_next_rotation_time.1.log";

  testing::remove_file(filename);
  testing::remove_file(filename_1);

  // 2023-01-01 00:30:00 UTC, so the first hourly rotation is due at 01:00:00
  std::chrono::system_clock::time_point const start_time{std::chrono::seconds{1672533000}};
  uint64_t const start_time_ns = static_cast<uint64_t>(
    std::chrono::duration_cast<std::chrono::nanoseconds>(start_time.time_since_epoch()).count());
  uint64_t const one_hour_ns = 3600ull * 1'000'000'000ull;

  auto write_record = [](auto& sink, std::string const& message, uint64_t timestamp)
  {
    sink.write_log(LogRecord{nullptr,
                             timestamp,
                             std::string_view{},
                             std::string_view{},
                             std::string{},
                             std::string_view{},
                             LogLevel::Info,
                             "INFO",
                             "I",
                             nullptr,
                             "",
                             message,
                             {}});
  };

  {
    RotatingFileSinkConfig cfg;
    cfg.set_open_mode('w');
    cfg.set_rotation_frequency_and_interval('H', 1);

    PartialFailingRenameRotatingFileSink sink{filename, cfg, FileEventNotifier{}, start_time};
    sink.set_fail_on_call(1);

    write_record(sink, "Record A\n", start_time_ns + 1'000'000'000ull);

    // The rotation is due but its rename fails, so the record stays in the current file
    write_record(sink, "Record B\n", start_time_ns + one_hour_ns);
    REQUIRE_FALSE(fs::exists(filename_1));

    sink.expire_rotation_retry_interval();
    write_record(sink, "Record C\n", start_time_ns + one_hour_ns + 2'000'000'000ull);
  }

  std::vector<std::string> const backup_contents = testing::file_contents(filename_1);
  REQUIRE_EQ(backup_contents.size(), 2u);
  REQUIRE_EQ(backup_contents[0], "Record A");
  REQUIRE_EQ(backup_contents[1], "Record B");

  std::vector<std::string> const file_contents = testing::file_contents(filename);
  REQUIRE_EQ(file_contents.size(), 1u);
  REQUIRE_EQ(file_contents[0], "Record C");

  testing::remove_file(filename);
  testing::remove_file(filename_1);
}

TEST_CASE("rotating_file_sink_size_check_does_not_overflow")
{
  fs::path const filename = "rotating_file_sink_size_check_does_not_overflow.log";
  fs::path const filename_1 = "rotating_file_sink_size_check_does_not_overflow.1.log";

  testing::remove_file(filename);
  testing::remove_file(filename_1);

  {
    RotatingFileSinkConfig cfg;
    cfg.set_rotation_max_file_size(512);
    cfg.set_open_mode('w');
    TrackedSizeRotatingFileSink sink{filename, cfg, FileEventNotifier{}};

    std::string const first_record = "first record";
    sink.write_log(LogRecord{
      nullptr, 0, {}, {}, {}, {}, LogLevel::Info, "INFO", "I", nullptr, {}, first_record, {}});
    sink.flush_sink(SinkFlushReason::Explicit);

    sink.set_tracked_file_size((std::numeric_limits<size_t>::max)() - 8u);
    std::string const second_record = "second record that crosses the tracked size boundary";
    sink.write_log(LogRecord{
      nullptr, 0, {}, {}, {}, {}, LogLevel::Info, "INFO", "I", nullptr, {}, second_record, {}});
  }

  REQUIRE(fs::exists(filename));
  REQUIRE(fs::exists(filename_1));
  REQUIRE(testing::file_contains(testing::file_contents(filename_1), "first record"));
  REQUIRE(testing::file_contains(testing::file_contents(filename), "second record"));

  testing::remove_file(filename);
  testing::remove_file(filename_1);
}

/***/
TEST_CASE("rotating_file_sink_interval_deadline_saturates_at_max_timestamp")
{
  RotatingFileSinkConfig cfg;
  cfg.set_rotation_frequency_and_interval('M', 1);
  cfg.set_open_mode('w');
  check_deadline_saturation("rotating_file_sink_interval_deadline_saturates", cfg);
}

/***/
TEST_CASE("rotating_file_sink_daily_deadline_saturates_at_max_timestamp")
{
  if constexpr (sizeof(time_t) < sizeof(uint64_t))
  {
    return;
  }

  RotatingFileSinkConfig cfg;
  cfg.set_rotation_time_daily("00:00");
  cfg.set_timezone(Timezone::GmtTime);
  cfg.set_open_mode('w');
  check_deadline_saturation("rotating_file_sink_daily_deadline_saturates", cfg);
}

/***/
TEST_CASE("rotating_file_sink_size_rotation_after_deleted_file_reopen")
{
#if !defined(_WIN32)
  // Deleting a file that is still held open requires POSIX semantics
  fs::path const filename = "rotating_file_sink_size_rotation_after_deleted_file_reopen.log";
  fs::path const filename_1 = "rotating_file_sink_size_rotation_after_deleted_file_reopen.1.log";

  testing::remove_file(filename);
  testing::remove_file(filename_1);

  {
    auto rfh = RotatingFileSink{filename,
                                []()
                                {
                                  RotatingFileSinkConfig cfg;
                                  cfg.set_rotation_max_file_size(2048);
                                  cfg.set_open_mode('w');
                                  return cfg;
                                }(),
                                FileEventNotifier{}};

    auto write_record = [&rfh](size_t i)
    {
      std::string s{"Record [" + std::to_string(i) + "]"};
      std::string formatted_log_statement;
      formatted_log_statement.append(s.data(), s.data() + s.size());

      std::string f;
      f.resize(590);
      formatted_log_statement.append(f.data(), f.data() + f.size());

      rfh.write_log(LogRecord{nullptr,
                              0,
                              std::string_view{},
                              std::string_view{},
                              std::string{},
                              std::string_view{},
                              LogLevel::Info,
                              "INFO",
                              "I",
                              nullptr,
                              "",
                              formatted_log_statement,
                              {}});
    };

    write_record(0);
    rfh.flush_sink(SinkFlushReason::Explicit);

    // Simulate an external process (e.g. logrotate) deleting the active log file
    fs::remove(filename);

    write_record(1);
    rfh.flush_sink(SinkFlushReason::Explicit); // detects the deleted file and reopens a fresh one

    // Both records fit inside rotation_max_file_size of the recreated file. A stale
    // _file_size carried over from before the reopen would trigger a bogus rotation here
    write_record(2);
    write_record(3);
  }

  REQUIRE(fs::exists(filename));
  REQUIRE_FALSE(fs::exists(filename_1));

  std::vector<std::string> const file_contents = testing::file_contents(filename);
  REQUIRE_EQ(testing::file_contains(file_contents, "Record [2]"), true);
  REQUIRE_EQ(testing::file_contains(file_contents, "Record [3]"), true);

  testing::remove_file(filename);
#endif
}

TEST_CASE("rotating_json_file_sink_size_rotation_uses_actual_json_size")
{
  fs::path const estimate_filename = "rotating_json_file_sink_size_rotation_estimate.log";
  fs::path const filename = "rotating_json_file_sink_size_rotation_actual.log";
  fs::path const filename_1 = "rotating_json_file_sink_size_rotation_actual.1.log";

  static constexpr MacroMetadata macro_metadata{"rotating_json_file_sink_size_rotation.cpp:42",
                                                "test_fn",
                                                "json message",
                                                nullptr,
                                                LogLevel::Info,
                                                MacroMetadata::Event::Log};

  std::vector<std::pair<std::string, std::string>> named_args{{"payload", std::string(700, 'A')}};

  auto write_json_record = [&named_args](auto& sink)
  {
    sink.write_log(LogRecord{&macro_metadata,
                             0,
                             "thread_id",
                             "thread_name",
                             "process_id",
                             "logger_name",
                             LogLevel::Info,
                             "INFO",
                             "I",
                             &named_args,
                             "ignored_log_message",
                             "x",
                             {}});
  };

  size_t estimated_json_size = 0;
  {
    FileSinkConfig cfg;
    cfg.set_open_mode('w');

    JsonFileSink json_sink{estimate_filename, cfg, FileEventNotifier{}};
    write_json_record(json_sink);
    json_sink.flush_sink(SinkFlushReason::Explicit);

    estimated_json_size = static_cast<size_t>(fs::file_size(estimate_filename));
  }

  testing::remove_file(estimate_filename);

  {
    // One JSON record already consumes `estimated_json_size` bytes on disk, so with
    // max_file_size = estimated_json_size + 1 the second write should rotate.
    // This catches the bug where rotation was checking `log_statement.size()` ("x")
    // instead of the actual generated JSON payload size.
    RotatingFileSinkConfig cfg;
    cfg.set_open_mode('w');
    cfg.set_rotation_max_file_size(estimated_json_size + 1);

    RotatingJsonFileSink rotating_json_sink{filename, cfg, FileEventNotifier{}};
    write_json_record(rotating_json_sink);
    rotating_json_sink.flush_sink(SinkFlushReason::Explicit);
    write_json_record(rotating_json_sink);
  }

  REQUIRE(fs::exists(filename));
  REQUIRE(fs::exists(filename_1));

  std::vector<std::string> const file_contents = testing::file_contents(filename);
  std::vector<std::string> const file_contents_1 = testing::file_contents(filename_1);

  REQUIRE_EQ(file_contents.size(), 1);
  REQUIRE_EQ(file_contents_1.size(), 1);

  testing::remove_file(filename);
  testing::remove_file(filename_1);
}

TEST_CASE("rotating_json_file_sink_failed_rotation_does_not_replay_stale_message")
{
#if !defined(QUILL_NO_EXCEPTIONS)
  // Regression: with size and time rotation both enabled, estimate_write_size() caches the built
  // json message for the record. When the size rotation then threw (e.g. disk full during the
  // reopen), the cached message was never consumed, and the next record that took the time
  // rotation branch (which skips the estimate) wrote the previous record's stale json payload
  // in its place
  fs::path const estimate_filename = "rotating_json_failed_rotation_stale_estimate.log";
  fs::path const filename = "rotating_json_failed_rotation_stale.log";
  fs::path const filename_1 = "rotating_json_failed_rotation_stale.1.log";

  testing::remove_file(estimate_filename);
  testing::remove_file(filename);
  testing::remove_file(filename_1);

  static constexpr MacroMetadata macro_metadata{
    "rotating_json_failed_rotation_stale.cpp:42", "test_fn", "json message", nullptr, LogLevel::Info, MacroMetadata::Event::Log};

  auto write_json_record = [](auto& sink, std::string const& payload, uint64_t timestamp)
  {
    std::vector<std::pair<std::string, std::string>> named_args{{"payload", payload}};
    sink.write_log(LogRecord{&macro_metadata,
                             timestamp,
                             "thread_id",
                             "thread_name",
                             "process_id",
                             "logger_name",
                             LogLevel::Info,
                             "INFO",
                             "I",
                             &named_args,
                             "ignored_log_message",
                             "x",
                             {}});
  };

  // 2023-01-01 00:30:00 UTC; hourly rotation puts the first time boundary at most one hour later
  std::chrono::system_clock::time_point const start_time{std::chrono::seconds{1672533000}};
  uint64_t const start_time_ns = static_cast<uint64_t>(
    std::chrono::duration_cast<std::chrono::nanoseconds>(start_time.time_since_epoch()).count());
  uint64_t const record_ab_timestamp = start_time_ns + 1'000'000'000;                  // + 1 second
  uint64_t const record_c_timestamp = start_time_ns + (2u * 3600u * 1'000'000'000ull); // + 2 hours

  // large enough that a single json record exceeds the 512-byte rotation_max_file_size minimum
  std::string const payload_a(700, 'a');
  std::string const payload_b(700, 'b');
  std::string const payload_c(700, 'c');

  // Measure the size of one json record so the second record triggers the size rotation
  size_t estimated_json_size = 0;
  {
    FileSinkConfig cfg;
    cfg.set_open_mode('w');

    JsonFileSink json_sink{estimate_filename, cfg, FileEventNotifier{}};
    write_json_record(json_sink, payload_a, record_ab_timestamp);
    json_sink.flush_sink(SinkFlushReason::Explicit);

    estimated_json_size = static_cast<size_t>(fs::file_size(estimate_filename));
  }

  testing::remove_file(estimate_filename);

  bool fail_open{false};
  FileEventNotifier file_event_notifier;
  file_event_notifier.after_open = [&fail_open](fs::path const&, FileEventNotifierHandle)
  {
    if (fail_open)
    {
      QUILL_THROW(QuillError{"after_open failure during rotation"});
    }
  };

  {
    RotatingFileSinkConfig cfg;
    cfg.set_open_mode('w');
    cfg.set_rotation_max_file_size(estimated_json_size + 1);
    cfg.set_rotation_frequency_and_interval('H', 1);

    RotatingJsonFileSink sink{filename, cfg, file_event_notifier, start_time};

    // Record A writes normally
    write_json_record(sink, payload_a, record_ab_timestamp);

    // Record B triggers the size rotation, and the rotation fails with an exception after the
    // estimate already cached B's json message. B is lost; the backend catches and reports this
    fail_open = true;
    REQUIRE_THROWS_AS(write_json_record(sink, payload_b, record_ab_timestamp), QuillError);
    fail_open = false;

    // Record C triggers the time rotation branch, which skips the estimate. It must write C's
    // own json message and not replay B's cached one
    write_json_record(sink, payload_c, record_c_timestamp);
  }

  REQUIRE(fs::exists(filename));
  REQUIRE(fs::exists(filename_1));

  std::vector<std::string> const file_contents = testing::file_contents(filename);
  std::vector<std::string> const file_contents_1 = testing::file_contents(filename_1);

  // The rotated file holds record A
  REQUIRE(testing::file_contains(file_contents_1, payload_a));

  // The current file holds record C's payload; B's stale payload must not appear anywhere
  REQUIRE(testing::file_contains(file_contents, payload_c));
  REQUIRE_FALSE(testing::file_contains(file_contents, payload_b));
  REQUIRE_FALSE(testing::file_contains(file_contents_1, payload_b));

  testing::remove_file(filename);
  testing::remove_file(filename_1);
#endif
}

/***/
TEST_CASE("rotating_file_sink_index_open_mode_write_clean_up_old_files")
{
  // On write mode, with RotateFileNamingScheme::Index, the log file names can collide
  // we need to clean up the old files
  fs::path const filename = "rotating_file_sink_index_open_mode_write_clean_up_old_files.log";
  fs::path const filename_1 = "rotating_file_sink_index_open_mode_write_clean_up_old_files.1.log";
  fs::path const filename_2 = "rotating_file_sink_index_open_mode_write_clean_up_old_files.2.log";
  fs::path const filename_3 = "rotating_file_sink_index_open_mode_write_clean_up_old_files.3.log";
  fs::path const filename_4 =
    "rotating_file_sink_index_open_mode_write_clean_up_old_files_another.2.log";

  // create all files simulating the previous run
  testing::create_file(filename);
  testing::create_file(filename_1);
  testing::create_file(filename_2);
  testing::create_file(filename_4);

  REQUIRE(fs::exists(filename));
  REQUIRE(fs::exists(filename_1));
  REQUIRE(fs::exists(filename_2));
  REQUIRE(fs::exists(filename_4));

  {
    auto rfh = RotatingFileSink{
      filename,
      []()
      {
        RotatingFileSinkConfig cfg;
        cfg.set_rotation_max_file_size(1024);
        cfg.set_rotation_naming_scheme(RotatingFileSinkConfig::RotationNamingScheme::Index);
        cfg.set_open_mode('w');
        return cfg;
      }(),
      FileEventNotifier{}};

    REQUIRE_EQ(static_cast<size_t>(fs::file_size(filename)), 0);
    REQUIRE(!fs::exists(filename_1));
    REQUIRE(!fs::exists(filename_2));
    REQUIRE(fs::exists(filename_4));

    // write some records to the file
    for (size_t i = 0; i < 4; ++i)
    {
      std::string s{"Record [" + std::to_string(i) + "]"};
      std::string formatted_log_statement;
      formatted_log_statement.append(s.data(), s.data() + s.size());

      // Add a big string to rotate the file
      std::string f;
      f.resize(1024);
      formatted_log_statement.append(f.data(), f.data() + f.size());

      rfh.write_log(LogRecord{nullptr,
                              0,
                              std::string_view{},
                              std::string_view{},
                              std::string{},
                              std::string_view{},
                              LogLevel::Info,
                              "INFO",
                              "I",
                              nullptr,
                              "",
                              formatted_log_statement,
                              {}});
    }
  }

  REQUIRE(fs::exists(filename));
  REQUIRE(fs::exists(filename_1));
  REQUIRE(fs::exists(filename_2));
  REQUIRE(fs::exists(filename_3));

  // Read file and check
  std::vector<std::string> const file_contents = testing::file_contents(filename);
  REQUIRE_EQ(testing::file_contains(file_contents, "Record [3]"), true);

  std::vector<std::string> const file_contents_1 = testing::file_contents(filename_1);
  REQUIRE_EQ(testing::file_contains(file_contents_1, "Record [2]"), true);

  std::vector<std::string> const file_contents_2 = testing::file_contents(filename_2);
  REQUIRE_EQ(testing::file_contains(file_contents_2, "Record [1]"), true);

  std::vector<std::string> const file_contents_3 = testing::file_contents(filename_3);
  REQUIRE_EQ(testing::file_contains(file_contents_3, "Record [0]"), true);

  testing::remove_file(filename);
  testing::remove_file(filename_1);
  testing::remove_file(filename_2);
  testing::remove_file(filename_3);
  testing::remove_file(filename_4);
}

/***/
TEST_CASE("rotating_file_sink_index_open_mode_write_dont_clean_up_old_files")
{
  // On write mode, with RotateFileNamingScheme::Index, the log file names can collide with old
  // files, but we do not want to clean them up
  // Eventually the files later will get overwritten by the new files

  fs::path const filename = "rotating_file_sink_index_open_mode_write_dont_clean_up_old_files.log";
  fs::path const filename_1 =
    "rotating_file_sink_index_open_mode_write_dont_clean_up_old_files.1.log";
  fs::path const filename_2 =
    "rotating_file_sink_index_open_mode_write_dont_clean_up_old_files.2.log";
  fs::path const filename_3 =
    "rotating_file_sink_index_open_mode_write_dont_clean_up_old_files.3.log";
  fs::path const filename_4 =
    "rotating_file_sink_index_open_mode_write_dont_clean_up_old_files_another.2.log";

  // create all files simulating the previous run
  testing::create_file(filename);
  testing::create_file(filename_1);
  testing::create_file(filename_2);
  testing::create_file(filename_4);

  REQUIRE(fs::exists(filename));
  REQUIRE(fs::exists(filename_1));
  REQUIRE(fs::exists(filename_2));
  REQUIRE(fs::exists(filename_4));

  {
    auto rfh = RotatingFileSink{
      filename,
      []()
      {
        RotatingFileSinkConfig cfg;
        cfg.set_rotation_max_file_size(1024);
        cfg.set_remove_old_files(false);
        cfg.set_rotation_naming_scheme(RotatingFileSinkConfig::RotationNamingScheme::Index);
        cfg.set_open_mode('w');
        return cfg;
      }(),
      FileEventNotifier{}};

    REQUIRE_EQ(static_cast<size_t>(fs::file_size(filename)), 0);
    REQUIRE(fs::exists(filename_1));
    REQUIRE(fs::exists(filename_2));
    REQUIRE(fs::exists(filename_4));

    // write some records to the file
    for (size_t i = 0; i < 4; ++i)
    {
      std::string s{"Record [" + std::to_string(i) + "]"};
      std::string formatted_log_statement;
      formatted_log_statement.append(s.data(), s.data() + s.size());

      // Add a big string to rotate the file
      std::string f;
      f.resize(1024);
      formatted_log_statement.append(f.data(), f.data() + f.size());

      rfh.write_log(LogRecord{nullptr,
                              0,
                              std::string_view{},
                              std::string_view{},
                              std::string{},
                              std::string_view{},
                              LogLevel::Info,
                              "INFO",
                              "I",
                              nullptr,
                              "",
                              formatted_log_statement,
                              {}});
    }
  }

  REQUIRE(fs::exists(filename));
  REQUIRE(fs::exists(filename_1));
  REQUIRE(fs::exists(filename_2));
  REQUIRE(fs::exists(filename_3));

  // Read file and check
  std::vector<std::string> const file_contents = testing::file_contents(filename);
  REQUIRE_EQ(testing::file_contains(file_contents, "Record [3]"), true);

  std::vector<std::string> const file_contents_1 = testing::file_contents(filename_1);
  REQUIRE_EQ(testing::file_contains(file_contents_1, "Record [2]"), true);

  std::vector<std::string> const file_contents_2 = testing::file_contents(filename_2);
  REQUIRE_EQ(testing::file_contains(file_contents_2, "Record [1]"), true);

  std::vector<std::string> const file_contents_3 = testing::file_contents(filename_3);
  REQUIRE_EQ(testing::file_contains(file_contents_3, "Record [0]"), true);

  testing::remove_file(filename);
  testing::remove_file(filename_1);
  testing::remove_file(filename_2);
  testing::remove_file(filename_3);
  testing::remove_file(filename_4);
}

/***/
TEST_CASE("rotating_file_sink_index_open_mode_append")
{
  // In append mode, with RotateFileNamingScheme::Index, the log file names can collide
  // we want to start appending to the last log file and then also rotate it with the correct index
  // continuing the count from the last run
  // On write mode, with RotateFileNamingScheme::Index, the log file names can collide
  // we need to clean up the old files
  fs::path const filename = "rotating_file_sink_index_open_mode_append.log";
  fs::path const filename_1 = "rotating_file_sink_index_open_mode_append.1.log";
  fs::path const filename_2 = "rotating_file_sink_index_open_mode_append.2.log";
  fs::path const filename_3 = "rotating_file_sink_index_open_mode_append.3.log";
  fs::path const filename_4 = "rotating_file_sink_index_open_mode_append.4.log";
  fs::path const filename_5 = "rotating_file_sink_index_open_mode_append.5.log";
  fs::path const filename_6 = "rotating_file_sink_index_open_mode_append.6.log";

  // create all files simulating the previous run
  testing::create_file(filename, "Existing [2]");
  testing::create_file(filename_1, "Existing [1]");
  testing::create_file(filename_2, "Existing [0]");

  REQUIRE(fs::exists(filename));
  REQUIRE(fs::exists(filename_1));
  REQUIRE(fs::exists(filename_2));

  {
    auto rfh = RotatingFileSink{
      filename,
      []()
      {
        RotatingFileSinkConfig cfg;
        cfg.set_rotation_max_file_size(1024);
        cfg.set_rotation_naming_scheme(RotatingFileSinkConfig::RotationNamingScheme::Index);
        cfg.set_open_mode('a');
        return cfg;
      }(),
      FileEventNotifier{}};

    // write some records to the file
    for (size_t i = 0; i < 4; ++i)
    {
      std::string s{"Record [" + std::to_string(i) + "]"};
      std::string formatted_log_statement;
      formatted_log_statement.append(s.data(), s.data() + s.size());

      // Add a big string to rotate the file
      std::string f;
      f.resize(1024);
      formatted_log_statement.append(f.data(), f.data() + f.size());

      rfh.write_log(LogRecord{nullptr,
                              0,
                              std::string_view{},
                              std::string_view{},
                              std::string{},
                              std::string_view{},
                              LogLevel::Info,
                              "INFO",
                              "I",
                              nullptr,
                              "",
                              formatted_log_statement,
                              {}});
    }
  }

  REQUIRE(fs::exists(filename));
  REQUIRE(fs::exists(filename_1));
  REQUIRE(fs::exists(filename_2));
  REQUIRE(fs::exists(filename_3));
  REQUIRE(fs::exists(filename_4));
  REQUIRE(fs::exists(filename_5));
  REQUIRE(fs::exists(filename_6));

  // Read file and check
  std::vector<std::string> const file_contents = testing::file_contents(filename);
  REQUIRE_EQ(testing::file_contains(file_contents, "Record [3]"), true);

  std::vector<std::string> const file_contents_1 = testing::file_contents(filename_1);
  REQUIRE_EQ(testing::file_contains(file_contents_1, "Record [2]"), true);

  std::vector<std::string> const file_contents_2 = testing::file_contents(filename_2);
  REQUIRE_EQ(testing::file_contains(file_contents_2, "Record [1]"), true);

  std::vector<std::string> const file_contents_3 = testing::file_contents(filename_3);
  REQUIRE_EQ(testing::file_contains(file_contents_3, "Record [0]"), true);

  std::vector<std::string> const file_contents_4 = testing::file_contents(filename_4);
  REQUIRE_EQ(testing::file_contains(file_contents_4, "Existing [2]"), true);

  std::vector<std::string> const file_contents_5 = testing::file_contents(filename_5);
  REQUIRE_EQ(testing::file_contains(file_contents_5, "Existing [1]"), true);

  std::vector<std::string> const file_contents_6 = testing::file_contents(filename_6);
  REQUIRE_EQ(testing::file_contains(file_contents_6, "Existing [0]"), true);

  testing::remove_file(filename);
  testing::remove_file(filename_1);
  testing::remove_file(filename_2);
  testing::remove_file(filename_3);
  testing::remove_file(filename_4);
  testing::remove_file(filename_5);
  testing::remove_file(filename_6);
}

/***/
TEST_CASE("rotating_file_sink_keeps_untracked_backup")
{
  fs::path const directory = "rotating_file_sink_keeps_untracked_backup";
  fs::path const filename = directory / "app.log";
  fs::path const backup_1 = directory / "app.1.log";

  // A backup that the sink does not track: open mode 'w' without set_remove_old_files() neither
  // removes nor recovers the backups of an earlier run
  fs::create_directories(directory);
  testing::create_file(backup_1, "earlier run");

  RotatingFileSinkConfig config;
  config.set_open_mode('w');
  config.set_remove_old_files(false);
  config.set_rotation_max_file_size(512);
  config.set_overwrite_rolled_files(false);

  auto write_record = [](RotatingFileSink& sink, char value)
  {
    sink.write_log(LogRecord{
      nullptr, 0, {}, {}, {}, {}, LogLevel::Info, "INFO", "I", nullptr, {}, std::string(399, value) + '\n', {}});
  };

  {
    RotatingFileSink sink{filename, config};
    write_record(sink, 'A');

    // The rotation that this record asks for would rename app.log over the backup
    write_record(sink, 'B');

#if !defined(QUILL_NO_EXCEPTIONS)
    REQUIRE_THROWS_AS(sink.flush_sink(SinkFlushReason::Explicit), QuillError);
#endif
  }

  REQUIRE(testing::file_contents(backup_1) == std::vector<std::string>{"earlier run"});
  REQUIRE(testing::file_contents(filename) ==
          std::vector<std::string>{std::string(399, 'A'), std::string(399, 'B')});
  fs::remove_all(directory);
}

/***/
TEST_CASE("rotating_file_sink_keeps_backup_of_case_alias")
{
  fs::path const directory = "rotating_file_sink_keeps_backup_of_case_alias";
  fs::path const filename = directory / "app.log";
  fs::path const alias_filename = directory / "App.log";
  fs::path const backup_1 = directory / "app.1.log";
  fs::path const backup_2 = directory / "app.2.log";

  RotatingFileSinkConfig config;
  config.set_open_mode('a');
  config.set_rotation_max_file_size(512);
  config.set_max_backup_files(5);
  config.set_overwrite_rolled_files(false);

  auto write_record = [](RotatingFileSink& sink, char value)
  {
    sink.write_log(LogRecord{
      nullptr, 0, {}, {}, {}, {}, LogLevel::Info, "INFO", "I", nullptr, {}, std::string(399, value) + '\n', {}});
  };

  {
    RotatingFileSink sink{filename, config};
    write_record(sink, 'A');
    write_record(sink, 'B');
  }

  // This scenario requires the actual filesystem to treat these spellings as aliases.
  if (!fs::exists(alias_filename))
  {
    fs::remove_all(directory);
    return;
  }

  REQUIRE(fs::equivalent(filename, alias_filename));
  REQUIRE(testing::file_contents(backup_1) == std::vector<std::string>{std::string(399, 'A')});

  {
    // app.1.log is not recovered as a backup of App.log, and it is the file that the rotation
    // for this record would rename App.log to
    RotatingFileSink sink{alias_filename, config};
    write_record(sink, 'C');
  }

  REQUIRE(testing::file_contents(backup_1) == std::vector<std::string>{std::string(399, 'A')});
  REQUIRE(testing::file_contents(filename) ==
          std::vector<std::string>{std::string(399, 'B'), std::string(399, 'C')});
  REQUIRE_FALSE(fs::exists(backup_2));
  fs::remove_all(directory);
}

/***/
TEST_CASE("rotating_sink_flushes_with_the_flush_of_its_base_sink")
{
  fs::path const filename = "rotating_sink_flushes_with_the_flush_of_its_base_sink.log";
  fs::path const backup = "rotating_sink_flushes_with_the_flush_of_its_base_sink.1.log";

  RotatingFileSinkConfig config;
  config.set_open_mode('w');
  config.set_rotation_max_file_size(1000);

  auto write_record = [](RotatingSink<BlockFileSink>& sink, char value)
  {
    sink.write_log(LogRecord{
      nullptr, 0, {}, {}, {}, {}, LogLevel::Info, "INFO", "I", nullptr, {}, std::string(699, value) + '\n', {}});
  };

  {
    RotatingSink<BlockFileSink> sink{filename, config};
    write_record(sink, 'A');

    // This record does not fit in the file, which is rotated. The base sink still has the end of
    // the first record, and writes it to the file in its flush before the file is renamed
    write_record(sink, 'B');
    sink.flush_sink(SinkFlushReason::Explicit);
  }

  REQUIRE(testing::file_contents(backup) == std::vector<std::string>{std::string(699, 'A')});
  REQUIRE(testing::file_contents(filename) == std::vector<std::string>{std::string(699, 'B')});

  testing::remove_file(filename);
  testing::remove_file(backup);
}

/** Tests for scheme date **/

/***/
TEST_CASE("rotating_file_sink_date_no_backup_limit")
{
  // e.g .2023-06-12. is the date the rotation occurred
  uint64_t const timestamp_20230612 = 1686528000000000000;
  uint64_t const timestamp_20230613 = 1686614400000000000;
  uint64_t const timestamp_20230614 = 1686700800000000000;

  fs::path const filename_1 = "rotating_file_sink_date_no_backup_limit.20230612.3.log";
  fs::path const filename_2 = "rotating_file_sink_date_no_backup_limit.20230612.2.log";
  fs::path const filename_3 = "rotating_file_sink_date_no_backup_limit.20230612.1.log";
  fs::path const filename_4 = "rotating_file_sink_date_no_backup_limit.20230612.log";
  fs::path const filename_5 = "rotating_file_sink_date_no_backup_limit.20230613.log";
  fs::path const filename_6 = "rotating_file_sink_date_no_backup_limit.20230614.1.log";
  fs::path const filename_7 = "rotating_file_sink_date_no_backup_limit.20230614.log";
  fs::path const filename = "rotating_file_sink_date_no_backup_limit.log";

  {
    auto rfh = RotatingFileSink{
      filename,
      []()
      {
        RotatingFileSinkConfig cfg;
        cfg.set_rotation_max_file_size(1024);
        cfg.set_rotation_naming_scheme(RotatingFileSinkConfig::RotationNamingScheme::Date);
        cfg.set_timezone(Timezone::GmtTime);
        cfg.set_open_mode('w');
        return cfg;
      }(),
      FileEventNotifier{},
      std::chrono::time_point<std::chrono::system_clock>(std::chrono::seconds(timestamp_20230612 / 1000000000))};

    // write some records to the file
    for (size_t i = 0; i < 4; ++i)
    {
      std::string s{"Record [" + std::to_string(i) + "]"};
      std::string formatted_log_statement;
      formatted_log_statement.append(s.data(), s.data() + s.size());

      // Add a big string to rotate the file
      std::string f;
      f.resize(1024);
      formatted_log_statement.append(f.data(), f.data() + f.size());

      rfh.write_log(LogRecord{nullptr,
                              timestamp_20230612,
                              std::string_view{},
                              std::string_view{},
                              std::string{},
                              std::string_view{},
                              LogLevel::Info,
                              "INFO",
                              "I",
                              nullptr,
                              "",
                              formatted_log_statement,
                              {}});
    }

    {
      std::string s{"Record [" + std::to_string(4) + "]"};
      std::string formatted_log_statement;
      formatted_log_statement.append(s.data(), s.data() + s.size());

      // Add a big string to rotate the file
      std::string f;
      f.resize(1024);
      formatted_log_statement.append(f.data(), f.data() + f.size());

      rfh.write_log(LogRecord{nullptr,
                              timestamp_20230613,
                              std::string_view{},
                              std::string_view{},
                              std::string{},
                              std::string_view{},
                              LogLevel::Info,
                              "INFO",
                              "I",
                              nullptr,
                              "",
                              formatted_log_statement,
                              {}});
    }

    // change the date and rotate again
    for (size_t i = 5; i < 8; ++i)
    {
      std::string s{"Record [" + std::to_string(i) + "]"};
      std::string formatted_log_statement;
      formatted_log_statement.append(s.data(), s.data() + s.size());

      // Add a big string to rotate the file
      std::string f;
      f.resize(1024);
      formatted_log_statement.append(f.data(), f.data() + f.size());

      rfh.write_log(LogRecord{nullptr,
                              timestamp_20230614,
                              std::string_view{},
                              std::string_view{},
                              std::string{},
                              std::string_view{},
                              LogLevel::Info,
                              "INFO",
                              "I",
                              nullptr,
                              "",
                              formatted_log_statement,
                              {}});
    }
  }

  REQUIRE(fs::exists(filename));
  REQUIRE(fs::exists(filename_1));
  REQUIRE(fs::exists(filename_2));
  REQUIRE(fs::exists(filename_3));
  REQUIRE(fs::exists(filename_4));
  REQUIRE(fs::exists(filename_5));
  REQUIRE(fs::exists(filename_6));
  REQUIRE(fs::exists(filename_7));

  // Read file and check
  std::vector<std::string> const file_contents_1 = testing::file_contents(filename_1);
  REQUIRE_EQ(testing::file_contains(file_contents_1, "Record [0]"), true);

  std::vector<std::string> const file_contents_2 = testing::file_contents(filename_2);
  REQUIRE_EQ(testing::file_contains(file_contents_2, "Record [1]"), true);

  std::vector<std::string> const file_contents_3 = testing::file_contents(filename_3);
  REQUIRE_EQ(testing::file_contains(file_contents_3, "Record [2]"), true);

  std::vector<std::string> const file_contents_4 = testing::file_contents(filename_4);
  REQUIRE_EQ(testing::file_contains(file_contents_4, "Record [3]"), true);

  std::vector<std::string> const file_contents_5 = testing::file_contents(filename_5);
  REQUIRE_EQ(testing::file_contains(file_contents_5, "Record [4]"), true);

  std::vector<std::string> const file_contents_6 = testing::file_contents(filename_6);
  REQUIRE_EQ(testing::file_contains(file_contents_6, "Record [5]"), true);

  std::vector<std::string> const file_contents_7 = testing::file_contents(filename_7);
  REQUIRE_EQ(testing::file_contains(file_contents_7, "Record [6]"), true);

  std::vector<std::string> const file_contents = testing::file_contents(filename);
  REQUIRE_EQ(testing::file_contains(file_contents, "Record [7]"), true);

  testing::remove_file(filename);
  testing::remove_file(filename_1);
  testing::remove_file(filename_2);
  testing::remove_file(filename_3);
  testing::remove_file(filename_4);
  testing::remove_file(filename_5);
  testing::remove_file(filename_6);
  testing::remove_file(filename_7);
}

/***/
TEST_CASE("rotating_file_sink_date_with_backup_limit_overwrite_rolled_files")
{
  // e.g .2023-06-12. is the date the rotation occurred
  uint64_t const timestamp_20230612 = 1686528000000000000;
  uint64_t const timestamp_20230613 = 1686614400000000000;
  uint64_t const timestamp_20230614 = 1686700800000000000;

  fs::path const filename_2 =
    "rotating_file_sink_date_with_backup_limit_overwrite_rolled_files.20230614.1.log";
  fs::path const filename_1 =
    "rotating_file_sink_date_with_backup_limit_overwrite_rolled_files.20230614.log";
  fs::path const filename = "rotating_file_sink_date_with_backup_limit_overwrite_rolled_files.log";

  {
    auto rfh = RotatingFileSink{
      filename,
      []()
      {
        RotatingFileSinkConfig cfg;
        cfg.set_rotation_max_file_size(1024);
        cfg.set_rotation_naming_scheme(RotatingFileSinkConfig::RotationNamingScheme::Date);
        cfg.set_timezone(Timezone::GmtTime);
        cfg.set_max_backup_files(2);
        cfg.set_overwrite_rolled_files(true);
        cfg.set_open_mode('w');
        return cfg;
      }(),
      FileEventNotifier{},
      std::chrono::time_point<std::chrono::system_clock>(std::chrono::seconds(timestamp_20230612 / 1000000000))};

    // write some records to the file
    for (size_t i = 0; i < 4; ++i)
    {
      std::string s{"Record [" + std::to_string(i) + "]"};
      std::string formatted_log_statement;
      formatted_log_statement.append(s.data(), s.data() + s.size());

      // Add a big string to rotate the file
      std::string f;
      f.resize(1024);
      formatted_log_statement.append(f.data(), f.data() + f.size());

      rfh.write_log(LogRecord{nullptr,
                              timestamp_20230612,
                              std::string_view{},
                              std::string_view{},
                              std::string{},
                              std::string_view{},
                              LogLevel::Info,
                              "INFO",
                              "I",
                              nullptr,
                              "",
                              formatted_log_statement,
                              {}});
    }

    {
      // change the date and rotate again
      std::string s{"Record [" + std::to_string(4) + "]"};
      std::string formatted_log_statement;
      formatted_log_statement.append(s.data(), s.data() + s.size());

      // Add a big string to rotate the file
      std::string f;
      f.resize(1024);
      formatted_log_statement.append(f.data(), f.data() + f.size());

      rfh.write_log(LogRecord{nullptr,
                              timestamp_20230613,
                              std::string_view{},
                              std::string_view{},
                              std::string{},
                              std::string_view{},
                              LogLevel::Info,
                              "INFO",
                              "I",
                              nullptr,
                              "",
                              formatted_log_statement,
                              {}});
    }

    // change the date and rotate again
    for (size_t i = 5; i < 8; ++i)
    {
      std::string s{"Record [" + std::to_string(i) + "]"};
      std::string formatted_log_statement;
      formatted_log_statement.append(s.data(), s.data() + s.size());

      // Add a big string to rotate the file
      std::string f;
      f.resize(1024);
      formatted_log_statement.append(f.data(), f.data() + f.size());

      rfh.write_log(LogRecord{nullptr,
                              timestamp_20230614,
                              std::string_view{},
                              std::string_view{},
                              std::string{},
                              std::string_view{},
                              LogLevel::Info,
                              "INFO",
                              "I",
                              nullptr,
                              "",
                              formatted_log_statement,
                              {}});
    }
  }

  REQUIRE(fs::exists(filename));
  REQUIRE(fs::exists(filename_1));
  REQUIRE(fs::exists(filename_2));

  // Read file and check
  std::vector<std::string> const file_contents_2 = testing::file_contents(filename_2);
  REQUIRE_EQ(testing::file_contains(file_contents_2, "Record [5]"), true);

  std::vector<std::string> const file_contents_1 = testing::file_contents(filename_1);
  REQUIRE_EQ(testing::file_contains(file_contents_1, "Record [6]"), true);

  std::vector<std::string> const file_contents = testing::file_contents(filename);
  REQUIRE_EQ(testing::file_contains(file_contents, "Record [7]"), true);

  testing::remove_file(filename);
  testing::remove_file(filename_1);
  testing::remove_file(filename_2);
}

/***/
TEST_CASE("rotating_file_sink_date_with_backup_limit_dont_overwrite_rolled_files")
{
  // e.g .2023-06-12. is the date the rotation occurred
  uint64_t const timestamp_20230612 = 1686528000000000000;
  uint64_t const timestamp_20230613 = 1686614400000000000;
  uint64_t const timestamp_20230614 = 1686700800000000000;

  fs::path const filename_1 =
    "rotating_file_sink_date_with_backup_limit_dont_overwrite_rolled_files.20230612.3.log";
  fs::path const filename_2 =
    "rotating_file_sink_date_with_backup_limit_dont_overwrite_rolled_files.20230612.2.log";
  fs::path const filename_3 =
    "rotating_file_sink_date_with_backup_limit_dont_overwrite_rolled_files.20230612.1.log";
  fs::path const filename_4 =
    "rotating_file_sink_date_with_backup_limit_dont_overwrite_rolled_files.20230612.log";
  fs::path const filename =
    "rotating_file_sink_date_with_backup_limit_dont_overwrite_rolled_files.log";

  {
    auto rfh = RotatingFileSink{
      filename,
      []()
      {
        RotatingFileSinkConfig cfg;
        cfg.set_rotation_max_file_size(1024);
        cfg.set_rotation_naming_scheme(RotatingFileSinkConfig::RotationNamingScheme::Date);
        cfg.set_timezone(Timezone::GmtTime);
        cfg.set_max_backup_files(4);
        cfg.set_overwrite_rolled_files(false);
        cfg.set_open_mode('w');
        return cfg;
      }(),
      FileEventNotifier{},
      std::chrono::time_point<std::chrono::system_clock>(std::chrono::seconds(timestamp_20230612 / 1000000000))};

    // write some records to the file
    for (size_t i = 0; i < 4; ++i)
    {
      std::string s{"Record [" + std::to_string(i) + "]"};
      std::string formatted_log_statement;
      formatted_log_statement.append(s.data(), s.data() + s.size());

      // Add a big string to rotate the file
      std::string f;
      f.resize(1024);
      formatted_log_statement.append(f.data(), f.data() + f.size());

      rfh.write_log(LogRecord{nullptr,
                              timestamp_20230612,
                              std::string_view{},
                              std::string_view{},
                              std::string{},
                              std::string_view{},
                              LogLevel::Info,
                              "INFO",
                              "I",
                              nullptr,
                              "",
                              formatted_log_statement,
                              {}});
    }

    {
      // change the date and rotate again
      std::string s{"Record [" + std::to_string(4) + "]"};
      std::string formatted_log_statement;
      formatted_log_statement.append(s.data(), s.data() + s.size());

      // Add a big string to rotate the file
      std::string f;
      f.resize(1024);
      formatted_log_statement.append(f.data(), f.data() + f.size());

      rfh.write_log(LogRecord{nullptr,
                              timestamp_20230613,
                              std::string_view{},
                              std::string_view{},
                              std::string{},
                              std::string_view{},
                              LogLevel::Info,
                              "INFO",
                              "I",
                              nullptr,
                              "",
                              formatted_log_statement,
                              {}});
    }

    // change the date and rotate again
    for (size_t i = 5; i < 8; ++i)
    {
      std::string s{"Record [" + std::to_string(i) + "]"};
      std::string formatted_log_statement;
      formatted_log_statement.append(s.data(), s.data() + s.size());

      // Add a big string to rotate the file
      std::string f;
      f.resize(1024);
      formatted_log_statement.append(f.data(), f.data() + f.size());

      rfh.write_log(LogRecord{nullptr,
                              timestamp_20230614,
                              std::string_view{},
                              std::string_view{},
                              std::string{},
                              std::string_view{},
                              LogLevel::Info,
                              "INFO",
                              "I",
                              nullptr,
                              "",
                              formatted_log_statement,
                              {}});
    }
  }

  REQUIRE(fs::exists(filename));
  REQUIRE(fs::exists(filename_1));
  REQUIRE(fs::exists(filename_2));
  REQUIRE(fs::exists(filename_3));
  REQUIRE(fs::exists(filename_4));

  // Read file and check
  std::vector<std::string> const file_contents_1 = testing::file_contents(filename_1);
  REQUIRE_EQ(testing::file_contains(file_contents_1, "Record [0]"), true);

  std::vector<std::string> const file_contents_2 = testing::file_contents(filename_2);
  REQUIRE_EQ(testing::file_contains(file_contents_2, "Record [1]"), true);

  std::vector<std::string> const file_contents_3 = testing::file_contents(filename_3);
  REQUIRE_EQ(testing::file_contains(file_contents_3, "Record [2]"), true);

  std::vector<std::string> const file_contents_4 = testing::file_contents(filename_4);
  REQUIRE_EQ(testing::file_contains(file_contents_4, "Record [3]"), true);

  std::vector<std::string> const file_contents_5 = testing::file_contents(filename);
  REQUIRE_EQ(testing::file_contains(file_contents_5, "Record [4]"), true);
  REQUIRE_EQ(testing::file_contains(file_contents_5, "Record [5]"), true);
  REQUIRE_EQ(testing::file_contains(file_contents_5, "Record [6]"), true);
  REQUIRE_EQ(testing::file_contains(file_contents_5, "Record [7]"), true);

  testing::remove_file(filename);
  testing::remove_file(filename_1);
  testing::remove_file(filename_2);
  testing::remove_file(filename_3);
  testing::remove_file(filename_4);
}

/***/
TEST_CASE("rotating_file_sink_date_open_mode_write_clean_up_old_files")
{
  // On write mode, with RotateFileNamingScheme::Index, the log file names can collide

  // e.g .2023-06-12. is the date the rotation occurred
  uint64_t const timestamp_20230612 = 1686528000000000000;

  fs::path const filename_1 =
    "rotating_file_sink_date_open_mode_write_clean_up_old_files.20230612.2.log";
  fs::path const filename_2 =
    "rotating_file_sink_date_open_mode_write_clean_up_old_files.20230612.1.log";
  fs::path const filename_3 =
    "rotating_file_sink_date_open_mode_write_clean_up_old_files.20230612.log";
  fs::path const filename = "rotating_file_sink_date_open_mode_write_clean_up_old_files.log";

  //  create files simulating the previous run
  testing::create_file(filename_1, "Existing [2]");
  testing::create_file(filename_2, "Existing [1]");
  testing::create_file(filename_3, "Existing [0]");
  testing::create_file(filename, "Existing [0]");

  REQUIRE(fs::exists(filename_1));
  REQUIRE(fs::exists(filename_2));
  REQUIRE(fs::exists(filename_3));
  REQUIRE(fs::exists(filename));

  {
    auto rfh = RotatingFileSink{
      filename,
      []()
      {
        RotatingFileSinkConfig cfg;
        cfg.set_rotation_max_file_size(1024);
        cfg.set_rotation_naming_scheme(RotatingFileSinkConfig::RotationNamingScheme::Date);
        cfg.set_timezone(Timezone::GmtTime);
        cfg.set_remove_old_files(true);
        cfg.set_open_mode('w');
        return cfg;
      }(),
      FileEventNotifier{},
      std::chrono::time_point<std::chrono::system_clock>(std::chrono::seconds(timestamp_20230612 / 1000000000))};

    REQUIRE_EQ(static_cast<size_t>(fs::file_size(filename)), 0);
    REQUIRE(!fs::exists(filename_1));
    REQUIRE(!fs::exists(filename_2));
    REQUIRE(!fs::exists(filename_3));

    // write some records to the file
    for (size_t i = 0; i < 4; ++i)
    {
      std::string s{"Record [" + std::to_string(i) + "]"};
      std::string formatted_log_statement;
      formatted_log_statement.append(s.data(), s.data() + s.size());

      // Add a big string to rotate the file
      std::string f;
      f.resize(1024);
      formatted_log_statement.append(f.data(), f.data() + f.size());

      rfh.write_log(LogRecord{nullptr,
                              timestamp_20230612,
                              std::string_view{},
                              std::string_view{},
                              std::string{},
                              std::string_view{},
                              LogLevel::Info,
                              "INFO",
                              "I",
                              nullptr,
                              "",
                              formatted_log_statement,
                              {}});
    }
  }

  REQUIRE(fs::exists(filename));
  REQUIRE(fs::exists(filename_1));
  REQUIRE(fs::exists(filename_2));
  REQUIRE(fs::exists(filename_3));

  // Read file and check
  std::vector<std::string> const file_contents_1 = testing::file_contents(filename);
  REQUIRE_EQ(testing::file_contains(file_contents_1, "Record [3]"), true);

  std::vector<std::string> const file_contents_2 = testing::file_contents(filename_3);
  REQUIRE_EQ(testing::file_contains(file_contents_2, "Record [2]"), true);

  std::vector<std::string> const file_contents_3 = testing::file_contents(filename_2);
  REQUIRE_EQ(testing::file_contains(file_contents_3, "Record [1]"), true);

  std::vector<std::string> const file_contents_4 = testing::file_contents(filename_1);
  REQUIRE_EQ(testing::file_contains(file_contents_4, "Record [0]"), true);

  testing::remove_file(filename);
  testing::remove_file(filename_1);
  testing::remove_file(filename_2);
  testing::remove_file(filename_3);
}

/***/
TEST_CASE("rotating_file_sink_date_open_mode_write_dont_clean_up_old_files")
{
  // On write mode, the log file names can collide with old
  // files, but we do not want to clean them up
  // Eventually the files later will get overwritten by the new files

  // e.g .2023-06-12. is the date the rotation occurred
  uint64_t const timestamp_20230612 = 1686528000000000000;

  fs::path const filename_1 =
    "rotating_file_sink_date_open_mode_write_dont_clean_up_old_files.20230612.2.log";
  fs::path const filename_2 =
    "rotating_file_sink_date_open_mode_write_dont_clean_up_old_files.20230612.1.log";
  fs::path const filename_3 =
    "rotating_file_sink_date_open_mode_write_dont_clean_up_old_files.20230612.log";
  fs::path const filename = "rotating_file_sink_date_open_mode_write_dont_clean_up_old_files.log";

  //  create files simulating the previous run
  testing::create_file(filename_1, "Existing [2]");
  testing::create_file(filename_2, "Existing [1]");
  testing::create_file(filename_3, "Existing [0]");
  testing::create_file(filename, "Existing [0]");

  REQUIRE(fs::exists(filename_1));
  REQUIRE(fs::exists(filename_2));
  REQUIRE(fs::exists(filename_3));
  REQUIRE(fs::exists(filename));

  {
    auto rfh = RotatingFileSink{
      filename,
      []()
      {
        RotatingFileSinkConfig cfg;
        cfg.set_rotation_max_file_size(1024);
        cfg.set_rotation_naming_scheme(RotatingFileSinkConfig::RotationNamingScheme::Date);
        cfg.set_timezone(Timezone::GmtTime);
        cfg.set_remove_old_files(false);
        cfg.set_open_mode('w');
        return cfg;
      }(),
      FileEventNotifier{},
      std::chrono::time_point<std::chrono::system_clock>(std::chrono::seconds(timestamp_20230612 / 1000000000))};

    REQUIRE_EQ(static_cast<size_t>(fs::file_size(filename)), 0);
    REQUIRE(fs::exists(filename_1));
    REQUIRE(fs::exists(filename_2));
    REQUIRE(fs::exists(filename_3));

    // write some records to the file
    for (size_t i = 0; i < 4; ++i)
    {
      std::string s{"Record [" + std::to_string(i) + "]"};
      std::string formatted_log_statement;
      formatted_log_statement.append(s.data(), s.data() + s.size());

      // Add a big string to rotate the file
      std::string f;
      f.resize(1024);
      formatted_log_statement.append(f.data(), f.data() + f.size());

      rfh.write_log(LogRecord{nullptr,
                              timestamp_20230612,
                              std::string_view{},
                              std::string_view{},
                              std::string{},
                              std::string_view{},
                              LogLevel::Info,
                              "INFO",
                              "I",
                              nullptr,
                              "",
                              formatted_log_statement,
                              {}});
    }
  }

  REQUIRE(fs::exists(filename));
  REQUIRE(fs::exists(filename_1));
  REQUIRE(fs::exists(filename_2));
  REQUIRE(fs::exists(filename_3));

  // Read file and check
  std::vector<std::string> const file_contents_1 = testing::file_contents(filename);
  REQUIRE_EQ(testing::file_contains(file_contents_1, "Record [3]"), true);

  std::vector<std::string> const file_contents_2 = testing::file_contents(filename_3);
  REQUIRE_EQ(testing::file_contains(file_contents_2, "Record [2]"), true);

  std::vector<std::string> const file_contents_3 = testing::file_contents(filename_2);
  REQUIRE_EQ(testing::file_contains(file_contents_3, "Record [1]"), true);

  std::vector<std::string> const file_contents_4 = testing::file_contents(filename_1);
  REQUIRE_EQ(testing::file_contains(file_contents_4, "Record [0]"), true);

  testing::remove_file(filename);
  testing::remove_file(filename_1);
  testing::remove_file(filename_2);
  testing::remove_file(filename_3);
}

/***/
TEST_CASE("rotating_file_sink_data_open_mode_append")
{
  // In append mode, with RotateFileNamingScheme::Index, the log file names can collide
  // we want to start appending to the last log file and then also rotate it with the correct index
  // continuing the count from the last run
  // e.g .2023-06-12. is the date the rotation occurred
  uint64_t const timestamp_20230612 = 1686528000000000000;

  fs::path const filename_7 = "rotating_file_sink_data_open_mode_append.20230612.6.log";
  fs::path const filename_6 = "rotating_file_sink_data_open_mode_append.20230612.5.log";
  fs::path const filename_5 = "rotating_file_sink_data_open_mode_append.20230612.4.log";
  fs::path const filename_4 = "rotating_file_sink_data_open_mode_append.20230612.3.log";
  fs::path const filename_3 = "rotating_file_sink_data_open_mode_append.20230612.2.log"; // 0
  fs::path const filename_2 = "rotating_file_sink_data_open_mode_append.20230612.1.log"; // 1
  fs::path const filename_1 = "rotating_file_sink_data_open_mode_append.20230612.log";   // 2
  fs::path const filename = "rotating_file_sink_data_open_mode_append.log";              // 3

  //  create files simulating the previous run
  testing::create_file(filename_1, "Existing [2]");
  testing::create_file(filename_2, "Existing [1]");
  testing::create_file(filename_3, "Existing [0]");
  testing::create_file(filename, "Existing [3]");

  REQUIRE(fs::exists(filename_1));
  REQUIRE(fs::exists(filename_2));
  REQUIRE(fs::exists(filename_3));
  REQUIRE(fs::exists(filename));

  {
    auto rfh = RotatingFileSink{
      filename,
      []()
      {
        RotatingFileSinkConfig cfg;
        cfg.set_rotation_max_file_size(1024);
        cfg.set_rotation_naming_scheme(RotatingFileSinkConfig::RotationNamingScheme::Date);
        cfg.set_timezone(Timezone::GmtTime);
        cfg.set_open_mode('a');
        return cfg;
      }(),
      FileEventNotifier{},
      std::chrono::time_point<std::chrono::system_clock>(std::chrono::seconds(timestamp_20230612 / 1000000000))};

    REQUIRE(fs::exists(filename));
    REQUIRE(fs::exists(filename_1));
    REQUIRE(fs::exists(filename_2));
    REQUIRE(fs::exists(filename_3));

    // write some records to the file
    for (size_t i = 0; i < 4; ++i)
    {
      std::string s{"Record [" + std::to_string(i) + "]"};
      std::string formatted_log_statement;
      formatted_log_statement.append(s.data(), s.data() + s.size());

      // Add a big string to rotate the file
      std::string f;
      f.resize(1024);
      formatted_log_statement.append(f.data(), f.data() + f.size());

      rfh.write_log(LogRecord{nullptr,
                              timestamp_20230612,
                              std::string_view{},
                              std::string_view{},
                              std::string{},
                              std::string_view{},
                              LogLevel::Info,
                              "INFO",
                              "I",
                              nullptr,
                              "",
                              formatted_log_statement,
                              {}});
    }
  }

  REQUIRE(fs::exists(filename));
  REQUIRE(fs::exists(filename_1));
  REQUIRE(fs::exists(filename_2));
  REQUIRE(fs::exists(filename_3));
  REQUIRE(fs::exists(filename_4));
  REQUIRE(fs::exists(filename_5));
  REQUIRE(fs::exists(filename_6));
  REQUIRE(fs::exists(filename_7));

  // Read file and check
  std::vector<std::string> const file_contents_7 = testing::file_contents(filename_7);
  REQUIRE_EQ(testing::file_contains(file_contents_7, "Existing [0]"), true);

  std::vector<std::string> const file_contents_6 = testing::file_contents(filename_6);
  REQUIRE_EQ(testing::file_contains(file_contents_6, "Existing [1]"), true);

  std::vector<std::string> const file_contents_5 = testing::file_contents(filename_5);
  REQUIRE_EQ(testing::file_contains(file_contents_5, "Existing [2]"), true);

  std::vector<std::string> const file_contents_4 = testing::file_contents(filename_4);
  REQUIRE_EQ(testing::file_contains(file_contents_4, "Existing [3]"), true);

  std::vector<std::string> const file_contents_3 = testing::file_contents(filename_3);
  REQUIRE_EQ(testing::file_contains(file_contents_3, "Record [0]"), true);

  std::vector<std::string> const file_contents_2 = testing::file_contents(filename_2);
  REQUIRE_EQ(testing::file_contains(file_contents_2, "Record [1]"), true);

  std::vector<std::string> const file_contents_1 = testing::file_contents(filename_1);
  REQUIRE_EQ(testing::file_contains(file_contents_1, "Record [2]"), true);

  std::vector<std::string> const file_contents = testing::file_contents(filename);
  REQUIRE_EQ(testing::file_contains(file_contents, "Record [3]"), true);

  testing::remove_file(filename);
  testing::remove_file(filename_1);
  testing::remove_file(filename_2);
  testing::remove_file(filename_3);
  testing::remove_file(filename_4);
  testing::remove_file(filename_5);
  testing::remove_file(filename_6);
  testing::remove_file(filename_7);
}

/** Tests for scheme DateAndTime **/

/***/
TEST_CASE("rotating_file_sink_dateandtime_no_backup_limit")
{
  // e.g .2023-06-12. is the date the rotation occurred
  uint64_t const timestamp_20230612 = 1686538000000000000;
  uint64_t const timestamp_20230613 = 1686634400000000000;
  uint64_t const timestamp_20230613_2 = 1686639400000000000;
  uint64_t const timestamp_20230614 = 1686700800000000000;

  fs::path const filename_1 =
    "rotating_file_sink_dateandtime_no_backup_limit.20230612_024640.3.log";
  fs::path const filename_2 =
    "rotating_file_sink_dateandtime_no_backup_limit.20230612_024640.2.log";
  fs::path const filename_3 =
    "rotating_file_sink_dateandtime_no_backup_limit.20230612_024640.1.log";
  fs::path const filename_4 = "rotating_file_sink_dateandtime_no_backup_limit.20230612_024640.log";
  fs::path const filename_5 = "rotating_file_sink_dateandtime_no_backup_limit.20230613_053320.log";
  fs::path const filename_6 = "rotating_file_sink_dateandtime_no_backup_limit.20230613_065640.log";
  fs::path const filename_7 =
    "rotating_file_sink_dateandtime_no_backup_limit.20230614_000000.1.log";
  fs::path const filename_8 = "rotating_file_sink_dateandtime_no_backup_limit.20230614_000000.log";
  fs::path const filename = "rotating_file_sink_dateandtime_no_backup_limit.log";

  {
    auto rfh = RotatingFileSink{
      filename,
      []()
      {
        RotatingFileSinkConfig cfg;
        cfg.set_rotation_max_file_size(1024);
        cfg.set_rotation_naming_scheme(RotatingFileSinkConfig::RotationNamingScheme::DateAndTime);
        cfg.set_timezone(Timezone::GmtTime);
        cfg.set_open_mode('w');
        return cfg;
      }(),
      FileEventNotifier{},
      std::chrono::time_point<std::chrono::system_clock>(std::chrono::seconds(timestamp_20230612 / 1000000000))};

    // write some records to the file
    for (size_t i = 0; i < 4; ++i)
    {
      std::string s{"Record [" + std::to_string(i) + "]"};
      std::string formatted_log_statement;
      formatted_log_statement.append(s.data(), s.data() + s.size());

      // Add a big string to rotate the file
      std::string f;
      f.resize(1024);
      formatted_log_statement.append(f.data(), f.data() + f.size());

      rfh.write_log(LogRecord{nullptr,
                              timestamp_20230612,
                              std::string_view{},
                              std::string_view{},
                              std::string{},
                              std::string_view{},
                              LogLevel::Info,
                              "INFO",
                              "I",
                              nullptr,
                              "",
                              formatted_log_statement,
                              {}});
    }

    {
      // change the date and rotate again

      std::string s{"Record [" + std::to_string(4) + "]"};
      std::string formatted_log_statement;
      formatted_log_statement.append(s.data(), s.data() + s.size());

      // Add a big string to rotate the file
      std::string f;
      f.resize(1024);
      formatted_log_statement.append(f.data(), f.data() + f.size());

      rfh.write_log(LogRecord{nullptr,
                              timestamp_20230613,
                              std::string_view{},
                              std::string_view{},
                              std::string{},
                              std::string_view{},
                              LogLevel::Info,
                              "INFO",
                              "I",
                              nullptr,
                              "",
                              formatted_log_statement,
                              {}});
    }

    {
      // change the date and rotate again
      std::string s{"Record [" + std::to_string(5) + "]"};
      std::string formatted_log_statement;
      formatted_log_statement.append(s.data(), s.data() + s.size());

      // Add a big string to rotate the file
      std::string f;
      f.resize(1024);
      formatted_log_statement.append(f.data(), f.data() + f.size());

      rfh.write_log(LogRecord{nullptr,
                              timestamp_20230613_2,
                              std::string_view{},
                              std::string_view{},
                              std::string{},
                              std::string_view{},
                              LogLevel::Info,
                              "INFO",
                              "I",
                              nullptr,
                              "",
                              formatted_log_statement,
                              {}});
    }

    // change the date and rotate again
    for (size_t i = 6; i < 9; ++i)
    {
      std::string s{"Record [" + std::to_string(i) + "]"};
      std::string formatted_log_statement;
      formatted_log_statement.append(s.data(), s.data() + s.size());

      // Add a big string to rotate the file
      std::string f;
      f.resize(1024);
      formatted_log_statement.append(f.data(), f.data() + f.size());

      rfh.write_log(LogRecord{nullptr,
                              timestamp_20230614,
                              std::string_view{},
                              std::string_view{},
                              std::string{},
                              std::string_view{},
                              LogLevel::Info,
                              "INFO",
                              "I",
                              nullptr,
                              "",
                              formatted_log_statement,
                              {}});
    }
  }

  REQUIRE(fs::exists(filename));
  REQUIRE(fs::exists(filename_1));
  REQUIRE(fs::exists(filename_2));
  REQUIRE(fs::exists(filename_3));
  REQUIRE(fs::exists(filename_4));
  REQUIRE(fs::exists(filename_5));
  REQUIRE(fs::exists(filename_6));
  REQUIRE(fs::exists(filename_7));
  REQUIRE(fs::exists(filename_8));

  // Read file and check
  std::vector<std::string> const file_contents_1 = testing::file_contents(filename_1);
  REQUIRE_EQ(testing::file_contains(file_contents_1, "Record [0]"), true);

  std::vector<std::string> const file_contents_2 = testing::file_contents(filename_2);
  REQUIRE_EQ(testing::file_contains(file_contents_2, "Record [1]"), true);

  std::vector<std::string> const file_contents_3 = testing::file_contents(filename_3);
  REQUIRE_EQ(testing::file_contains(file_contents_3, "Record [2]"), true);

  std::vector<std::string> const file_contents_4 = testing::file_contents(filename_4);
  REQUIRE_EQ(testing::file_contains(file_contents_4, "Record [3]"), true);

  std::vector<std::string> const file_contents_5 = testing::file_contents(filename_5);
  REQUIRE_EQ(testing::file_contains(file_contents_5, "Record [4]"), true);

  std::vector<std::string> const file_contents_6 = testing::file_contents(filename_6);
  REQUIRE_EQ(testing::file_contains(file_contents_6, "Record [5]"), true);

  std::vector<std::string> const file_contents_7 = testing::file_contents(filename_7);
  REQUIRE_EQ(testing::file_contains(file_contents_7, "Record [6]"), true);

  std::vector<std::string> const file_contents_8 = testing::file_contents(filename_8);
  REQUIRE_EQ(testing::file_contains(file_contents_8, "Record [7]"), true);

  std::vector<std::string> const file_contents = testing::file_contents(filename);
  REQUIRE_EQ(testing::file_contains(file_contents, "Record [8]"), true);

  testing::remove_file(filename);
  testing::remove_file(filename_1);
  testing::remove_file(filename_2);
  testing::remove_file(filename_3);
  testing::remove_file(filename_4);
  testing::remove_file(filename_5);
  testing::remove_file(filename_6);
  testing::remove_file(filename_7);
  testing::remove_file(filename_8);
}

/***/
TEST_CASE("rotating_file_sink_dateandtime_with_backup_limit_overwrite_rolled_files")
{
  // e.g .2023-06-12. is the date the rotation occurred
  uint64_t const timestamp_20230612 = 1686578000000000000;
  uint64_t const timestamp_20230613 = 1686624400000000000;
  uint64_t const timestamp_20230614 = 1686720800000000000;

  fs::path const filename_2 =
    "rotating_file_sink_dateandtime_with_backup_limit_overwrite_rolled_files.20230614_053320.1.log";
  fs::path const filename_1 =
    "rotating_file_sink_dateandtime_with_backup_limit_overwrite_rolled_files.20230614_053320.log";
  fs::path const filename =
    "rotating_file_sink_dateandtime_with_backup_limit_overwrite_rolled_files.log";

  {
    auto rfh = RotatingFileSink{
      filename,
      []()
      {
        RotatingFileSinkConfig cfg;
        cfg.set_rotation_max_file_size(1024);
        cfg.set_rotation_naming_scheme(RotatingFileSinkConfig::RotationNamingScheme::DateAndTime);
        cfg.set_timezone(Timezone::GmtTime);
        cfg.set_max_backup_files(2);
        cfg.set_overwrite_rolled_files(true);
        cfg.set_open_mode('w');
        return cfg;
      }(),
      FileEventNotifier{},
      std::chrono::time_point<std::chrono::system_clock>(std::chrono::seconds(timestamp_20230612 / 1000000000))};

    // write some records to the file
    for (size_t i = 0; i < 4; ++i)
    {
      std::string s{"Record [" + std::to_string(i) + "]"};
      std::string formatted_log_statement;
      formatted_log_statement.append(s.data(), s.data() + s.size());

      // Add a big string to rotate the file
      std::string f;
      f.resize(1024);
      formatted_log_statement.append(f.data(), f.data() + f.size());

      rfh.write_log(LogRecord{nullptr,
                              0,
                              std::string_view{},
                              std::string_view{},
                              std::string{},
                              std::string_view{},
                              LogLevel::Info,
                              "INFO",
                              "I",
                              nullptr,
                              "",
                              formatted_log_statement,
                              {}});
    }

    {
      // change the date and rotate again
      std::string s{"Record [" + std::to_string(4) + "]"};
      std::string formatted_log_statement;
      formatted_log_statement.append(s.data(), s.data() + s.size());

      // Add a big string to rotate the file
      std::string f;
      f.resize(1024);
      formatted_log_statement.append(f.data(), f.data() + f.size());

      rfh.write_log(LogRecord{nullptr,
                              timestamp_20230613,
                              std::string_view{},
                              std::string_view{},
                              std::string{},
                              std::string_view{},
                              LogLevel::Info,
                              "INFO",
                              "I",
                              nullptr,
                              "",
                              formatted_log_statement,
                              {}});
    }

    // change the date and rotate again
    for (size_t i = 5; i < 8; ++i)
    {
      std::string s{"Record [" + std::to_string(i) + "]"};
      std::string formatted_log_statement;
      formatted_log_statement.append(s.data(), s.data() + s.size());

      // Add a big string to rotate the file
      std::string f;
      f.resize(1024);
      formatted_log_statement.append(f.data(), f.data() + f.size());

      rfh.write_log(LogRecord{nullptr,
                              timestamp_20230614,
                              std::string_view{},
                              std::string_view{},
                              std::string{},
                              std::string_view{},
                              LogLevel::Info,
                              "INFO",
                              "I",
                              nullptr,
                              "",
                              formatted_log_statement,
                              {}});
    }
  }

  REQUIRE(fs::exists(filename));
  REQUIRE(fs::exists(filename_1));
  REQUIRE(fs::exists(filename_2));

  // Read file and check
  std::vector<std::string> const file_contents_2 = testing::file_contents(filename_2);
  REQUIRE_EQ(testing::file_contains(file_contents_2, "Record [5]"), true);

  std::vector<std::string> const file_contents_1 = testing::file_contents(filename_1);
  REQUIRE_EQ(testing::file_contains(file_contents_1, "Record [6]"), true);

  std::vector<std::string> const file_contents = testing::file_contents(filename);
  REQUIRE_EQ(testing::file_contains(file_contents, "Record [7]"), true);

  testing::remove_file(filename);
  testing::remove_file(filename_1);
  testing::remove_file(filename_2);
}

/***/
TEST_CASE("rotating_file_sink_dateandtime_with_backup_limit_dont_overwrite_rolled_files")
{
  // e.g .2023-06-12. is the date the rotation occurred
  uint64_t const timestamp_20230612 = 1686548000000000000;
  uint64_t const timestamp_20230613 = 1686619400000000000;
  uint64_t const timestamp_20230614 = 1686710800000000000;

  fs::path const filename_1 =
    "rotating_file_sink_dateandtime_with_backup_limit_dont_overwrite_rolled_files.20230612_053320."
    "3."
    "log";
  fs::path const filename_2 =
    "rotating_file_sink_dateandtime_with_backup_limit_dont_overwrite_rolled_files.20230612_053320."
    "2."
    "log";
  fs::path const filename_3 =
    "rotating_file_sink_dateandtime_with_backup_limit_dont_overwrite_rolled_files.20230612_053320."
    "1."
    "log";
  fs::path const filename_4 =
    "rotating_file_sink_dateandtime_with_backup_limit_dont_overwrite_rolled_files.20230612_053320."
    "log";
  fs::path const filename =
    "rotating_file_sink_dateandtime_with_backup_limit_dont_overwrite_rolled_files.log";

  {
    auto rfh = RotatingFileSink{
      filename,
      []()
      {
        RotatingFileSinkConfig cfg;
        cfg.set_rotation_max_file_size(1024);
        cfg.set_rotation_naming_scheme(RotatingFileSinkConfig::RotationNamingScheme::DateAndTime);
        cfg.set_timezone(Timezone::GmtTime);
        cfg.set_max_backup_files(4);
        cfg.set_overwrite_rolled_files(false);
        cfg.set_open_mode('w');
        return cfg;
      }(),
      FileEventNotifier{},
      std::chrono::time_point<std::chrono::system_clock>(std::chrono::seconds(timestamp_20230612 / 1000000000))};

    // write some records to the file
    for (size_t i = 0; i < 4; ++i)
    {
      std::string s{"Record [" + std::to_string(i) + "]"};
      std::string formatted_log_statement;
      formatted_log_statement.append(s.data(), s.data() + s.size());

      // Add a big string to rotate the file
      std::string f;
      f.resize(1024);
      formatted_log_statement.append(f.data(), f.data() + f.size());

      rfh.write_log(LogRecord{nullptr,
                              timestamp_20230612,
                              std::string_view{},
                              std::string_view{},
                              std::string{},
                              std::string_view{},
                              LogLevel::Info,
                              "INFO",
                              "I",
                              nullptr,
                              "",
                              formatted_log_statement,
                              {}});
    }

    {
      // change the date and rotate again
      std::string s{"Record [" + std::to_string(4) + "]"};
      std::string formatted_log_statement;
      formatted_log_statement.append(s.data(), s.data() + s.size());

      // Add a big string to rotate the file
      std::string f;
      f.resize(1024);
      formatted_log_statement.append(f.data(), f.data() + f.size());

      rfh.write_log(LogRecord{nullptr,
                              timestamp_20230613,
                              std::string_view{},
                              std::string_view{},
                              std::string{},
                              std::string_view{},
                              LogLevel::Info,
                              "INFO",
                              "I",
                              nullptr,
                              "",
                              formatted_log_statement,
                              {}});
    }

    // change the date and rotate again
    for (size_t i = 5; i < 8; ++i)
    {
      std::string s{"Record [" + std::to_string(i) + "]"};
      std::string formatted_log_statement;
      formatted_log_statement.append(s.data(), s.data() + s.size());

      // Add a big string to rotate the file
      std::string f;
      f.resize(1024);
      formatted_log_statement.append(f.data(), f.data() + f.size());

      rfh.write_log(LogRecord{nullptr,
                              timestamp_20230614,
                              std::string_view{},
                              std::string_view{},
                              std::string{},
                              std::string_view{},
                              LogLevel::Info,
                              "INFO",
                              "I",
                              nullptr,
                              "",
                              formatted_log_statement,
                              {}});
    }
  }

  REQUIRE(fs::exists(filename));
  REQUIRE(fs::exists(filename_1));
  REQUIRE(fs::exists(filename_2));
  REQUIRE(fs::exists(filename_3));
  REQUIRE(fs::exists(filename_4));

  // Read file and check
  std::vector<std::string> const file_contents_1 = testing::file_contents(filename_1);
  REQUIRE_EQ(testing::file_contains(file_contents_1, "Record [0]"), true);

  std::vector<std::string> const file_contents_2 = testing::file_contents(filename_2);
  REQUIRE_EQ(testing::file_contains(file_contents_2, "Record [1]"), true);

  std::vector<std::string> const file_contents_3 = testing::file_contents(filename_3);
  REQUIRE_EQ(testing::file_contains(file_contents_3, "Record [2]"), true);

  std::vector<std::string> const file_contents_4 = testing::file_contents(filename_4);
  REQUIRE_EQ(testing::file_contains(file_contents_4, "Record [3]"), true);

  std::vector<std::string> const file_contents_5 = testing::file_contents(filename);
  REQUIRE_EQ(testing::file_contains(file_contents_5, "Record [4]"), true);
  REQUIRE_EQ(testing::file_contains(file_contents_5, "Record [5]"), true);
  REQUIRE_EQ(testing::file_contains(file_contents_5, "Record [6]"), true);
  REQUIRE_EQ(testing::file_contains(file_contents_5, "Record [7]"), true);

  testing::remove_file(filename);
  testing::remove_file(filename_1);
  testing::remove_file(filename_2);
  testing::remove_file(filename_3);
  testing::remove_file(filename_4);
}

/***/
TEST_CASE("rotating_file_sink_date_append_recovers_previous_run_files")
{
  // In append mode with the Date naming scheme, rotated files left behind by previous runs,
  // including previous days, should count towards max_backup_files instead of accumulating
  // forever across restarts (#930)
  uint64_t const timestamp_20230612 = 1686528000000000000;

  fs::path const filename_old_1 =
    "rotating_file_sink_date_append_recovers_previous_run_files.20230610.log";
  fs::path const filename_old_2 =
    "rotating_file_sink_date_append_recovers_previous_run_files.20230611.log";
  fs::path const filename_rotated =
    "rotating_file_sink_date_append_recovers_previous_run_files.20230612.log";
  fs::path const filename_rotated_1 =
    "rotating_file_sink_date_append_recovers_previous_run_files.20230612.1.log";
  fs::path const filename = "rotating_file_sink_date_append_recovers_previous_run_files.log";

  // create files simulating the previous runs
  testing::create_file(filename_old_1, "Old [0]");
  testing::create_file(filename_old_2, "Old [1]");
  testing::create_file(filename, "Old [2]");

  REQUIRE(fs::exists(filename_old_1));
  REQUIRE(fs::exists(filename_old_2));
  REQUIRE(fs::exists(filename));

  {
    auto rfh = RotatingFileSink{
      filename,
      []()
      {
        RotatingFileSinkConfig cfg;
        cfg.set_rotation_max_file_size(1024);
        cfg.set_rotation_naming_scheme(RotatingFileSinkConfig::RotationNamingScheme::Date);
        cfg.set_timezone(Timezone::GmtTime);
        cfg.set_max_backup_files(1);
        cfg.set_open_mode('a');
        return cfg;
      }(),
      FileEventNotifier{},
      std::chrono::time_point<std::chrono::system_clock>(std::chrono::seconds(timestamp_20230612 / 1000000000))};

    // the recovered files exceed max_backup_files, the oldest one is removed on startup
    REQUIRE_FALSE(fs::exists(filename_old_1));
    REQUIRE(fs::exists(filename_old_2));
    REQUIRE(fs::exists(filename));

    // write some records to the file
    for (size_t i = 0; i < 2; ++i)
    {
      std::string s{"Record [" + std::to_string(i) + "]"};
      std::string formatted_log_statement;
      formatted_log_statement.append(s.data(), s.data() + s.size());

      // Add a big string to rotate the file
      std::string f;
      f.resize(1024);
      formatted_log_statement.append(f.data(), f.data() + f.size());

      rfh.write_log(LogRecord{nullptr,
                              timestamp_20230612,
                              std::string_view{},
                              std::string_view{},
                              std::string{},
                              std::string_view{},
                              LogLevel::Info,
                              "INFO",
                              "I",
                              nullptr,
                              "",
                              formatted_log_statement,
                              {}});
    }
  }

  // each rotation displaces the oldest recovered file, keeping max_backup_files enforced
  REQUIRE(fs::exists(filename));
  REQUIRE(fs::exists(filename_rotated));
  REQUIRE_FALSE(fs::exists(filename_old_1));
  REQUIRE_FALSE(fs::exists(filename_old_2));
  REQUIRE_FALSE(fs::exists(filename_rotated_1));

  // Read file and check
  std::vector<std::string> const file_contents = testing::file_contents(filename);
  REQUIRE_EQ(testing::file_contains(file_contents, "Record [1]"), true);

  std::vector<std::string> const file_contents_rotated = testing::file_contents(filename_rotated);
  REQUIRE_EQ(testing::file_contains(file_contents_rotated, "Record [0]"), true);

  testing::remove_file(filename);
  testing::remove_file(filename_rotated);
  testing::remove_file(filename_rotated_1);
  testing::remove_file(filename_old_1);
  testing::remove_file(filename_old_2);
}

/***/
TEST_CASE("rotating_file_sink_dateandtime_append_recovers_previous_run_files")
{
  // In append mode with the DateAndTime naming scheme, rotated files left behind by previous
  // runs should count towards max_backup_files instead of accumulating forever across
  // restarts (#930)
  uint64_t const timestamp_20230612 = 1686538000000000000; // 20230612_024640
  uint64_t const timestamp_20230613 = 1686634400000000000;

  fs::path const filename_old_1 =
    "rotating_file_sink_dateandtime_append_recovers_previous_run_files.20230610_080000.1.log";
  fs::path const filename_old_2 =
    "rotating_file_sink_dateandtime_append_recovers_previous_run_files.20230610_080000.log";
  fs::path const filename_old_3 =
    "rotating_file_sink_dateandtime_append_recovers_previous_run_files.20230611_090000.log";
  fs::path const filename_rotated =
    "rotating_file_sink_dateandtime_append_recovers_previous_run_files.20230612_024640.log";
  fs::path const filename_rotated_1 =
    "rotating_file_sink_dateandtime_append_recovers_previous_run_files.20230612_024640.1.log";
  fs::path const filename = "rotating_file_sink_dateandtime_append_recovers_previous_run_files.log";

  // create files simulating the previous runs, within the same date_time suffix a greater
  // index means an older file
  testing::create_file(filename_old_1, "Old [0]");
  testing::create_file(filename_old_2, "Old [1]");
  testing::create_file(filename_old_3, "Old [2]");
  testing::create_file(filename, "Old [3]");

  REQUIRE(fs::exists(filename_old_1));
  REQUIRE(fs::exists(filename_old_2));
  REQUIRE(fs::exists(filename_old_3));
  REQUIRE(fs::exists(filename));

  {
    auto rfh = RotatingFileSink{
      filename,
      []()
      {
        RotatingFileSinkConfig cfg;
        cfg.set_rotation_max_file_size(1024);
        cfg.set_rotation_naming_scheme(RotatingFileSinkConfig::RotationNamingScheme::DateAndTime);
        cfg.set_timezone(Timezone::GmtTime);
        cfg.set_max_backup_files(2);
        cfg.set_open_mode('a');
        return cfg;
      }(),
      FileEventNotifier{},
      std::chrono::time_point<std::chrono::system_clock>(std::chrono::seconds(timestamp_20230612 / 1000000000))};

    // the recovered files exceed max_backup_files, the oldest one is removed on startup
    REQUIRE_FALSE(fs::exists(filename_old_1));
    REQUIRE(fs::exists(filename_old_2));
    REQUIRE(fs::exists(filename_old_3));
    REQUIRE(fs::exists(filename));

    {
      std::string s{"Record [0]"};
      std::string formatted_log_statement;
      formatted_log_statement.append(s.data(), s.data() + s.size());

      // Add a big string to rotate the file
      std::string f;
      f.resize(1024);
      formatted_log_statement.append(f.data(), f.data() + f.size());

      rfh.write_log(LogRecord{nullptr,
                              timestamp_20230612,
                              std::string_view{},
                              std::string_view{},
                              std::string{},
                              std::string_view{},
                              LogLevel::Info,
                              "INFO",
                              "I",
                              nullptr,
                              "",
                              formatted_log_statement,
                              {}});
    }

    {
      std::string s{"Record [1]"};
      std::string formatted_log_statement;
      formatted_log_statement.append(s.data(), s.data() + s.size());

      // Add a big string to rotate the file
      std::string f;
      f.resize(1024);
      formatted_log_statement.append(f.data(), f.data() + f.size());

      rfh.write_log(LogRecord{nullptr,
                              timestamp_20230613,
                              std::string_view{},
                              std::string_view{},
                              std::string{},
                              std::string_view{},
                              LogLevel::Info,
                              "INFO",
                              "I",
                              nullptr,
                              "",
                              formatted_log_statement,
                              {}});
    }
  }

  // each rotation displaces the oldest recovered file, keeping max_backup_files enforced
  REQUIRE(fs::exists(filename));
  REQUIRE(fs::exists(filename_rotated));
  REQUIRE(fs::exists(filename_rotated_1));
  REQUIRE_FALSE(fs::exists(filename_old_1));
  REQUIRE_FALSE(fs::exists(filename_old_2));
  REQUIRE_FALSE(fs::exists(filename_old_3));

  // Read file and check
  std::vector<std::string> const file_contents = testing::file_contents(filename);
  REQUIRE_EQ(testing::file_contains(file_contents, "Record [1]"), true);

  std::vector<std::string> const file_contents_rotated = testing::file_contents(filename_rotated);
  REQUIRE_EQ(testing::file_contains(file_contents_rotated, "Record [0]"), true);

  std::vector<std::string> const file_contents_rotated_1 = testing::file_contents(filename_rotated_1);
  REQUIRE_EQ(testing::file_contains(file_contents_rotated_1, "Old [3]"), true);

  testing::remove_file(filename);
  testing::remove_file(filename_rotated);
  testing::remove_file(filename_rotated_1);
  testing::remove_file(filename_old_1);
  testing::remove_file(filename_old_2);
  testing::remove_file(filename_old_3);
}

/***/
TEST_CASE("rotating_file_sink_dateandtime_append_recovers_previous_run_files_without_extension")
{
  // Extensionless base filenames still generate rotated names with suffixes that look like file
  // extensions to std::filesystem::path::extension(); recovery must parse them as rotation
  // suffixes instead of skipping them.
  uint64_t const timestamp_20230612 = 1686538000000000000; // 20230612_024640
  uint64_t const timestamp_20230613 = 1686634400000000000;

  fs::path const filename_old_1 =
    "rotating_file_sink_dateandtime_append_recovers_previous_run_files_without_extension.1."
    "20230610_080000";
  fs::path const filename_old_2 =
    "rotating_file_sink_dateandtime_append_recovers_previous_run_files_without_extension.20230610_"
    "080000";
  fs::path const filename_old_3 =
    "rotating_file_sink_dateandtime_append_recovers_previous_run_files_without_extension.20230611_"
    "090000";
  fs::path const filename_rotated =
    "rotating_file_sink_dateandtime_append_recovers_previous_run_files_without_extension.20230612_"
    "024640";
  fs::path const filename_rotated_1 =
    "rotating_file_sink_dateandtime_append_recovers_previous_run_files_without_extension.1."
    "20230612_024640";
  fs::path const filename =
    "rotating_file_sink_dateandtime_append_recovers_previous_run_files_without_extension";

  testing::create_file(filename_old_1, "Old [0]");
  testing::create_file(filename_old_2, "Old [1]");
  testing::create_file(filename_old_3, "Old [2]");
  testing::create_file(filename, "Old [3]");

  REQUIRE(fs::exists(filename_old_1));
  REQUIRE(fs::exists(filename_old_2));
  REQUIRE(fs::exists(filename_old_3));
  REQUIRE(fs::exists(filename));

  {
    auto rfh = RotatingFileSink{
      filename,
      []()
      {
        RotatingFileSinkConfig cfg;
        cfg.set_rotation_max_file_size(1024);
        cfg.set_rotation_naming_scheme(RotatingFileSinkConfig::RotationNamingScheme::DateAndTime);
        cfg.set_timezone(Timezone::GmtTime);
        cfg.set_max_backup_files(2);
        cfg.set_open_mode('a');
        return cfg;
      }(),
      FileEventNotifier{},
      std::chrono::time_point<std::chrono::system_clock>(std::chrono::seconds(timestamp_20230612 / 1000000000))};

    REQUIRE_FALSE(fs::exists(filename_old_1));
    REQUIRE(fs::exists(filename_old_2));
    REQUIRE(fs::exists(filename_old_3));
    REQUIRE(fs::exists(filename));

    {
      std::string s{"Record [0]"};
      std::string formatted_log_statement;
      formatted_log_statement.append(s.data(), s.data() + s.size());

      std::string f;
      f.resize(1024);
      formatted_log_statement.append(f.data(), f.data() + f.size());

      rfh.write_log(LogRecord{nullptr,
                              timestamp_20230612,
                              std::string_view{},
                              std::string_view{},
                              std::string{},
                              std::string_view{},
                              LogLevel::Info,
                              "INFO",
                              "I",
                              nullptr,
                              "",
                              formatted_log_statement,
                              {}});
    }

    {
      std::string s{"Record [1]"};
      std::string formatted_log_statement;
      formatted_log_statement.append(s.data(), s.data() + s.size());

      std::string f;
      f.resize(1024);
      formatted_log_statement.append(f.data(), f.data() + f.size());

      rfh.write_log(LogRecord{nullptr,
                              timestamp_20230613,
                              std::string_view{},
                              std::string_view{},
                              std::string{},
                              std::string_view{},
                              LogLevel::Info,
                              "INFO",
                              "I",
                              nullptr,
                              "",
                              formatted_log_statement,
                              {}});
    }
  }

  REQUIRE(fs::exists(filename));
  REQUIRE(fs::exists(filename_rotated));
  REQUIRE(fs::exists(filename_rotated_1));
  REQUIRE_FALSE(fs::exists(filename_old_1));
  REQUIRE_FALSE(fs::exists(filename_old_2));
  REQUIRE_FALSE(fs::exists(filename_old_3));

  std::vector<std::string> const file_contents = testing::file_contents(filename);
  REQUIRE_EQ(testing::file_contains(file_contents, "Record [1]"), true);

  std::vector<std::string> const file_contents_rotated = testing::file_contents(filename_rotated);
  REQUIRE_EQ(testing::file_contains(file_contents_rotated, "Record [0]"), true);

  std::vector<std::string> const file_contents_rotated_1 = testing::file_contents(filename_rotated_1);
  REQUIRE_EQ(testing::file_contains(file_contents_rotated_1, "Old [3]"), true);

  testing::remove_file(filename);
  testing::remove_file(filename_rotated);
  testing::remove_file(filename_rotated_1);
  testing::remove_file(filename_old_1);
  testing::remove_file(filename_old_2);
  testing::remove_file(filename_old_3);
}

/***/
TEST_CASE("rotating_file_sink_dateandtime_append_dont_overwrite_preserves_previous_run_files")
{
  // When overwrite_rolled_files is false, files recovered from previous runs must never be
  // deleted; instead the rotation stops and the current file keeps growing
  uint64_t const timestamp_20230612 = 1686538000000000000; // 20230612_024640

  fs::path const filename_old_1 =
    "rotating_file_sink_dateandtime_append_dont_overwrite_previous_run.20230610_080000.log";
  fs::path const filename_old_2 =
    "rotating_file_sink_dateandtime_append_dont_overwrite_previous_run.20230611_090000.log";
  fs::path const filename_rotated =
    "rotating_file_sink_dateandtime_append_dont_overwrite_previous_run.20230612_024640.log";
  fs::path const filename = "rotating_file_sink_dateandtime_append_dont_overwrite_previous_run.log";

  // create files simulating the previous runs
  testing::create_file(filename_old_1, "Old [0]");
  testing::create_file(filename_old_2, "Old [1]");
  testing::create_file(filename, "Old [2]");

  {
    auto rfh = RotatingFileSink{
      filename,
      []()
      {
        RotatingFileSinkConfig cfg;
        cfg.set_rotation_max_file_size(1024);
        cfg.set_rotation_naming_scheme(RotatingFileSinkConfig::RotationNamingScheme::DateAndTime);
        cfg.set_timezone(Timezone::GmtTime);
        cfg.set_max_backup_files(1);
        cfg.set_overwrite_rolled_files(false);
        cfg.set_open_mode('a');
        return cfg;
      }(),
      FileEventNotifier{},
      std::chrono::time_point<std::chrono::system_clock>(std::chrono::seconds(timestamp_20230612 / 1000000000))};

    // nothing is removed on startup when overwrite_rolled_files is false
    REQUIRE(fs::exists(filename_old_1));
    REQUIRE(fs::exists(filename_old_2));
    REQUIRE(fs::exists(filename));

    // write some records to the file
    for (size_t i = 0; i < 2; ++i)
    {
      std::string s{"Record [" + std::to_string(i) + "]"};
      std::string formatted_log_statement;
      formatted_log_statement.append(s.data(), s.data() + s.size());

      // Add a big string to rotate the file
      std::string f;
      f.resize(1024);
      formatted_log_statement.append(f.data(), f.data() + f.size());

      rfh.write_log(LogRecord{nullptr,
                              timestamp_20230612,
                              std::string_view{},
                              std::string_view{},
                              std::string{},
                              std::string_view{},
                              LogLevel::Info,
                              "INFO",
                              "I",
                              nullptr,
                              "",
                              formatted_log_statement,
                              {}});
    }
  }

  // the recovered files already exceed max_backup_files so the rotation stopped and everything
  // was appended to the current file, nothing was deleted
  REQUIRE(fs::exists(filename));
  REQUIRE(fs::exists(filename_old_1));
  REQUIRE(fs::exists(filename_old_2));
  REQUIRE_FALSE(fs::exists(filename_rotated));

  // Read file and check
  std::vector<std::string> const file_contents = testing::file_contents(filename);
  REQUIRE_EQ(testing::file_contains(file_contents, "Old [2]"), true);
  REQUIRE_EQ(testing::file_contains(file_contents, "Record [0]"), true);
  REQUIRE_EQ(testing::file_contains(file_contents, "Record [1]"), true);

  std::vector<std::string> const file_contents_old_1 = testing::file_contents(filename_old_1);
  REQUIRE_EQ(testing::file_contains(file_contents_old_1, "Old [0]"), true);

  std::vector<std::string> const file_contents_old_2 = testing::file_contents(filename_old_2);
  REQUIRE_EQ(testing::file_contains(file_contents_old_2, "Old [1]"), true);

  testing::remove_file(filename);
  testing::remove_file(filename_old_1);
  testing::remove_file(filename_old_2);
  testing::remove_file(filename_rotated);
}

/***/
TEST_CASE("time_rotation_minutes_rotating_file_sink_index")
{
  uint64_t const timestamp_20230612 = 1686528000000000000;

  fs::path const filename_1 = "time_rotation_minutes_rotating_file_sink_index.20230612.3.log";
  fs::path const filename_2 = "time_rotation_minutes_rotating_file_sink_index.20230612.2.log";
  fs::path const filename_3 = "time_rotation_minutes_rotating_file_sink_index.20230612.1.log";
  fs::path const filename_4 = "time_rotation_minutes_rotating_file_sink_index.20230612.log";
  fs::path const filename = "time_rotation_minutes_rotating_file_sink_index.log";

  {
    auto rfh = RotatingFileSink{
      filename,
      []()
      {
        RotatingFileSinkConfig cfg;
        cfg.set_rotation_frequency_and_interval('m', 1);
        cfg.set_rotation_naming_scheme(RotatingFileSinkConfig::RotationNamingScheme::Date);
        cfg.set_timezone(Timezone::GmtTime);
        cfg.set_open_mode('w');
        return cfg;
      }(),
      FileEventNotifier{},
      std::chrono::time_point<std::chrono::system_clock>(std::chrono::seconds(timestamp_20230612 / 1000000000))};

    uint64_t timestamp = timestamp_20230612;

    for (size_t i = 0; i < 5; ++i)
    {
      std::string s{"Record [" + std::to_string(i) + "]"};
      std::string formatted_log_statement;
      formatted_log_statement.append(s.data(), s.data() + s.size());

      // Add a big string to rotate the file
      std::string f;
      f.resize(1024);
      formatted_log_statement.append(f.data(), f.data() + f.size());

      rfh.write_log(LogRecord{nullptr,
                              timestamp,
                              std::string_view{},
                              std::string_view{},
                              std::string{},
                              std::string_view{},
                              LogLevel::Info,
                              "INFO",
                              "I",
                              nullptr,
                              "",
                              formatted_log_statement,
                              {}});

      timestamp += static_cast<uint64_t>(std::chrono::nanoseconds(std::chrono::minutes(1)).count());
    }
  }

  REQUIRE(fs::exists(filename));
  REQUIRE(fs::exists(filename_1));
  REQUIRE(fs::exists(filename_2));
  REQUIRE(fs::exists(filename_3));
  REQUIRE(fs::exists(filename_4));

  // Read file and check
  std::vector<std::string> const file_contents_1 = testing::file_contents(filename_1);
  REQUIRE_EQ(testing::file_contains(file_contents_1, "Record [0]"), true);

  std::vector<std::string> const file_contents_2 = testing::file_contents(filename_2);
  REQUIRE_EQ(testing::file_contains(file_contents_2, "Record [1]"), true);

  std::vector<std::string> const file_contents_3 = testing::file_contents(filename_3);
  REQUIRE_EQ(testing::file_contains(file_contents_3, "Record [2]"), true);

  std::vector<std::string> const file_contents_4 = testing::file_contents(filename_4);
  REQUIRE_EQ(testing::file_contains(file_contents_4, "Record [3]"), true);

  std::vector<std::string> const file_contents = testing::file_contents(filename);
  REQUIRE_EQ(testing::file_contains(file_contents, "Record [4]"), true);

  testing::remove_file(filename);
  testing::remove_file(filename_1);
  testing::remove_file(filename_2);
  testing::remove_file(filename_3);
  testing::remove_file(filename_4);
}

/***/
TEST_CASE("time_rotation_skipped_for_empty_file_dates_next_backup_from_first_record")
{
  uint64_t const timestamp_20230612 = 1686528000000000000;
  uint64_t const one_minute_ns = std::chrono::nanoseconds(std::chrono::minutes(1)).count();

  fs::path const filename = "time_rotation_skipped_for_empty_file.log";

  // Opened at 00:00, but the first record arrives at 00:10, so that backup covers 00:10 onwards
  fs::path const expected_backup = "time_rotation_skipped_for_empty_file.20230612_001000.log";
  fs::path const stale_backup = "time_rotation_skipped_for_empty_file.20230612_000000.log";

  {
    auto rfh = RotatingFileSink{
      filename,
      []()
      {
        RotatingFileSinkConfig cfg;
        cfg.set_rotation_frequency_and_interval('m', 1);
        cfg.set_rotation_naming_scheme(RotatingFileSinkConfig::RotationNamingScheme::DateAndTime);
        cfg.set_timezone(Timezone::GmtTime);
        cfg.set_open_mode('w');
        return cfg;
      }(),
      FileEventNotifier{},
      std::chrono::time_point<std::chrono::system_clock>(std::chrono::seconds(timestamp_20230612 / 1000000000))};

    rfh.write_log(LogRecord{nullptr,
                            timestamp_20230612 + 10 * one_minute_ns,
                            std::string_view{},
                            std::string_view{},
                            std::string{},
                            std::string_view{},
                            LogLevel::Info,
                            "INFO",
                            "I",
                            nullptr,
                            "",
                            "Record [0]\n",
                            {}});
    rfh.write_log(LogRecord{nullptr,
                            timestamp_20230612 + 11 * one_minute_ns,
                            std::string_view{},
                            std::string_view{},
                            std::string{},
                            std::string_view{},
                            LogLevel::Info,
                            "INFO",
                            "I",
                            nullptr,
                            "",
                            "Record [1]\n",
                            {}});
  }

  REQUIRE_FALSE(fs::exists(stale_backup));
  REQUIRE(fs::exists(expected_backup));
  REQUIRE(testing::file_contains(testing::file_contents(expected_backup), "Record [0]"));
  REQUIRE(testing::file_contains(testing::file_contents(filename), "Record [1]"));

  testing::remove_file(filename);
  testing::remove_file(expected_backup);
  testing::remove_file(stale_backup);
}

/***/
TEST_CASE("size_rotation_dates_first_backup_from_first_record")
{
  uint64_t const timestamp_20230612 = 1686528000000000000;
  uint64_t const one_day_ns = std::chrono::nanoseconds(std::chrono::hours(24)).count();

  fs::path const filename = "size_rotation_dates_first_backup_from_first_record.log";

  // Created on 2023-06-12, but the first record arrives on 2023-06-15
  fs::path const expected_backup =
    "size_rotation_dates_first_backup_from_first_record.20230615.log";
  fs::path const stale_backup = "size_rotation_dates_first_backup_from_first_record.20230612.log";

  testing::remove_file(filename);
  testing::remove_file(expected_backup);
  testing::remove_file(stale_backup);

  {
    auto rfh = RotatingFileSink{
      filename,
      []()
      {
        RotatingFileSinkConfig cfg;
        cfg.set_rotation_max_file_size(512);
        cfg.set_rotation_naming_scheme(RotatingFileSinkConfig::RotationNamingScheme::Date);
        cfg.set_timezone(Timezone::GmtTime);
        cfg.set_open_mode('w');
        return cfg;
      }(),
      FileEventNotifier{},
      std::chrono::time_point<std::chrono::system_clock>(std::chrono::seconds(timestamp_20230612 / 1000000000))};

    // Each record fills more than half of the file, so the second one rotates the first
    std::string const padding(300, 'x');

    rfh.write_log(LogRecord{nullptr,
                            timestamp_20230612 + 3 * one_day_ns,
                            std::string_view{},
                            std::string_view{},
                            std::string{},
                            std::string_view{},
                            LogLevel::Info,
                            "INFO",
                            "I",
                            nullptr,
                            "",
                            "Record [0] " + padding + "\n",
                            {}});
    rfh.write_log(LogRecord{nullptr,
                            timestamp_20230612 + 4 * one_day_ns,
                            std::string_view{},
                            std::string_view{},
                            std::string{},
                            std::string_view{},
                            LogLevel::Info,
                            "INFO",
                            "I",
                            nullptr,
                            "",
                            "Record [1] " + padding + "\n",
                            {}});
  }

  REQUIRE_FALSE(fs::exists(stale_backup));
  REQUIRE(fs::exists(expected_backup));
  REQUIRE(testing::file_contains(testing::file_contents(expected_backup), "Record [0]"));
  REQUIRE(testing::file_contains(testing::file_contents(filename), "Record [1]"));

  testing::remove_file(filename);
  testing::remove_file(expected_backup);
  testing::remove_file(stale_backup);
}

/***/
TEST_CASE("time_rotation_hours_rotating_file_sink_index")
{
  uint64_t const timestamp_20230612 = 1686528000000000000;

  fs::path const filename_1 = "time_rotation_hours_rotating_file_sink_index.20230612.1.log";
  fs::path const filename_2 = "time_rotation_hours_rotating_file_sink_index.20230612.log";
  fs::path const filename = "time_rotation_hours_rotating_file_sink_index.log";

  {
    auto rfh = RotatingFileSink{
      filename,
      []()
      {
        RotatingFileSinkConfig cfg;
        cfg.set_rotation_frequency_and_interval('h', 2);
        cfg.set_rotation_naming_scheme(RotatingFileSinkConfig::RotationNamingScheme::Date);
        cfg.set_timezone(Timezone::GmtTime);
        cfg.set_open_mode('w');
        return cfg;
      }(),
      FileEventNotifier{},
      std::chrono::time_point<std::chrono::system_clock>(std::chrono::seconds(timestamp_20230612 / 1000000000))};

    uint64_t timestamp = timestamp_20230612;

    for (size_t i = 0; i < 5; ++i)
    {
      std::string s{"Record [" + std::to_string(i) + "]"};
      std::string formatted_log_statement;
      formatted_log_statement.append(s.data(), s.data() + s.size());

      // Add a big string to rotate the file
      std::string f;
      f.resize(1024);
      formatted_log_statement.append(f.data(), f.data() + f.size());

      rfh.write_log(LogRecord{nullptr,
                              timestamp,
                              std::string_view{},
                              std::string_view{},
                              std::string{},
                              std::string_view{},
                              LogLevel::Info,
                              "INFO",
                              "I",
                              nullptr,
                              "",
                              formatted_log_statement,
                              {}});

      timestamp += static_cast<uint64_t>(std::chrono::nanoseconds(std::chrono::hours(1)).count());
    }
  }

  REQUIRE(fs::exists(filename));
  REQUIRE(fs::exists(filename_1));
  REQUIRE(fs::exists(filename_2));

  // With interval=2 hours starting at hour 0:
  //   Initial rotation fires at +2h. Records [0],[1] go to first rotated file.
  //   Next rotation fires at +4h. Records [2],[3] go to second rotated file.
  //   Record [4] stays in the current file.
  std::vector<std::string> const file_contents_1 = testing::file_contents(filename_1);
  REQUIRE_EQ(testing::file_contains(file_contents_1, "Record [0]"), true);
  REQUIRE_EQ(testing::file_contains(file_contents_1, "Record [1]"), true);

  std::vector<std::string> const file_contents_2 = testing::file_contents(filename_2);
  REQUIRE_EQ(testing::file_contains(file_contents_2, "Record [2]"), true);
  REQUIRE_EQ(testing::file_contains(file_contents_2, "Record [3]"), true);

  std::vector<std::string> const file_contents = testing::file_contents(filename);
  REQUIRE_EQ(testing::file_contains(file_contents, "Record [4]"), true);

  testing::remove_file(filename);
  testing::remove_file(filename_1);
  testing::remove_file(filename_2);
}

/***/
TEST_CASE("time_rotation_daily_at_time_rotating_file_sink_index")
{
  uint64_t const timestamp_20230612 = 1686529000000000000;

  fs::path const filename_1 = "time_rotation_daily_at_time_rotating_file_sink_index.20230612.log";
  fs::path const filename_2 = "time_rotation_daily_at_time_rotating_file_sink_index.20230613.log";
  fs::path const filename_3 = "time_rotation_daily_at_time_rotating_file_sink_index.20230614.log";
  fs::path const filename_4 = "time_rotation_daily_at_time_rotating_file_sink_index.20230615.log";
  fs::path const filename = "time_rotation_daily_at_time_rotating_file_sink_index.log";

  {
    auto rfh = RotatingFileSink{
      filename,
      []()
      {
        RotatingFileSinkConfig cfg;
        cfg.set_rotation_time_daily("08:00");
        cfg.set_rotation_naming_scheme(RotatingFileSinkConfig::RotationNamingScheme::Date);
        cfg.set_timezone(Timezone::GmtTime);
        cfg.set_open_mode('w');
        return cfg;
      }(),
      FileEventNotifier{},
      std::chrono::time_point<std::chrono::system_clock>(std::chrono::seconds(timestamp_20230612 / 1000000000))};

    uint64_t ts = timestamp_20230612;

    for (size_t i = 0; i < 5; ++i)
    {
      struct tm timeinfo;
      char buffer[80];

      // Get the timeinfo struct using std::gmtime#
      time_t timestamp = static_cast<time_t>(ts / 1000000000);
      gmtime_rs(&timestamp, &timeinfo);

      // Use std::strftime to format the date
      std::strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", &timeinfo);

      std::string s{"Record [" + std::string(buffer) + "]"};
      std::string formatted_log_statement;
      formatted_log_statement.append(s.data(), s.data() + s.size());

      // Add a big string to rotate the file
      std::string f;
      f.resize(1024);
      formatted_log_statement.append(f.data(), f.data() + f.size());

      rfh.write_log(LogRecord{nullptr,
                              ts,
                              std::string_view{},
                              std::string_view{},
                              std::string{},
                              std::string_view{},
                              LogLevel::Info,
                              "INFO",
                              "I",
                              nullptr,
                              "",
                              formatted_log_statement,
                              {}});

      ts += static_cast<uint64_t>(std::chrono::nanoseconds(std::chrono::hours(24)).count());
    }
  }

  REQUIRE(fs::exists(filename));
  REQUIRE(fs::exists(filename_1));
  REQUIRE(fs::exists(filename_2));
  REQUIRE(fs::exists(filename_3));
  REQUIRE(fs::exists(filename_4));

  // Read file and check
  std::vector<std::string> const file_contents_1 = testing::file_contents(filename_1);
  REQUIRE_EQ(testing::file_contains(file_contents_1, "Record [2023-06-12 00:16:40]"), true);

  std::vector<std::string> const file_contents_2 = testing::file_contents(filename_2);
  REQUIRE_EQ(testing::file_contains(file_contents_2, "Record [2023-06-13 00:16:40]"), true);

  std::vector<std::string> const file_contents_3 = testing::file_contents(filename_3);
  REQUIRE_EQ(testing::file_contains(file_contents_3, "Record [2023-06-14 00:16:40]"), true);

  std::vector<std::string> const file_contents_4 = testing::file_contents(filename_4);
  REQUIRE_EQ(testing::file_contains(file_contents_4, "Record [2023-06-15 00:16:40]"), true);

  std::vector<std::string> const file_contents = testing::file_contents(filename);
  REQUIRE_EQ(testing::file_contains(file_contents, "Record [2023-06-16 00:16:40]"), true);

  testing::remove_file(filename);
  testing::remove_file(filename_1);
  testing::remove_file(filename_2);
  testing::remove_file(filename_3);
  testing::remove_file(filename_4);
}

namespace
{
void set_last_write_time(fs::path const& filename, std::chrono::system_clock::time_point last_write_time)
{
  fs::last_write_time(filename,
                      fs::file_time_type::clock::now() +
                        std::chrono::duration_cast<fs::file_time_type::duration>(
                          last_write_time - std::chrono::system_clock::now()));
}

/** Creates the file of an earlier run that was last written at the given time */
void create_file_of_earlier_run(fs::path const& filename, std::chrono::system_clock::time_point last_write_time)
{
  {
    std::ofstream file{filename};
    file << "Earlier run\n";
  }

  set_last_write_time(filename, last_write_time);
}

/** Appends the records in a run that starts at the time of the first one */
void append_records(fs::path const& filename, RotatingFileSinkConfig cfg,
                    std::vector<std::pair<std::chrono::system_clock::time_point, std::string>> const& records)
{
  cfg.set_open_mode('a');

  RotatingFileSink sink{filename, cfg, FileEventNotifier{}, records.front().first};

  for (auto const& [record_time, message] : records)
  {
    write_log_statement(
      sink,
      static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(record_time.time_since_epoch()).count()),
      message);
  }
}

void append_record_with_daily_rotation(fs::path const& filename, std::string const& rotation_time,
                                       std::chrono::system_clock::time_point start_time,
                                       std::string const& message)
{
  RotatingFileSinkConfig cfg;
  cfg.set_rotation_time_daily(rotation_time);
  cfg.set_rotation_naming_scheme(RotatingFileSinkConfig::RotationNamingScheme::Date);
  cfg.set_timezone(Timezone::GmtTime);

  append_records(filename, cfg, {{start_time, message}});
}
} // namespace

/***/
TEST_CASE("time_rotation_daily_append_rotates_file_of_previous_day")
{
  // An application that is never running at midnight still gets one file per day
  fs::path const filename = "time_rotation_daily_append_rotates_file_of_previous_day.log";
  fs::path const backup = "time_rotation_daily_append_rotates_file_of_previous_day.20230101.log";

  testing::remove_file(filename);
  testing::remove_file(backup);

  // 2023-01-01 16:00:00 UTC
  std::chrono::system_clock::time_point const last_write_time{std::chrono::seconds{1672588800}};
  // 2023-01-02 09:00:00 UTC
  std::chrono::system_clock::time_point const start_time{std::chrono::seconds{1672650000}};

  create_file_of_earlier_run(filename, last_write_time);
  append_record_with_daily_rotation(filename, "00:00", start_time, "Record A\n");
  append_record_with_daily_rotation(filename, "00:00", start_time + std::chrono::minutes{5},
                                    "Record B\n");

  std::vector<std::string> const backup_contents = testing::file_contents(backup);
  REQUIRE_EQ(backup_contents.size(), 1u);
  REQUIRE_EQ(backup_contents[0], "Earlier run");

  std::vector<std::string> const file_contents = testing::file_contents(filename);
  REQUIRE_EQ(file_contents.size(), 2u);
  REQUIRE_EQ(file_contents[0], "Record A");
  REQUIRE_EQ(file_contents[1], "Record B");

  testing::remove_file(filename);
  testing::remove_file(backup);
}

/***/
TEST_CASE("time_rotation_daily_append_keeps_file_of_same_day")
{
  // Restarting before the next rotation time appends to the same file
  fs::path const filename = "time_rotation_daily_append_keeps_file_of_same_day.log";
  fs::path const backup = "time_rotation_daily_append_keeps_file_of_same_day.20230101.log";

  testing::remove_file(filename);
  testing::remove_file(backup);

  // 2023-01-01 09:00:00 UTC
  std::chrono::system_clock::time_point const last_write_time{std::chrono::seconds{1672563600}};
  // 2023-01-01 16:00:00 UTC
  std::chrono::system_clock::time_point const start_time{std::chrono::seconds{1672588800}};

  create_file_of_earlier_run(filename, last_write_time);
  append_record_with_daily_rotation(filename, "00:00", start_time, "Record A\n");
  append_record_with_daily_rotation(filename, "00:00", start_time + std::chrono::minutes{5},
                                    "Record B\n");

  REQUIRE_FALSE(fs::exists(backup));

  std::vector<std::string> const file_contents = testing::file_contents(filename);
  REQUIRE_EQ(file_contents.size(), 3u);
  REQUIRE_EQ(file_contents[0], "Earlier run");
  REQUIRE_EQ(file_contents[1], "Record A");
  REQUIRE_EQ(file_contents[2], "Record B");

  testing::remove_file(filename);
  testing::remove_file(backup);
}

/***/
TEST_CASE("time_rotation_daily_append_uses_configured_rotation_time")
{
  // The rotation at 18:30 was missed although both runs are on the same date
  fs::path const filename = "time_rotation_daily_append_uses_configured_rotation_time.log";
  fs::path const backup = "time_rotation_daily_append_uses_configured_rotation_time.20230101.log";

  testing::remove_file(filename);
  testing::remove_file(backup);

  // 2023-01-01 16:00:00 UTC
  std::chrono::system_clock::time_point const last_write_time{std::chrono::seconds{1672588800}};
  // 2023-01-01 20:00:00 UTC
  std::chrono::system_clock::time_point const start_time{std::chrono::seconds{1672603200}};

  create_file_of_earlier_run(filename, last_write_time);
  append_record_with_daily_rotation(filename, "18:30", start_time, "Record A\n");
  append_record_with_daily_rotation(filename, "18:30", start_time + std::chrono::minutes{5},
                                    "Record B\n");

  std::vector<std::string> const backup_contents = testing::file_contents(backup);
  REQUIRE_EQ(backup_contents.size(), 1u);
  REQUIRE_EQ(backup_contents[0], "Earlier run");

  std::vector<std::string> const file_contents = testing::file_contents(filename);
  REQUIRE_EQ(file_contents.size(), 2u);
  REQUIRE_EQ(file_contents[0], "Record A");
  REQUIRE_EQ(file_contents[1], "Record B");

  testing::remove_file(filename);
  testing::remove_file(backup);
}

/***/
TEST_CASE("time_rotation_hourly_append_rotates_file_of_previous_hour")
{
  // A job that starts every few minutes and never runs at the full hour still gets one file per hour
  fs::path const filename = "time_rotation_hourly_append_rotates_file_of_previous_hour.log";
  fs::path const backup = "time_rotation_hourly_append_rotates_file_of_previous_hour.1.log";

  testing::remove_file(filename);
  testing::remove_file(backup);

  RotatingFileSinkConfig cfg;
  cfg.set_rotation_frequency_and_interval('H', 1);
  cfg.set_timezone(Timezone::GmtTime);

  // 2023-01-01 09:00:00 UTC
  std::chrono::system_clock::time_point const nine{std::chrono::seconds{1672563600}};

  create_file_of_earlier_run(filename, nine + std::chrono::minutes{10});
  append_records(filename, cfg, {{nine + std::chrono::minutes{40}, "Record A\n"}});
  REQUIRE_FALSE(fs::exists(backup));

  set_last_write_time(filename, nine + std::chrono::minutes{40});
  append_records(filename, cfg, {{nine + std::chrono::minutes{70}, "Record B\n"}});

  std::vector<std::string> const backup_contents = testing::file_contents(backup);
  REQUIRE_EQ(backup_contents.size(), 2u);
  REQUIRE_EQ(backup_contents[0], "Earlier run");
  REQUIRE_EQ(backup_contents[1], "Record A");

  std::vector<std::string> const file_contents = testing::file_contents(filename);
  REQUIRE_EQ(file_contents.size(), 1u);
  REQUIRE_EQ(file_contents[0], "Record B");

  testing::remove_file(filename);
  testing::remove_file(backup);
}

/***/
TEST_CASE("time_rotation_minutely_append_keeps_schedule_after_missed_rotation")
{
  std::string const stem = "time_rotation_minutely_append_keeps_schedule_after_missed_rotation";
  fs::path const filename = stem + ".log";
  fs::path const backup_1 = stem + ".1.log";
  fs::path const backup_2 = stem + ".2.log";

  testing::remove_file(filename);
  testing::remove_file(backup_1);
  testing::remove_file(backup_2);

  RotatingFileSinkConfig cfg;
  cfg.set_rotation_frequency_and_interval('M', 15);
  cfg.set_timezone(Timezone::GmtTime);

  // 2023-01-01 09:00:00 UTC
  std::chrono::system_clock::time_point const nine{std::chrono::seconds{1672563600}};

  // The first record is written after the rotation that was missed at 09:15, the next rotation of
  // this run is at 09:35
  create_file_of_earlier_run(filename, nine);
  append_records(filename, cfg,
                 {{nine + std::chrono::minutes{20}, "Record A\n"},
                  {nine + std::chrono::minutes{34}, "Record B\n"},
                  {nine + std::chrono::minutes{35}, "Record C\n"}});

  std::vector<std::string> const backup_2_contents = testing::file_contents(backup_2);
  REQUIRE_EQ(backup_2_contents.size(), 1u);
  REQUIRE_EQ(backup_2_contents[0], "Earlier run");

  std::vector<std::string> const backup_1_contents = testing::file_contents(backup_1);
  REQUIRE_EQ(backup_1_contents.size(), 2u);
  REQUIRE_EQ(backup_1_contents[0], "Record A");
  REQUIRE_EQ(backup_1_contents[1], "Record B");

  std::vector<std::string> const file_contents = testing::file_contents(filename);
  REQUIRE_EQ(file_contents.size(), 1u);
  REQUIRE_EQ(file_contents[0], "Record C");

  testing::remove_file(filename);
  testing::remove_file(backup_1);
  testing::remove_file(backup_2);
}

/***/
TEST_CASE("time_rotation_hourly_append_when_local_time_skips_an_hour")
{
#if defined(_WIN32)
  // The name of the time zone this test sets is not supported
  return;
#else
  // Greenland changed its standard time on 2023-03-25 and skipped the hour from 22:00. That is the
  // next full hour of a file last written at 21:35, and mktime() fails for it
  char const* const current_tz = std::getenv("TZ");
  bool const had_previous_tz = current_tz != nullptr;
  std::string const previous_tz = had_previous_tz ? current_tz : "";

  setenv("TZ", "America/Nuuk", 1);
  tzset();

  fs::path const filename = "time_rotation_hourly_append_when_local_time_skips_an_hour.log";
  fs::path const backup = "time_rotation_hourly_append_when_local_time_skips_an_hour.1.log";

  testing::remove_file(filename);
  testing::remove_file(backup);

  RotatingFileSinkConfig cfg;
  cfg.set_rotation_frequency_and_interval('H', 1);
  cfg.set_timezone(Timezone::LocalTime);

  // 2023-03-26 00:35:00 UTC
  std::chrono::system_clock::time_point const last_write_time{std::chrono::seconds{1679790900}};

  create_file_of_earlier_run(filename, last_write_time);
  append_records(filename, cfg, {{last_write_time + std::chrono::hours{1}, "Record A\n"}});

  std::vector<std::string> const backup_contents = testing::file_contents(backup);
  std::vector<std::string> const file_contents = testing::file_contents(filename);

  testing::remove_file(filename);
  testing::remove_file(backup);

  if (had_previous_tz)
  {
    setenv("TZ", previous_tz.c_str(), 1);
  }
  else
  {
    unsetenv("TZ");
  }

  tzset();

  REQUIRE_EQ(backup_contents.size(), 1u);
  REQUIRE_EQ(backup_contents[0], "Earlier run");
  REQUIRE_EQ(file_contents.size(), 1u);
  REQUIRE_EQ(file_contents[0], "Record A");
#endif
}

/***/
TEST_CASE("max_size_and_time_rotation_daily_at_time_rotating_file_sink_index")
{
  uint64_t const timestamp_20230612 = 1686529000000000000;

  fs::path const filename_1 =
    "max_size_and_time_rotation_daily_at_time_rotating_file_sink_index.20230612.2.log";
  fs::path const filename_2 =
    "max_size_and_time_rotation_daily_at_time_rotating_file_sink_index.20230612.1.log";
  fs::path const filename_3 =
    "max_size_and_time_rotation_daily_at_time_rotating_file_sink_index.20230612.log";
  fs::path const filename_4 =
    "max_size_and_time_rotation_daily_at_time_rotating_file_sink_index.20230613.log";
  fs::path const filename = "max_size_and_time_rotation_daily_at_time_rotating_file_sink_index.log";

  {
    auto rfh = RotatingFileSink{
      filename,
      []()
      {
        RotatingFileSinkConfig cfg;
        cfg.set_rotation_time_daily("08:00");
        cfg.set_rotation_max_file_size(1024);
        cfg.set_rotation_naming_scheme(RotatingFileSinkConfig::RotationNamingScheme::Date);
        cfg.set_timezone(Timezone::GmtTime);
        cfg.set_open_mode('w');
        return cfg;
      }(),
      FileEventNotifier{},
      std::chrono::time_point<std::chrono::system_clock>(std::chrono::seconds(timestamp_20230612 / 1000000000))};

    uint64_t ts = timestamp_20230612;

    {
      struct tm timeinfo;
      char buffer[80];

      // Get the timeinfo struct using std::gmtime
      time_t timestamp = static_cast<time_t>(ts / 1000000000);
      gmtime_rs(&timestamp, &timeinfo);

      // Use std::strftime to format the date
      std::strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", &timeinfo);

      std::string s{"Record [0 " + std::string(buffer) + "]"};
      std::string formatted_log_statement;
      formatted_log_statement.append(s.data(), s.data() + s.size());

      rfh.write_log(LogRecord{nullptr,
                              ts,
                              std::string_view{},
                              std::string_view{},
                              std::string{},
                              std::string_view{},
                              LogLevel::Info,
                              "INFO",
                              "I",
                              nullptr,
                              "",
                              formatted_log_statement,
                              {}});
    }

    {
      struct tm timeinfo;
      char buffer[80];

      // Get the timeinfo struct using std::gmtime#
      time_t timestamp = static_cast<time_t>(ts / 1000000000);
      gmtime_rs(&timestamp, &timeinfo);

      // Use std::strftime to format the date
      std::strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", &timeinfo);

      std::string s{"Record [1 " + std::string(buffer) + "]"};
      std::string formatted_log_statement;
      formatted_log_statement.append(s.data(), s.data() + s.size());

      // Add a big string to rotate the file
      std::string f;
      f.resize(1024);
      formatted_log_statement.append(f.data(), f.data() + f.size());

      rfh.write_log(LogRecord{nullptr,
                              ts,
                              std::string_view{},
                              std::string_view{},
                              std::string{},
                              std::string_view{},
                              LogLevel::Info,
                              "INFO",
                              "I",
                              nullptr,
                              "",
                              formatted_log_statement,
                              {}});
    }

    for (size_t i = 2; i < 4; ++i)
    {
      struct tm timeinfo;
      char buffer[80];

      // Get the timeinfo struct using std::gmtime#
      time_t timestamp = static_cast<time_t>(ts / 1000000000);
      gmtime_rs(&timestamp, &timeinfo);

      // Use std::strftime to format the date
      std::strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", &timeinfo);

      std::string s{"Record [" + std::to_string(i) + " " + std::string(buffer) + "]"};
      std::string formatted_log_statement;
      formatted_log_statement.append(s.data(), s.data() + s.size());

      rfh.write_log(LogRecord{nullptr,
                              ts,
                              std::string_view{},
                              std::string_view{},
                              std::string{},
                              std::string_view{},
                              LogLevel::Info,
                              "INFO",
                              "I",
                              nullptr,
                              "",
                              formatted_log_statement,
                              {}});

      ts += static_cast<uint64_t>(std::chrono::nanoseconds(std::chrono::hours(24)).count());
    }

    {
      struct tm timeinfo;
      char buffer[80];

      // Get the timeinfo struct using std::gmtime#
      time_t timestamp = static_cast<time_t>(ts / 1000000000);
      gmtime_rs(&timestamp, &timeinfo);

      // Use std::strftime to format the date
      std::strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", &timeinfo);

      std::string s{"Record [4 " + std::string(buffer) + "]"};
      std::string formatted_log_statement;
      formatted_log_statement.append(s.data(), s.data() + s.size());

      // Add a big string to rotate the file
      std::string f;
      f.resize(1024);
      formatted_log_statement.append(f.data(), f.data() + f.size());

      rfh.write_log(LogRecord{nullptr,
                              ts,
                              std::string_view{},
                              std::string_view{},
                              std::string{},
                              std::string_view{},
                              LogLevel::Info,
                              "INFO",
                              "I",
                              nullptr,
                              "",
                              formatted_log_statement,
                              {}});
    }
  }

  REQUIRE(fs::exists(filename));
  REQUIRE(fs::exists(filename_1));
  REQUIRE(fs::exists(filename_2));
  REQUIRE(fs::exists(filename_3));
  REQUIRE(fs::exists(filename_4));

  // Read file and check
  std::vector<std::string> const file_contents_1 = testing::file_contents(filename_1);
  REQUIRE_EQ(testing::file_contains(file_contents_1, "Record [0 2023-06-12 00:16:40]"), true);

  std::vector<std::string> const file_contents_2 = testing::file_contents(filename_2);
  REQUIRE_EQ(testing::file_contains(file_contents_2, "Record [1 2023-06-12 00:16:40]"), true);

  std::vector<std::string> const file_contents_3 = testing::file_contents(filename_3);
  REQUIRE_EQ(testing::file_contains(file_contents_3, "Record [2 2023-06-12 00:16:40]"), true);

  std::vector<std::string> const file_contents_4 = testing::file_contents(filename_4);
  REQUIRE_EQ(testing::file_contains(file_contents_4, "Record [3 2023-06-13 00:16:40]"), true);

  std::vector<std::string> const file_contents = testing::file_contents(filename);
  REQUIRE_EQ(testing::file_contains(file_contents, "Record [4 2023-06-14 00:16:40]"), true);

  testing::remove_file(filename);
  testing::remove_file(filename_1);
  testing::remove_file(filename_2);
  testing::remove_file(filename_3);
  testing::remove_file(filename_4);
}

/***/
TEST_CASE("rotating_file_sink_index_dont_remove_unrelated_files")
{
  fs::path const filename = "rotating_file_sink_index_dont_remove_unrelated_files.log";
  fs::path const filename_1 = "rotating_file_sink_index_dont_remove_unrelated_files.1.log";
  fs::path const filename_2 = "rotating_file_sink_index_dont_remove_unrelated_files.2.log";
  fs::path const filename_3 = "rotating_file_sink_index_dont_remove_unrelated_files.3.log";
  fs::path const filename_yaml = "rotating_file_sink_index_dont_remove_unrelated_files.yaml";
  fs::path const filename_other = "config_rotating_file_sink_index_dont_remove_unrelated_files";

  // create all files simulating the previous run
  testing::create_file(filename, "Existing [2]");
  testing::create_file(filename_1, "Existing [1]");
  testing::create_file(filename_2, "Existing [0]");
  testing::create_file(filename_3, "Existing [-1]");
  testing::create_file(filename_yaml, "YAML config");
  testing::create_file(filename_other, "YAML config");

  REQUIRE(fs::exists(filename));
  REQUIRE(fs::exists(filename_1));
  REQUIRE(fs::exists(filename_2));
  REQUIRE(fs::exists(filename_3));
  REQUIRE(fs::exists(filename_yaml));
  REQUIRE(fs::exists(filename_other));

  {
    auto rfh = RotatingFileSink{filename,
                                []()
                                {
                                  RotatingFileSinkConfig cfg;
                                  cfg.set_remove_old_files(true);
                                  cfg.set_rotation_max_file_size(1024);
                                  cfg.set_open_mode('w');
                                  return cfg;
                                }(),
                                FileEventNotifier{}};

    REQUIRE(!fs::exists(filename_1));
    REQUIRE(!fs::exists(filename_2));
    REQUIRE(!fs::exists(filename_3));
    REQUIRE(fs::exists(filename_yaml));
    REQUIRE(fs::exists(filename_other));

    // write some records to the file
    for (size_t i = 0; i < 4; ++i)
    {
      std::string s{"Record [" + std::to_string(i) + "]"};
      std::string formatted_log_statement;
      formatted_log_statement.append(s.data(), s.data() + s.size());

      // Add a big string to rotate the file
      std::string f;
      f.resize(1024);
      formatted_log_statement.append(f.data(), f.data() + f.size());

      rfh.write_log(LogRecord{nullptr,
                              0,
                              std::string_view{},
                              std::string_view{},
                              std::string{},
                              std::string_view{},
                              LogLevel::Info,
                              "INFO",
                              "I",
                              nullptr,
                              "",
                              formatted_log_statement,
                              {}});
    }
  }

  REQUIRE(fs::exists(filename));
  REQUIRE(fs::exists(filename_1));
  REQUIRE(fs::exists(filename_2));
  REQUIRE(fs::exists(filename_3));

  // Read file and check
  std::vector<std::string> const file_contents = testing::file_contents(filename);
  REQUIRE_EQ(testing::file_contains(file_contents, "Record [3]"), true);

  std::vector<std::string> const file_contents_1 = testing::file_contents(filename_1);
  REQUIRE_EQ(testing::file_contains(file_contents_1, "Record [2]"), true);

  std::vector<std::string> const file_contents_2 = testing::file_contents(filename_2);
  REQUIRE_EQ(testing::file_contains(file_contents_2, "Record [1]"), true);

  std::vector<std::string> const file_contents_3 = testing::file_contents(filename_3);
  REQUIRE_EQ(testing::file_contains(file_contents_3, "Record [0]"), true);

  testing::remove_file(filename);
  testing::remove_file(filename_1);
  testing::remove_file(filename_2);
  testing::remove_file(filename_3);
  testing::remove_file(filename_yaml);
  testing::remove_file(filename_other);
}

/***/
TEST_CASE("rotating_file_sink_invalid_params")
{
  fs::path const filename = "rotating_file_sink_invalid_params.log";
#if !defined(QUILL_NO_EXCEPTIONS)
  REQUIRE_THROWS(RotatingFileSink{filename, []()
                                  {
                                    RotatingFileSinkConfig cfg;
                                    cfg.set_rotation_max_file_size(128);
                                    cfg.set_open_mode('w');
                                    return cfg;
                                  }()});
#endif

  REQUIRE_FALSE(fs::exists(filename));

#if !defined(QUILL_NO_EXCEPTIONS)
  REQUIRE_THROWS(RotatingFileSink{filename, []()
                                  {
                                    RotatingFileSinkConfig cfg;
                                    cfg.set_rotation_frequency_and_interval('Z', 123);
                                    cfg.set_open_mode('w');
                                    return cfg;
                                  }()});
#endif

  REQUIRE_FALSE(fs::exists(filename));

#if !defined(QUILL_NO_EXCEPTIONS)
  REQUIRE_THROWS(RotatingFileSink{filename, []()
                                  {
                                    RotatingFileSinkConfig cfg;
                                    cfg.set_rotation_frequency_and_interval('M', 0);
                                    cfg.set_open_mode('w');
                                    return cfg;
                                  }()});
#endif

  REQUIRE_FALSE(fs::exists(filename));
}

/***/
TEST_CASE("rotating_file_sink_date_append_mode")
{
  fs::path const filename_base = "rotating_file_sink_date_append_mode.log";
  uint32_t iter{0};
  uint64_t const timestamp_20230612 = 1686528000000000000;

  auto make_sink = [&](uint64_t ts)
  {
    return RotatingFileSink{
      filename_base,
      []()
      {
        quill::RotatingFileSinkConfig cfg;
        cfg.set_open_mode('a');
        cfg.set_timezone(quill::Timezone::GmtTime);
        cfg.set_filename_append_option(quill::FilenameAppendOption::StartDate);
        cfg.set_rotation_max_file_size(512);
        cfg.set_max_backup_files(7);
        return cfg;
      }(),
      FileEventNotifier{},
      std::chrono::time_point<std::chrono::system_clock>(std::chrono::seconds(ts / 1000000000))};
  };

  auto write_records = [&](RotatingFileSink& rfh, uint32_t iter_id)
  {
    for (size_t i = 0; i < 100; ++i)
    {
      std::string s{"Record [" + std::to_string(iter_id) + "][" + std::to_string(i) + "]"};
      std::string formatted_log_statement = s + "\n";
      rfh.write_log(LogRecord{nullptr,
                              0,
                              std::string_view{},
                              std::string_view{},
                              std::string{},
                              std::string_view{},
                              LogLevel::Info,
                              "INFO",
                              "I",
                              nullptr,
                              "",
                              formatted_log_statement,
                              {}});
    }
  };

  auto read_all_records = [&](std::vector<fs::path> const& files)
  {
    std::vector<std::string> all;
    for (auto const& f : files)
    {
      if (fs::exists(f))
      {
        auto contents = testing::file_contents(f);
        all.insert(all.end(), contents.begin(), contents.end());
      }
    }
    return all;
  };

  auto filter_records = [&](std::vector<std::string> const& all, uint32_t iter_id)
  {
    std::vector<std::string> result;
    std::string prefix = "Record [" + std::to_string(iter_id) + "][";
    for (auto const& rec : all)
    {
      if (rec.rfind(prefix, 0) == 0) // starts with prefix
      {
        result.push_back(rec);
      }
    }
    return result;
  };

  auto verify_records_exist = [&](std::vector<std::string> const& records, uint32_t iter_id, uint32_t count)
  {
    REQUIRE_EQ(records.size(), count);
    for (uint32_t j = 0; j < count; ++j)
    {
      std::string expected_record =
        "Record [" + std::to_string(iter_id) + "][" + std::to_string(j) + "]";
      REQUIRE_EQ(std::count(records.begin(), records.end(), expected_record), 1);
    }
  };

  // Run 0
  {
    auto rfh = make_sink(timestamp_20230612);
    write_records(rfh, iter);
    iter++;
  }

  // Collect all existing files after run 0
  std::vector<fs::path> run0_files;
  std::string base_pattern = filename_base.stem().string() + "_20230612";

  // Add the main file
  fs::path main_file = base_pattern + ".log";
  if (fs::exists(main_file))
  {
    run0_files.push_back(main_file);
  }

  // Add numbered backup files that exist after run 0
  for (int i = 1; i <= 10; ++i)
  {
    fs::path backup_file = base_pattern + "." + std::to_string(i) + ".log";
    if (fs::exists(backup_file))
    {
      run0_files.push_back(backup_file);
    }
  }

  {
    auto all = read_all_records(run0_files);
    auto iter0 = filter_records(all, 0);

    REQUIRE_EQ(all.size(), 100);
    REQUIRE_EQ(iter0.size(), all.size());
  }

  // Run 1 (Recovery)
  {
    auto rfh = make_sink(timestamp_20230612);
    write_records(rfh, iter);
    iter++;
  }

  // Collect all existing files after run 1
  std::vector<fs::path> run1_files;
  std::string run1_pattern = filename_base.stem().string() + "_20230612";

  // Add the main file
  fs::path run1_main_file = run1_pattern + ".log";
  if (fs::exists(run1_main_file))
  {
    run1_files.push_back(run1_main_file);
  }

  // Add numbered backup files that exist after run 1
  for (int i = 1; i <= 10; ++i)
  { // Check more files than expected to be thorough
    fs::path backup_file = run1_pattern + "." + std::to_string(i) + ".log";
    if (fs::exists(backup_file))
    {
      run1_files.push_back(backup_file);
    }
  }

  {
    auto all = read_all_records(run1_files);
    auto iter0 = filter_records(all, 0);
    auto iter1 = filter_records(all, 1);

    REQUIRE_GE(iter1.size(), 100);
    REQUIRE_GE(all.size(), 200);
  }

  // Run 2
  {
    auto rfh = make_sink(timestamp_20230612);
    write_records(rfh, iter);
    iter++;
  }

  // Collect all existing files with the date pattern
  std::vector<fs::path> all_files;
  std::string run2_pattern = filename_base.stem().string() + "_20230612";

  // Add the main file
  fs::path run2_main_file = run2_pattern + ".log";
  if (fs::exists(run2_main_file))
  {
    all_files.push_back(run2_main_file);
  }

  // Add numbered backup files (check more than max_backup_files to catch any extra files)
  for (int i = 1; i <= 10; ++i)
  {
    fs::path backup_file = run2_pattern + "." + std::to_string(i) + ".log";
    if (fs::exists(backup_file))
    {
      all_files.push_back(backup_file);
    }
  }

  // Verify we don't exceed max_backup_files (7 + 1 main = 8 total max)
  fs::path filename_8 = run2_pattern + ".8.log";
  REQUIRE_FALSE(fs::exists(filename_8)); // max_backup_files = 7

  {
    auto all = read_all_records(all_files);

    // Due to backup file limit (7), older files may be deleted.
    auto iter0 = filter_records(all, 0);
    auto iter1 = filter_records(all, 1);
    auto iter2 = filter_records(all, 2);

    // The most recent iterations (1 and 2) should be complete
    verify_records_exist(iter1, 1, 100);
    verify_records_exist(iter2, 2, 100);

    // Records from iteration 0 may be partially lost due to backup file limit
    // but iteration 2 (most recent) should always be complete
    REQUIRE_GE(all.size(), 250);
    REQUIRE_LE(all.size(), 300);
  }

  // Clean up all files with the date pattern, regardless of test success/failure
  std::string final_cleanup_pattern = filename_base.stem().string() + "_20230612";
  fs::path final_cleanup_main = final_cleanup_pattern + ".log";
  testing::remove_file(final_cleanup_main);

  for (int i = 1; i <= 15; ++i)
  {
    fs::path final_backup_file = final_cleanup_pattern + "." + std::to_string(i) + ".log";
    testing::remove_file(final_backup_file);
  }
}

/***/
TEST_CASE("rotating_file_sink_retries_removing_locked_backups_without_renaming_them")
{
#if !defined(_WIN32)
  return;
#else
  using Scheme = RotatingFileSinkConfig::RotationNamingScheme;
  struct Backups
  {
    Scheme scheme;
    char const* oldest;
    char const* middle;
    char const* newest;
  };

  static constexpr Backups cases[] = {
    {Scheme::Index, "app.3.log", "app.2.log", "app.1.log"},
    {Scheme::Date, "app.20000101.log", "app.20000102.log", "app.20230612.log"},
    {Scheme::Date, "app.20230612.2.log", "app.20230612.1.log", "app.20230612.log"},
    {Scheme::DateAndTime, "app.20230612_000000.2.log", "app.20230612_000000.1.log",
     "app.20230612_000000.log"}};

  fs::path const dir{"rotating_file_sink_locked_backup"};
  auto const start = std::chrono::system_clock::time_point{std::chrono::seconds{1686528000}};
  uint64_t constexpr timestamp = 1'686'528'000'000'000'000ull;

  for (auto const& backups : cases)
  {
    CAPTURE(backups.oldest);
    fs::remove_all(dir);
    fs::create_directories(dir);
    fs::path const oldest = dir / backups.oldest;
    std::ofstream{oldest} << "first";
    std::ofstream{dir / backups.middle} << "second";
    std::ofstream{dir / backups.newest} << "third";

    RotatingFileSinkConfig cfg;
    cfg.set_open_mode('a');
    cfg.set_timezone(Timezone::GmtTime);
    cfg.set_rotation_naming_scheme(backups.scheme);
    cfg.set_rotation_max_file_size(512);
    cfg.set_max_backup_files(1);

    // The limit fell from three backups to one. A reader prevents deleting the oldest,
    // but rotation only needs the name freed by deleting the middle backup.
    HANDLE const reader = ::CreateFileW(oldest.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                        nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    REQUIRE(reader != INVALID_HANDLE_VALUE);
    {
      RotatingFileSink sink{dir / "app.log", cfg, FileEventNotifier{}, start};
      write_log_statement(sink, timestamp, std::string(400, 'A'));
      write_log_statement(sink, timestamp, std::string(400, 'B'));
      ::CloseHandle(reader);
      CHECK_EQ(read_file_bytes(oldest), "first");
      CHECK_FALSE(fs::exists(dir / backups.middle));
      CHECK_EQ(read_file_bytes(dir / backups.newest), std::string(400, 'A'));

      write_log_statement(sink, timestamp, std::string(400, 'C'));
      CHECK_FALSE(fs::exists(oldest));
      CHECK_EQ(read_file_bytes(dir / backups.newest), std::string(400, 'B'));
    }
    CHECK_EQ(read_file_bytes(dir / "app.log"), std::string(400, 'C'));
    fs::remove_all(dir);
  }
#endif
}

/***/
TEST_CASE("rotating_file_sink_skips_unrelated_native_windows_filename")
{
#if defined(_WIN32)
  fs::path const directory{"rotating_sink_native_filenames"};
  fs::create_directories(directory);
  fs::path const unrelated{directory / (std::wstring{L"unrelated_"} + static_cast<wchar_t>(0xD800) + L".txt")};
  HANDLE const file{::CreateFileW(unrelated.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                                  FILE_ATTRIBUTE_NORMAL, nullptr)};
  if (file == INVALID_HANDLE_VALUE)
  {
    // Some filesystems reject an unpaired UTF-16 surrogate in a filename.
    fs::remove(directory);
    return;
  }
  ::CloseHandle(file);

  fs::path const filename{directory / "ordinary.log"};
  {
    RotatingFileSink sink{filename, RotatingFileSinkConfig{}};
    REQUIRE(fs::exists(filename));
    REQUIRE(fs::exists(unrelated));
  }
  fs::remove(filename);
  fs::remove(unrelated);
  fs::remove(directory);
#endif
}

/***/
TEST_CASE("rotating_file_sink_windows_dev_null_discards_output")
{
#if defined(_WIN32)
  FileEventNotifier notifier;
  notifier.before_open = [](fs::path const&) { FAIL("The null sink should never open a file"); };
  RotatingFileSink sink{"/dev/null", RotatingFileSinkConfig{}, notifier};
  REQUIRE(sink.is_null());

  LogRecord record;
  record.log_statement = "Discarded";
  sink.write_log(record);
  sink.flush_sink(SinkFlushReason::Final);
#endif
}

/***/
TEST_CASE("rotating_file_sink_preserves_four_gib_at_startup")
{
  // Only a 32-bit build, where size_t is 32 bits, would misread this file size
#if defined(_WIN32)
  fs::path const filename{"rotating_file_sink_four_gib.log"};
  fs::path const backup{"rotating_file_sink_four_gib.1.log"};
  constexpr uint64_t file_size{1ull << 32};
  HANDLE const file{::CreateFileW(filename.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                                  FILE_ATTRIBUTE_NORMAL, nullptr)};
  REQUIRE(file != INVALID_HANDLE_VALUE);

  DWORD returned{0};
  LARGE_INTEGER end{};
  end.QuadPart = static_cast<LONGLONG>(file_size);
  bool const sparse{::DeviceIoControl(file, FSCTL_SET_SPARSE, nullptr, 0, nullptr, 0, &returned, nullptr) != 0};
  bool const resized{sparse && ::SetFilePointerEx(file, end, nullptr, FILE_BEGIN) && ::SetEndOfFile(file)};
  ::CloseHandle(file);
  if (!sparse)
  {
    // Avoid allocating 4 GiB on a filesystem without sparse files.
    fs::remove(filename);
    return;
  }
  REQUIRE(resized);

  RotatingFileSinkConfig config;
  config.set_open_mode('w');
  config.set_rotation_max_file_size(1024);
  config.set_rotation_on_creation(true);
  {
    RotatingFileSink sink{filename, config};
    REQUIRE_EQ(fs::file_size(backup), file_size);
    REQUIRE_EQ(fs::file_size(filename), 0u);
  }

  fs::remove(filename);
  fs::remove(backup);
#endif
}

/***/
TEST_CASE("rotating_file_sink_rotation_on_creation_enabled")
{
  // Test that when rotation_on_creation is enabled, an existing non-empty file gets rotated on creation
  fs::path const filename = "rotating_file_sink_rotation_on_creation_enabled.log";
  fs::path const filename_1 = "rotating_file_sink_rotation_on_creation_enabled.1.log";

  // First, create a file with some content
  {
    auto rfh = RotatingFileSink{filename,
                                []()
                                {
                                  RotatingFileSinkConfig cfg;
                                  cfg.set_rotation_max_file_size(1024);
                                  cfg.set_rotation_on_creation(false);
                                  cfg.set_open_mode('w');
                                  return cfg;
                                }(),
                                FileEventNotifier{}};

    std::string s{"Initial Record"};
    std::string formatted_log_statement;
    formatted_log_statement.append(s.data(), s.data() + s.size());

    rfh.write_log(LogRecord{nullptr,
                            0,
                            std::string_view{},
                            std::string_view{},
                            std::string{},
                            std::string_view{},
                            LogLevel::Info,
                            "INFO",
                            "I",
                            nullptr,
                            "",
                            formatted_log_statement,
                            {}});
  }

  REQUIRE(fs::exists(filename));
  REQUIRE_FALSE(fs::exists(filename_1));

  // Now create a new sink with rotation_on_creation enabled
  {
    auto rfh = RotatingFileSink{filename,
                                []()
                                {
                                  RotatingFileSinkConfig cfg;
                                  cfg.set_rotation_max_file_size(1024);
                                  cfg.set_rotation_on_creation(true);
                                  cfg.set_open_mode('a');
                                  return cfg;
                                }(),
                                FileEventNotifier{}};

    // The existing file should have been rotated to .1
    REQUIRE(fs::exists(filename_1));

    // Write a new record to the main file
    std::string s{"New Record"};
    std::string formatted_log_statement;
    formatted_log_statement.append(s.data(), s.data() + s.size());

    rfh.write_log(LogRecord{nullptr,
                            0,
                            std::string_view{},
                            std::string_view{},
                            std::string{},
                            std::string_view{},
                            LogLevel::Info,
                            "INFO",
                            "I",
                            nullptr,
                            "",
                            formatted_log_statement,
                            {}});
  }

  // Verify the rotated file contains the initial record
  std::vector<std::string> const file_contents_1 = testing::file_contents(filename_1);
  REQUIRE_EQ(testing::file_contains(file_contents_1, "Initial Record"), true);

  // Verify the main file contains the new record
  std::vector<std::string> const file_contents = testing::file_contents(filename);
  REQUIRE_EQ(testing::file_contains(file_contents, "New Record"), true);

  testing::remove_file(filename);
  testing::remove_file(filename_1);
}

/***/
TEST_CASE("rotating_file_sink_rotation_on_creation_with_date_naming")
{
  // Test rotation_on_creation with Date naming scheme
  fs::path const filename = "rotating_file_sink_rotation_on_creation_date.log";
  fs::path const filename_dated = "rotating_file_sink_rotation_on_creation_date.20230612.log";

  std::chrono::system_clock::time_point const start_time =
    std::chrono::system_clock::time_point{std::chrono::seconds{1686528000}}; // 2023-06-12 00:00:00

  // First, create a file with some content
  {
    auto rfh = RotatingFileSink{
      filename,
      []()
      {
        RotatingFileSinkConfig cfg;
        cfg.set_rotation_max_file_size(1024);
        cfg.set_timezone(quill::Timezone::GmtTime);
        cfg.set_rotation_naming_scheme(RotatingFileSinkConfig::RotationNamingScheme::Date);
        cfg.set_rotation_on_creation(false);
        cfg.set_open_mode('w');
        return cfg;
      }(),
      FileEventNotifier{}, start_time};

    std::string s{"Initial Record"};
    std::string formatted_log_statement;
    formatted_log_statement.append(s.data(), s.data() + s.size());

    rfh.write_log(LogRecord{nullptr,
                            0,
                            std::string_view{},
                            std::string_view{},
                            std::string{},
                            std::string_view{},
                            LogLevel::Info,
                            "INFO",
                            "I",
                            nullptr,
                            "",
                            formatted_log_statement,
                            {}});
  }

  REQUIRE(fs::exists(filename));
  REQUIRE_FALSE(fs::exists(filename_dated));

  // Now create a new sink with rotation_on_creation enabled
  {
    auto rfh = RotatingFileSink{
      filename,
      []()
      {
        RotatingFileSinkConfig cfg;
        cfg.set_rotation_max_file_size(1024);
        cfg.set_timezone(quill::Timezone::GmtTime);
        cfg.set_rotation_naming_scheme(RotatingFileSinkConfig::RotationNamingScheme::Date);
        cfg.set_rotation_on_creation(true);
        cfg.set_open_mode('a');
        return cfg;
      }(),
      FileEventNotifier{}, start_time};

    // The existing file should have been rotated with date suffix
    REQUIRE(fs::exists(filename_dated));
    REQUIRE(fs::exists(filename));

    // Write a new record to the main file
    std::string s{"New Record"};
    std::string formatted_log_statement;
    formatted_log_statement.append(s.data(), s.data() + s.size());

    rfh.write_log(LogRecord{nullptr,
                            0,
                            std::string_view{},
                            std::string_view{},
                            std::string{},
                            std::string_view{},
                            LogLevel::Info,
                            "INFO",
                            "I",
                            nullptr,
                            "",
                            formatted_log_statement,
                            {}});
  }

  // Verify the rotated file contains the initial record
  std::vector<std::string> const file_contents_1 = testing::file_contents(filename_dated);
  REQUIRE_EQ(testing::file_contains(file_contents_1, "Initial Record"), true);

  // Verify the main file contains the new record
  std::vector<std::string> const file_contents = testing::file_contents(filename);
  REQUIRE_EQ(testing::file_contains(file_contents, "New Record"), true);

  testing::remove_file(filename);
  testing::remove_file(filename_dated);
}

/***/
TEST_CASE("rotating_file_sink_rotation_on_creation_dateandtime_same_second_restarts")
{
  // Runs in "w" mode do not track the backups of earlier runs, and runs that start within the
  // same second produce the same DateAndTime backup name. Rotation must not replace that backup,
  // and the newest backup must keep index 0, which append-mode recovery treats as the newest.
  fs::path const filename = "rotating_file_sink_rotation_on_creation_dateandtime_same_second.log";
  fs::path const newest_backup =
    "rotating_file_sink_rotation_on_creation_dateandtime_same_second.20230612_000000.log";
  fs::path const oldest_backup =
    "rotating_file_sink_rotation_on_creation_dateandtime_same_second.20230612_000000.1.log";

  testing::remove_file(filename);
  testing::remove_file(newest_backup);
  testing::remove_file(oldest_backup);

  std::chrono::system_clock::time_point const start_time =
    std::chrono::system_clock::time_point{std::chrono::seconds{1686528000}}; // 2023-06-12 00:00:00

  for (size_t run = 1; run <= 3; ++run)
  {
    auto rfh = RotatingFileSink{
      filename,
      []()
      {
        RotatingFileSinkConfig cfg;
        cfg.set_rotation_max_file_size(1024);
        cfg.set_timezone(quill::Timezone::GmtTime);
        cfg.set_rotation_naming_scheme(RotatingFileSinkConfig::RotationNamingScheme::DateAndTime);
        cfg.set_rotation_on_creation(true);
        cfg.set_open_mode('w');
        return cfg;
      }(),
      FileEventNotifier{}, start_time};

    std::string const formatted_log_statement{"Run " + std::to_string(run) + "\n"};
    rfh.write_log(LogRecord{nullptr,
                            0,
                            std::string_view{},
                            std::string_view{},
                            std::string{},
                            std::string_view{},
                            LogLevel::Info,
                            "INFO",
                            "I",
                            nullptr,
                            "",
                            formatted_log_statement,
                            {}});
  }

  REQUIRE(testing::file_contains(testing::file_contents(newest_backup), "Run 2"));
  REQUIRE(testing::file_contains(testing::file_contents(oldest_backup), "Run 1"));
  REQUIRE(testing::file_contains(testing::file_contents(filename), "Run 3"));

  // Recovery in append mode keeps the newest backup when it enforces the backup limit
  {
    auto rfh = RotatingFileSink{
      filename,
      []()
      {
        RotatingFileSinkConfig cfg;
        cfg.set_rotation_max_file_size(1024);
        cfg.set_timezone(quill::Timezone::GmtTime);
        cfg.set_rotation_naming_scheme(RotatingFileSinkConfig::RotationNamingScheme::DateAndTime);
        cfg.set_max_backup_files(1);
        cfg.set_open_mode('a');
        return cfg;
      }(),
      FileEventNotifier{}, start_time};
  }

  REQUIRE(testing::file_contains(testing::file_contents(newest_backup), "Run 2"));
  REQUIRE_FALSE(fs::exists(oldest_backup));
  REQUIRE(testing::file_contains(testing::file_contents(filename), "Run 3"));

  testing::remove_file(filename);
  testing::remove_file(newest_backup);
  testing::remove_file(oldest_backup);
}

/***/
TEST_CASE(
  "rotating_file_sink_rotation_on_creation_dateandtime_same_second_restarts_at_backup_limit")
{
  // A backup left by an earlier run within the same second counts towards max_backup_files. With
  // overwrite_rolled_files disabled, reaching the limit must keep that backup and append to the
  // current file instead of rotating
  fs::path const filename = "rotating_file_sink_rotation_on_creation_dateandtime_backup_limit.log";
  fs::path const backup =
    "rotating_file_sink_rotation_on_creation_dateandtime_backup_limit.20230612_000000.log";
  fs::path const second_backup =
    "rotating_file_sink_rotation_on_creation_dateandtime_backup_limit.20230612_000000.1.log";

  testing::remove_file(filename);
  testing::remove_file(backup);
  testing::remove_file(second_backup);

  std::chrono::system_clock::time_point const start_time =
    std::chrono::system_clock::time_point{std::chrono::seconds{1686528000}}; // 2023-06-12 00:00:00

  for (size_t run = 1; run <= 3; ++run)
  {
    auto rfh = RotatingFileSink{
      filename,
      []()
      {
        RotatingFileSinkConfig cfg;
        cfg.set_rotation_max_file_size(1024);
        cfg.set_timezone(quill::Timezone::GmtTime);
        cfg.set_rotation_naming_scheme(RotatingFileSinkConfig::RotationNamingScheme::DateAndTime);
        cfg.set_rotation_on_creation(true);
        cfg.set_max_backup_files(1);
        cfg.set_overwrite_rolled_files(false);
        cfg.set_open_mode('w');
        return cfg;
      }(),
      FileEventNotifier{}, start_time};

    std::string const formatted_log_statement{"Run " + std::to_string(run) + "\n"};
    rfh.write_log(LogRecord{nullptr,
                            0,
                            std::string_view{},
                            std::string_view{},
                            std::string{},
                            std::string_view{},
                            LogLevel::Info,
                            "INFO",
                            "I",
                            nullptr,
                            "",
                            formatted_log_statement,
                            {}});
  }

  std::vector<std::string> const backup_contents = testing::file_contents(backup);
  REQUIRE_EQ(backup_contents.size(), 1u);
  REQUIRE_EQ(backup_contents[0], "Run 1");
  REQUIRE_FALSE(fs::exists(second_backup));

  std::vector<std::string> const file_contents = testing::file_contents(filename);
  REQUIRE_EQ(file_contents.size(), 2u);
  REQUIRE_EQ(file_contents[0], "Run 2");
  REQUIRE_EQ(file_contents[1], "Run 3");

  testing::remove_file(filename);
  testing::remove_file(backup);
  testing::remove_file(second_backup);
}

/***/
TEST_CASE("rotating_file_sink_dateandtime_does_not_rename_a_directory_named_like_a_backup")
{
  fs::path const filename = "rotating_file_sink_dateandtime_directory.log";
  fs::path const backup_name = "rotating_file_sink_dateandtime_directory.20230612_000000.log";
  fs::path const renamed_directory =
    "rotating_file_sink_dateandtime_directory.20230612_000000.1.log";
  fs::path const file_in_directory = backup_name / "kept.txt";

  std::error_code ec;
  fs::remove_all(backup_name, ec);
  fs::remove_all(renamed_directory, ec);
  testing::remove_file(filename);

  // A directory with the name that the backup of this run gets, and the log file of an earlier run
  fs::create_directory(backup_name);
  testing::create_file(file_in_directory, "Kept");
  testing::create_file(filename, "Previous run");

  std::chrono::system_clock::time_point const start_time =
    std::chrono::system_clock::time_point{std::chrono::seconds{1686528000}}; // 2023-06-12 00:00:00

  {
    auto rfh = RotatingFileSink{
      filename,
      []()
      {
        RotatingFileSinkConfig cfg;
        cfg.set_rotation_max_file_size(1024);
        cfg.set_timezone(quill::Timezone::GmtTime);
        cfg.set_rotation_naming_scheme(RotatingFileSinkConfig::RotationNamingScheme::DateAndTime);
        cfg.set_rotation_on_creation(true);
        cfg.set_open_mode('w');
        return cfg;
      }(),
      FileEventNotifier{}, start_time};
  }

  // The directory is not a backup of the sink: it is not renamed to make room for one
  REQUIRE(fs::is_directory(backup_name));
  REQUIRE(testing::file_contains(testing::file_contents(file_in_directory), "Kept"));
  REQUIRE_FALSE(fs::exists(renamed_directory));

  // The log file cannot be rotated to that name, so it is kept with its content
  REQUIRE(testing::file_contains(testing::file_contents(filename), "Previous run"));

  fs::remove_all(backup_name, ec);
  testing::remove_file(filename);
}

/***/
TEST_CASE("rotating_file_sink_dateandtime_removes_every_backup_over_a_lowered_limit")
{
  fs::path const filename = "rotating_file_sink_dateandtime_lowered_limit.log";
  fs::path const backup = "rotating_file_sink_dateandtime_lowered_limit.20230612_000000.log";
  fs::path const backup_1 = "rotating_file_sink_dateandtime_lowered_limit.20230612_000000.1.log";
  fs::path const backup_2 = "rotating_file_sink_dateandtime_lowered_limit.20230612_000000.2.log";
  fs::path const backup_3 = "rotating_file_sink_dateandtime_lowered_limit.20230612_000000.3.log";

  for (fs::path const& file : {filename, backup, backup_1, backup_2, backup_3})
  {
    testing::remove_file(file);
  }

  // Three earlier runs that started in the same second left their backups, and the last run its log file
  testing::create_file(backup_2, "Run 1");
  testing::create_file(backup_1, "Run 2");
  testing::create_file(backup, "Run 3");
  testing::create_file(filename, "Run 4");

  std::chrono::system_clock::time_point const start_time =
    std::chrono::system_clock::time_point{std::chrono::seconds{1686528000}}; // 2023-06-12 00:00:00

  // This run starts in that second as well, with a limit of one backup. Rotating its log file
  // tracks all three backups, as they have the name of the new one
  {
    auto rfh = RotatingFileSink{
      filename,
      []()
      {
        RotatingFileSinkConfig cfg;
        cfg.set_rotation_max_file_size(1024);
        cfg.set_timezone(quill::Timezone::GmtTime);
        cfg.set_rotation_naming_scheme(RotatingFileSinkConfig::RotationNamingScheme::DateAndTime);
        cfg.set_rotation_on_creation(true);
        cfg.set_max_backup_files(1);
        cfg.set_open_mode('w');
        return cfg;
      }(),
      FileEventNotifier{}, start_time};
  }

  // Only the newest backup is left
  REQUIRE(testing::file_contains(testing::file_contents(backup), "Run 4"));
  REQUIRE_FALSE(fs::exists(backup_1));
  REQUIRE_FALSE(fs::exists(backup_2));
  REQUIRE_FALSE(fs::exists(backup_3));

  for (fs::path const& file : {filename, backup, backup_1, backup_2, backup_3})
  {
    testing::remove_file(file);
  }
}

TEST_CASE("rotating_file_sink_dateandtime_local_time_repeated_hour")
{
#if defined(_WIN32)
  // The POSIX TZ rule this test sets is not supported
  return;
#else
  // Local time repeats one hour when daylight saving time ends, so a backup of the second pass
  // gets the name of a backup of the first pass. Rotation must shift the earlier backup to index
  // 1 and keep rotating afterwards.
  std::string previous_tz;
  bool had_previous_tz = false;
  char const* const current_tz = std::getenv("TZ");

  if (current_tz)
  {
    previous_tz = current_tz;
    had_previous_tz = true;
  }

  setenv("TZ", "EST5EDT,M3.2.0/2,M11.1.0/2", 1);
  tzset();

  // 2025-11-02 04:45:00 UTC is 00:45:00 EDT. Local time goes from 01:59:59 EDT to 01:00:00 EST
  uint64_t constexpr start_time_s = 1762058700ull;
  uint64_t constexpr start_time_ns = start_time_s * 1'000'000'000ull;
  uint64_t constexpr half_hour_ns = 1800ull * 1'000'000'000ull;

  std::string const stem = "rotating_file_sink_dateandtime_local_time_repeated_hour";
  fs::path const filename = stem + ".log";
  std::vector<std::string> const backups = {
    stem + ".20251102_010000.log", stem + ".20251102_011500.log", stem + ".20251102_011500.1.log",
    stem + ".20251102_014500.log", stem + ".20251102_014500.1.log"};

  testing::remove_file(filename);

  for (std::string const& backup : backups)
  {
    testing::remove_file(backup);
  }

  {
    auto rfh = RotatingFileSink{
      filename,
      []()
      {
        RotatingFileSinkConfig cfg;
        cfg.set_rotation_frequency_and_interval('m', 30);
        cfg.set_timezone(quill::Timezone::LocalTime);
        cfg.set_rotation_naming_scheme(RotatingFileSinkConfig::RotationNamingScheme::DateAndTime);
        cfg.set_open_mode('w');
        return cfg;
      }(),
      FileEventNotifier{}, std::chrono::system_clock::time_point{std::chrono::seconds{start_time_s}}};

    // Record 0 at 01:00 EDT, then one record at each rotation: 01:15 EDT, 01:45 EDT, 01:15 EST,
    // 01:45 EST and 02:15 EST
    for (uint64_t i = 0; i < 6; ++i)
    {
      uint64_t const timestamp =
        (i == 0) ? (start_time_ns + (half_hour_ns / 2)) : (start_time_ns + (i * half_hour_ns));
      std::string const formatted_log_statement{"Record [" + std::to_string(i) + "]\n"};

      rfh.write_log(LogRecord{nullptr,
                              timestamp,
                              std::string_view{},
                              std::string_view{},
                              std::string{},
                              std::string_view{},
                              LogLevel::Info,
                              "INFO",
                              "I",
                              nullptr,
                              "",
                              formatted_log_statement,
                              {}});
    }
  }

  REQUIRE(testing::file_contains(testing::file_contents(backups[0]), "Record [0]"));
  REQUIRE(testing::file_contains(testing::file_contents(backups[2]), "Record [1]"));
  REQUIRE(testing::file_contains(testing::file_contents(backups[4]), "Record [2]"));
  REQUIRE(testing::file_contains(testing::file_contents(backups[1]), "Record [3]"));
  REQUIRE(testing::file_contains(testing::file_contents(backups[3]), "Record [4]"));

  std::vector<std::string> const file_contents = testing::file_contents(filename);
  REQUIRE_EQ(file_contents.size(), 1u);
  REQUIRE_EQ(file_contents[0], "Record [5]");

  testing::remove_file(filename);

  for (std::string const& backup : backups)
  {
    testing::remove_file(backup);
  }

  if (had_previous_tz)
  {
    setenv("TZ", previous_tz.c_str(), 1);
  }
  else
  {
    unsetenv("TZ");
  }

  tzset();
#endif
}

TEST_CASE("rotating_file_sink_cleanup_preserves_unrelated_prefix_files")
{
  fs::path const dir = "rotating_file_sink_cleanup_preserves_unrelated_prefix_files";
  fs::path const filename = dir / "app.log";
  fs::path const rotated_filename = dir / "app.1.log";
  fs::path const unrelated_filename = dir / "app.backup.log";
  fs::path const unrelated_numeric_prefix_filename = dir / "app.123.backup.log";
  fs::path const unrelated_alt_suffix_filename = dir / "app.not.log";

  std::error_code ec;
  fs::remove_all(dir, ec);
  REQUIRE_FALSE(ec);
  fs::create_directories(dir, ec);
  REQUIRE_FALSE(ec);

  testing::create_file(rotated_filename, "previous rotated file\n");
  testing::create_file(unrelated_filename, "must survive startup cleanup\n");
  testing::create_file(unrelated_numeric_prefix_filename, "must also survive startup cleanup\n");
  testing::create_file(unrelated_alt_suffix_filename,
                       "must also survive alternate suffix startup cleanup\n");

#if !defined(_WIN32)
  fs::path const unrelated_link_target = dir / "other.9.log";
  fs::path const owned_link = dir / "app.9.log";
  testing::create_file(unrelated_link_target, "keep the target of an owned backup symlink\n");
  std::error_code link_error;
  fs::create_symlink(unrelated_link_target.filename(), owned_link, link_error);
#endif

  REQUIRE(fs::exists(rotated_filename));
  REQUIRE(fs::exists(unrelated_filename));
  REQUIRE(fs::exists(unrelated_numeric_prefix_filename));
  REQUIRE(fs::exists(unrelated_alt_suffix_filename));

  {
    auto rfh = RotatingFileSink{
      filename,
      []()
      {
        RotatingFileSinkConfig cfg;
        cfg.set_rotation_max_file_size(1024);
        cfg.set_rotation_naming_scheme(RotatingFileSinkConfig::RotationNamingScheme::Index);
        cfg.set_remove_old_files(true);
        cfg.set_open_mode('w');
        return cfg;
      }(),
      FileEventNotifier{}};

    REQUIRE(fs::exists(filename));
  }

  REQUIRE_FALSE(fs::exists(rotated_filename));
#if !defined(_WIN32)
  REQUIRE(fs::exists(unrelated_link_target));
#endif
  REQUIRE(fs::exists(unrelated_filename));
  REQUIRE(fs::exists(unrelated_numeric_prefix_filename));
  REQUIRE(fs::exists(unrelated_alt_suffix_filename));

  fs::remove_all(dir, ec);
  REQUIRE_FALSE(ec);
}

TEST_CASE("rotating_file_sink_date_cleanup_preserves_unrelated_prefix_files")
{
  fs::path const dir = "rotating_file_sink_date_cleanup_preserves_unrelated_prefix_files";
  fs::path const filename = dir / "app.log";
  fs::path const rotated_filename = dir / "app.20230612.log";
  fs::path const rotated_indexed_filename = dir / "app.20230612.1.log";
  fs::path const unrelated_filename = dir / "app.backup.log";
  fs::path const unrelated_date_like_filename = dir / "app.20230612.backup.log";
  fs::path const unrelated_alt_suffix_filename = dir / "app.not.log";

  std::error_code ec;
  fs::remove_all(dir, ec);
  REQUIRE_FALSE(ec);
  fs::create_directories(dir, ec);
  REQUIRE_FALSE(ec);

  testing::create_file(rotated_filename, "previous rotated file\n");
  testing::create_file(rotated_indexed_filename, "previous indexed rotated file\n");
  testing::create_file(unrelated_filename, "must survive startup cleanup\n");
  testing::create_file(unrelated_date_like_filename, "must also survive startup cleanup\n");
  testing::create_file(unrelated_alt_suffix_filename,
                       "must also survive alternate suffix startup cleanup\n");

  REQUIRE(fs::exists(rotated_filename));
  REQUIRE(fs::exists(rotated_indexed_filename));
  REQUIRE(fs::exists(unrelated_filename));
  REQUIRE(fs::exists(unrelated_date_like_filename));
  REQUIRE(fs::exists(unrelated_alt_suffix_filename));

  {
    auto rfh = RotatingFileSink{
      filename,
      []()
      {
        RotatingFileSinkConfig cfg;
        cfg.set_rotation_max_file_size(1024);
        cfg.set_rotation_naming_scheme(RotatingFileSinkConfig::RotationNamingScheme::Date);
        cfg.set_timezone(Timezone::GmtTime);
        cfg.set_remove_old_files(true);
        cfg.set_open_mode('w');
        return cfg;
      }(),
      FileEventNotifier{},
      std::chrono::time_point<std::chrono::system_clock>(std::chrono::seconds{1686528000})};

    REQUIRE(fs::exists(filename));
  }

  REQUIRE_FALSE(fs::exists(rotated_filename));
  REQUIRE_FALSE(fs::exists(rotated_indexed_filename));
  REQUIRE(fs::exists(unrelated_filename));
  REQUIRE(fs::exists(unrelated_date_like_filename));
  REQUIRE(fs::exists(unrelated_alt_suffix_filename));

  fs::remove_all(dir, ec);
  REQUIRE_FALSE(ec);
}

TEST_CASE("rotating_file_sink_partial_rename_failure_corrupts_metadata")
{
  // After a partial rotation failure (some renames succeed, one fails midway),
  // _created_files metadata is left inconsistent: entries for successfully-renamed
  // files have updated indices, but the rotation was aborted. The metadata no
  // longer matches the expected pre-rotation state.
  fs::path const filename = "partial_rename_failure_metadata.log";
  fs::path const filename_1 = "partial_rename_failure_metadata.1.log";
  fs::path const filename_2 = "partial_rename_failure_metadata.2.log";
  fs::path const filename_3 = "partial_rename_failure_metadata.3.log";

  testing::remove_file(filename);
  testing::remove_file(filename_1);
  testing::remove_file(filename_2);
  testing::remove_file(filename_3);

  auto rfh = PartialFailingRenameRotatingFileSink{filename,
                                                  []()
                                                  {
                                                    RotatingFileSinkConfig cfg;
                                                    cfg.set_rotation_max_file_size(1024);
                                                    cfg.set_open_mode('w');
                                                    return cfg;
                                                  }(),
                                                  FileEventNotifier{}};

  auto write_record = [&](std::string const& msg)
  {
    std::string formatted_log_statement;
    formatted_log_statement.append(msg);
    std::string padding;
    padding.resize(1024);
    formatted_log_statement.append(padding);
    rfh.write_log(LogRecord{nullptr,
                            0,
                            std::string_view{},
                            std::string_view{},
                            std::string{},
                            std::string_view{},
                            LogLevel::Info,
                            "INFO",
                            "I",
                            nullptr,
                            "",
                            formatted_log_statement,
                            {}});
  };

  // Create 3 rotated files: base.log, base.1.log, base.2.log
  write_record("Record_A");
  write_record("Record_B");
  write_record("Record_C");

  REQUIRE_EQ(rfh.created_files().size(), 3);
  REQUIRE_EQ(rfh.created_files()[0].index, 0);
  REQUIRE_EQ(rfh.created_files()[1].index, 1);
  REQUIRE_EQ(rfh.created_files()[2].index, 2);

  // Fail the 2nd rename call during the next rotation.
  // Loop iterates rbegin->rend:
  //   1st rename: .2 -> .3 (succeeds)
  //   2nd rename: .1 -> .2 (FAILS, loop breaks)
  // Rotation aborted: completed renames are undone (.3 -> .2), base.log reopened.
  rfh.set_fail_on_call(2);
  rfh.reset_rename_count();
  write_record("Record_D");

  // After the fix, the undo logic restores .3 back to .2, so on-disk state
  // is unchanged from before the failed rotation (except base.log has Record_D appended).
  REQUIRE(fs::exists(filename));
  REQUIRE(fs::exists(filename_1));
  REQUIRE(fs::exists(filename_2));
  REQUIRE_FALSE(fs::exists(filename_3));

  REQUIRE_EQ(rfh.created_files().size(), 3);

  // Metadata should be unchanged from pre-rotation state since the rotation was rolled back.
  CHECK_EQ(rfh.created_files()[0].index, 0);
  CHECK_EQ(rfh.created_files()[1].index, 1);
  CHECK_EQ(rfh.created_files()[2].index, 2);

  testing::remove_file(filename);
  testing::remove_file(filename_1);
  testing::remove_file(filename_2);
  testing::remove_file(filename_3);
}

/***/
TEST_CASE("rotating_file_sink_keeps_backups_when_rollback_fails")
{
  fs::path const dir{"rotating_file_sink_failed_rollback"};
  fs::remove_all(dir);

  RotatingFileSinkConfig cfg;
  cfg.set_rotation_max_file_size(512);
  cfg.set_max_backup_files(20);
  cfg.set_overwrite_rolled_files(false);

  {
    PartialFailingRenameRotatingFileSink sink{dir / "app.log", cfg};

    for (char value : std::string_view{"ABCDE"})
    {
      write_log_statement(sink, 0, std::string(400, value));
    }

    // A reader holds .1, and another opens the new .3 after .4, .3 and .2 moved up.
    // Moving .1 to .2 and undoing .3 to .2 and .4 to .3 would all fail. Undoing
    // .5 to .4 would then overwrite B.
    sink.reset_rename_count();
    sink.set_fail_on_call(4, 3);
    write_log_statement(sink, 0, std::string(400, 'F'));
    REQUIRE_EQ(read_file_bytes(dir / "app.4.log"), std::string(400, 'B'));

    // Both readers have left. The next rotation must still know about .5.
    sink.set_fail_on_call(0);
    sink.expire_rotation_retry_interval();
    write_log_statement(sink, 0, std::string(400, 'G'));
  }

  CHECK_EQ(read_file_bytes(dir / "app.6.log"), std::string(400, 'A'));
  CHECK_EQ(read_file_bytes(dir / "app.5.log"), std::string(400, 'B'));
  CHECK_EQ(read_file_bytes(dir / "app.4.log"), std::string(400, 'C'));
  CHECK_EQ(read_file_bytes(dir / "app.2.log"), std::string(400, 'D'));
  CHECK_EQ(read_file_bytes(dir / "app.1.log"), std::string(400, 'E') + std::string(400, 'F'));
  CHECK_EQ(read_file_bytes(dir / "app.log"), std::string(400, 'G'));
  fs::remove_all(dir);
}

/***/
TEST_CASE("rotating_file_sink_rotates_after_backup_is_removed_externally")
{
  fs::path const filename = "rotating_file_sink_backup_removed_externally.log";
  auto backup = [](uint32_t index)
  {
    return fs::path{"rotating_file_sink_backup_removed_externally." + std::to_string(index) +
                    ".log"};
  };

  for (uint32_t i = 1; i <= 6; ++i)
  {
    testing::remove_file(backup(i));
  }

  {
    auto rfh = RotatingFileSink{filename,
                                []()
                                {
                                  RotatingFileSinkConfig cfg;
                                  cfg.set_rotation_max_file_size(1024);
                                  cfg.set_open_mode('w');
                                  return cfg;
                                }(),
                                FileEventNotifier{}};

    auto write_record = [&rfh](std::string const& msg)
    {
      std::string formatted_log_statement{msg};
      formatted_log_statement.append(600, 'x');
      formatted_log_statement.push_back('\n');
      rfh.write_log(LogRecord{nullptr,
                              0,
                              std::string_view{},
                              std::string_view{},
                              std::string{},
                              std::string_view{},
                              LogLevel::Info,
                              "INFO",
                              "I",
                              nullptr,
                              "",
                              formatted_log_statement,
                              {}});
    };

    for (size_t i = 0; i < 4; ++i)
    {
      write_record("Record_" + std::to_string(i));
    }

    REQUIRE(fs::exists(backup(3)));

    // e.g. a cron job compresses or deletes the oldest backup while the sink is running
    testing::remove_file(backup(3));

    for (size_t i = 4; i < 7; ++i)
    {
      write_record("Record_" + std::to_string(i));
      REQUIRE_LE(fs::file_size(filename), 1024u);
    }
  }

  std::vector<std::string> const file_contents = testing::file_contents(filename);
  REQUIRE(testing::file_contains(file_contents, "Record_6"));
  REQUIRE_EQ(file_contents.size(), 1);

  testing::remove_file(filename);
  for (uint32_t i = 1; i <= 6; ++i)
  {
    testing::remove_file(backup(i));
  }
}

/***/
TEST_CASE("rotating_file_sink_date_scheme_rotates_after_backups_are_removed_externally")
{
  // 2023-06-12 and 2023-06-13 at midnight GMT
  uint64_t const timestamp_20230612 = 1686528000000000000;
  uint64_t const timestamp_20230613 = 1686614400000000000;

  fs::path const filename = "rotating_file_sink_date_backup_removed_externally.log";
  fs::path const backup_20230612 = "rotating_file_sink_date_backup_removed_externally.20230612.log";
  fs::path const backup_20230612_1 =
    "rotating_file_sink_date_backup_removed_externally.20230612.1.log";
  fs::path const backup_20230612_2 =
    "rotating_file_sink_date_backup_removed_externally.20230612.2.log";
  fs::path const backup_20230613 = "rotating_file_sink_date_backup_removed_externally.20230613.log";
  fs::path const backup_20230613_1 =
    "rotating_file_sink_date_backup_removed_externally.20230613.1.log";

  for (fs::path const& backup :
       {backup_20230612, backup_20230612_1, backup_20230612_2, backup_20230613, backup_20230613_1})
  {
    testing::remove_file(backup);
  }

  {
    auto rfh = RotatingFileSink{
      filename,
      []()
      {
        RotatingFileSinkConfig cfg;
        cfg.set_rotation_max_file_size(1024);
        cfg.set_rotation_naming_scheme(RotatingFileSinkConfig::RotationNamingScheme::Date);
        cfg.set_timezone(Timezone::GmtTime);
        cfg.set_open_mode('w');
        return cfg;
      }(),
      FileEventNotifier{},
      std::chrono::time_point<std::chrono::system_clock>(std::chrono::seconds(timestamp_20230612 / 1000000000))};

    // Each record fills more than half of the size limit, so every record after the first rotates
    auto write_record = [&rfh](std::string const& msg, uint64_t timestamp)
    {
      std::string formatted_log_statement{msg};
      formatted_log_statement.append(600, 'x');
      formatted_log_statement.push_back('\n');
      rfh.write_log(LogRecord{nullptr,
                              timestamp,
                              std::string_view{},
                              std::string_view{},
                              std::string{},
                              std::string_view{},
                              LogLevel::Info,
                              "INFO",
                              "I",
                              nullptr,
                              "",
                              formatted_log_statement,
                              {}});
    };

    for (size_t i = 0; i < 3; ++i)
    {
      write_record("Record_" + std::to_string(i), timestamp_20230612);
    }

    REQUIRE(fs::exists(backup_20230612_1));

    // A backup that the next rotation renames, as it has the date of that rotation
    testing::remove_file(backup_20230612_1);

    write_record("Record_3", timestamp_20230612);
    REQUIRE(fs::exists(backup_20230612_1));

    write_record("Record_4", timestamp_20230613);
    REQUIRE(fs::exists(backup_20230612_2));

    // A backup with another date than the next rotation, which does not rename it
    testing::remove_file(backup_20230612_2);

    write_record("Record_5", timestamp_20230613);
    write_record("Record_6", timestamp_20230613);
    REQUIRE(fs::exists(backup_20230613_1));
  }

  std::vector<std::string> const file_contents = testing::file_contents(filename);
  REQUIRE(testing::file_contains(file_contents, "Record_6"));
  REQUIRE_EQ(file_contents.size(), 1);

  testing::remove_file(filename);
  for (fs::path const& backup :
       {backup_20230612, backup_20230612_1, backup_20230612_2, backup_20230613, backup_20230613_1})
  {
    testing::remove_file(backup);
  }
}

/***/
TEST_CASE("rotating_file_sink_index_append_ignores_files_with_an_index_it_does_not_write")
{
  fs::path const filename = "rotating_file_sink_index_append_stray_index.log";
  fs::path const backup_1 = "rotating_file_sink_index_append_stray_index.1.log";
  fs::path const backup_2 = "rotating_file_sink_index_append_stray_index.2.log";
  fs::path const backup_3 = "rotating_file_sink_index_append_stray_index.3.log";

  // The sink numbers its backups from 1 without leading zeros, so these are not its backups, e.g.
  // files that another tool wrote next to the log file
  fs::path const stray_zero = "rotating_file_sink_index_append_stray_index.0.log";
  fs::path const stray_zero_padded = "rotating_file_sink_index_append_stray_index.01.log";

  // An index that no rotation reaches: one more wraps to zero, the name of the log file
  fs::path const stray_max = "rotating_file_sink_index_append_stray_index.4294967295.log";

  for (fs::path const& file : {filename, backup_1, backup_2, backup_3, stray_zero, stray_zero_padded, stray_max})
  {
    testing::remove_file(file);
  }

  // The files of a previous run and the stray files
  testing::create_file(filename, "Previous_run");
  testing::create_file(backup_1, "Previous_backup");
  testing::create_file(stray_zero, "Stray_zero");
  testing::create_file(stray_zero_padded, "Stray_zero_padded");
  testing::create_file(stray_max, "Stray_max");

  {
    auto rfh = RotatingFileSink{filename,
                                []()
                                {
                                  RotatingFileSinkConfig cfg;
                                  cfg.set_rotation_max_file_size(1024);
                                  cfg.set_open_mode('a');
                                  return cfg;
                                }(),
                                FileEventNotifier{}};

    // Each record fills more than half of the size limit, so every record after the first rotates
    auto write_record = [&rfh](std::string const& msg)
    {
      std::string formatted_log_statement{msg};
      formatted_log_statement.append(600, 'x');
      formatted_log_statement.push_back('\n');
      rfh.write_log(LogRecord{nullptr,
                              0,
                              std::string_view{},
                              std::string_view{},
                              std::string{},
                              std::string_view{},
                              LogLevel::Info,
                              "INFO",
                              "I",
                              nullptr,
                              "",
                              formatted_log_statement,
                              {}});
    };

    for (size_t i = 0; i < 3; ++i)
    {
      write_record("Record_" + std::to_string(i));
    }
  }

  // The sink rotated twice
  std::vector<std::string> const file_contents = testing::file_contents(filename);
  REQUIRE_EQ(file_contents.size(), 1);
  REQUIRE(testing::file_contains(file_contents, "Record_2"));

  std::vector<std::string> const backup_1_contents = testing::file_contents(backup_1);
  REQUIRE_EQ(backup_1_contents.size(), 1);
  REQUIRE(testing::file_contains(backup_1_contents, "Record_1"));

  std::vector<std::string> const backup_2_contents = testing::file_contents(backup_2);
  REQUIRE(testing::file_contains(backup_2_contents, "Previous_run"));
  REQUIRE(testing::file_contains(backup_2_contents, "Record_0"));

  REQUIRE(testing::file_contains(testing::file_contents(backup_3), "Previous_backup"));

  // and left the stray files as they were
  REQUIRE(testing::file_contains(testing::file_contents(stray_zero), "Stray_zero"));
  REQUIRE(testing::file_contains(testing::file_contents(stray_zero_padded), "Stray_zero_padded"));
  REQUIRE(testing::file_contains(testing::file_contents(stray_max), "Stray_max"));

  for (fs::path const& file : {filename, backup_1, backup_2, backup_3, stray_zero, stray_zero_padded, stray_max})
  {
    testing::remove_file(file);
  }
}

/***/
TEST_CASE("rotating_file_sink_index_append_does_not_track_a_directory_named_like_a_backup")
{
  fs::path const filename = "rotating_file_sink_index_append_directory.log";
  fs::path const backup_name = "rotating_file_sink_index_append_directory.1.log";
  fs::path const renamed_directory = "rotating_file_sink_index_append_directory.2.log";
  fs::path const file_in_directory = backup_name / "kept.txt";

  std::error_code ec;
  fs::remove_all(backup_name, ec);
  fs::remove_all(renamed_directory, ec);
  testing::remove_file(filename);

  // A directory with the name of the first backup, and the log file of an earlier run
  fs::create_directory(backup_name);
  testing::create_file(file_in_directory, "Kept");
  testing::create_file(filename, "Previous_run");

  {
    auto rfh = RotatingFileSink{filename,
                                []()
                                {
                                  RotatingFileSinkConfig cfg;
                                  cfg.set_rotation_max_file_size(1024);
                                  cfg.set_open_mode('a');
                                  return cfg;
                                }(),
                                FileEventNotifier{}};

    // Each record fills more than half of the size limit, so the second one rotates
    for (size_t i = 0; i < 2; ++i)
    {
      std::string formatted_log_statement{"Record_" + std::to_string(i)};
      formatted_log_statement.append(600, 'x');
      formatted_log_statement.push_back('\n');
      rfh.write_log(LogRecord{nullptr,
                              0,
                              std::string_view{},
                              std::string_view{},
                              std::string{},
                              std::string_view{},
                              LogLevel::Info,
                              "INFO",
                              "I",
                              nullptr,
                              "",
                              formatted_log_statement,
                              {}});
    }
  }

  // The directory is not a backup of the sink: the rotation does not rename it to the next index
  REQUIRE(fs::is_directory(backup_name));
  REQUIRE(testing::file_contains(testing::file_contents(file_in_directory), "Kept"));
  REQUIRE_FALSE(fs::exists(renamed_directory));

  // The log file cannot be rotated to that name, so it keeps every record
  std::vector<std::string> const file_contents = testing::file_contents(filename);
  REQUIRE(testing::file_contains(file_contents, "Previous_run"));
  REQUIRE(testing::file_contains(file_contents, "Record_0"));
  REQUIRE(testing::file_contains(file_contents, "Record_1"));

  fs::remove_all(backup_name, ec);
  testing::remove_file(filename);
}

/***/
TEST_CASE("rotating_file_sink_index_clean_up_keeps_files_with_an_index_it_does_not_write")
{
  fs::path const filename = "rotating_file_sink_index_clean_up_stray_index.log";
  fs::path const backup_1 = "rotating_file_sink_index_clean_up_stray_index.1.log";
  fs::path const stray_zero = "rotating_file_sink_index_clean_up_stray_index.0.log";
  fs::path const stray_zero_padded = "rotating_file_sink_index_clean_up_stray_index.01.log";
  fs::path const stray_max = "rotating_file_sink_index_clean_up_stray_index.4294967295.log";

  testing::create_file(filename, "Previous_run");
  testing::create_file(backup_1, "Previous_backup");
  testing::create_file(stray_zero, "Stray_zero");
  testing::create_file(stray_zero_padded, "Stray_zero_padded");
  testing::create_file(stray_max, "Stray_max");

  {
    auto rfh = RotatingFileSink{filename,
                                []()
                                {
                                  RotatingFileSinkConfig cfg;
                                  cfg.set_remove_old_files(true);
                                  cfg.set_rotation_max_file_size(1024);
                                  cfg.set_open_mode('w');
                                  return cfg;
                                }(),
                                FileEventNotifier{}};
  }

  // The backup of the previous run is removed, the files that the sink does not write are kept
  REQUIRE_FALSE(fs::exists(backup_1));
  REQUIRE(testing::file_contains(testing::file_contents(stray_zero), "Stray_zero"));
  REQUIRE(testing::file_contains(testing::file_contents(stray_zero_padded), "Stray_zero_padded"));
  REQUIRE(testing::file_contains(testing::file_contents(stray_max), "Stray_max"));

  for (fs::path const& file : {filename, stray_zero, stray_zero_padded, stray_max})
  {
    testing::remove_file(file);
  }
}

/***/
TEST_CASE("rotating_file_sink_date_append_ignores_files_with_an_index_it_does_not_write")
{
  // 2023-06-12 at midnight GMT
  uint64_t const timestamp_20230612 = 1686528000000000000;

  fs::path const filename = "rotating_file_sink_date_append_stray_index.log";
  fs::path const backup_20230612 = "rotating_file_sink_date_append_stray_index.20230612.log";
  fs::path const backup_20230612_1 = "rotating_file_sink_date_append_stray_index.20230612.1.log";
  fs::path const backup_20230612_2 = "rotating_file_sink_date_append_stray_index.20230612.2.log";

  // The first backup of a date has no index and the next ones are numbered from 1
  fs::path const stray_zero = "rotating_file_sink_date_append_stray_index.20230612.0.log";
  fs::path const stray_zero_padded = "rotating_file_sink_date_append_stray_index.20230612.01.log";

  for (fs::path const& file :
       {filename, backup_20230612, backup_20230612_1, backup_20230612_2, stray_zero, stray_zero_padded})
  {
    testing::remove_file(file);
  }

  // The files of a previous run and the stray files
  testing::create_file(filename, "Previous_run");
  testing::create_file(backup_20230612, "Previous_backup");
  testing::create_file(stray_zero, "Stray_zero");
  testing::create_file(stray_zero_padded, "Stray_zero_padded");

  {
    auto rfh = RotatingFileSink{
      filename,
      []()
      {
        RotatingFileSinkConfig cfg;
        cfg.set_rotation_max_file_size(1024);
        cfg.set_rotation_naming_scheme(RotatingFileSinkConfig::RotationNamingScheme::Date);
        cfg.set_timezone(Timezone::GmtTime);
        cfg.set_open_mode('a');
        return cfg;
      }(),
      FileEventNotifier{},
      std::chrono::time_point<std::chrono::system_clock>(std::chrono::seconds(timestamp_20230612 / 1000000000))};

    // Each record fills more than half of the size limit, so every record after the first rotates
    auto write_record = [&rfh](std::string const& msg, uint64_t timestamp)
    {
      std::string formatted_log_statement{msg};
      formatted_log_statement.append(600, 'x');
      formatted_log_statement.push_back('\n');
      rfh.write_log(LogRecord{nullptr,
                              timestamp,
                              std::string_view{},
                              std::string_view{},
                              std::string{},
                              std::string_view{},
                              LogLevel::Info,
                              "INFO",
                              "I",
                              nullptr,
                              "",
                              formatted_log_statement,
                              {}});
    };

    for (size_t i = 0; i < 3; ++i)
    {
      write_record("Record_" + std::to_string(i), timestamp_20230612);
    }
  }

  // The sink rotated twice
  std::vector<std::string> const file_contents = testing::file_contents(filename);
  REQUIRE_EQ(file_contents.size(), 1);
  REQUIRE(testing::file_contains(file_contents, "Record_2"));

  std::vector<std::string> const backup_contents = testing::file_contents(backup_20230612);
  REQUIRE_EQ(backup_contents.size(), 1);
  REQUIRE(testing::file_contains(backup_contents, "Record_1"));

  std::vector<std::string> const backup_1_contents = testing::file_contents(backup_20230612_1);
  REQUIRE(testing::file_contains(backup_1_contents, "Previous_run"));
  REQUIRE(testing::file_contains(backup_1_contents, "Record_0"));

  REQUIRE(testing::file_contains(testing::file_contents(backup_20230612_2), "Previous_backup"));

  // and left the stray files as they were
  REQUIRE(testing::file_contains(testing::file_contents(stray_zero), "Stray_zero"));
  REQUIRE(testing::file_contains(testing::file_contents(stray_zero_padded), "Stray_zero_padded"));

  for (fs::path const& file :
       {filename, backup_20230612, backup_20230612_1, backup_20230612_2, stray_zero, stray_zero_padded})
  {
    testing::remove_file(file);
  }
}

/***/
TEST_CASE("rotating_file_sink_date_write_mode_without_extension_removes_only_its_backups")
{
  // The sink writes the indexed backup of an extensionless base filename as "requests.1.20240102".
  // "requests.20240102.1" is the spelling of a base filename with an extension, so another file
  fs::path const dir = "rotating_file_sink_date_write_mode_without_extension";
  fs::path const filename = dir / "requests";
  fs::path const backup = dir / "requests.20240102";
  fs::path const indexed_backup = dir / "requests.1.20240102";
  fs::path const unrelated_file = dir / "requests.20240102.1";

  std::error_code ec;
  fs::remove_all(dir, ec);
  REQUIRE_FALSE(ec);
  fs::create_directories(dir, ec);
  REQUIRE_FALSE(ec);

  testing::create_file(backup, "previous backup\n");
  testing::create_file(indexed_backup, "previous indexed backup\n");
  testing::create_file(unrelated_file, "must survive startup cleanup\n");

  {
    // 2024-01-02 at midnight GMT
    auto rfh = RotatingFileSink{
      filename,
      []()
      {
        RotatingFileSinkConfig cfg;
        cfg.set_rotation_naming_scheme(RotatingFileSinkConfig::RotationNamingScheme::Date);
        cfg.set_timezone(Timezone::GmtTime);
        cfg.set_remove_old_files(true);
        cfg.set_open_mode('w');
        return cfg;
      }(),
      FileEventNotifier{},
      std::chrono::time_point<std::chrono::system_clock>(std::chrono::seconds{1704153600})};

    REQUIRE(fs::exists(filename));
  }

  REQUIRE_FALSE(fs::exists(backup));
  REQUIRE_FALSE(fs::exists(indexed_backup));
  REQUIRE(fs::exists(unrelated_file));

  fs::remove_all(dir, ec);
  REQUIRE_FALSE(ec);
}

/***/
TEST_CASE("rotating_file_sink_date_append_without_extension_recovers_only_its_backups")
{
  // Counting "requests.20240102.1" as a backup made two backups of one name, and the limit of one
  // removed the sink's own "requests.1.20240102"
  fs::path const dir = "rotating_file_sink_date_append_without_extension";
  fs::path const filename = dir / "requests";
  fs::path const indexed_backup = dir / "requests.1.20240102";
  fs::path const unrelated_file = dir / "requests.20240102.1";

  std::error_code ec;
  fs::remove_all(dir, ec);
  REQUIRE_FALSE(ec);
  fs::create_directories(dir, ec);
  REQUIRE_FALSE(ec);

  testing::create_file(indexed_backup, "previous indexed backup\n");
  testing::create_file(unrelated_file, "another file\n");

  {
    // 2024-01-02 at midnight GMT
    auto rfh = RotatingFileSink{
      filename,
      []()
      {
        RotatingFileSinkConfig cfg;
        cfg.set_rotation_naming_scheme(RotatingFileSinkConfig::RotationNamingScheme::Date);
        cfg.set_timezone(Timezone::GmtTime);
        cfg.set_max_backup_files(1);
        cfg.set_open_mode('a');
        return cfg;
      }(),
      FileEventNotifier{},
      std::chrono::time_point<std::chrono::system_clock>(std::chrono::seconds{1704153600})};

    REQUIRE(fs::exists(filename));
  }

  REQUIRE(fs::exists(indexed_backup));
  REQUIRE(fs::exists(unrelated_file));

  fs::remove_all(dir, ec);
  REQUIRE_FALSE(ec);
}

/***/
TEST_CASE("rotating_file_sink_dateandtime_append_without_extension_recovers_only_its_backups")
{
  // As with Date: "requests.20240102_000000.1" is not a backup of the extensionless "requests"
  fs::path const dir = "rotating_file_sink_dateandtime_append_without_extension";
  fs::path const filename = dir / "requests";
  fs::path const indexed_backup = dir / "requests.1.20240102_000000";
  fs::path const unrelated_file = dir / "requests.20240102_000000.1";

  std::error_code ec;
  fs::remove_all(dir, ec);
  REQUIRE_FALSE(ec);
  fs::create_directories(dir, ec);
  REQUIRE_FALSE(ec);

  testing::create_file(indexed_backup, "previous indexed backup\n");
  testing::create_file(unrelated_file, "another file\n");

  {
    // 2024-01-02 at midnight GMT
    auto rfh = RotatingFileSink{
      filename,
      []()
      {
        RotatingFileSinkConfig cfg;
        cfg.set_rotation_naming_scheme(RotatingFileSinkConfig::RotationNamingScheme::DateAndTime);
        cfg.set_timezone(Timezone::GmtTime);
        cfg.set_max_backup_files(1);
        cfg.set_open_mode('a');
        return cfg;
      }(),
      FileEventNotifier{},
      std::chrono::time_point<std::chrono::system_clock>(std::chrono::seconds{1704153600})};

    REQUIRE(fs::exists(filename));
  }

  REQUIRE(fs::exists(indexed_backup));
  REQUIRE(fs::exists(unrelated_file));

  fs::remove_all(dir, ec);
  REQUIRE_FALSE(ec);
}

/***/
TEST_CASE("rotating_file_sink_index_recognises_the_backup_names_it_writes")
{
  check_recovered_backup_names("rotating_file_sink_index_backup_names", "app.log",
                               RotatingFileSinkConfig::RotationNamingScheme::Index,
                               {{"app.1.log", true, 1, ""},
                                {"app.10.log", true, 10, ""},
                                {"app.2147483647.log", true, 2147483647u, ""},
                                {"app.20240102.log", true, 20240102, ""},
                                {"app.0.log", false, 0, ""},
                                {"app.01.log", false, 0, ""},
                                {"app.2147483648.log", false, 0, ""},
                                {"app.4294967296.log", false, 0, ""},
                                {"app..log", false, 0, ""},
                                {"app.1.2.log", false, 0, ""},
                                {"app.a.log", false, 0, ""},
                                {"app.1.txt", false, 0, ""},
                                {"app.log.1", false, 0, ""},
                                {"xapp.1.log", false, 0, ""},
                                {"app1.log", false, 0, ""}});

  check_recovered_backup_names("rotating_file_sink_index_backup_names_without_extension", "app",
                               RotatingFileSinkConfig::RotationNamingScheme::Index,
                               {{"app.1", true, 1, ""},
                                {"app.10", true, 10, ""},
                                {"app.0", false, 0, ""},
                                {"app.01", false, 0, ""},
                                {"app.1.log", false, 0, ""},
                                {"app.1.2", false, 0, ""},
                                {"app1", false, 0, ""}});
}

/***/
TEST_CASE("rotating_file_sink_date_recognises_the_backup_names_it_writes")
{
  check_recovered_backup_names("rotating_file_sink_date_backup_names", "app.log",
                               RotatingFileSinkConfig::RotationNamingScheme::Date,
                               {{"app.20240102.log", true, 0, "20240102"},
                                {"app.00000000.log", true, 0, "00000000"},
                                {"app.20240102.1.log", true, 1, "20240102"},
                                {"app.20240102.2147483647.log", true, 2147483647u, "20240102"},
                                {"app.20240101.20240102.log", true, 20240102, "20240101"},
                                {"app.20240102.0.log", false, 0, ""},
                                {"app.20240102.01.log", false, 0, ""},
                                {"app.20240102.2147483648.log", false, 0, ""},
                                {"app.20240102..log", false, 0, ""},
                                {"app.20240102.1.2.log", false, 0, ""},
                                {"app.1.20240102.log", false, 0, ""},
                                {"app.2024010.log", false, 0, ""},
                                {"app.202401021.log", false, 0, ""},
                                {"app.2024010a.log", false, 0, ""},
                                {"app.20240102_030405.log", false, 0, ""},
                                {"app.1.log", false, 0, ""},
                                {"app.20240102", false, 0, ""}});

  // Without an extension the index comes first, as the date is the extension the index is added to
  check_recovered_backup_names("rotating_file_sink_date_backup_names_without_extension", "app",
                               RotatingFileSinkConfig::RotationNamingScheme::Date,
                               {{"app.20240102", true, 0, "20240102"},
                                {"app.1.20240102", true, 1, "20240102"},
                                {"app.123456789.20240102", true, 123456789, "20240102"},
                                {"app.0.20240102", false, 0, ""},
                                {"app.01.20240102", false, 0, ""},
                                {"app.20240102.1", false, 0, ""},
                                {"app.20240101.20240102", false, 0, ""},
                                {"app.1.2.20240102", false, 0, ""},
                                {"app.1.20240102.1", false, 0, ""},
                                {"app.1.2024010", false, 0, ""},
                                {"app.1.202401021", false, 0, ""},
                                {"app.1.20240102_030405", false, 0, ""},
                                {"app.2024010", false, 0, ""},
                                {"app.1", false, 0, ""}});
}

/***/
TEST_CASE("rotating_file_sink_dateandtime_recognises_the_backup_names_it_writes")
{
  check_recovered_backup_names("rotating_file_sink_dateandtime_backup_names", "app.log",
                               RotatingFileSinkConfig::RotationNamingScheme::DateAndTime,
                               {{"app.20240102_030405.log", true, 0, "20240102_030405"},
                                {"app.20240102_030405.1.log", true, 1, "20240102_030405"},
                                {"app.20240102_030405.0.log", false, 0, ""},
                                {"app.20240102_030405.01.log", false, 0, ""},
                                {"app.20240102_030405.1.2.log", false, 0, ""},
                                {"app.1.20240102_030405.log", false, 0, ""},
                                {"app.20240102030405.log", false, 0, ""},
                                {"app.20240102-030405.log", false, 0, ""},
                                {"app.2024010_0304050.log", false, 0, ""},
                                {"app.20240102_03040.log", false, 0, ""},
                                {"app.20240102_0304050.log", false, 0, ""},
                                {"app.20240102_03040a.log", false, 0, ""},
                                {"app.20240102.log", false, 0, ""}});

  check_recovered_backup_names("rotating_file_sink_dateandtime_backup_names_without_extension",
                               "app", RotatingFileSinkConfig::RotationNamingScheme::DateAndTime,
                               {{"app.20240102_030405", true, 0, "20240102_030405"},
                                {"app.1.20240102_030405", true, 1, "20240102_030405"},
                                {"app.0.20240102_030405", false, 0, ""},
                                {"app.01.20240102_030405", false, 0, ""},
                                {"app.20240102_030405.1", false, 0, ""},
                                {"app.20240101_000000.20240102_030405", false, 0, ""},
                                {"app.1.2.20240102_030405", false, 0, ""},
                                {"app.1.20240102030405", false, 0, ""},
                                {"app.1.20240102", false, 0, ""}});
}

/***/
TEST_CASE("rotating_file_sink_at_backup_limit_rotates_after_backup_is_removed_externally")
{
  fs::path const filename = "rotating_file_sink_backup_limit_removed_externally.log";
  fs::path const backup{"rotating_file_sink_backup_limit_removed_externally.1.log"};
  testing::remove_file(backup);

  {
    auto rfh = RotatingFileSink{filename,
                                []()
                                {
                                  RotatingFileSinkConfig cfg;
                                  cfg.set_rotation_max_file_size(1024);
                                  cfg.set_max_backup_files(1);
                                  cfg.set_overwrite_rolled_files(false);
                                  cfg.set_open_mode('w');
                                  return cfg;
                                }(),
                                FileEventNotifier{}};

    auto write_record = [&rfh](std::string const& msg)
    {
      std::string formatted_log_statement{msg};
      formatted_log_statement.append(600, 'x');
      formatted_log_statement.push_back('\n');
      rfh.write_log(LogRecord{nullptr,
                              0,
                              std::string_view{},
                              std::string_view{},
                              std::string{},
                              std::string_view{},
                              LogLevel::Info,
                              "INFO",
                              "I",
                              nullptr,
                              "",
                              formatted_log_statement,
                              {}});
    };

    write_record("Record_0");
    write_record("Record_1");
    REQUIRE(fs::exists(backup));

    // The only allowed backup is removed, which frees the slot even with overwriting disabled
    testing::remove_file(backup);

    write_record("Record_2");
    REQUIRE(fs::exists(backup));
    REQUIRE_LE(fs::file_size(filename), 1024u);
  }

  std::vector<std::string> const file_contents = testing::file_contents(filename);
  REQUIRE(testing::file_contains(file_contents, "Record_2"));
  REQUIRE_EQ(file_contents.size(), 1);

  testing::remove_file(filename);
  testing::remove_file(backup);
}

/***/
TEST_CASE("rotating_file_sink_at_backup_limit_recovers_after_failed_reopen")
{
#if !defined(QUILL_NO_EXCEPTIONS)
  fs::path const filename = "rotating_file_sink_backup_limit_failed_reopen.log";
  fs::path const backup{"rotating_file_sink_backup_limit_failed_reopen.1.log"};
  testing::remove_file(backup);

  {
    // Only the reopen after the first rotation fails, e.g. a transient permission error
    uint32_t opens{0};
    FileEventNotifier notifier;
    notifier.before_open = [&opens](fs::path const&)
    {
      if (++opens == 2)
      {
        throw std::runtime_error{"reopen fails"};
      }
    };

    auto rfh = RotatingFileSink{filename,
                                []()
                                {
                                  RotatingFileSinkConfig cfg;
                                  cfg.set_rotation_max_file_size(1024);
                                  cfg.set_max_backup_files(1);
                                  cfg.set_overwrite_rolled_files(false);
                                  cfg.set_open_mode('w');
                                  return cfg;
                                }(),
                                notifier};

    auto write_record = [&rfh](std::string const& msg, size_t padding = 600)
    {
      std::string formatted_log_statement{msg};
      formatted_log_statement.append(padding, 'x');
      formatted_log_statement.push_back('\n');
      rfh.write_log(LogRecord{nullptr,
                              0,
                              std::string_view{},
                              std::string_view{},
                              std::string{},
                              std::string_view{},
                              LogLevel::Info,
                              "INFO",
                              "I",
                              nullptr,
                              "",
                              formatted_log_statement,
                              {}});
    };

    write_record("Record_0");
    REQUIRE_THROWS(write_record("Record_1"));
    REQUIRE(fs::exists(backup));

    // The backup limit is reached, but the active file must still be reopened, also by records
    // too short to reach the rotation threshold
    write_record("Record_2", 0);
  }

  std::vector<std::string> const file_contents = testing::file_contents(filename);
  REQUIRE(testing::file_contains(file_contents, "Record_2"));

  testing::remove_file(filename);
  testing::remove_file(backup);
#endif
}

/***/
TEST_CASE("time_rotation_initial_rotation_respects_interval_hours")
{
  // Start at 2023-06-12 00:00:00 UTC
  uint64_t const timestamp_start = 1686528000000000000;

  fs::path const filename = "time_rotation_initial_respects_interval_hours.log";
  fs::path const filename_rotated = "time_rotation_initial_respects_interval_hours.20230612.log";

  {
    auto rfh = RotatingFileSink{
      filename,
      []()
      {
        RotatingFileSinkConfig cfg;
        cfg.set_rotation_frequency_and_interval('h', 6);
        cfg.set_rotation_naming_scheme(RotatingFileSinkConfig::RotationNamingScheme::Date);
        cfg.set_timezone(Timezone::GmtTime);
        cfg.set_open_mode('w');
        return cfg;
      }(),
      FileEventNotifier{},
      std::chrono::time_point<std::chrono::system_clock>(std::chrono::seconds(timestamp_start / 1000000000))};

    uint64_t timestamp = timestamp_start;

    // Write logs at +0h, +1h, +2h, +3h, +4h, +5h — all should stay in the same file
    // because the interval is 6 hours. The first rotation should happen at +6h.
    for (size_t i = 0; i < 6; ++i)
    {
      std::string s{"Record [" + std::to_string(i) + "]"};
      std::string formatted_log_statement;
      formatted_log_statement.append(s.data(), s.data() + s.size());

      rfh.write_log(LogRecord{nullptr,
                              timestamp,
                              std::string_view{},
                              std::string_view{},
                              std::string{},
                              std::string_view{},
                              LogLevel::Info,
                              "INFO",
                              "I",
                              nullptr,
                              "",
                              formatted_log_statement,
                              {}});

      timestamp += static_cast<uint64_t>(std::chrono::nanoseconds(std::chrono::hours(1)).count());
    }

    // Now write at +6h — this should trigger the first rotation
    {
      std::string s{"Record [6]"};
      std::string formatted_log_statement;
      formatted_log_statement.append(s.data(), s.data() + s.size());

      rfh.write_log(LogRecord{nullptr,
                              timestamp,
                              std::string_view{},
                              std::string_view{},
                              std::string{},
                              std::string_view{},
                              LogLevel::Info,
                              "INFO",
                              "I",
                              nullptr,
                              "",
                              formatted_log_statement,
                              {}});
    }
  }

  // Records 0-5 should be in the rotated file, Record 6 in the current file
  REQUIRE(fs::exists(filename));
  REQUIRE(fs::exists(filename_rotated));

  std::vector<std::string> const rotated_contents = testing::file_contents(filename_rotated);
  REQUIRE_EQ(testing::file_contains(rotated_contents, "Record [0]"), true);
  REQUIRE_EQ(testing::file_contains(rotated_contents, "Record [5]"), true);

  std::vector<std::string> const current_contents = testing::file_contents(filename);
  REQUIRE_EQ(testing::file_contains(current_contents, "Record [6]"), true);

  testing::remove_file(filename);
  testing::remove_file(filename_rotated);
}

/***/
TEST_CASE("time_rotation_initial_rotation_respects_interval_minutes")
{
  // Start at 2023-06-12 00:00:00 UTC
  uint64_t const timestamp_start = 1686528000000000000;

  fs::path const filename = "time_rotation_initial_respects_interval_minutes.log";
  fs::path const filename_rotated = "time_rotation_initial_respects_interval_minutes.20230612.log";

  {
    auto rfh = RotatingFileSink{
      filename,
      []()
      {
        RotatingFileSinkConfig cfg;
        cfg.set_rotation_frequency_and_interval('m', 5);
        cfg.set_rotation_naming_scheme(RotatingFileSinkConfig::RotationNamingScheme::Date);
        cfg.set_timezone(Timezone::GmtTime);
        cfg.set_open_mode('w');
        return cfg;
      }(),
      FileEventNotifier{},
      std::chrono::time_point<std::chrono::system_clock>(std::chrono::seconds(timestamp_start / 1000000000))};

    uint64_t timestamp = timestamp_start;

    // Write logs at +0m, +1m, +2m, +3m, +4m — all should stay in the same file
    // because the interval is 5 minutes.
    for (size_t i = 0; i < 5; ++i)
    {
      std::string s{"Record [" + std::to_string(i) + "]"};
      std::string formatted_log_statement;
      formatted_log_statement.append(s.data(), s.data() + s.size());

      rfh.write_log(LogRecord{nullptr,
                              timestamp,
                              std::string_view{},
                              std::string_view{},
                              std::string{},
                              std::string_view{},
                              LogLevel::Info,
                              "INFO",
                              "I",
                              nullptr,
                              "",
                              formatted_log_statement,
                              {}});

      timestamp += static_cast<uint64_t>(std::chrono::nanoseconds(std::chrono::minutes(1)).count());
    }

    // Now write at +5m — this should trigger the first rotation
    {
      std::string s{"Record [5]"};
      std::string formatted_log_statement;
      formatted_log_statement.append(s.data(), s.data() + s.size());

      rfh.write_log(LogRecord{nullptr,
                              timestamp,
                              std::string_view{},
                              std::string_view{},
                              std::string{},
                              std::string_view{},
                              LogLevel::Info,
                              "INFO",
                              "I",
                              nullptr,
                              "",
                              formatted_log_statement,
                              {}});
    }
  }

  // Records 0-4 should be in the rotated file, Record 5 in the current file
  REQUIRE(fs::exists(filename));
  REQUIRE(fs::exists(filename_rotated));

  std::vector<std::string> const rotated_contents = testing::file_contents(filename_rotated);
  REQUIRE_EQ(testing::file_contains(rotated_contents, "Record [0]"), true);
  REQUIRE_EQ(testing::file_contains(rotated_contents, "Record [4]"), true);

  std::vector<std::string> const current_contents = testing::file_contents(filename);
  REQUIRE_EQ(testing::file_contains(current_contents, "Record [5]"), true);

  testing::remove_file(filename);
  testing::remove_file(filename_rotated);
}

/***/
TEST_CASE("time_rotation_interval_boundaries_stay_wall_clock_aligned")
{
  // Regression: a rotation triggered late (sparse logging past a missed boundary) used to
  // schedule the next boundary at record_timestamp + interval, permanently drifting all
  // subsequent boundaries off the wall-clock alignment of the initial rotation time point
  uint64_t const timestamp_start = 1686528000000000000; // 2023-06-12 00:00:00 UTC
  uint64_t const one_minute_ns =
    static_cast<uint64_t>(std::chrono::nanoseconds(std::chrono::minutes(1)).count());

  fs::path const filename = "time_rotation_interval_boundaries_aligned.log";
  fs::path const filename_rotated = "time_rotation_interval_boundaries_aligned.20230612.log";
  fs::path const filename_rotated_1 = "time_rotation_interval_boundaries_aligned.20230612.1.log";
  fs::path const filename_rotated_2 = "time_rotation_interval_boundaries_aligned.20230612.2.log";
  fs::path const filename_rotated_3 = "time_rotation_interval_boundaries_aligned.20230612.3.log";

  testing::remove_file(filename);
  testing::remove_file(filename_rotated);
  testing::remove_file(filename_rotated_1);
  testing::remove_file(filename_rotated_2);
  testing::remove_file(filename_rotated_3);

  {
    auto rfh = RotatingFileSink{
      filename,
      []()
      {
        RotatingFileSinkConfig cfg;
        cfg.set_rotation_frequency_and_interval('m', 5);
        cfg.set_rotation_naming_scheme(RotatingFileSinkConfig::RotationNamingScheme::Date);
        cfg.set_timezone(Timezone::GmtTime);
        cfg.set_open_mode('w');
        return cfg;
      }(),
      FileEventNotifier{},
      std::chrono::time_point<std::chrono::system_clock>(std::chrono::seconds(timestamp_start / 1000000000))};

    auto write_record = [&rfh](std::string const& s, uint64_t timestamp)
    {
      std::string formatted_log_statement;
      formatted_log_statement.append(s.data(), s.data() + s.size());
      rfh.write_log(LogRecord{nullptr,
                              timestamp,
                              std::string_view{},
                              std::string_view{},
                              std::string{},
                              std::string_view{},
                              LogLevel::Info,
                              "INFO",
                              "I",
                              nullptr,
                              "",
                              formatted_log_statement,
                              {}});
    };

    // Boundaries are aligned at +5m, +10m, +15m, ...
    write_record("Record [0]", timestamp_start);

    // +7m is 2 minutes past the missed +5m boundary and triggers the first rotation. The next
    // boundary must stay at +10m; the drifting behaviour would schedule it at +12m instead
    write_record("Record [1]", timestamp_start + (7 * one_minute_ns));

    // +11m is past the aligned +10m boundary and must trigger the second rotation. With the
    // drifted +12m boundary it would stay in the same file. The next boundary becomes +15m
    write_record("Record [2]", timestamp_start + (11 * one_minute_ns));

    // +27m is more than two whole intervals past the missed +15m boundary. This triggers
    // exactly one rotation (empty windows do not produce empty files) and the next boundary
    // jumps to the next aligned multiple after the record: +30m, not +32m
    write_record("Record [3]", timestamp_start + (27 * one_minute_ns));

    // +29m is before the +30m boundary and must not rotate; it stays with Record [3]
    write_record("Record [4]", timestamp_start + (29 * one_minute_ns));

    // +31m is past the aligned +30m boundary and rotates again
    write_record("Record [5]", timestamp_start + (31 * one_minute_ns));
  }

  REQUIRE(fs::exists(filename));
  REQUIRE(fs::exists(filename_rotated));
  REQUIRE(fs::exists(filename_rotated_1));
  REQUIRE(fs::exists(filename_rotated_2));
  REQUIRE(fs::exists(filename_rotated_3));

  std::vector<std::string> const rotated_contents_3 = testing::file_contents(filename_rotated_3);
  REQUIRE_EQ(testing::file_contains(rotated_contents_3, "Record [0]"), true);

  std::vector<std::string> const rotated_contents_2 = testing::file_contents(filename_rotated_2);
  REQUIRE_EQ(testing::file_contains(rotated_contents_2, "Record [1]"), true);

  std::vector<std::string> const rotated_contents_1 = testing::file_contents(filename_rotated_1);
  REQUIRE_EQ(testing::file_contains(rotated_contents_1, "Record [2]"), true);

  std::vector<std::string> const rotated_contents = testing::file_contents(filename_rotated);
  REQUIRE_EQ(testing::file_contains(rotated_contents, "Record [3]"), true);
  REQUIRE_EQ(testing::file_contains(rotated_contents, "Record [4]"), true);

  std::vector<std::string> const current_contents = testing::file_contents(filename);
  REQUIRE_EQ(testing::file_contains(current_contents, "Record [5]"), true);

  testing::remove_file(filename);
  testing::remove_file(filename_rotated);
  testing::remove_file(filename_rotated_1);
  testing::remove_file(filename_rotated_2);
  testing::remove_file(filename_rotated_3);
}

#ifdef QUILL_ENABLE_EXTENSIVE_TESTS
TEST_CASE("time_rotation_daily_at_time_rotating_file_sink_localtime_dst")
{
  std::string previous_tz;
  bool had_previous_tz = false;

  #if defined(_WIN32)
  char* current_tz = nullptr;
  size_t current_tz_len = 0;
  if ((_dupenv_s(&current_tz, &current_tz_len, "TZ") == 0) && current_tz)
  {
    previous_tz = current_tz;
    had_previous_tz = true;
  }
  std::free(current_tz);
  #else
  if (char const* current_tz = std::getenv("TZ"))
  {
    previous_tz = current_tz;
    had_previous_tz = true;
  }
  #endif

  #if defined(_WIN32)
  _putenv_s("TZ", "EST5EDT,M3.2.0/2,M11.1.0/2");
  _tzset();
  #else
  setenv("TZ", "EST5EDT,M3.2.0/2,M11.1.0/2", 1);
  tzset();
  #endif

  // Hardcoded local timestamps in EST/EDT:
  // 2025-03-08 00:30:00 EST
  uint64_t constexpr start_timestamp = 1741411800000000000ull;
  // 2025-03-08 07:30:00 EST
  uint64_t constexpr before_rotation_timestamp = 1741437000000000000ull;
  // 2025-03-08 08:05:00 EST
  uint64_t constexpr first_post_threshold_timestamp = 1741439100000000000ull;
  // 2025-03-09 08:05:00 EDT
  uint64_t constexpr next_day_post_threshold_timestamp = 1741521900000000000ull;

  auto const elapsed_between_days = std::chrono::duration_cast<std::chrono::hours>(
    std::chrono::nanoseconds{next_day_post_threshold_timestamp - first_post_threshold_timestamp});
  CHECK_EQ(elapsed_between_days, std::chrono::hours{23});

  fs::path const filename = "time_rotation_daily_at_time_rotating_file_sink_localtime_dst.log";
  fs::path const filename_1 =
    "time_rotation_daily_at_time_rotating_file_sink_localtime_dst.20250308.log";
  fs::path const filename_2 =
    "time_rotation_daily_at_time_rotating_file_sink_localtime_dst.20250308.1.log";

  {
    auto rfh = RotatingFileSink{
      filename,
      []()
      {
        RotatingFileSinkConfig cfg;
        cfg.set_rotation_time_daily("08:00");
        cfg.set_rotation_naming_scheme(RotatingFileSinkConfig::RotationNamingScheme::Date);
        cfg.set_timezone(Timezone::LocalTime);
        cfg.set_open_mode('w');
        return cfg;
      }(),
      FileEventNotifier{},
      std::chrono::time_point_cast<std::chrono::system_clock::duration>(
        std::chrono::time_point<std::chrono::system_clock, std::chrono::nanoseconds>{
          std::chrono::nanoseconds{start_timestamp}})};

    auto write_record = [&rfh](uint64_t ts, std::string const& message)
    {
      rfh.write_log(LogRecord{nullptr,
                              ts,
                              std::string_view{},
                              std::string_view{},
                              std::string{},
                              std::string_view{},
                              LogLevel::Info,
                              "INFO",
                              "I",
                              nullptr,
                              "",
                              message,
                              {}});
    };

    write_record(before_rotation_timestamp, "Record [before rotation]");
    write_record(first_post_threshold_timestamp, "Record [first post-threshold]");
    write_record(next_day_post_threshold_timestamp, "Record [next day post-threshold]");
  }

  CHECK(fs::exists(filename));
  CHECK(fs::exists(filename_1));
  CHECK(fs::exists(filename_2));

  std::vector<std::string> const file_contents = testing::file_contents(filename);
  CHECK_EQ(testing::file_contains(file_contents, "Record [next day post-threshold]"), true);

  std::vector<std::string> const file_contents_1 = testing::file_contents(filename_1);
  CHECK_EQ(testing::file_contains(file_contents_1, "Record [first post-threshold]"), true);

  std::vector<std::string> const file_contents_2 = testing::file_contents(filename_2);
  CHECK_EQ(testing::file_contains(file_contents_2, "Record [before rotation]"), true);

  testing::remove_file(filename);
  testing::remove_file(filename_1);
  testing::remove_file(filename_2);

  // Starting after the missing 02:30 on March 9 must still rotate at 02:30 on March 10.
  fs::path const missing_hour_file = "daily_rotation_missing_hour.log";
  fs::path const missing_hour_rolled = "daily_rotation_missing_hour.1.log";
  auto local_timestamp = [](int day, int hour, int minute)
  {
    tm date{};
    date.tm_year = 125;
    date.tm_mon = 2;
    date.tm_mday = day;
    date.tm_hour = hour;
    date.tm_min = minute;
    date.tm_isdst = -1;
    return static_cast<uint64_t>(std::mktime(&date)) * 1'000'000'000ull;
  };
  {
    RotatingFileSinkConfig config;
    config.set_open_mode('w');
    config.set_rotation_time_daily("02:30");
    config.set_timezone(Timezone::LocalTime);
    auto const start = local_timestamp(9, 4, 0);
    RotatingFileSink sink{
      missing_hour_file, config, {}, std::chrono::system_clock::from_time_t(static_cast<time_t>(start / 1'000'000'000ull))};
    auto write_record = [&sink](uint64_t timestamp)
    {
      sink.write_log(LogRecord{
        nullptr, timestamp, {}, {}, {}, {}, LogLevel::Info, "INFO", "I", nullptr, "", "record\n", {}});
      sink.flush_sink(SinkFlushReason::Explicit);
    };
    write_record(start);
    write_record(local_timestamp(10, 2, 15));
    CHECK_FALSE(fs::exists(missing_hour_rolled));
    write_record(local_timestamp(10, 2, 45));
    CHECK(fs::exists(missing_hour_rolled));
  }
  testing::remove_file(missing_hour_file);
  testing::remove_file(missing_hour_rolled);

  #if defined(_WIN32)
  if (had_previous_tz)
  {
    _putenv_s("TZ", previous_tz.c_str());
  }
  else
  {
    _putenv_s("TZ", "");
  }
  _tzset();
  #else
  if (had_previous_tz)
  {
    setenv("TZ", previous_tz.c_str(), 1);
  }
  else
  {
    unsetenv("TZ");
  }
  tzset();
  #endif
}
#endif

/***/
TEST_CASE("rotating_file_sink_rotation_on_creation_enabled_write_mode")
{
  fs::path const filename = "rotating_file_sink_rotation_on_creation_write.log";
  fs::path const filename_1 = "rotating_file_sink_rotation_on_creation_write.1.log";

  {
    auto rfh = RotatingFileSink{filename,
                                []()
                                {
                                  RotatingFileSinkConfig cfg;
                                  cfg.set_rotation_max_file_size(1024);
                                  cfg.set_rotation_on_creation(false);
                                  cfg.set_open_mode('w');
                                  return cfg;
                                }(),
                                FileEventNotifier{}};

    std::string s{"Initial Record"};
    std::string formatted_log_statement;
    formatted_log_statement.append(s.data(), s.data() + s.size());

    rfh.write_log(LogRecord{nullptr,
                            0,
                            std::string_view{},
                            std::string_view{},
                            std::string{},
                            std::string_view{},
                            LogLevel::Info,
                            "INFO",
                            "I",
                            nullptr,
                            "",
                            formatted_log_statement,
                            {}});
  }

  REQUIRE(fs::exists(filename));
  REQUIRE_FALSE(fs::exists(filename_1));

  {
    auto rfh = RotatingFileSink{filename,
                                []()
                                {
                                  RotatingFileSinkConfig cfg;
                                  cfg.set_rotation_max_file_size(1024);
                                  cfg.set_rotation_on_creation(true);
                                  cfg.set_open_mode('w');
                                  return cfg;
                                }(),
                                FileEventNotifier{}};

    REQUIRE(fs::exists(filename_1));

    std::string s{"New Record"};
    std::string formatted_log_statement;
    formatted_log_statement.append(s.data(), s.data() + s.size());

    rfh.write_log(LogRecord{nullptr,
                            0,
                            std::string_view{},
                            std::string_view{},
                            std::string{},
                            std::string_view{},
                            LogLevel::Info,
                            "INFO",
                            "I",
                            nullptr,
                            "",
                            formatted_log_statement,
                            {}});
  }

  std::vector<std::string> const file_contents_1 = testing::file_contents(filename_1);
  REQUIRE_EQ(testing::file_contains(file_contents_1, "Initial Record"), true);

  std::vector<std::string> const file_contents = testing::file_contents(filename);
  REQUIRE_EQ(testing::file_contains(file_contents, "New Record"), true);

  testing::remove_file(filename);
  testing::remove_file(filename_1);
}

/***/
TEST_CASE("rotating_file_sink_rotation_on_creation_empty_file_does_not_rotate")
{
  fs::path const filename = "rotating_file_sink_rotation_on_creation_empty.log";
  fs::path const filename_1 = "rotating_file_sink_rotation_on_creation_empty.1.log";

  testing::remove_file(filename);
  testing::remove_file(filename_1);
  testing::create_file(filename);

  {
    auto rfh = RotatingFileSink{filename,
                                []()
                                {
                                  RotatingFileSinkConfig cfg;
                                  cfg.set_rotation_max_file_size(1024);
                                  cfg.set_rotation_on_creation(true);
                                  cfg.set_open_mode('w');
                                  return cfg;
                                }(),
                                FileEventNotifier{}};

    REQUIRE(fs::exists(filename));
    REQUIRE_FALSE(fs::exists(filename_1));

    std::string s{"New Record"};
    std::string formatted_log_statement;
    formatted_log_statement.append(s.data(), s.data() + s.size());

    rfh.write_log(LogRecord{nullptr,
                            0,
                            std::string_view{},
                            std::string_view{},
                            std::string{},
                            std::string_view{},
                            LogLevel::Info,
                            "INFO",
                            "I",
                            nullptr,
                            "",
                            formatted_log_statement,
                            {}});
  }

  REQUIRE_FALSE(fs::exists(filename_1));

  std::vector<std::string> const file_contents = testing::file_contents(filename);
  REQUIRE_EQ(testing::file_contains(file_contents, "New Record"), true);

  testing::remove_file(filename);
  testing::remove_file(filename_1);
}

/***/
TEST_CASE(
  "rotating_file_sink_rotation_on_creation_write_mode_without_backup_slots_preserves_existing_file")
{
  fs::path const filename =
    "rotating_file_sink_rotation_on_creation_write_mode_without_backup_slots.log";

  testing::remove_file(filename);
  testing::create_file(filename, "Initial Record");

  {
    auto rfh = RotatingFileSink{filename,
                                []()
                                {
                                  RotatingFileSinkConfig cfg;
                                  cfg.set_rotation_max_file_size(1024);
                                  cfg.set_rotation_on_creation(true);
                                  cfg.set_max_backup_files(0);
                                  cfg.set_overwrite_rolled_files(false);
                                  cfg.set_open_mode('w');
                                  return cfg;
                                }(),
                                FileEventNotifier{}};
  }

  std::vector<std::string> const file_contents = testing::file_contents(filename);
  REQUIRE_EQ(file_contents.size(), 1);
  REQUIRE_EQ(file_contents[0], "Initial Record");

  testing::remove_file(filename);
}

/***/
TEST_CASE(
  "rotating_file_sink_rotation_on_creation_append_mode_without_backup_slots_preserves_and_appends")
{
  fs::path const filename =
    "rotating_file_sink_rotation_on_creation_append_mode_without_backup_slots.log";
  fs::path const filename_1 =
    "rotating_file_sink_rotation_on_creation_append_mode_without_backup_slots.1.log";

  testing::remove_file(filename);
  testing::remove_file(filename_1);
  testing::create_file(filename, "Initial Record\n");

  {
    auto rfh = RotatingFileSink{filename,
                                []()
                                {
                                  RotatingFileSinkConfig cfg;
                                  cfg.set_rotation_max_file_size(1024);
                                  cfg.set_rotation_on_creation(true);
                                  cfg.set_max_backup_files(0);
                                  cfg.set_overwrite_rolled_files(false);
                                  cfg.set_open_mode('a');
                                  return cfg;
                                }(),
                                FileEventNotifier{}};

    std::string s{"New Record"};
    std::string formatted_log_statement;
    formatted_log_statement.append(s.data(), s.data() + s.size());

    rfh.write_log(LogRecord{nullptr,
                            0,
                            std::string_view{},
                            std::string_view{},
                            std::string{},
                            std::string_view{},
                            LogLevel::Info,
                            "INFO",
                            "I",
                            nullptr,
                            "",
                            formatted_log_statement,
                            {}});
  }

  REQUIRE_FALSE(fs::exists(filename_1));

  std::vector<std::string> const file_contents = testing::file_contents(filename);
  REQUIRE_EQ(file_contents.size(), 2);
  REQUIRE_EQ(file_contents[0], "Initial Record");
  REQUIRE_EQ(file_contents[1], "New Record");

  testing::remove_file(filename);
  testing::remove_file(filename_1);
}

/***/
TEST_CASE("rotating_file_sink_rotation_on_creation_with_date_naming_write_mode")
{
  fs::path const filename = "rotating_file_sink_rotation_on_creation_date_write.log";
  fs::path const filename_dated = "rotating_file_sink_rotation_on_creation_date_write.20230612.log";

  std::chrono::system_clock::time_point const start_time =
    std::chrono::system_clock::time_point{std::chrono::seconds{1686528000}}; // 2023-06-12 00:00:00

  {
    auto rfh = RotatingFileSink{
      filename,
      []()
      {
        RotatingFileSinkConfig cfg;
        cfg.set_rotation_max_file_size(1024);
        cfg.set_timezone(quill::Timezone::GmtTime);
        cfg.set_rotation_naming_scheme(RotatingFileSinkConfig::RotationNamingScheme::Date);
        cfg.set_rotation_on_creation(false);
        cfg.set_open_mode('w');
        return cfg;
      }(),
      FileEventNotifier{}, start_time};

    std::string s{"Initial Record"};
    std::string formatted_log_statement;
    formatted_log_statement.append(s.data(), s.data() + s.size());

    rfh.write_log(LogRecord{nullptr,
                            0,
                            std::string_view{},
                            std::string_view{},
                            std::string{},
                            std::string_view{},
                            LogLevel::Info,
                            "INFO",
                            "I",
                            nullptr,
                            "",
                            formatted_log_statement,
                            {}});
  }

  REQUIRE(fs::exists(filename));
  REQUIRE_FALSE(fs::exists(filename_dated));

  {
    auto rfh = RotatingFileSink{
      filename,
      []()
      {
        RotatingFileSinkConfig cfg;
        cfg.set_rotation_max_file_size(1024);
        cfg.set_timezone(quill::Timezone::GmtTime);
        cfg.set_rotation_naming_scheme(RotatingFileSinkConfig::RotationNamingScheme::Date);
        cfg.set_rotation_on_creation(true);
        cfg.set_open_mode('w');
        return cfg;
      }(),
      FileEventNotifier{}, start_time};

    REQUIRE(fs::exists(filename_dated));
    REQUIRE(fs::exists(filename));

    std::string s{"New Record"};
    std::string formatted_log_statement;
    formatted_log_statement.append(s.data(), s.data() + s.size());

    rfh.write_log(LogRecord{nullptr,
                            0,
                            std::string_view{},
                            std::string_view{},
                            std::string{},
                            std::string_view{},
                            LogLevel::Info,
                            "INFO",
                            "I",
                            nullptr,
                            "",
                            formatted_log_statement,
                            {}});
  }

  std::vector<std::string> const file_contents_1 = testing::file_contents(filename_dated);
  REQUIRE_EQ(testing::file_contains(file_contents_1, "Initial Record"), true);

  std::vector<std::string> const file_contents = testing::file_contents(filename);
  REQUIRE_EQ(testing::file_contains(file_contents, "New Record"), true);

  testing::remove_file(filename);
  testing::remove_file(filename_dated);
}

/***/
TEST_CASE("rotating_file_sink_rotation_on_creation_with_dateandtime_naming_write_mode")
{
  fs::path const filename = "rotating_file_sink_rotation_on_creation_datetime_write.log";
  fs::path const filename_dated =
    "rotating_file_sink_rotation_on_creation_datetime_write.20230612_000521.log";

  std::chrono::system_clock::time_point const start_time =
    std::chrono::system_clock::time_point{std::chrono::seconds{1686528321}}; // 2023-06-12 00:05:21

  testing::remove_file(filename);
  testing::remove_file(filename_dated);

  {
    auto rfh = RotatingFileSink{
      filename,
      []()
      {
        RotatingFileSinkConfig cfg;
        cfg.set_rotation_max_file_size(1024);
        cfg.set_rotation_naming_scheme(RotatingFileSinkConfig::RotationNamingScheme::DateAndTime);
        cfg.set_timezone(Timezone::GmtTime);
        cfg.set_rotation_on_creation(false);
        cfg.set_open_mode('w');
        return cfg;
      }(),
      FileEventNotifier{}, start_time};

    std::string s{"Initial Record"};
    std::string formatted_log_statement;
    formatted_log_statement.append(s.data(), s.data() + s.size());

    rfh.write_log(LogRecord{nullptr,
                            0,
                            std::string_view{},
                            std::string_view{},
                            std::string{},
                            std::string_view{},
                            LogLevel::Info,
                            "INFO",
                            "I",
                            nullptr,
                            "",
                            formatted_log_statement,
                            {}});
  }

  REQUIRE(fs::exists(filename));
  REQUIRE_FALSE(fs::exists(filename_dated));

  {
    auto rfh = RotatingFileSink{
      filename,
      []()
      {
        RotatingFileSinkConfig cfg;
        cfg.set_rotation_max_file_size(1024);
        cfg.set_rotation_naming_scheme(RotatingFileSinkConfig::RotationNamingScheme::DateAndTime);
        cfg.set_timezone(Timezone::GmtTime);
        cfg.set_rotation_on_creation(true);
        cfg.set_open_mode('w');
        return cfg;
      }(),
      FileEventNotifier{}, start_time};

    REQUIRE(fs::exists(filename_dated));
    REQUIRE(fs::exists(filename));

    std::string s{"New Record"};
    std::string formatted_log_statement;
    formatted_log_statement.append(s.data(), s.data() + s.size());

    rfh.write_log(LogRecord{nullptr,
                            0,
                            std::string_view{},
                            std::string_view{},
                            std::string{},
                            std::string_view{},
                            LogLevel::Info,
                            "INFO",
                            "I",
                            nullptr,
                            "",
                            formatted_log_statement,
                            {}});
  }

  std::vector<std::string> const file_contents_1 = testing::file_contents(filename_dated);
  REQUIRE_EQ(testing::file_contains(file_contents_1, "Initial Record"), true);

  std::vector<std::string> const file_contents = testing::file_contents(filename);
  REQUIRE_EQ(testing::file_contains(file_contents, "New Record"), true);

  testing::remove_file(filename);
  testing::remove_file(filename_dated);
}

/***/
TEST_CASE("rotating_file_sink_reopen_failure_does_not_crash")
{
#if defined(QUILL_NO_EXCEPTIONS)
  // This test deliberately forces open_file() to throw via a before_open callback to
  // simulate a disk-full reopen failure, so it requires exceptions-enabled builds.
  return;
#else
  fs::path const log_dir = "rotating_file_sink_reopen_failure";
  fs::path const filename = log_dir / "rotating_file_sink_reopen_failure.log";

  std::error_code ec;
  fs::remove_all(log_dir, ec);
  fs::create_directories(log_dir, ec);
  REQUIRE_FALSE(ec);

  // Fail only the second open_file() — the reopen that happens during the first
  // rotation — to leave the sink with no open file. Subsequent writes must recover
  // without crashing.
  size_t before_open_calls{0};
  FileEventNotifier file_event_notifier;
  file_event_notifier.before_open = [&before_open_calls](fs::path const&)
  {
    ++before_open_calls;
    if (before_open_calls == 2)
    {
      throw std::runtime_error{"simulated disk full during reopen"};
    }
  };

  RotatingFileSinkConfig cfg;
  cfg.set_rotation_max_file_size(512);
  cfg.set_open_mode('w');

  RotatingFileSink sink{filename, cfg, file_event_notifier};

  auto write = [&sink](std::string_view log_statement)
  {
    sink.write_log(LogRecord{nullptr,
                             0,
                             std::string_view{},
                             std::string_view{},
                             std::string{},
                             std::string_view{},
                             LogLevel::Info,
                             "INFO",
                             "I",
                             nullptr,
                             "",
                             log_statement,
                             {}});
  };

  write("Record [0]\n");

  std::string oversized_record = "Record [1]\n";
  oversized_record.append(600, 'x');

  // First oversized write triggers rotation. The reopen throws from before_open and
  // leaves the sink without an open file.
  try
  {
    write(oversized_record);
  }
  catch (std::exception const&)
  {
  }
  REQUIRE_EQ(before_open_calls, 2u);

  // Second oversized write re-enters rotation with a null file. Before the fix this
  // reached fsync_file() on a null handle and crashed with SIGSEGV. With the fix the
  // sink detects the missing handle, reopens the file (before_open call #3 now
  // succeeds), and the write goes through.
  write(oversized_record);
  REQUIRE_EQ(before_open_calls, 3u);

  // A third write should work normally — the sink is fully recovered.
  write("Record [2]\n");

  fs::remove_all(log_dir, ec);
#endif
}

/***/
TEST_CASE("rotating_file_sink_directory_scan_failure_throws")
{
#if defined(_WIN32) || defined(QUILL_NO_EXCEPTIONS)
  // Removing directory-list permission portably requires ACL manipulation on Windows.
  return;
#else
  fs::path const log_dir = "rotating_file_sink_scan_failure";
  fs::path const filename = log_dir / "application.log";
  fs::path const backup_filename = log_dir / "application.1.log";

  std::error_code ec;
  fs::remove_all(log_dir, ec);
  fs::create_directories(log_dir, ec);
  REQUIRE_FALSE(ec);

  std::string const active_prefix(500, 'A');
  std::string const backup_sentinel{"existing backup must survive"};
  testing::create_file(filename, active_prefix);
  testing::create_file(backup_filename, backup_sentinel);

  struct DirectoryCleanup
  {
    explicit DirectoryCleanup(fs::path in_path) : path{std::move(in_path)} {}
    ~DirectoryCleanup()
    {
      restore_permissions();
      std::error_code remove_ec;
      fs::remove_all(path, remove_ec);
    }

    void restore_permissions() const noexcept { (void)::chmod(path.string().c_str(), 0700); }

    fs::path path;
  } directory_cleanup{log_dir};

  if (::chmod(log_dir.string().c_str(), 0300) != 0)
  {
    return;
  }

  // Root and some filesystems can still enumerate this directory; skip when the failure cannot
  // be reproduced on the current platform.
  std::error_code probe_ec;
  fs::directory_iterator probe{log_dir, probe_ec};
  (void)probe;
  if (!probe_ec)
  {
    return;
  }

  // The sink cannot find the backups of the previous run, and a rotation that does not know of
  // application.1.log would rename the active file over it. It is not created, in either mode
  for (char const open_mode : {'a', 'w'})
  {
    RotatingFileSinkConfig cfg;
    cfg.set_rotation_max_file_size(512);
    cfg.set_open_mode(open_mode);

    REQUIRE_THROWS_AS(RotatingFileSink(filename, cfg, FileEventNotifier{}), QuillError);
  }

  directory_cleanup.restore_permissions();

  std::vector<std::string> const backup_contents = testing::file_contents(backup_filename);
  REQUIRE_EQ(backup_contents.size(), 1u);
  REQUIRE_EQ(backup_contents[0], backup_sentinel);

  std::vector<std::string> const active_contents = testing::file_contents(filename);
  REQUIRE_EQ(active_contents.size(), 1u);
  REQUIRE_EQ(active_contents[0], active_prefix);
#endif
}

TEST_CASE("rotating_file_sink_unicode_paths")
{
  fs::path const directory{u"rotating_file_sink_\u65e5\u672c"};
  auto const start_time = std::chrono::system_clock::time_point{std::chrono::seconds{1583376945}};
  using Naming = RotatingFileSinkConfig::RotationNamingScheme;

  for (Naming const naming : {Naming::Index, Naming::Date, Naming::DateAndTime})
  {
    fs::path const filename = directory / fs::path{u"\u65e5\u672c_\u00e9.log"};
    fs::path const backup = directory /
      fs::path{naming == Naming::Index    ? u"\u65e5\u672c_\u00e9.1.log"
                 : naming == Naming::Date ? u"\u65e5\u672c_\u00e9.20200305.log"
                                          : u"\u65e5\u672c_\u00e9.20200305_025545.log"};

    RotatingFileSinkConfig config;
    config.set_timezone(Timezone::GmtTime);
    config.set_rotation_naming_scheme(naming);
    config.set_rotation_max_file_size(512);
    config.set_max_backup_files(1);

    auto write_record = [](RotatingFileSink& sink, char value)
    {
      sink.write_log(LogRecord{
        nullptr, 1583376945000000000ull, {}, {}, {}, {}, LogLevel::Info, "INFO", "I", nullptr, {}, std::string(399, value) + '\n', {}});
    };

    {
      RotatingFileSink sink{filename, config, {}, start_time};
      write_record(sink, 'A');
      write_record(sink, 'B');
    }

    REQUIRE(testing::file_contents(backup) == std::vector<std::string>{std::string(399, 'A')});

#if !defined(_WIN32)
    fs::path const unrelated_symlink = directory / "unrelated.1.log";
    std::error_code symlink_error;
    fs::create_symlink(backup.filename(), unrelated_symlink, symlink_error);
#endif

    {
      // Append-mode recovery must recognize the Unicode backup and enforce retention.
      RotatingFileSink sink{filename, config, {}, start_time};
      write_record(sink, 'C');
    }

    REQUIRE(testing::file_contents(backup) == std::vector<std::string>{std::string(399, 'B')});
    REQUIRE(testing::file_contents(filename) == std::vector<std::string>{std::string(399, 'C')});

#if !defined(_WIN32)
    if (!symlink_error)
    {
      REQUIRE(fs::is_symlink(unrelated_symlink));
      REQUIRE(fs::remove(unrelated_symlink));
    }
#endif
    REQUIRE(fs::remove(filename));
    REQUIRE(fs::remove(backup));
    REQUIRE(fs::is_empty(directory));
  }

  REQUIRE(fs::remove(directory));
}

/***/
TEST_CASE("rotating_file_sink_binary_records_rotate_by_size_after_the_file_header")
{
  fs::path const filename = "rotating_file_sink_binary_records.bin";
  fs::path const filename_1 = "rotating_file_sink_binary_records.1.bin";
  fs::path const filename_2 = "rotating_file_sink_binary_records.2.bin";
  fs::path const filename_3 = "rotating_file_sink_binary_records.3.bin";

  testing::remove_file(filename);
  testing::remove_file(filename_1);
  testing::remove_file(filename_2);
  testing::remove_file(filename_3);

  // A header with bytes that a text file would not keep, such as the global header of a pcap file
  std::string const file_header{
    "\xd4\xc3\xb2\xa1\x02\x00\x04\x00\x00\x00\x00\x00"
    "\x00\x00\x00\x00\xff\xff\x00\x00\x01\x00\x00\x00",
    24};

  // Two records fit in a file after its header, and the third rotates it
  static constexpr size_t record_size{200};
  std::vector<std::string> const records{
    std::string(record_size, '\0'), std::string(record_size, '\n'), std::string(record_size, '\r'),
    std::string(record_size, '\xff'), std::string(record_size, 'A')};

  {
    RotatingFileSinkConfig cfg;
    cfg.set_rotation_max_file_size(512);
    cfg.set_open_mode('w');
    cfg.set_file_header(file_header);

    RotatingFileSink sink{filename, cfg};

    for (std::string const& record : records)
    {
      sink.write_binary(BinaryRecord{nullptr, 0, std::string_view{}, std::string_view{},
                                     std::string_view{}, std::string_view{},
                                     reinterpret_cast<std::byte const*>(record.data()), record.size()});
    }
  }

  REQUIRE(read_file_bytes(filename_2) == file_header + records[0] + records[1]);
  REQUIRE(read_file_bytes(filename_1) == file_header + records[2] + records[3]);
  REQUIRE(read_file_bytes(filename) == file_header + records[4]);
  REQUIRE_FALSE(fs::exists(filename_3));

  testing::remove_file(filename);
  testing::remove_file(filename_1);
  testing::remove_file(filename_2);
}

/***/
TEST_CASE("rotating_file_sink_counts_the_frame_of_a_binary_record")
{
  fs::path const filename = "rotating_file_sink_binary_frames.bin";
  fs::path const filename_1 = "rotating_file_sink_binary_frames.1.bin";
  fs::path const filename_2 = "rotating_file_sink_binary_frames.2.bin";

  testing::remove_file(filename);
  testing::remove_file(filename_1);
  testing::remove_file(filename_2);

  // Two records of 250 bytes fill 500 of the 512 bytes of a file. Their frames of 12 bytes take
  // the rest, so the second record no longer fits and goes to the next file with its frame
  std::string const record(250, 'r');
  uint64_t const timestamp{7};

  std::string frame{reinterpret_cast<char const*>(&timestamp), sizeof(timestamp)};
  uint32_t const record_size{250};
  frame.append(reinterpret_cast<char const*>(&record_size), sizeof(record_size));

  {
    RotatingFileSinkConfig cfg;
    cfg.set_rotation_max_file_size(512);
    cfg.set_open_mode('w');
    cfg.set_binary_record_framing(BinaryRecordFraming::TimestampAndSize);

    RotatingFileSink sink{filename, cfg};

    for (size_t i = 0; i < 2; ++i)
    {
      sink.write_binary(BinaryRecord{nullptr, timestamp, std::string_view{}, std::string_view{},
                                     std::string_view{}, std::string_view{},
                                     reinterpret_cast<std::byte const*>(record.data()), record.size()});
    }
  }

  REQUIRE(read_file_bytes(filename_1) == frame + record);
  REQUIRE(read_file_bytes(filename) == frame + record);
  REQUIRE_FALSE(fs::exists(filename_2));

  testing::remove_file(filename);
  testing::remove_file(filename_1);
}

/***/
TEST_CASE("rotating_json_file_sink_ignores_binary_records")
{
  fs::path const filename = "rotating_json_file_sink_ignores_binary_records.json";
  fs::path const backup_filename = "rotating_json_file_sink_ignores_binary_records.1.json";
  testing::remove_file(filename);
  testing::remove_file(backup_filename);

  MacroMetadata const macro_metadata{"file.cpp:1", "function",     "message",
                                     nullptr,      LogLevel::Info, MacroMetadata::Event::Log};

  static constexpr uint64_t start_timestamp = 1'686'528'000'000'000'000ull;
  constexpr uint64_t one_minute_ns = 60'000'000'000ull;
  auto const write_json_record = [&macro_metadata](RotatingJsonFileSink& sink)
  {
    sink.write_log(LogRecord{&macro_metadata,
                             start_timestamp,
                             "thread_id",
                             std::string_view{},
                             std::string{},
                             "logger",
                             LogLevel::Info,
                             "INFO",
                             "I",
                             nullptr,
                             "message",
                             "",
                             {}});
  };

  {
    RotatingFileSinkConfig cfg;
    cfg.set_open_mode('w');
    cfg.set_rotation_max_file_size(512);
    cfg.set_max_backup_files(1);
    cfg.set_rotation_frequency_and_interval('m', 1);
    cfg.set_rotation_naming_scheme(RotatingFileSinkConfig::RotationNamingScheme::Index);

    RotatingJsonFileSink sink{
      filename, cfg, FileEventNotifier{},
      std::chrono::system_clock::time_point{std::chrono::seconds{start_timestamp / 1'000'000'000u}}};

    write_json_record(sink);

    // The bytes of a binary record are not JSON: the sink writes nothing for it
    std::string const binary_record(1024, '\0');
    BinaryRecord record{nullptr,
                        start_timestamp,
                        {},
                        {},
                        {},
                        {},
                        reinterpret_cast<std::byte const*>(binary_record.data()),
                        binary_record.size()};
    sink.write_binary(record);
    write_json_record(sink);

    REQUIRE_FALSE(fs::exists(backup_filename));

    record.timestamp += one_minute_ns;
    sink.write_binary(record);
  }

  CHECK(testing::file_contents(filename).empty());
  std::vector<std::string> const file_contents = testing::file_contents(backup_filename);
  REQUIRE_EQ(file_contents.size(), 2);
  REQUIRE_EQ(file_contents[0].front(), '{');
  REQUIRE_EQ(file_contents[0].back(), '}');
  REQUIRE_EQ(file_contents[0], file_contents[1]);

  testing::remove_file(filename);
  testing::remove_file(backup_filename);
}

/***/
TEST_CASE("rotating_sink_retries_only_the_original_external_target")
{
#if defined(_WIN32) || defined(QUILL_NO_EXCEPTIONS)
  return;
#else
  fs::path const directory{"rotating_sink_retries_only_the_original_external_target"};
  fs::path const original = directory / "original.log";
  fs::path const other = directory / "other.log";
  fs::path const alias = directory / "current.log";
  REQUIRE(fs::create_directory(directory));
  testing::create_file(other, "other target\n");
  fs::create_symlink(original.filename(), alias);

  {
    RotatingFileSinkConfig config;
    config.set_open_mode('a');
    RotatingFileSink sink{alias, config};

    write_log_statement(sink, 1, "before replacement\n");
    sink.flush_sink(SinkFlushReason::Explicit);

    REQUIRE(fs::remove(alias));
    fs::create_symlink(other.filename(), alias);
    REQUIRE(fs::remove(original));

    // The path leads to another file, which is reported once
    write_log_statement(sink, 2, "unlinked\n");
    CHECK_THROWS_AS(sink.flush_sink(SinkFlushReason::Explicit), QuillError);
    write_log_statement(sink, 3, "wrong target\n");
    sink.flush_sink(SinkFlushReason::Explicit);
    CHECK_EQ(read_file_bytes(other), "other target\n");

    REQUIRE(fs::remove(alias));
    fs::create_symlink(original.filename(), alias);
    sink.flush_sink(SinkFlushReason::Explicit);
    write_log_statement(sink, 4, "recovered\n");
    sink.flush_sink(SinkFlushReason::Explicit);
    CHECK_EQ(read_file_bytes(original), "recovered\n");
  }

  fs::remove_all(directory);
#endif
}

/***/
TEST_CASE("rotating_sink_rejects_a_symbolic_link_to_its_file")
{
#if defined(_WIN32) || defined(QUILL_NO_EXCEPTIONS)
  return;
#else
  fs::path const directory{"rotating_sink_rejects_a_symbolic_link_to_its_file"};
  fs::path const target = directory / "target.log";
  fs::path const alias = directory / "current.log";
  fs::path const linked_directory{"rotating_sink_rejects_a_symbolic_link_to_its_file_dir"};
  REQUIRE(fs::create_directory(directory));
  testing::create_file(target, "initial\n");
  fs::create_symlink(target.filename(), alias);
  fs::create_directory_symlink(directory.filename(), linked_directory);

  RotatingFileSinkConfig config;
  config.set_open_mode('w');
  config.set_rotation_max_file_size(512);

  // A rotation would rename the link and not the file
  REQUIRE_THROWS_AS(RotatingFileSink(alias, config), QuillError);
  CHECK(fs::is_symlink(alias));
  CHECK_EQ(read_file_bytes(target), "initial\n");

  // A symbolic link to the directory of the file still rotates the file
  {
    RotatingFileSink sink{linked_directory / "app.log", config};
    write_log_statement(sink, 1, std::string(399, 'a') + '\n');
    write_log_statement(sink, 2, std::string(399, 'b') + '\n');
    sink.flush_sink(SinkFlushReason::Explicit);
  }

  CHECK_EQ(read_file_bytes(directory / "app.1.log"), std::string(399, 'a') + '\n');
  CHECK_EQ(read_file_bytes(directory / "app.log"), std::string(399, 'b') + '\n');

  fs::remove(linked_directory);
  fs::remove_all(directory);
#endif
}

/***/
TEST_CASE("rotating_sink_reopened_by_a_write_checks_rotation_against_the_new_file")
{
#if defined(_WIN32) || defined(QUILL_NO_EXCEPTIONS)
  return;
#else
  // An hourly rotation falls due while the replaced file cannot be opened. The write that opens it
  // again must not rotate the new, empty file, which would leave its first record alone in a backup
  fs::path const directory{"rotating_sink_reopened_by_a_write_checks_rotation"};
  fs::path const filename = directory / "app.log";
  REQUIRE(fs::create_directory(directory));

  uint64_t const day_ns{86'400ull * 1'000'000'000ull};
  uint64_t const day_one{1'767'225'600ull * 1'000'000'000ull}; // 2026-01-01 00:00:00 UTC
  uint64_t const day_five{day_one + 4u * day_ns};

  {
    RotatingFileSinkConfig config;
    config.set_open_mode('a');
    config.set_timezone(Timezone::GmtTime);
    config.set_rotation_naming_scheme(RotatingFileSinkConfig::RotationNamingScheme::Date);
    config.set_rotation_frequency_and_interval('H', 1);
    std::chrono::system_clock::time_point const start_time{
      std::chrono::duration_cast<std::chrono::system_clock::duration>(std::chrono::nanoseconds{day_one})};
    RotatingFileSink sink{filename, config, FileEventNotifier{}, start_time};

    write_log_statement(sink, day_one, "day one\n");
    sink.flush_sink(SinkFlushReason::Explicit);

    REQUIRE(fs::remove(filename));
    REQUIRE(fs::remove(directory));
    write_log_statement(sink, day_one + 1u, "unlinked\n");
    CHECK_THROWS_AS(sink.flush_sink(SinkFlushReason::Explicit), QuillError);
    REQUIRE(fs::create_directory(directory));

    write_log_statement(sink, day_five, "day five 0\n");
    write_log_statement(sink, day_five + 1u, "day five 1\n");
    sink.flush_sink(SinkFlushReason::Explicit);
  }

  size_t file_count{0};
  for (auto const& entry : fs::directory_iterator(directory))
  {
    (void)entry;
    ++file_count;
  }

  CHECK_EQ(file_count, 1u);
  CHECK_EQ(read_file_bytes(filename), "day five 0\nday five 1\n");
  fs::remove_all(directory);
#endif
}

/***/
TEST_CASE("rotating_sink_reopened_by_a_write_names_the_backup_of_the_new_file")
{
#if defined(_WIN32) || defined(QUILL_NO_EXCEPTIONS)
  return;
#else
  // The replaced file already holds records when a write opens it again. The size rotation of that
  // write names the backup after the reopen, not after the removed file
  fs::path const directory{"rotating_sink_reopened_by_a_write_names_the_backup"};
  fs::path const filename = directory / "app.log";
  REQUIRE(fs::create_directory(directory));

  uint64_t const day_ns{86'400ull * 1'000'000'000ull};
  uint64_t const day_one{1'767'225'600ull * 1'000'000'000ull}; // 2026-01-01 00:00:00 UTC
  uint64_t const day_two{day_one + day_ns};

  {
    RotatingFileSinkConfig config;
    config.set_open_mode('a');
    config.set_timezone(Timezone::GmtTime);
    config.set_rotation_naming_scheme(RotatingFileSinkConfig::RotationNamingScheme::Date);
    config.set_rotation_max_file_size(512);
    std::chrono::system_clock::time_point const start_time{
      std::chrono::duration_cast<std::chrono::system_clock::duration>(std::chrono::nanoseconds{day_one})};
    RotatingFileSink sink{filename, config, FileEventNotifier{}, start_time};

    write_log_statement(sink, day_one, "day one\n");
    sink.flush_sink(SinkFlushReason::Explicit);

    REQUIRE(fs::remove(filename));
    REQUIRE(fs::remove(directory));
    write_log_statement(sink, day_one + 1u, "unlinked\n");
    CHECK_THROWS_AS(sink.flush_sink(SinkFlushReason::Explicit), QuillError);
    REQUIRE(fs::create_directory(directory));
    testing::create_file(filename, std::string(500, 'x'));

    write_log_statement(sink, day_two, std::string(29, 'y') + "\n");
    sink.flush_sink(SinkFlushReason::Explicit);
  }

  CHECK_EQ(read_file_bytes(directory / "app.20260102.log"), std::string(500, 'x'));
  CHECK_EQ(read_file_bytes(filename), std::string(29, 'y') + "\n");
  fs::remove_all(directory);
#endif
}

/***/
TEST_CASE("write_binary_passes_a_record_without_bytes_to_before_write")
{
  fs::path const filename = "write_binary_passes_a_record_without_bytes_to_before_write.bin";
  testing::remove_file(filename);

  {
    RotatingFileSinkConfig cfg;
    cfg.set_open_mode('w');
    cfg.set_rotation_max_file_size(1024);

    // The callback delimits every record, also one without bytes
    FileEventNotifier file_event_notifier;
    file_event_notifier.before_write = [](std::string_view bytes)
    { return "<" + std::string{bytes} + ">"; };

    RotatingFileSink sink{filename, cfg, file_event_notifier};

    std::string const bytes{"record"};
    sink.write_binary(BinaryRecord{nullptr, 0, std::string_view{}, std::string_view{},
                                   std::string_view{}, std::string_view{},
                                   reinterpret_cast<std::byte const*>(bytes.data()), bytes.size()});

    sink.write_binary(BinaryRecord{nullptr, 0, std::string_view{}, std::string_view{},
                                   std::string_view{}, std::string_view{}, nullptr, 0});
  }

  REQUIRE(read_file_bytes(filename) == "<record><>");

  testing::remove_file(filename);
}

/***/
TEST_CASE("write_binary_rotates_for_records_that_before_write_makes_larger")
{
  fs::path const filename = "write_binary_rotates_for_records_that_before_write_makes_larger.bin";
  fs::path const filename_1 =
    "write_binary_rotates_for_records_that_before_write_makes_larger.1.bin";
  fs::path const filename_2 =
    "write_binary_rotates_for_records_that_before_write_makes_larger.2.bin";
  testing::remove_file(filename);
  testing::remove_file(filename_1);
  testing::remove_file(filename_2);

  {
    RotatingFileSinkConfig cfg;
    cfg.set_open_mode('w');
    cfg.set_rotation_max_file_size(512);

    // Each record is written as 300 bytes, also one without bytes of its own
    FileEventNotifier file_event_notifier;
    file_event_notifier.before_write = [](std::string_view) { return std::string(300, 'x'); };

    RotatingFileSink sink{filename, cfg, file_event_notifier};

    for (int i = 0; i < 4; ++i)
    {
      sink.write_binary(BinaryRecord{nullptr, 0, std::string_view{}, std::string_view{},
                                     std::string_view{}, std::string_view{}, nullptr, 0});
    }
  }

  // The size rotation estimates a record before before_write, so a file can exceed the limit by
  // one record, as it can with log statements, and the next record rotates it
  REQUIRE_EQ(fs::file_size(filename), 600u);
  REQUIRE_EQ(fs::file_size(filename_1), 600u);
  REQUIRE_FALSE(fs::exists(filename_2));

  testing::remove_file(filename);
  testing::remove_file(filename_1);
}

/***/
TEST_CASE("time_rotation_skipped_for_file_with_only_its_header")
{
  uint64_t const timestamp_20230612 = 1686528000000000000;
  uint64_t const one_minute_ns = std::chrono::nanoseconds(std::chrono::minutes(1)).count();

  fs::path const filename = "time_rotation_skipped_for_file_with_only_its_header.csv";

  // Opened at 00:00, but the first record arrives at 00:10. Until then the file has only its
  // header, so it is not rotated and its backup covers 00:10 onwards
  fs::path const expected_backup =
    "time_rotation_skipped_for_file_with_only_its_header.20230612_001000.csv";
  fs::path const stale_backup =
    "time_rotation_skipped_for_file_with_only_its_header.20230612_000000.csv";

  testing::remove_file(filename);
  testing::remove_file(expected_backup);
  testing::remove_file(stale_backup);

  {
    RotatingFileSinkConfig cfg;
    cfg.set_rotation_frequency_and_interval('m', 1);
    cfg.set_rotation_naming_scheme(RotatingFileSinkConfig::RotationNamingScheme::DateAndTime);
    cfg.set_timezone(Timezone::GmtTime);
    cfg.set_open_mode('w');
    cfg.set_file_header("id,name\n");

    RotatingFileSink sink{filename, cfg, FileEventNotifier{},
                          std::chrono::time_point<std::chrono::system_clock>(
                            std::chrono::seconds(timestamp_20230612 / 1000000000))};

    write_log_statement(sink, timestamp_20230612 + 10 * one_minute_ns, "0,first\n");
    write_log_statement(sink, timestamp_20230612 + 11 * one_minute_ns, "1,second\n");
  }

  REQUIRE_FALSE(fs::exists(stale_backup));
  REQUIRE(read_file_bytes(expected_backup) == "id,name\n0,first\n");
  REQUIRE(read_file_bytes(filename) == "id,name\n1,second\n");

  testing::remove_file(filename);
  testing::remove_file(expected_backup);
  testing::remove_file(stale_backup);
}

/***/
TEST_CASE("time_rotation_rotates_an_appended_file_smaller_than_its_header")
{
  uint64_t const timestamp_20230612 = 1686528000000000000;
  uint64_t const one_minute_ns = std::chrono::nanoseconds(std::chrono::minutes(1)).count();

  fs::path const filename = "time_rotation_rotates_an_appended_file_smaller_than_its_header.csv";

  // The file that is appended to has content, although less than a header, and is rotated
  fs::path const expected_backup =
    "time_rotation_rotates_an_appended_file_smaller_than_its_header.20230612_000000.csv";

  testing::remove_file(filename);
  testing::remove_file(expected_backup);
  testing::create_file(filename, "x");

  {
    RotatingFileSinkConfig cfg;
    cfg.set_rotation_frequency_and_interval('m', 1);
    cfg.set_rotation_naming_scheme(RotatingFileSinkConfig::RotationNamingScheme::DateAndTime);
    cfg.set_timezone(Timezone::GmtTime);
    cfg.set_open_mode('a');
    cfg.set_file_header("id,name\n");

    RotatingFileSink sink{filename, cfg, FileEventNotifier{},
                          std::chrono::time_point<std::chrono::system_clock>(
                            std::chrono::seconds(timestamp_20230612 / 1000000000))};

    // A file with content gets no header
    REQUIRE(read_file_bytes(filename) == "x");

    write_log_statement(sink, timestamp_20230612 + 10 * one_minute_ns, "0,first\n");
  }

  REQUIRE(read_file_bytes(expected_backup) == "x");
  REQUIRE(read_file_bytes(filename) == "id,name\n0,first\n");

  testing::remove_file(filename);
  testing::remove_file(expected_backup);
}

/***/
TEST_CASE("time_rotation_rotates_an_appended_file_of_the_size_of_its_header")
{
  uint64_t const timestamp_20230612 = 1686528000000000000;
  uint64_t const one_minute_ns = std::chrono::nanoseconds(std::chrono::minutes(1)).count();

  fs::path const filename = "time_rotation_rotates_an_appended_file_of_the_size_of_its_header.csv";

  // The file that is appended to is as long as a header, but the sink did not write it: it has
  // content of its own and is rotated
  fs::path const expected_backup =
    "time_rotation_rotates_an_appended_file_of_the_size_of_its_header.20230612_000000.csv";

  testing::remove_file(filename);
  testing::remove_file(expected_backup);
  testing::create_file(filename, "OLD-DATA");

  {
    RotatingFileSinkConfig cfg;
    cfg.set_rotation_frequency_and_interval('m', 1);
    cfg.set_rotation_naming_scheme(RotatingFileSinkConfig::RotationNamingScheme::DateAndTime);
    cfg.set_timezone(Timezone::GmtTime);
    cfg.set_open_mode('a');
    cfg.set_file_header("HEADER01");

    RotatingFileSink sink{filename, cfg, FileEventNotifier{},
                          std::chrono::time_point<std::chrono::system_clock>(
                            std::chrono::seconds(timestamp_20230612 / 1000000000))};

    write_log_statement(sink, timestamp_20230612 + 10 * one_minute_ns, "NEW");
  }

  REQUIRE(read_file_bytes(expected_backup) == "OLD-DATA");
  REQUIRE(read_file_bytes(filename) == "HEADER01NEW");

  testing::remove_file(filename);
  testing::remove_file(expected_backup);
}

/***/
TEST_CASE("rotation_on_creation_rotates_a_file_smaller_than_the_header")
{
  fs::path const filename = "rotation_on_creation_rotates_a_file_smaller_than_the_header.csv";
  fs::path const filename_1 = "rotation_on_creation_rotates_a_file_smaller_than_the_header.1.csv";

  testing::remove_file(filename);
  testing::remove_file(filename_1);
  testing::create_file(filename, "x");

  {
    // Opening the file for writing would truncate it, so it is rotated first whatever its size
    RotatingFileSinkConfig cfg;
    cfg.set_rotation_max_file_size(1024);
    cfg.set_rotation_on_creation(true);
    cfg.set_open_mode('w');
    cfg.set_file_header("id,name\n");

    RotatingFileSink sink{filename, cfg};
  }

  REQUIRE(read_file_bytes(filename_1) == "x");
  REQUIRE(read_file_bytes(filename) == "id,name\n");

  testing::remove_file(filename);
  testing::remove_file(filename_1);
}

/***/
TEST_CASE("rename_failure_reopens_the_file_without_another_header")
{
  fs::path const filename = "rename_failure_reopens_the_file_without_another_header.csv";
  fs::path const filename_1 = "rename_failure_reopens_the_file_without_another_header.1.csv";

  testing::remove_file(filename);
  testing::remove_file(filename_1);

  // Each row fills more than half of the file, so the second one is due for a rotation
  std::string const first_row = "0," + std::string(300, 'a') + "\n";
  std::string const second_row = "1," + std::string(300, 'b') + "\n";

  {
    RotatingFileSinkConfig cfg;
    cfg.set_rotation_max_file_size(512);
    cfg.set_open_mode('w');
    cfg.set_file_header("id,name\n");

    FailingRenameRotatingFileSink sink{filename, cfg};

    write_log_statement(sink, 0, first_row);

    // The rotation cannot rename the file and opens it again to append to it. It has content,
    // so the header is not written in the middle of it
    write_log_statement(sink, 0, second_row);
  }

  REQUIRE_FALSE(fs::exists(filename_1));
  REQUIRE(read_file_bytes(filename) == "id,name\n" + first_row + second_row);

  testing::remove_file(filename);
}

/***/
TEST_CASE("size_rotation_counts_what_after_open_writes_to_a_new_file")
{
  fs::path const filename = "size_rotation_counts_what_after_open_writes.log";
  fs::path const filename_1 = "size_rotation_counts_what_after_open_writes.1.log";
  fs::path const filename_2 = "size_rotation_counts_what_after_open_writes.2.log";

  testing::remove_file(filename);
  testing::remove_file(filename_1);
  testing::remove_file(filename_2);

  // The callback writes a preamble of 240 bytes to every file it is opened for. It is called
  // before the sink writes the header, so the preamble comes first
  std::string const preamble(240, 'p');

  FileEventNotifier file_event_notifier;
  file_event_notifier.after_open = [&preamble](fs::path const&, FileEventNotifierHandle file)
  {
#if defined(_WIN32)
    DWORD bytes_written{0};
    REQUIRE(::WriteFile(file, preamble.data(), static_cast<DWORD>(preamble.size()), &bytes_written, nullptr));
#else
    StreamSink::safe_fwrite(preamble.data(), sizeof(char), preamble.size(), file);
#endif
  };

  std::string const record(110, 'r');

  {
    RotatingFileSinkConfig cfg;
    cfg.set_rotation_max_file_size(512);
    cfg.set_open_mode('w');
    cfg.set_file_header("HEAD");

    RotatingFileSink sink{filename, cfg, file_event_notifier};

    // Two records fit in a file of 512 bytes after the 244 bytes that it starts with
    for (size_t i = 0; i < 5; ++i)
    {
      write_log_statement(sink, 0, record);
    }
  }

  REQUIRE(read_file_bytes(filename_2) == preamble + "HEAD" + record + record);
  REQUIRE(read_file_bytes(filename_1) == preamble + "HEAD" + record + record);
  REQUIRE(read_file_bytes(filename) == preamble + "HEAD" + record);

  testing::remove_file(filename);
  testing::remove_file(filename_1);
  testing::remove_file(filename_2);
}

/***/
TEST_CASE("rotating_file_sink_size_rotation_with_the_write_buffer_disabled")
{
  fs::path const filename = "rotating_file_sink_write_buffer_disabled.log";
  fs::path const filename_1 = "rotating_file_sink_write_buffer_disabled.1.log";
  fs::path const filename_2 = "rotating_file_sink_write_buffer_disabled.2.log";

  {
    auto rfh = RotatingFileSink{filename,
                                []()
                                {
                                  RotatingFileSinkConfig cfg;
                                  cfg.set_rotation_max_file_size(1024);
                                  cfg.set_open_mode('w');

                                  // Every record goes through the handle of the file
                                  cfg.set_write_buffer_size(0);
                                  return cfg;
                                }(),
                                FileEventNotifier{}};

    // Two records fit in a file, so the third and the fifth one rotate it
    for (size_t i = 0; i < 5; ++i)
    {
      std::string formatted_log_statement{"Record [" + std::to_string(i) + "]"};
      formatted_log_statement.resize(400, '.');
      formatted_log_statement.push_back('\n');

      rfh.write_log(LogRecord{nullptr,
                              0,
                              std::string_view{},
                              std::string_view{},
                              std::string{},
                              std::string_view{},
                              LogLevel::Info,
                              "INFO",
                              "I",
                              nullptr,
                              "",
                              formatted_log_statement,
                              {}});
    }
  }

  std::vector<std::string> const file_contents = testing::file_contents(filename);
  REQUIRE_EQ(file_contents.size(), 1);
  REQUIRE_EQ(testing::file_contains(file_contents, "Record [4]"), true);

  std::vector<std::string> const file_contents_1 = testing::file_contents(filename_1);
  REQUIRE_EQ(file_contents_1.size(), 2);
  REQUIRE_EQ(testing::file_contains(file_contents_1, "Record [2]"), true);
  REQUIRE_EQ(testing::file_contains(file_contents_1, "Record [3]"), true);

  std::vector<std::string> const file_contents_2 = testing::file_contents(filename_2);
  REQUIRE_EQ(file_contents_2.size(), 2);
  REQUIRE_EQ(testing::file_contains(file_contents_2, "Record [0]"), true);
  REQUIRE_EQ(testing::file_contains(file_contents_2, "Record [1]"), true);

  testing::remove_file(filename);
  testing::remove_file(filename_1);
  testing::remove_file(filename_2);
}

/**
 * The daily rotation times of a sink that uses local time come from mktime(), which returns -1 for
 * a time that it cannot represent
 */
TEST_CASE("mktime_throws_for_a_time_that_cannot_be_represented")
{
#if defined(QUILL_NO_EXCEPTIONS)
  return;
#else
  tm local_time{};
  local_time.tm_year = 120;
  local_time.tm_mon = 5;
  local_time.tm_mday = 15;
  local_time.tm_hour = 12;
  local_time.tm_isdst = -1;

  tm expected_local_time = local_time;
  REQUIRE_EQ(detail::mktime(&local_time), std::mktime(&expected_local_time));

  // The month after the last one of the last year that a tm has
  tm unrepresentable_time{};
  unrepresentable_time.tm_year = (std::numeric_limits<int>::max)();
  unrepresentable_time.tm_mon = 12;
  unrepresentable_time.tm_mday = 1;
  unrepresentable_time.tm_isdst = -1;

  REQUIRE_THROWS_AS(detail::mktime(&unrepresentable_time), QuillError);
#endif
}

/***/
TEST_CASE("rotating_sinks_that_fail_to_open_leave_stdout_and_stderr_open")
{
#if defined(_WIN32) || defined(QUILL_NO_EXCEPTIONS) || QUILL_HAS_FEATURE(thread_sanitizer) ||      \
  defined(__SANITIZE_THREAD__)
  // The check needs POSIX file descriptors and a fork, which is unsupported under TSan
  return;
#else
  // StreamSink gives the file names stdout and stderr the streams of the process. The sinks are
  // created in a child, so that a stream that they close does not hide the output of the test.
  // What is buffered is written first, so that the child does not write it again
  std::fflush(nullptr);
  pid_t const child = fork();
  REQUIRE_NE(child, -1);

  if (child == 0)
  {
    FileEventNotifier failing_open;
    failing_open.before_open = [](fs::path const&) { throw QuillError{"before_open failed"}; };

    int thrown{0};

    try
    {
      RotatingFileSink sink{"stdout", RotatingFileSinkConfig{}, failing_open};
    }
    catch (QuillError const&)
    {
      ++thrown;
    }

    try
    {
      RotatingJsonFileSink sink{"stderr", RotatingFileSinkConfig{}, failing_open};
    }
    catch (QuillError const&)
    {
      ++thrown;
    }

    bool const streams_open = (fcntl(STDOUT_FILENO, F_GETFD) != -1) && (fcntl(STDERR_FILENO, F_GETFD) != -1);
    std::_Exit(((thrown == 2) && streams_open) ? EXIT_SUCCESS : EXIT_FAILURE);
  }

  int status{0};
  REQUIRE_EQ(waitpid(child, &status, 0), child);
  REQUIRE(WIFEXITED(status));
  REQUIRE_EQ(WEXITSTATUS(status), EXIT_SUCCESS);
#endif
}

TEST_SUITE_END();
