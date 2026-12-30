#include "quill/backend/RdtscClock.h"
#include "doctest/doctest.h"

#include "quill/core/Rdtsc.h"

#include <atomic>
#include <chrono>
#include <limits>
#include <thread>

TEST_SUITE_BEGIN("RdtscClock");

void check_wall_time_now(quill::detail::RdtscClock const& tsc_clock, size_t& failures)
{
  std::chrono::milliseconds constexpr offset{10};

  auto const wall_time_chrono = std::chrono::nanoseconds{quill::detail::get_system_time_ns()};
  auto const wall_time_tsc = std::chrono::nanoseconds{tsc_clock.time_since_epoch(quill::detail::rdtsc())};

  auto const lower_bound = wall_time_chrono - offset;
  auto const upper_bound = wall_time_chrono + offset;

  if (!((wall_time_tsc > lower_bound) && (wall_time_tsc < upper_bound)))
  {
    ++failures;

    if (failures > 1)
    {
      // wall_time_tsc is not between wall_time_chrono - 1 and wall_time_chrono + 1
      FAIL("wall_time_tsc: " << wall_time_tsc.count() << " lower_bound: " << lower_bound.count()
                             << " upper_bound: " << upper_bound.count() << "\n");
    }
  }
}

TEST_CASE("wall_time")
{
  quill::detail::RdtscClock const tsc_clock{std::chrono::milliseconds{1200}};

  constexpr size_t num_reps{10};
  size_t failures{0};

  for (size_t i = 1; i <= num_reps; ++i)
  {
    check_wall_time_now(tsc_clock, failures);
    std::this_thread::sleep_for(std::chrono::milliseconds{i * 100});
  }

  REQUIRE_LE(failures, 1);
}

class RdtscClockMock : public quill::detail::RdtscClock
{
public:
  using quill::detail::RdtscClock::RdtscClock;

  int64_t& resync_interval_ticks() { return _resync_interval_ticks; }
  uint32_t resync_lag_ticks() const { return _ticks_of(resync_lag_ns); }
  int64_t& resync_interval_original() { return _resync_interval_original; }
  double& ns_per_tick() { return _ns_per_tick; }
  std::atomic<uint32_t>& version() { return _version; }
  std::array<BaseTimeTsc, 2>& base() { return _base; }

  // Published as a resync does, so that the tests exercise the stores of the backend
  void publish_snapshot(int64_t base_time, uint64_t base_tsc)
  {
    _publish(base_time, base_tsc, _ns_per_tick);
  }
};

