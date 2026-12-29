/**
 * Copyright(c) 2020-present, Odysseas Georgoudis & quill contributors.
 * Distributed under the MIT License (http://opensource.org/licenses/MIT)
 */

#pragma once

#include "hot_path_bench_config.h"

#include "quill/backend/BackendUtilities.h"
#include "quill/core/Rdtsc.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <functional>
#include <iostream>
#include <limits>
#include <memory>
#include <random>
#include <sstream>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#if defined(_WIN32)
  #if !defined(WIN32_LEAN_AND_MEAN)
    #define WIN32_LEAN_AND_MEAN
  #endif
  #if !defined(NOMINMAX)
    #define NOMINMAX
  #endif
  #include <windows.h>
#else
  #include <unistd.h>
#endif

#if defined(__linux__)
  #include <sys/mman.h>
#endif

#if defined(__APPLE__)
  #include <sys/sysctl.h>
  #include <sys/types.h>
#endif

/**
 * The benchmark clock: the TSC on x86-64 and the virtual counter on AArch64, read with
 * quill::detail::rdtsc(). Not serialized, it is only used to wait for the start time of a sample.
 */
inline uint64_t bench_clock() noexcept { return quill::detail::rdtsc(); }

/**
 * Neither RDTSC on x86-64 nor CNTVCT_EL0 on AArch64 is a serializing read. Fence both sides so the
 * measured logging calls cannot move into or out of the timed region. Other targets, including
 * 32-bit x86 where SSE2 is not guaranteed, use quill::detail::rdtsc() unfenced.
 *
 * With GCC and Clang the fences and the read are one asm statement, so the compiler cannot put its
 * own instructions between the read and the fence after it. _mm_lfence() orders only memory
 * accesses for the compiler: GCC and Clang put the combining of the two halves of the counter,
 * copies of the arguments and stack spills there, which delayed the timed calls, differently in
 * each benchmark. MSVC has no inline assembly on x64, and its __rdtsc() always combines the halves
 * before the fence, with the same two instructions.
 */
inline uint64_t serialized_bench_clock() noexcept
{
#if defined(__x86_64__)
  uint64_t low;
  uint64_t high;
  __asm__ volatile("lfence\n\trdtsc\n\tlfence" : "=a"(low), "=d"(high) : : "memory");
  return (high << 32) | low;
#elif defined(_M_X64)
  _mm_lfence();
  uint64_t const timestamp = quill::detail::rdtsc();
  _mm_lfence();
  return timestamp;
#elif defined(__aarch64__)
  uint64_t timestamp;
  __asm__ volatile("isb\n\tmrs %0, cntvct_el0\n\tisb" : "=r"(timestamp) : : "memory");
  return timestamp;
#else
  return quill::detail::rdtsc();
#endif
}

/**
 * Maps the CPU numbers used by the benchmarks (1-4 = caller threads, 5 = backend thread) to an OS
 * logical processor. The main thread uses CPU 1.
 *
 * The environment variable BENCH_CPUS replaces the mapping with five other CPUs in that order, such
 * as 8,9,10,11,24 to put the backend on another NUMA node.
 *
 * Without it, this is the identity mapping outside Windows.
 *
 * On Windows each benchmark CPU maps to the first logical processor of a distinct physical core,
 * preferring the highest performance efficiency class (P-cores on hybrid CPUs), so the benchmark
 * threads never share an SMT sibling or land on an E-core.
 */
inline size_t bench_cpu(size_t cpu)
{
  static std::vector<size_t> const chosen_cpus = []()
  {
    std::string value;
#if defined(_MSC_VER)
    // MSVC warns about std::getenv()
    char buffer[256]{};
    size_t size{0};
    (void)::getenv_s(&size, buffer, sizeof(buffer), "BENCH_CPUS");
    value = buffer;
#else
    char const* const variable = std::getenv("BENCH_CPUS");
    if (variable)
    {
      value = variable;
    }
#endif

    std::vector<size_t> result;
    std::istringstream list{value};
    for (std::string item; std::getline(list, item, ',');)
    {
      result.push_back(std::stoul(item));
    }
    return result;
  }();

  if (!chosen_cpus.empty())
  {
    return chosen_cpus.at(cpu - 1);
  }

#if defined(_WIN32)
  static std::vector<size_t> const cpu_map = []()
  {
    struct Core
    {
      int efficiency_class;
      size_t first_logical_cpu;
    };

    std::vector<Core> cores;

    DWORD length = 0;
    GetLogicalProcessorInformationEx(RelationProcessorCore, nullptr, &length);
    std::vector<char> buffer(length);

    if (GetLogicalProcessorInformationEx(
          RelationProcessorCore,
          reinterpret_cast<PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX>(buffer.data()), &length))
    {
      for (char* ptr = buffer.data(); ptr < buffer.data() + length;)
      {
        auto const* info = reinterpret_cast<PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX>(ptr);

        // Only processor group 0 is used, as SetThreadAffinityMask works on the current group
        if ((info->Processor.GroupMask[0].Group == 0) && (info->Processor.GroupMask[0].Mask != 0))
        {
          size_t first_bit = 0;
          while (((info->Processor.GroupMask[0].Mask >> first_bit) & 1) == 0)
          {
            ++first_bit;
          }
          cores.push_back(Core{static_cast<int>(info->Processor.EfficiencyClass), first_bit});
        }

        ptr += info->Size;
      }
    }

    std::stable_sort(cores.begin(), cores.end(), [](Core const& lhs, Core const& rhs)
                     { return lhs.efficiency_class > rhs.efficiency_class; });

    std::vector<size_t> result;
    for (Core const& core : cores)
    {
      result.push_back(core.first_logical_cpu);
    }
    return result;
  }();

  return cpu < cpu_map.size() ? cpu_map[cpu] : cpu;
#else
  return cpu;
#endif
}

