#include "doctest/doctest.h"

#include "quill/Backend.h"

#include "quill/backend/BackendUtilities.h"
#include "quill/backend/BackendWorker.h"
#include "quill/backend/BackendWorkerLock.h"
#include "quill/backend/ThreadUtilities.h"
#include "quill/backend/Utf8Conv.h"
#include "quill/core/Filesystem.h"
#include "quill/core/SinkManager.h"
#include "quill/sinks/FileSink.h"

#include <type_traits>

#include <cstddef>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

TEST_SUITE_BEGIN("BackendUtilities");

using namespace quill;
using namespace quill::detail;

TEST_CASE("backend_options_is_an_aggregate")
{
  // Allows designated initializers in C++20
  static_assert(std::is_aggregate_v<quill::BackendOptions>);

  quill::BackendOptions const options{"custom_backend"};
  REQUIRE_EQ(options.thread_name, "custom_backend");
  // The members after the one given keep their defaults
#if defined(__ANDROID__)
  REQUIRE_EQ(options.sleep_duration, std::chrono::milliseconds{10});
#else
  REQUIRE_EQ(options.sleep_duration, std::chrono::microseconds{500});
#endif
}

TEST_CASE("backend_options_spin_wait_duration_defaults_to_10us")
{
  quill::BackendOptions const options{};
  REQUIRE_EQ(options.spin_wait_duration, std::chrono::microseconds{10});
}

TEST_CASE("validate_options_rejects_a_spin_wait_duration_outside_0_to_1ms")
{
#if defined(QUILL_NO_EXCEPTIONS)
  return;
#else
  quill::BackendOptions options;

  options.spin_wait_duration = std::chrono::nanoseconds{-1};
  REQUIRE_THROWS_AS(BackendWorker::validate_options(options), quill::QuillError);

  options.spin_wait_duration = std::chrono::microseconds{1001};
  REQUIRE_THROWS_AS(BackendWorker::validate_options(options), quill::QuillError);

  options.spin_wait_duration = std::chrono::nanoseconds{0};
  REQUIRE_NOTHROW(BackendWorker::validate_options(options));

  options.spin_wait_duration = std::chrono::milliseconds{1};
  REQUIRE_NOTHROW(BackendWorker::validate_options(options));
#endif
}

TEST_CASE("validate_options_rejects_negative_durations")
{
#if defined(QUILL_NO_EXCEPTIONS)
  return;
#else
  quill::BackendOptions options;
  options.sleep_duration = std::chrono::nanoseconds{-1};
  REQUIRE_THROWS_AS(BackendWorker::validate_options(options), quill::QuillError);

  options = quill::BackendOptions{};
  options.log_timestamp_ordering_grace_period = std::chrono::microseconds{-1};
  REQUIRE_THROWS_AS(BackendWorker::validate_options(options), quill::QuillError);

  options = quill::BackendOptions{};
  options.rdtsc_resync_interval = std::chrono::milliseconds{-1};
  REQUIRE_THROWS_AS(BackendWorker::validate_options(options), quill::QuillError);

  options = quill::BackendOptions{};
  options.sink_min_flush_interval = std::chrono::milliseconds{-1};
  REQUIRE_THROWS_AS(BackendWorker::validate_options(options), quill::QuillError);

  options = quill::BackendOptions{};
  REQUIRE_NOTHROW(BackendWorker::validate_options(options));
#endif
}

TEST_CASE("version_macros_match_version_constants")
{
  static_assert(QUILL_VERSION == (QUILL_VERSION_MAJOR * 10000 + QUILL_VERSION_MINOR * 100 + QUILL_VERSION_PATCH));
  static_assert(quill::Version == QUILL_VERSION);
  static_assert(quill::VersionMajor == QUILL_VERSION_MAJOR);

  // The inline namespace is named after the major version
  REQUIRE_EQ(&quill::v15::VersionMajor, &quill::VersionMajor);
}

TEST_CASE("normalize_file_sink_path_preserves_special_paths")
{
  REQUIRE_EQ(normalize_file_sink_path(fs::path{"stdout"}).string(), "stdout");
  REQUIRE_EQ(normalize_file_sink_path(fs::path{"stderr"}).string(), "stderr");
  REQUIRE_EQ(normalize_file_sink_path(fs::path{"/dev/null"}).string(), "/dev/null");
}

TEST_CASE("normalize_file_sink_path_missing_directory_without_creation_throws")
{
  fs::path const missing_dir = "backend_utilities_missing_dir";
  std::error_code ec;
  fs::remove_all(missing_dir, ec);

#if !defined(QUILL_NO_EXCEPTIONS)
  auto const normalize_missing_path = [&]()
  { return normalize_file_sink_path(missing_dir / "missing.log", false); };
  REQUIRE_THROWS_AS(normalize_missing_path(), QuillError);
#endif
}