TEST_CASE("time_since_epoch_safe_handles_concurrent_slot_reuse")
{
  RdtscClockMock tsc_clock{std::chrono::milliseconds{1200}};
  tsc_clock.ns_per_tick() = 1.0;

  constexpr uint64_t rdtsc_value{1'000'000};
  constexpr uint64_t expected_wall_time{10'000'000};
  constexpr uint32_t iterations{100'000};

  tsc_clock.publish_snapshot(static_cast<int64_t>(expected_wall_time), rdtsc_value);

  std::atomic<bool> start{false};
  std::atomic<uint32_t> ready{0};
  std::atomic<uint32_t> mismatches{0};

  auto reader = [&]()
  {
    ready.fetch_add(1u, std::memory_order_release);
    while (!start.load(std::memory_order_acquire))
    {
      std::this_thread::yield();
    }

    for (uint32_t i = 0; i < iterations; ++i)
    {
      if (tsc_clock.time_since_epoch_safe(rdtsc_value) != expected_wall_time)
      {
        mismatches.fetch_add(1u, std::memory_order_relaxed);
      }
    }
  };

  std::thread reader_one{reader};
  std::thread reader_two{reader};

  while (ready.load(std::memory_order_acquire) != 2u)
  {
    std::this_thread::yield();
  }
  start.store(true, std::memory_order_release);

  for (uint32_t generation = 1; generation <= iterations; ++generation)
  {
    tsc_clock.publish_snapshot(static_cast<int64_t>(expected_wall_time + generation), rdtsc_value + generation);
    if ((generation & 0xffu) == 0u)
    {
      std::this_thread::yield();
    }
  }

  reader_one.join();
  reader_two.join();

  REQUIRE_EQ(mismatches.load(std::memory_order_relaxed), 0u);
}

TEST_CASE("reconfigure_is_safe_with_concurrent_readers")
{
  quill::detail::RdtscClock tsc_clock{std::chrono::milliseconds{500}};

  std::atomic<bool> keep_reading{true};
  std::atomic<uint32_t> readers_started{0};
  std::atomic<uint32_t> zero_timestamps{0};

  auto reader = [&]()
  {
    readers_started.fetch_add(1u, std::memory_order_release);
    while (keep_reading.load(std::memory_order_acquire))
    {
      if (tsc_clock.time_since_epoch_safe(quill::detail::rdtsc()) == 0)
      {
        zero_timestamps.fetch_add(1u, std::memory_order_relaxed);
      }
    }
  };

  std::thread reader_one{reader};
  std::thread reader_two{reader};

  while (readers_started.load(std::memory_order_acquire) != 2u)
  {
    std::this_thread::yield();
  }

  constexpr uint32_t reconfigure_iterations{1'000};
  for (uint32_t i = 0; i < reconfigure_iterations; ++i)
  {
    auto const interval = ((i & 1u) == 0u) ? std::chrono::milliseconds{250} : std::chrono::milliseconds{750};
    tsc_clock.reconfigure(interval);
  }

  keep_reading.store(false, std::memory_order_release);
  reader_one.join();
  reader_two.join();

  REQUIRE_EQ(zero_timestamps.load(std::memory_order_relaxed), 0u);
}

TEST_CASE("system_time_at_subtracts_the_age_of_the_value")
{
  uint64_t const time_before = quill::detail::get_system_time_ns();
  uint64_t const rdtsc_value = quill::detail::rdtsc();
  uint64_t const time_after = quill::detail::get_system_time_ns();

  std::this_thread::sleep_for(std::chrono::milliseconds{100});

  constexpr uint64_t tolerance_ns{20'000'000};
  uint64_t const time = quill::detail::RdtscClock::system_time_at(rdtsc_value);
  REQUIRE_GE(time, time_before - tolerance_ns);
  REQUIRE_LE(time, time_after + tolerance_ns);
}

TEST_CASE("system_time_at_reads_the_system_clock_again_after_a_while")
{
  quill::detail::RdtscClock::SystemTimeTsc base;

  uint64_t const first = quill::detail::rdtsc();
  uint64_t const first_time = quill::detail::RdtscClock::system_time_at(first, base);
  uint64_t const first_base_tsc = base.tsc;
  REQUIRE_NE(first_base_tsc, 0u);

  // Values close to the last read use it, also when they are older
  uint64_t const same_time = quill::detail::RdtscClock::system_time_at(first_base_tsc, base);
  REQUIRE_EQ(base.tsc, first_base_tsc);
  REQUIRE_EQ(same_time, static_cast<uint64_t>(base.wall_time));

  std::this_thread::sleep_for(std::chrono::milliseconds{5});

  uint64_t const second_time = quill::detail::RdtscClock::system_time_at(quill::detail::rdtsc(), base);
  REQUIRE_NE(base.tsc, first_base_tsc);
  REQUIRE_GT(second_time, first_time);
}

TEST_CASE("resync_refines_tick_rate_from_previous_base")
{
  RdtscClockMock tsc_clock{std::chrono::milliseconds{500}};
  double const startup_rate = tsc_clock.ns_per_tick();

  // A base published 100 s of ticks ago (capped if the counter just started) at a wall time that
  // implies a rate 100 ppm faster. A 100 s span keeps the +/-50 ppm window (+/-5 ms) well above VM
  // scheduling jitter.
  uint64_t const beg_tsc = quill::detail::rdtsc();
  int64_t const now_time = static_cast<int64_t>(quill::detail::get_system_time_ns());
  uint64_t const end_tsc = quill::detail::rdtsc();
  uint64_t const now_tsc = beg_tsc + ((end_tsc - beg_tsc) / 2u);
  double const ticks_per_second = 1e9 / startup_rate;
  double const max_safe_seconds = (static_cast<double>(now_tsc) / ticks_per_second) * 0.5;
  double const interval_seconds =
    (max_safe_seconds < 100.0) ? ((max_safe_seconds > 1.0) ? max_safe_seconds : 1.0) : 100.0;
  tsc_clock.publish_snapshot(now_time - static_cast<int64_t>(interval_seconds * 1e9 * 1.0001),
                             now_tsc - static_cast<uint64_t>(interval_seconds * ticks_per_second));

  REQUIRE(tsc_clock.try_resync(std::numeric_limits<uint32_t>::max()));
  size_t const index = tsc_clock.version().load() & (tsc_clock.base().size() - 1);
  double const refined = tsc_clock.base()[index].ns_per_tick.load();
  REQUIRE_GT(refined / startup_rate - 1.0, 50e-6);
  REQUIRE_LT(refined / startup_rate - 1.0, 150e-6);

  // A wall clock step implies an implausible rate, which is ignored
  tsc_clock.publish_snapshot(static_cast<int64_t>(quill::detail::get_system_time_ns()) - 10'000'000'000,
                             quill::detail::rdtsc() - static_cast<uint64_t>(ticks_per_second));
  REQUIRE(tsc_clock.try_resync(std::numeric_limits<uint32_t>::max()));
  size_t const stepped_index = tsc_clock.version().load() & (tsc_clock.base().size() - 1);
  REQUIRE_EQ(tsc_clock.base()[stepped_index].ns_per_tick.load(), doctest::Approx(startup_rate));

  // A wall clock that stepped backwards says nothing about the tick rate, so the refined rate of
  // the previous base is kept
  tsc_clock.publish_snapshot(static_cast<int64_t>(quill::detail::get_system_time_ns()) + 10'000'000'000,
                             quill::detail::rdtsc() - static_cast<uint64_t>(ticks_per_second));
  size_t const refined_index = tsc_clock.version().load() & (tsc_clock.base().size() - 1);
  tsc_clock.base()[refined_index].ns_per_tick = refined;

  REQUIRE(tsc_clock.try_resync(std::numeric_limits<uint32_t>::max()));
  size_t const backward_index = tsc_clock.version().load() & (tsc_clock.base().size() - 1);
  REQUIRE_EQ(tsc_clock.base()[backward_index].ns_per_tick.load(), doctest::Approx(refined));
}

TEST_CASE("resync_lag_budget_is_the_same_time_for_every_counter")
{
  RdtscClockMock tsc_clock{std::chrono::milliseconds{500}};

  // A 3 GHz x86 TSC
  tsc_clock.ns_per_tick() = 1.0 / 3.0;
  REQUIRE_EQ(tsc_clock.resync_lag_ticks(), 48'000u);

  // The 24 MHz ARM generic timer of e.g. Apple Silicon, for which 48,000 ticks would be 2 ms
  tsc_clock.ns_per_tick() = 1e9 / 24e6;
  REQUIRE_EQ(tsc_clock.resync_lag_ticks(), 384u);
}

TEST_CASE("reconfigure_publishes_a_base_when_the_system_clock_is_slow")
{
#if !defined(__x86_64__) && !defined(_M_X64) && !defined(__i386__) && !defined(_M_IX86)
  // Only the x86 TSC is guaranteed to advance while the wall clock is read, as in the next test
  return;
#else
  RdtscClockMock tsc_clock{std::chrono::milliseconds{500}};

  // At this rate both lag budgets are zero ticks, so every read of the system clock takes too long
  tsc_clock.ns_per_tick() = 1e6;
  tsc_clock.publish_snapshot(0, 0);

  uint64_t const time_before = quill::detail::get_system_time_ns();
  tsc_clock.reconfigure(std::chrono::milliseconds{500});
  uint64_t const time_after = quill::detail::get_system_time_ns();

  size_t const index = tsc_clock.version().load() & (tsc_clock.base().size() - 1);
  uint64_t const base_time = static_cast<uint64_t>(tsc_clock.base()[index].base_time.load());
  REQUIRE_GE(base_time, time_before);
  REQUIRE_LE(base_time, time_after);
#endif
}

TEST_CASE("failed_idle_resync_does_not_lengthen_resync_interval")
{
#if !defined(__x86_64__) && !defined(_M_X64) && !defined(__i386__) && !defined(_M_IX86)
  // Only the x86 TSC is guaranteed to advance while the wall clock is read. Coarser counters, such
  // as the 24 MHz ARM generic timer, can return the same value twice and meet a zero lag budget.
  return;
#else
  RdtscClockMock tsc_clock{std::chrono::milliseconds{500}};

  // A busy VM can stall the resyncs of the constructor, and each failed one doubles the interval,
  // so the test starts from the configured interval
  int64_t const interval = tsc_clock.resync_interval_original();
  tsc_clock.resync_interval_ticks() = interval;

  // A zero lag budget can never be met, so every attempt fails
  REQUIRE_FALSE(tsc_clock.try_resync(0));
  REQUIRE_EQ(tsc_clock.resync_interval_ticks(), interval);

  // The logging path backs off instead, so it does not retry on every call
  REQUIRE_FALSE(tsc_clock.resync(0));
  REQUIRE_EQ(tsc_clock.resync_interval_ticks(), interval * 2);

  // The idle resync never changes the logging path's interval, whether it fails or succeeds. At
  // this rate both of its lag budgets are zero ticks, so the first call fails
  double const ns_per_tick = tsc_clock.ns_per_tick();
  tsc_clock.ns_per_tick() = 32'000.0;
  REQUIRE_FALSE(tsc_clock.resync_when_idle());
  REQUIRE_EQ(tsc_clock.resync_interval_ticks(), interval * 2);

  tsc_clock.ns_per_tick() = ns_per_tick;
  (void)tsc_clock.resync_when_idle();
  REQUIRE_EQ(tsc_clock.resync_interval_ticks(), interval * 2);

  // A successful logging-path resync restores the configured interval
  REQUIRE(tsc_clock.resync(std::numeric_limits<uint32_t>::max()));
  REQUIRE_EQ(tsc_clock.resync_interval_ticks(), interval);
#endif
}

TEST_CASE("time_since_epoch_uses_resynced_slot")
{
  RdtscClockMock tsc_clock{std::chrono::milliseconds{1200}};

  // Force the next call to trigger a resync so we can verify which slot is used afterwards.
  tsc_clock.resync_interval_ticks() = 0;
  tsc_clock.resync_interval_original() = 0;

  // At this rate the lag budget of the resync is 1.6e9 ticks, so a system clock read that a busy
  // VM stalls cannot make the resync fail
  tsc_clock.ns_per_tick() = 1e-5;

  uint32_t const version_before = tsc_clock.version().load(std::memory_order_relaxed);
  size_t const old_index = version_before & (tsc_clock.base().size() - 1);

  uint64_t const rdtsc_value = quill::detail::rdtsc();

  // Make the currently active slot a stale sentinel before forcing resync. If time_since_epoch()
  // accidentally keeps using this old slot after resync, the result will be near 42 instead of
  // the real wall-clock timestamp from the new slot.
  constexpr int64_t stale_base_time = 42;
  tsc_clock.base()[old_index].base_time = stale_base_time;
  tsc_clock.base()[old_index].base_tsc = rdtsc_value - 1;

  uint64_t const result = tsc_clock.time_since_epoch(rdtsc_value);

  uint32_t const version_after = tsc_clock.version().load(std::memory_order_relaxed);
  REQUIRE_NE(version_after, version_before);

  size_t const new_index = version_after & (tsc_clock.base().size() - 1);
  REQUIRE_NE(new_index, old_index);

  auto const diff_new = static_cast<int64_t>(rdtsc_value - tsc_clock.base()[new_index].base_tsc);
  uint64_t const expected_new = static_cast<uint64_t>(
    tsc_clock.base()[new_index].base_time +
    static_cast<int64_t>(static_cast<double>(diff_new) * tsc_clock.base()[new_index].ns_per_tick.load()));

  auto const diff_stale = static_cast<int64_t>(rdtsc_value - tsc_clock.base()[old_index].base_tsc);
  uint64_t const expected_from_stale_slot = static_cast<uint64_t>(
    tsc_clock.base()[old_index].base_time +
    static_cast<int64_t>(static_cast<double>(diff_stale) * tsc_clock.base()[old_index].ns_per_tick.load()));

  REQUIRE_EQ(result, expected_new);
  REQUIRE_NE(result, expected_from_stale_slot);
}

TEST_SUITE_END();