/**
 * Pins the calling thread to the given benchmark CPU. Pinning can legitimately fail (e.g. Apple
 * Silicon does not support the affinity policy, or the machine has fewer CPUs); warn and continue
 * instead of terminating the benchmark.
 */
inline void set_thread_affinity([[maybe_unused]] size_t cpu_num)
{
#if defined(__APPLE__) && defined(__aarch64__)
  // Thread placement is controlled by the OS
#elif defined(QUILL_NO_EXCEPTIONS)
  quill::detail::set_cpu_affinity({static_cast<uint16_t>(bench_cpu(cpu_num))});
#else
  try
  {
    quill::detail::set_cpu_affinity({static_cast<uint16_t>(bench_cpu(cpu_num))});
  }
  catch (std::exception const& e)
  {
    std::cerr << "Failed to set cpu affinity: " << e.what() << std::endl;
  }
#endif
}

/** -------- **/
inline double ns_per_bench_clock_tick()
{
  // Convert the benchmark clock to wall time: the median ticks per ns over a number of 10 ms
  // observations
  constexpr std::chrono::milliseconds spin_duration = std::chrono::milliseconds{10};

  constexpr size_t trials = 13;
  std::array<double, trials> rates = {{0}};

  for (size_t i = 0; i < trials; ++i)
  {
    auto const beg_ts =
      std::chrono::nanoseconds{std::chrono::steady_clock::now().time_since_epoch().count()};
    uint64_t const beg_tsc = serialized_bench_clock();

    std::chrono::nanoseconds elapsed_ns;
    uint64_t end_tsc;
    do
    {
      auto const end_ts =
        std::chrono::nanoseconds{std::chrono::steady_clock::now().time_since_epoch().count()};
      end_tsc = serialized_bench_clock();

      elapsed_ns = end_ts - beg_ts;
    } while (elapsed_ns < spin_duration);

    rates[i] = static_cast<double>(end_tsc - beg_tsc) / static_cast<double>(elapsed_ns.count());
  }

  std::nth_element(rates.begin(), rates.begin() + trials / 2, rates.end());

  double const ticks_per_ns = rates[trials / 2];
  return 1 / ticks_per_ns;
}

/**
 * Warns when the benchmark clock is coarse, as the AArch64 virtual counter often is (e.g. 24 MHz,
 * about 42 ns per tick, on Apple Silicon), since one tick is then a large part of a sample.
 * Prints nothing on x86-64.
 */
inline void warn_if_coarse_bench_clock(double ns_per_tick, size_t calls_per_sample)
{
  uint64_t min_step = (std::numeric_limits<uint64_t>::max)();
  size_t repeated_reads = 0;
  constexpr size_t clock_samples = 1000;
  uint64_t prev_tsc = bench_clock();
  for (size_t i = 0; i < clock_samples; ++i)
  {
    uint64_t const cur_tsc = bench_clock();
    if (cur_tsc == prev_tsc)
    {
      ++repeated_reads;
    }
    else
    {
      min_step = (std::min)(min_step, cur_tsc - prev_tsc);
      prev_tsc = cur_tsc;
    }
  }

  double resolution_ns = ns_per_tick;
  if ((repeated_reads > (clock_samples / 2)) && (min_step != (std::numeric_limits<uint64_t>::max)()))
  {
    resolution_ns = static_cast<double>(min_step) * ns_per_tick;
  }

  if (resolution_ns > 1.5)
  {
    std::cout << "Warning: the benchmark clock on this system has an observed minimum step of "
              << resolution_ns << " ns. With " << calls_per_sample
              << " call(s) per sample, this limits the per-call clock granularity to "
              << resolution_ns / static_cast<double>(calls_per_sample) << " ns\n";
  }
}

/**
 * The size of the L2 cache of the calling thread's core, 2 MiB if it cannot be read
 */