TEST_CASE("sink_manager_get_sink_missing_path_throws")
{
  fs::path const missing_dir = "sink_manager_missing_dir";
  std::error_code ec;
  fs::remove_all(missing_dir, ec);

#if !defined(QUILL_NO_EXCEPTIONS)
  auto const get_missing_sink = [&]()
  { return SinkManager::instance().get_sink((missing_dir / "missing.log").string()); };
  REQUIRE_THROWS_AS(get_missing_sink(), QuillError);
#endif
}

TEST_CASE("backend_worker_lock_rejects_duplicate_while_original_is_alive")
{
  std::string const pid = std::to_string(get_process_id()) + std::string{"1"};
  BackendWorkerLock first_lock{pid};

#if !defined(QUILL_NO_EXCEPTIONS) && !defined(__ANDROID__)
  REQUIRE_THROWS_AS(BackendWorkerLock{pid}, QuillError);
#endif
}

TEST_CASE("backend_worker_lock_no_throw")
{
  std::string const pid = std::to_string(get_process_id()) + std::string{"2"};
  {
    BackendWorkerLock first_lock{pid};
  }
  REQUIRE_NOTHROW(BackendWorkerLock{pid});
}

TEST_CASE("lock_file_cleaned_up_destruction")
{
#if !defined(_WIN32) && !defined(__ANDROID__)
  std::string const pid = "test_99997";
  std::string const path = "/tmp/QuillBackendLock" + pid;

  {
    BackendWorkerLock first_lock{pid};
    REQUIRE(fs::exists(path));
  }

  REQUIRE_FALSE(fs::exists(path));
#else
  return;
#endif
}

TEST_CASE("backend_worker_run_rejects_duplicate_while_original_is_alive")
{
  BackendOptions options;
  options.error_notifier = [](std::string const&) {};

  detail::BackendWorker first_backend_worker;
  first_backend_worker.run(options);

  detail::BackendWorker second_backend_worker;

#if !defined(QUILL_NO_EXCEPTIONS) && !defined(__ANDROID__)
  auto const start_second_backend_worker = [&]() { second_backend_worker.run(options); };
  REQUIRE_THROWS_AS(start_second_backend_worker(), QuillError);
#endif

  first_backend_worker.stop();
  second_backend_worker.stop();
}

TEST_CASE("backend_worker_lock_can_be_reacquired_after_release")
{
  std::string const pid = std::to_string(get_process_id()) + std::string{"3"};

  {
    BackendWorkerLock first_lock{pid};
  }

  REQUIRE_NOTHROW(BackendWorkerLock{pid});
}

TEST_CASE("get_process_id_matches_current_process")
{
#if defined(_WIN32) && !defined(__CYGWIN__)
  REQUIRE_EQ(get_process_id(), static_cast<uint32_t>(::GetCurrentProcessId()));
#else
  REQUIRE_EQ(get_process_id(), static_cast<uint32_t>(::getpid()));
#endif
}

TEST_CASE("set_cpu_affinity_accepts_current_cpu_and_rejects_invalid_cpu")
{
#if defined(__linux__) && !defined(__ANDROID__)
  REQUIRE_NOTHROW(set_cpu_affinity({}));

  cpu_set_t original_cpuset;
  REQUIRE_EQ(::sched_getaffinity(0, sizeof(original_cpuset), &original_cpuset), 0);

  int selected_cpu = -1;
  for (int cpu = 0; cpu < CPU_SETSIZE; ++cpu)
  {
    if (CPU_ISSET(static_cast<size_t>(cpu), &original_cpuset))
    {
      selected_cpu = cpu;
      break;
    }
  }

  REQUIRE_NE(selected_cpu, -1);

  REQUIRE_NOTHROW(set_cpu_affinity({static_cast<uint16_t>(selected_cpu)}));
  REQUIRE_EQ(::sched_setaffinity(0, sizeof(original_cpuset), &original_cpuset), 0);

  #if !defined(QUILL_NO_EXCEPTIONS)
  REQUIRE_THROWS_AS(set_cpu_affinity({static_cast<uint16_t>(CPU_SETSIZE)}), QuillError);
  #endif
#else
  return;
#endif
}

TEST_CASE("set_thread_name_validates_length")
{
#if defined(__linux__) && !defined(__ANDROID__) && !defined(QUILL_NO_THREAD_NAME_SUPPORT)
  set_thread_name("quill-test");

  char current_name[16]{};
  REQUIRE_EQ(::pthread_getname_np(::pthread_self(), current_name, sizeof(current_name)), 0);
  REQUIRE_EQ(std::string{current_name}, "quill-test");

  set_thread_name("quill-thread-name-too-long");
  REQUIRE_EQ(::pthread_getname_np(::pthread_self(), current_name, sizeof(current_name)), 0);
  REQUIRE_EQ(std::string{current_name}, "quill-thread-na");
#else
  return;
#endif
}

TEST_CASE("set_thread_name_keeps_percent_characters")
{
#if ((defined(__linux__) && !defined(__ANDROID__)) || defined(__NetBSD__)) && !defined(QUILL_NO_THREAD_NAME_SUPPORT)
  // NetBSD sets the name from a printf format, which the name must not be taken for
  set_thread_name("quill-%s-%d");

  char current_name[32]{};
  REQUIRE_EQ(::pthread_getname_np(::pthread_self(), current_name, sizeof(current_name)), 0);
  REQUIRE_EQ(std::string{current_name}, "quill-%s-%d");
#else
  return;
#endif
}

TEST_CASE("windows_thread_name_preserves_long_unicode_descriptions")
{
#if defined(_WIN32) && !defined(__CYGWIN__) && !defined(QUILL_NO_THREAD_NAME_SUPPORT)
  HMODULE const kernel{::GetModuleHandleW(L"KernelBase.dll")};
  if (!kernel || !::GetProcAddress(kernel, "GetThreadDescription") ||
      !::GetProcAddress(kernel, "SetThreadDescription"))
  {
    return;
  }

  // 262 UTF-16 code units with a surrogate pair across the old 256 unit limit
  std::string const previous{get_thread_name()};
  std::string const name{std::string(255, 'a') + "\xf0\x9f\x98\x80" + " tail"};
  set_thread_name(name.c_str());
  std::string const actual{get_thread_name()};
  set_thread_name(previous.c_str());

  REQUIRE_EQ(actual, name);
#endif
}

TEST_CASE("utf8_encode_converts_around_the_short_string_buffer_size")
{
#if defined(_WIN32)
  // Arguments are stored unaligned in the queue, so encode from an odd address
  auto const encode = [](std::wstring const& text)
  {
    std::vector<std::byte> storage(text.size() * sizeof(wchar_t) + 1u);
    std::memcpy(storage.data() + 1, text.data(), text.size() * sizeof(wchar_t));
    return utf8_encode(storage.data() + 1, text.size());
  };

  auto const repeat = [](std::string const& text, size_t count)
  {
    std::string result;
    for (size_t i = 0; i < count; ++i)
    {
      result += text;
    }
    return result;
  };

  // Up to 64 UTF-16 code units use a stack buffer of three UTF-8 bytes per code unit
  REQUIRE_EQ(encode(std::wstring(64, L'\u4e2d')), repeat("\xe4\xb8\xad", 64));
  REQUIRE_EQ(encode(std::wstring(65, L'\u4e2d')), repeat("\xe4\xb8\xad", 65));

  std::wstring emoji;
  for (size_t i = 0; i < 32; ++i)
  {
    emoji += L"\U0001F600";
  }
  REQUIRE_EQ(encode(emoji), repeat("\xf0\x9f\x98\x80", 32));

  // A surrogate pair split at the end becomes U+FFFD
  std::wstring const split_pair{std::wstring(63, L'a') + static_cast<wchar_t>(0xD83D)};
  REQUIRE_EQ(encode(split_pair), std::string(63, 'a') + "\xef\xbf\xbd");
#endif
}

TEST_CASE("get_thread_name_returns_names_longer_than_15_characters")
{
#if defined(__APPLE__) && !defined(QUILL_NO_THREAD_NAME_SUPPORT)
  // Unlike Linux, macOS keeps thread names of up to 63 bytes
  std::string const long_thread_name{"quill-thread-name-longer-than-15"};
  set_thread_name(long_thread_name.data());

  REQUIRE_EQ(get_thread_name(), long_thread_name);

  // A name that macOS has no room for is truncated, as it is on the other platforms, and not
  // rejected
  std::string const too_long_thread_name(100, 'q');
  set_thread_name(too_long_thread_name.data());

  REQUIRE_EQ(get_thread_name(), std::string(63, 'q'));
#else
  return;
#endif
}