inline size_t l2_cache_size() noexcept
{
  size_t size = 0;
#if defined(_WIN32)
  DWORD length = 0;
  GetLogicalProcessorInformationEx(RelationCache, nullptr, &length);
  std::vector<char> buffer(length);
  if (GetLogicalProcessorInformationEx(
        RelationCache, reinterpret_cast<PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX>(buffer.data()), &length))
  {
    for (char* ptr = buffer.data(); ptr < buffer.data() + length;)
    {
      auto const* info = reinterpret_cast<PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX>(ptr);
      if (info->Cache.Level == 2)
      {
        size = (std::max)(size, static_cast<size_t>(info->Cache.CacheSize));
      }
      ptr += info->Size;
    }
  }
#elif defined(__APPLE__)
  uint64_t value = 0;
  size_t value_size = sizeof(value);
  if (sysctlbyname("hw.l2cachesize", &value, &value_size, nullptr, 0) == 0)
  {
    size = static_cast<size_t>(value);
  }
#elif defined(_SC_LEVEL2_CACHE_SIZE)
  long const value = sysconf(_SC_LEVEL2_CACHE_SIZE);
  size = value > 0 ? static_cast<size_t>(value) : 0;
#endif
  return size != 0 ? size : size_t{2} * 1024 * 1024;
}

/**
 * Evicts the caller's L1 and L2 caches by reading one byte of every cache line of a private
 * buffer four times the size of L2 (at least 4 MiB). The logger's data is then served from L3
 * or memory, as on a busy thread that logs every few events.
 *
 * The buffer is in 2 MiB pages when the system has them: Linux once hugetlbfs pages are reserved
 * (sysctl vm.nr_hugepages), Windows for a user who holds the "Lock pages in memory" privilege.
 * The sweep then reads a few pages, and leaves the logger's address translations in the TLB.
 * Otherwise the buffer is a default allocation, mostly in 4 KiB pages (Linux transparent huge
 * pages can back part of it): in 4 KiB pages the sweep reads more than a thousand pages, and in
 * some runs, depending on where the buffer and the logger fall, also evicts some of the logger's
 * address translations, which makes those runs slower.
 */
class CacheSweeper
{
public:
  CacheSweeper()
    : _size((std::max)(size_t{4} * 1024 * 1024, 4 * l2_cache_size())), _buffer(allocate_large_pages(_size))
  {
    if (!_buffer)
    {
      _default_allocation.reset(new char[_size]);
      _buffer = _default_allocation.get();
    }

    // Touch every page so the sweep never faults
    for (size_t i = 0; i < _size; i += 64)
    {
      _buffer[i] = static_cast<char>(i);
    }
  }

  ~CacheSweeper()
  {
    if (!_default_allocation)
    {
      free_large_pages(_buffer, _size);
    }
  }

  CacheSweeper(CacheSweeper const&) = delete;
  CacheSweeper& operator=(CacheSweeper const&) = delete;

  void sweep() noexcept
  {
    char sum = 0;
    for (size_t i = 0; i < _size; i += 64)
    {
      sum = static_cast<char>(sum + _buffer[i]);
    }
    _sink.store(sum, std::memory_order_relaxed);
  }

  size_t size() const noexcept { return _size; }

  /**
   * True when the buffer is in 2 MiB pages, false when it is a default allocation
   */
  bool large_pages() const noexcept { return !_default_allocation; }

  /**
   * The median time in ns to reload a cache line read before a sweep, measured with a chain of
   * dependent loads. About an L3 hit means the sweep evicts L2 as intended.
   */
  double reload_latency_ns(double ns_per_tick)
  {
    constexpr size_t lines = 64;
    // One line per 4 KiB page plus a line, so the canaries do not share cache sets
    constexpr size_t stride = 4096 + 64;
    std::unique_ptr<char[]> storage(new char[lines * stride + 64]);
    std::vector<void*> chain(lines);
    for (size_t i = 0; i < lines; ++i)
    {
      chain[i] = storage.get() + i * stride;
    }
    for (size_t i = 0; i < lines; ++i)
    {
      *static_cast<void**>(chain[i]) = chain[(i + 1) % lines];
    }

    std::vector<double> samples;
    for (size_t trial = 0; trial < 201; ++trial)
    {
      void* p = chain[0];
      for (size_t i = 0; i < lines; ++i)
      {
        p = *static_cast<void**>(p);
      }
      sweep();
      uint64_t const start = serialized_bench_clock();
      for (size_t i = 0; i < lines; ++i)
      {
        p = *static_cast<void**>(p);
      }
      uint64_t const end = serialized_bench_clock();
      _sink.store(static_cast<char>(reinterpret_cast<uintptr_t>(p)), std::memory_order_relaxed);
      samples.push_back(static_cast<double>(end - start) * ns_per_tick / static_cast<double>(lines));
    }
    std::nth_element(samples.begin(),
                     samples.begin() + static_cast<std::ptrdiff_t>(samples.size() / 2), samples.end());
    return samples[samples.size() / 2];
  }

private:
  static size_t round_up_to_large_pages(size_t size) noexcept
  {
    return ((size + large_page_size - 1) / large_page_size) * large_page_size;
  }

  /**
   * A buffer of size bytes in 2 MiB pages, or nullptr when the system has none to give and on
   * systems other than Linux and Windows
   */
  static char* allocate_large_pages([[maybe_unused]] size_t size) noexcept
  {
#if defined(_WIN32)
    // A user who holds the privilege still has to enable it in the process
    HANDLE token;
    if (OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES, &token))
    {
      TOKEN_PRIVILEGES privileges{};
      privileges.PrivilegeCount = 1;
      privileges.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
      if (LookupPrivilegeValueA(nullptr, "SeLockMemoryPrivilege", &privileges.Privileges[0].Luid))
      {
        AdjustTokenPrivileges(token, FALSE, &privileges, 0, nullptr, nullptr);
      }
      CloseHandle(token);
    }