TEST_CASE("timestamp_ordering_grace_period_survives_wall_clock_corrections")
{
  uint64_t steady_time{100};
  size_t clock_reads{0};
  auto steady_now = [&]()
  {
    ++clock_reads;
    return steady_time;
  };

  // Ordinary eligible records need no extra clock read.
  auto const [defer_eligible, eligible_deadline] =
    should_defer_timestamp(90, 100, 5, 0, steady_time, steady_now);
  CHECK_FALSE(defer_eligible);
  CHECK_EQ(eligible_deadline, 0u);
  CHECK_EQ(clock_reads, 0u);

  auto const [defer_future, first_deadline] =
    should_defer_timestamp(110, 100, 5, eligible_deadline, steady_time, steady_now);
  CHECK(defer_future);
  CHECK_EQ(first_deadline, 105u);

  // Moving wall time backwards must not extend the original grace deadline.
  steady_time = 104;
  auto const [defer_after_rollback, deadline_after_rollback] =
    should_defer_timestamp(110, 40, 5, first_deadline, steady_time, steady_now);
  CHECK(defer_after_rollback);
  CHECK_EQ(deadline_after_rollback, first_deadline);

  steady_time = 105;
  auto const [defer_after_expiry, deadline_after_expiry] =
    should_defer_timestamp(110, 41, 5, deadline_after_rollback, steady_time, steady_now);
  CHECK_FALSE(defer_after_expiry);
  CHECK_EQ(deadline_after_expiry, 0u);

  // The next head gets its own grace window; a wall-clock catch-up can release it early.
  auto const [defer_next_head, next_deadline] =
    should_defer_timestamp(120, 41, 5, deadline_after_expiry, steady_time, steady_now);
  CHECK(defer_next_head);
  CHECK_EQ(next_deadline, 110u);

  auto const [defer_after_catch_up, deadline_after_catch_up] =
    should_defer_timestamp(120, 120, 5, next_deadline, steady_time, steady_now);
  CHECK_FALSE(defer_after_catch_up);
  CHECK_EQ(deadline_after_catch_up, 0u);
  CHECK_EQ(clock_reads, 2u);

  auto const [defer_new_head, new_deadline] =
    should_defer_timestamp(121, 120, 5, deadline_after_catch_up, steady_time, steady_now);
  CHECK(defer_new_head);
  CHECK_EQ(new_deadline, 110u);
}

TEST_CASE("timestamp_ordering_grace_period_keeps_a_consistent_scan_cutoff")
{
  uint64_t steady_time{203};
  auto steady_now = [&]() { return steady_time; };

  // Wall time is steady time + 900. Both messages were published before the scan.
  auto const [defer_older, older_deadline] = should_defer_timestamp(1100, 1092, 10, 0, 202, steady_now);
  steady_time = 204;
  auto const [defer_newer, newer_deadline] = should_defer_timestamp(1101, 1092, 10, 0, 202, steady_now);
  REQUIRE(defer_older);
  REQUIRE(defer_newer);

  // The next scan samples wall time at 1109, giving a cutoff of 1099. The backend
  // checks the older head, then is descheduled until both steady deadlines expire.
  steady_time = 210;
  auto const [defer_older_after_pause, older_next_deadline] =
    should_defer_timestamp(1100, 1099, 10, older_deadline, 209, steady_now);
  steady_time = 215;
  auto const [defer_newer_after_pause, newer_next_deadline] =
    should_defer_timestamp(1101, 1099, 10, newer_deadline, 209, steady_now);

  // A later clock read must not release the newer head while the older head stays queued.
  CHECK(defer_older_after_pause);
  CHECK(defer_newer_after_pause);
  CHECK_EQ(older_next_deadline, older_deadline);
  CHECK_EQ(newer_next_deadline, newer_deadline);

  // With a fresh cutoff, both heads are eligible and can be merged in timestamp order.
  auto const [defer_older_next_scan, older_final_deadline] =
    should_defer_timestamp(1100, 1105, 10, older_next_deadline, 215, steady_now);
  auto const [defer_newer_next_scan, newer_final_deadline] =
    should_defer_timestamp(1101, 1105, 10, newer_next_deadline, 215, steady_now);
  CHECK_FALSE(defer_older_next_scan);
  CHECK_FALSE(defer_newer_next_scan);
  CHECK_EQ(older_final_deadline, 0u);
  CHECK_EQ(newer_final_deadline, 0u);
}

/***/
TEST_CASE("prefetch_cache_line_accepts_any_address")
{
  // A prefetch is a hint that reads nothing and cannot fault, so there is no result to check:
  // the addresses below are the first and last byte of a buffer, one past its end and nullptr
  std::vector<char> const buffer(1024, 'x');

  prefetch_cache_line(buffer.data());
  prefetch_cache_line(buffer.data() + 1023);
  prefetch_cache_line(buffer.data() + buffer.size());
  prefetch_cache_line(nullptr);

  CHECK_EQ(buffer.front(), 'x');
}

TEST_SUITE_END();