    if (GetLargePageMinimum() != large_page_size)
    {
      return nullptr;
    }
    return static_cast<char*>(VirtualAlloc(nullptr, round_up_to_large_pages(size),
                                           MEM_RESERVE | MEM_COMMIT | MEM_LARGE_PAGES, PAGE_READWRITE));
#elif defined(__linux__)
    // MAP_HUGE_2MB, which older libc headers do not define: log2 of the page size << 26
    void* const buffer = mmap(nullptr, round_up_to_large_pages(size), PROT_READ | PROT_WRITE,
                              MAP_PRIVATE | MAP_ANONYMOUS | MAP_HUGETLB | (21 << 26), -1, 0);
    return (buffer != MAP_FAILED) ? static_cast<char*>(buffer) : nullptr;
#else
    return nullptr;
#endif
  }

  static void free_large_pages([[maybe_unused]] char* buffer, [[maybe_unused]] size_t size) noexcept
  {
#if defined(_WIN32)
    VirtualFree(buffer, 0, MEM_RELEASE);
#elif defined(__linux__)
    munmap(buffer, round_up_to_large_pages(size));
#endif
  }

  static constexpr size_t large_page_size = size_t{2} * 1024 * 1024;

  size_t _size;
  char* _buffer;
  std::unique_ptr<char[]> _default_allocation;
  std::atomic<char> _sink{0};
};

/**
 * A shared schedule of sample start times. Every thread draws the same sequence of gaps, so with
 * several threads the calls of a sample are made at the same time.
 *
 * A thread waits for its next start time in two stages: counted loops of one decrement and branch
 * for most of the gap, then a loop that reads the timestamp counter for the last 16 to 20 us. Both
 * are needed on the Intel Golden Cove cores these benchmarks run on:
 * - Reading the timestamp counter for the whole gap leaves the branch predictor in a state that an
 *   application does not log from. After about 40 us in one small loop that is fetched and
 *   predicted on every iteration, the first taken branches after the loop are mispredicted, on
 *   every sample, and one of them can be a branch of the timed log call: about 8 ns added to a
 *   call of 5 ns. The counted loop is replayed from the loop buffer of the CPU without the branch
 *   predictor, and the timestamp loop that follows it is shorter than that.
 * - A counted loop until the start time leaves a second effect: with four threads leaving it at the
 *   same time, the calls made in the first microseconds after it stall for about 10 ns, in up to a
 *   third of the samples. After 16 us or more of the timestamp loop they do not.
 *
 * Both loops are timed with the benchmark clock, so on AArch64 the speed of the counted loop is
 * measured in ticks of the virtual counter.
 */
class Schedule
{
public:
  Schedule(uint64_t start_tsc, double ns_per_tick)
    : _next(start_tsc),
      _ticks_per_ns(1.0 / ns_per_tick),
      _gen(0x51ee'50a7u),
      _dist(static_cast<int64_t>(std::chrono::nanoseconds{MIN_WAIT_DURATION}.count()),
            static_cast<int64_t>(std::chrono::nanoseconds{MAX_WAIT_DURATION}.count())),
      _fine_wait_ticks(static_cast<uint64_t>(fine_wait_ns * _ticks_per_ns))
  {
    // The speed of the counted loop on this core: the fastest of a few runs. A coarse clock, as
    // the AArch64 virtual counter can be, still sees hundreds of ticks in a run, and an elapsed
    // time of at least one tick keeps the speed finite.
    for (int trial = 0; trial < 3; ++trial)
    {
      uint64_t const begin = bench_clock();
      bench_counted_spin(calibration_iterations);
      uint64_t const elapsed = (std::max)(uint64_t{1}, bench_clock() - begin);
      _iterations_per_tick =
        (std::max)(_iterations_per_tick,
                   static_cast<double>(calibration_iterations) / static_cast<double>(elapsed));
    }
    _min_iterations_per_tick = _iterations_per_tick / 8;
  }

  /**
   * Waits until the next start time. A thread that fell behind starts at once.
   *
   * It is never inlined, so that the benchmark loop is compiled the same way whatever this
   * function does.
   */
  BENCH_NOINLINE void wait_next() noexcept
  {
    // Counted loops until less than a quarter more than the fine wait is left. Each one aims short
    // of the start of the fine wait, so that a loop that runs slower than the last one did does not
    // overrun it.
    for (;;)
    {
      uint64_t const now = bench_clock();
      if ((now >= _next) || ((_next - now) <= _fine_wait_ticks + _fine_wait_ticks / 4))
      {
        break;
      }

      uint64_t const iterations = static_cast<uint64_t>(
        static_cast<double>(_next - now - _fine_wait_ticks) * _iterations_per_tick * coarse_wait_fraction);
      bench_counted_spin(iterations);

      if (iterations >= min_measured_iterations)
      {
        // Follow the speed of the core. The floor keeps one interrupted loop from shrinking the
        // loops that follow it to nothing.
        _iterations_per_tick =
          (std::max)(_min_iterations_per_tick,
                     static_cast<double>(iterations) /
                       static_cast<double>((std::max)(uint64_t{1}, bench_clock() - now)));
      }
    }

    while (bench_clock() < _next)
    {
    }
    _next += static_cast<uint64_t>(static_cast<double>(_dist(_gen)) * _ticks_per_ns);
  }

private:
  // The timestamp loop runs for this and up to a quarter more: long enough for the second effect
  // above, and short of the first
  static constexpr double fine_wait_ns = 16'000.0;
  static constexpr double coarse_wait_fraction = 15.0 / 16.0;
  static constexpr uint64_t calibration_iterations = uint64_t{1} << 16;
  static constexpr uint64_t min_measured_iterations = uint64_t{1} << 12;

  uint64_t _next;
  double _ticks_per_ns;
  std::mt19937 _gen;
  std::uniform_int_distribution<int64_t> _dist;
  uint64_t _fine_wait_ticks;
  double _iterations_per_tick{0};
  double _min_iterations_per_tick{0};
};

inline void wait_for_all_threads_to_start(std::atomic<size_t>& started_threads, size_t participant_count,
                                          std::atomic<uint64_t>& start_tsc, double ns_per_tick) noexcept
{
  if (started_threads.fetch_add(1, std::memory_order_acq_rel) + 1 == participant_count)
  {
    // The last thread to arrive sets the shared start time, 1 ms from now
    start_tsc.store(bench_clock() + static_cast<uint64_t>(1'000'000.0 / ns_per_tick), std::memory_order_release);
  }
  while (start_tsc.load(std::memory_order_acquire) == 0)
  {
  }
}

/**
 * Payloads are built before the timed loop, so building them never runs between two samples.
 * A sample uses payloads[i % payload_count].
 */
constexpr size_t payload_count = 64;

/**
 * The arguments of the multi_str payload: a uint64_t, a double, two std::string too long for the
 * short string optimization, the third string logged as a std::string_view, and a char const*
 */
struct BenchMultiStr
{
  uint64_t req_id;
  double latency_ms;
  std::string endpoint;
  std::string trace_id;
  std::string region_owner;
  char const* status;
};

#if defined(BENCH_MANY_SITES)
struct BenchEvent
{
  uint64_t id;
  uint64_t quantity;
  double price;
  std::string text;
};

using bench_payload_t = std::array<BenchEvent, MESSAGES_PER_ITERATION>;
#elif defined(BENCH_VECTOR_LARGESTR)
using bench_payload_t = std::vector<std::string>;
#elif defined(BENCH_INT_INT_LARGESTR)
using bench_payload_t = std::string;
#elif defined(BENCH_MULTI_STR)
using bench_payload_t = BenchMultiStr;
#else
using bench_payload_t = double;
#endif

inline std::vector<bench_payload_t> make_payloads([[maybe_unused]] size_t thread_num)
{
  std::vector<bench_payload_t> payloads;
  payloads.reserve(payload_count);

#if defined(BENCH_MANY_SITES)
  std::mt19937 rng{static_cast<uint32_t>(0xc001'c0deu + thread_num)};
  uint64_t id = thread_num * 1'000'000ull;
#elif defined(BENCH_VECTOR_LARGESTR)
  // Keep vector contents identical for the same producer in every executable.
  // This matters for loggers that compress or defer formatting the payload.
  std::mt19937 gen{static_cast<std::mt19937::result_type>(0xc001'c0deu + thread_num)};
  std::uniform_int_distribution<int> length_dist(50, 60); // large strings
  std::uniform_int_distribution<int> char_dist(65, 90);   // ASCII uppercase letters
#elif defined(BENCH_MULTI_STR)
  static constexpr std::array<char const*, 4> endpoints{
    "/api/v2/upload/execute/", "/api/v2/upload/cancel/", "/api/v2/documents/query/",
    "/api/v2/auth/precheck/"};
  static constexpr std::array<char const*, 4> regions{"us-east-1", "eu-west-1", "ap-northeast-1",
                                                      "us-west-2"};
  static constexpr std::array<char const*, 4> statuses{"ACCEPTED", "PASSED", "PENDING", "REJECTED"};
#endif

  for (size_t i = 0; i < payload_count; ++i)
  {
#if defined(BENCH_MANY_SITES)
    auto& block = payloads.emplace_back();
    for (BenchEvent& event : block)
    {
      event.id = id++;
      event.quantity = rng() % 10'000u;
      // Three fractional digits and at most six significant digits also fit default streams.
      event.price = static_cast<double>(rng() % 4'000u) * 0.25 + 0.125;
      event.text.resize(4u + rng() % 61u);
      for (char& c : event.text)
      {
        c = static_cast<char>('A' + rng() % 26u);
      }
    }
#elif defined(BENCH_VECTOR_LARGESTR)
    std::vector<std::string> v(16);
    for (std::string& str : v)
    {
      int const length = length_dist(gen);
      str.reserve(static_cast<size_t>(length));
      for (int char_idx = 0; char_idx < length; ++char_idx)
      {
        str.push_back(static_cast<char>(char_dist(gen)));
      }
    }
    payloads.push_back(std::move(v));
#elif defined(BENCH_INT_INT_LARGESTR)
    std::string v{"Lorem ipsum dolor sit amet, consectetur "};
    v += std::to_string(i);
    payloads.push_back(std::move(v));
#elif defined(BENCH_MULTI_STR)
    BenchMultiStr ev;
    ev.req_id = 50'000'000ull + (thread_num * 1'000'000ull) + i;
    ev.latency_ms = 0.125 + (0.01 * static_cast<double>(i));
    ev.endpoint = std::string{endpoints[i & 3u]} + std::to_string(1000u + i);
    char trace_buf[48];
    std::snprintf(trace_buf, sizeof(trace_buf), "7f3c9a12-4b8e-4d1a-9f02-%012zu", 100000u + i);
    ev.trace_id = trace_buf;
    ev.region_owner = regions[(i >> 2u) & 3u];
    ev.status = statuses[(i >> 4u) & 3u];
    payloads.push_back(std::move(ev));
#else
    payloads.push_back(static_cast<double>(i) + (0.1 * static_cast<double>(i)));
#endif
  }

  return payloads;
}

/**
 * Reads the payload so it is in the cache when the call starts, as an argument the caller has
 * just computed would be
 */
inline void touch_payload(bench_payload_t const& payload, size_t volatile& sink) noexcept
{
#if defined(BENCH_MANY_SITES)
  size_t sum = 0;
  for (BenchEvent const& event : payload)
  {
    sum += static_cast<size_t>(event.id + event.quantity) + static_cast<size_t>(event.price);
    for (char c : event.text)
    {
      sum += static_cast<unsigned char>(c);
    }
  }
  sink = sum;
#elif defined(BENCH_VECTOR_LARGESTR)
  size_t sum = 0;
  for (std::string const& s : payload)
  {
    for (char c : s)
    {
      sum += static_cast<unsigned char>(c);
    }
  }
  sink = sum;
#elif defined(BENCH_INT_INT_LARGESTR)
  size_t sum = 0;
  for (char c : payload)
  {
    sum += static_cast<unsigned char>(c);
  }
  sink = sum;
#elif defined(BENCH_MULTI_STR)
  size_t sum = static_cast<size_t>(payload.req_id);
  for (char c : payload.endpoint)
  {
    sum += static_cast<unsigned char>(c);
  }
  for (char c : payload.trace_id)
  {
    sum += static_cast<unsigned char>(c);
  }
  for (char c : payload.region_owner)
  {
    sum += static_cast<unsigned char>(c);
  }
  for (char const* p = payload.status; *p != '\0'; ++p)
  {
    sum += static_cast<unsigned char>(*p);
  }
  sink = sum;
#else
  sink = static_cast<size_t>(payload);
#endif
}

/**
 * How a sample is measured. The number of calls per sample is a template argument of the functions
 * below, a constant of the scenario.
 */
struct SampleMode
{
  char const* name;
  bool cold;
};

#if defined(BENCH_MANY_SITES)
// Single calls use 320 functions. Bursts use 16 functions of 20 statements each.
constexpr size_t bench_block_count = 320 / MESSAGES_PER_ITERATION;
static_assert(MESSAGES_PER_ITERATION == 1 || MESSAGES_PER_ITERATION == 20);

// Some loggers register each site on first use. Visit every site even in a shortened run.
constexpr size_t bench_warmup_iterations = (std::max)(WARMUP_ITERATIONS, bench_block_count);

// Shuffle each cycle independently. Each producer has the same sequence across libraries and
// platforms, independent of the other producers and the start-time schedule.
inline std::vector<uint16_t> make_site_order(size_t thread_num, size_t samples)
{
  std::mt19937 rng{static_cast<uint32_t>(0x51'7e'0000u + thread_num)};
  std::array<uint16_t, bench_block_count> blocks{};
  for (size_t i = 0; i < blocks.size(); ++i)
  {
    blocks[i] = static_cast<uint16_t>(i);
  }

  std::vector<uint16_t> order;
  order.reserve(samples);
  while (order.size() < samples)
  {
    for (size_t i = blocks.size(); i > 1; --i)
    {
      std::swap(blocks[i - 1], blocks[rng() % i]);
    }
    size_t const count = (std::min)(blocks.size(), samples - order.size());
    order.insert(order.end(), blocks.begin(), blocks.begin() + static_cast<ptrdiff_t>(count));
  }
  return order;
}

/**
 * One instantiation per block. The caller selects the block before this function reads the
 * clock. The block contains a compiler barrier after each statement. Pass the small closure
 * by value to avoid an extra indirection when it captures a logger by reference.
 */
template <typename TBlock>
BENCH_NOINLINE uint64_t bench_timed_calls(TBlock log_block, bench_payload_t const& payload)
{
  uint64_t volatile start = serialized_bench_clock();
  log_block(payload);
  uint64_t const end = serialized_bench_clock();
  return end - start;
}
#else
constexpr size_t bench_warmup_iterations = WARMUP_ITERATIONS;

/**
 * The timed region: CallsPerSample calls between two reads of the benchmark clock. Returns the
 * ticks between the two reads.
 *
 * It is a function of its own, never inlined, to keep the harness's own work out of the timed
 * region:
 * - What the calls need from the harness arrives in registers, as arguments. Inlined into the
 *   benchmark loop, the compiler kept the number of calls per sample on the stack for some
 *   libraries and read it back between the two timestamps, from a cache line that the cold
 *   scenarios had evicted.
 * - The number of calls is a constant: with one call per sample the region is the call alone,
 *   without the branches of a loop around it. With several calls the compiler can still keep the
 *   loop counter on the stack, as it can at an application's call site in a loop.
 * - The region is compiled the same way whatever the rest of the harness does.
 */
template <size_t CallsPerSample, typename TLogFunc>
BENCH_NOINLINE uint64_t bench_timed_calls(TLogFunc const& log_func, size_t i, bench_payload_t const& v)
{
  // A volatile, so every benchmark stores the start to the stack once, after the fence. Otherwise
  // the compiler keeps it in a register or spills it, depending on the registers the calls need,
  // and MSVC can spill it before the fence.
  uint64_t volatile start = serialized_bench_clock();
  for (size_t j = 0; j < CallsPerSample; ++j)
  {
    log_func(i, j, v);
    // Emits no instruction, and every scenario makes it after every call
    bench_compiler_barrier();
  }
  uint64_t const end = serialized_bench_clock();
  return end - start;
}
#endif

/***/
template <size_t CallsPerSample, typename TOnThreadStart, typename TLogFunc, typename TOnThreadExit>
inline void run_log_benchmark(size_t num_iterations, SampleMode mode, TOnThreadStart const& on_thread_start,
                              TLogFunc const& log_func, TOnThreadExit const& on_thread_exit,
                              std::atomic<size_t>& started_threads, std::atomic<uint64_t>& start_tsc,
                              size_t participant_count, size_t current_thread_num,
                              std::vector<double>& latencies, double ns_per_tick)
{
  // running thread affinity
  set_thread_affinity(current_thread_num);

  std::vector<bench_payload_t> const payloads = make_payloads(current_thread_num);
#if defined(BENCH_MANY_SITES)
  auto const order = make_site_order(current_thread_num, bench_warmup_iterations + num_iterations);
#endif
  size_t volatile payload_sink{0};
  std::unique_ptr<CacheSweeper> sweeper;
  if (mode.cold)
  {
    sweeper = std::make_unique<CacheSweeper>();

    // Checked on the buffer and the CPU of the samples, before the logger runs. The cold scenarios
    // run one thread.
    std::cout << "Cold cache check: sweeping " << sweeper->size() / 1024 << " KiB in "
              << (sweeper->large_pages() ? "2 MiB pages" : "the default allocation")
              << ", a line read before the sweep reloads in "
              << sweeper->reload_latency_ns(ns_per_tick) << " ns (median)\n";
  }

  on_thread_start();
  wait_for_all_threads_to_start(started_threads, participant_count, start_tsc, ns_per_tick);

  Schedule schedule{start_tsc.load(std::memory_order_acquire), ns_per_tick};
  size_t const total_iterations = bench_warmup_iterations + num_iterations;
  latencies.reserve(num_iterations);

  for (size_t i = 0; i < total_iterations; ++i)
  {
    bench_payload_t const& v = payloads[i % payload_count];

    schedule.wait_next();

    if (sweeper)
    {
      sweeper->sweep();
      // The sweep also evicted what a running thread always has in its cache
      bench_touch_thread_state();
    }
    touch_payload(v, payload_sink);

#if defined(BENCH_MANY_SITES)
    uint64_t const ticks = log_func(order[i], v);
#else
    uint64_t const ticks = bench_timed_calls<CallsPerSample>(log_func, i, v);
#endif

    // The first iterations warm up the logger and are not recorded
    if (i >= bench_warmup_iterations)
    {
      latencies.push_back(static_cast<double>(ticks) * ns_per_tick / static_cast<double>(CallsPerSample));
    }
  }

  on_thread_exit();
}

inline void print_latency_results(char const* benchmark_name, SampleMode mode, int32_t thread_count,
                                  size_t total_messages, std::vector<double>& latencies)
{
  std::sort(latencies.begin(), latencies.end());

  std::cout << "Thread Count " << thread_count << " - Total messages " << total_messages << " - "
            << benchmark_name << " - Scenario: " << mode.name << "\n";

  if (latencies.empty())
  {
    std::cout << " | no latency samples |\n\n";
    return;
  }

  size_t const sample_count = latencies.size();
  auto percentile = [&latencies, sample_count](double p)
  {
    size_t const nearest_rank = static_cast<size_t>(std::ceil(static_cast<double>(sample_count) * p));
    return latencies[(std::min)(sample_count - 1, nearest_rank == 0 ? size_t{0} : (nearest_rank - 1))];
  };

  char line[256];
  std::snprintf(line, sizeof(line),
                " |  %.1f  |  %.1f  |  %.1f  |  %.1f  |  %.1f  |  %.1f  |  %.1f  |\n",
                percentile(0.5), percentile(0.75), percentile(0.9), percentile(0.95),
                percentile(0.99), percentile(0.999), latencies.back());

  std::cout << " |  50th | 75th | 90th | 95th | 99th | 99.9th | Worst |\n" << line << "\n";
}

/***/
template <size_t CallsPerSample, typename TOnThreadStart, typename TLogFunc, typename TOnThreadExit>
inline void run_benchmark_mode(char const* benchmark_name, SampleMode mode, int32_t thread_count,
                               size_t num_iterations, TOnThreadStart const& on_thread_start,
                               TLogFunc const& log_func, TOnThreadExit const& on_thread_exit)
{
  size_t const thread_count_size = static_cast<size_t>(thread_count);

  // The main thread shares the first caller's CPU, as it only waits while the callers run
  set_thread_affinity(1);

  double const ns_per_tick = ns_per_bench_clock_tick();
  warn_if_coarse_bench_clock(ns_per_tick, CallsPerSample);

  std::vector<std::vector<double>> latencies(thread_count_size);
  std::vector<std::thread> threads;
  threads.reserve(thread_count_size);
  std::atomic<size_t> started_threads{0};
  std::atomic<uint64_t> start_tsc{0};

  for (size_t thread_num = 0; thread_num < thread_count_size; ++thread_num)
  {
    threads.emplace_back(run_log_benchmark<CallsPerSample, TOnThreadStart, TLogFunc, TOnThreadExit>,
                         num_iterations, mode, std::cref(on_thread_start), std::cref(log_func),
                         std::cref(on_thread_exit), std::ref(started_threads), std::ref(start_tsc),
                         thread_count_size, thread_num + 1, std::ref(latencies[thread_num]), ns_per_tick);
  }

  for (auto& thread : threads)
  {
    thread.join();
  }

  std::vector<double> latencies_combined;
  latencies_combined.reserve(num_iterations * thread_count_size);
  for (auto const& elem : latencies)
  {
    latencies_combined.insert(latencies_combined.end(), elem.begin(), elem.end());
  }

  size_t const total_messages = (bench_warmup_iterations + num_iterations) * CallsPerSample * thread_count_size;
  print_latency_results(benchmark_name, mode, thread_count, total_messages, latencies_combined);

#if defined(BENCH_DISABLED_EXPENSIVE_ARG)
  // A logger that evaluates the arguments of a disabled statement computes the argument on every call
  uint64_t const evaluations = g_bench_expensive_argument_calls.exchange(0, std::memory_order_relaxed);
  std::cout << "Disabled argument: " << (evaluations != 0 ? "evaluated" : "skipped")
            << ", computed " << evaluations << " times in " << total_messages << " calls\n\n";
#endif
}

/**
 * Runs the scenario the benchmark is built for. Each thread makes MESSAGES_PER_ITERATION calls per
 * sample, a constant of the scenario: the messages_per_iteration argument is kept for the callers
 * and must be that constant.
 */
template <typename TOnThreadStart, typename TLogFunc, typename TOnThreadExit>
inline void run_benchmark(char const* benchmark_name, int32_t thread_count, size_t num_iterations,
                          [[maybe_unused]] size_t messages_per_iteration, TOnThreadStart const& on_thread_start,
                          TLogFunc const& log_func, TOnThreadExit const& on_thread_exit)
{
  if (thread_count <= 0)
  {
    std::cout << "Thread Count 0 - Total messages 0 - " << benchmark_name << "\n | no latency samples |\n\n";
    return;
  }

#if defined(__APPLE__) && defined(__aarch64__)
  std::cout << "CPU affinity is unavailable on Apple Silicon; thread placement is controlled by "
               "the OS\n";
#endif

#if defined(BENCH_SCENARIO_DISABLED)
  constexpr size_t hot_calls = DISABLED_HOT_CALLS;
#else
  constexpr size_t calls_per_sample = MESSAGES_PER_ITERATION;
#endif

#if defined(BENCH_SCENARIO_DISABLED) && defined(BENCH_DISABLED_EXPENSIVE_ARG)
  run_benchmark_mode<hot_calls>(benchmark_name, SampleMode{"disabled_argument", false}, thread_count,
                                num_iterations / 10, on_thread_start, log_func, on_thread_exit);
#elif defined(BENCH_SCENARIO_DISABLED)
  run_benchmark_mode<hot_calls>(benchmark_name, SampleMode{"disabled_hot", false}, thread_count,
                                num_iterations / 10, on_thread_start, log_func, on_thread_exit);
  run_benchmark_mode<1>(benchmark_name, SampleMode{"disabled_cold", true}, thread_count,
                        num_iterations, on_thread_start, log_func, on_thread_exit);
#elif defined(BENCH_COLD_CACHE)
  run_benchmark_mode<calls_per_sample>(benchmark_name, SampleMode{bench_scenario_name(), true}, thread_count,
                                       num_iterations, on_thread_start, log_func, on_thread_exit);
#else
  run_benchmark_mode<calls_per_sample>(benchmark_name, SampleMode{bench_scenario_name(), false}, thread_count,
                                       num_iterations, on_thread_start, log_func, on_thread_exit);
#endif
}
