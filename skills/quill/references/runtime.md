# Queues, backend thread, flushing, shutdown, clocks, tests

Each thread that logs owns a single-producer queue. One backend thread drains the queues, orders
the records by timestamp, formats them and writes to the sinks. `FrontendOptions` is a type that
configures the queues at compile time; `BackendOptions` is a struct passed to `Backend::start()`.

## Queue

| Requirement | `queue_type` | When the queue is full |
|---|---|---|
| no record lost under overload; memory may grow in a burst (**default**) | `QueueType::UnboundedBlocking` | doubles on the calling thread up to `unbounded_queue_max_capacity` (2 GiB), then blocks |
| a log call never blocks and the queue never grows; losing records under overload is acceptable | `QueueType::BoundedDropping` | drops the record and counts it |
| fixed memory and no loss; the caller may stall | `QueueType::BoundedBlocking` | blocks until the backend frees space |
| grow like the default but never block | `QueueType::UnboundedDropping` | grows to the maximum, then drops |

```cpp
#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/Logger.h"
#include "quill/sinks/ConsoleSink.h"

struct AppFrontendOptions : quill::FrontendOptions // derive, and redeclare only what changes
{
  static constexpr quill::QueueType queue_type = quill::QueueType::BoundedDropping;
  static constexpr size_t initial_queue_capacity = 4u * 1024u * 1024u; // bytes, per logging thread
};

// In place of quill::Logger in the logging header (quill/Logger.h), and of quill::Frontend in the
// setup sources (quill/Frontend.h)
using AppLogger = quill::LoggerImpl<AppFrontendOptions>;
using AppFrontend = quill::FrontendImpl<AppFrontendOptions>;

int main()
{
  quill::Backend::start();

  auto sink = AppFrontend::create_or_get_sink<quill::ConsoleSink>("console");
  AppLogger* logger = AppFrontend::create_or_get_logger("app", sink);

  AppFrontend::preallocate(); // on each latency-sensitive thread: allocates its queue now
  LOG_INFO(logger, "bounded dropping queue of {} MiB per thread", 4);
}
```

- `initial_queue_capacity` is 128 KiB by default, is rounded up to a power of two and is the fixed
  size of a bounded queue, which allocates twice that. A record takes 32 bytes plus its arguments,
  plus any runtime metadata, rounded up to 8. A record with an argument of a non-built-in codec,
  such as a `quill/std/` container, a `DeferredFormatCodec` or a custom codec, also stores the
  encoded size of its arguments, `sizeof(size_t)` bytes, before the rounding.
- A record larger than a bounded queue is dropped by `BoundedDropping`, and `BoundedBlocking`
  throws `QuillError: Logging a single message larger than the configured bounded queue capacity`.
  One larger than `unbounded_queue_max_capacity` throws `QuillError` from an unbounded queue, and
  when the queue cannot grow for lack of memory, a record that does not fit is dropped.
- A dropping queue drops log, binary and metric records, not control calls: `set_mdc()`,
  `flush_log()` and the others wait for space while the backend runs. Without a running backend
  they return: `flush_log()` at once, the others after queuing the event only if it fits.
- No queue type alone keeps a log call from allocating: a thread's first call allocates its queue
  unless it called `Frontend::preallocate()`, a `DeferredFormatCodec` copy of a heap-owning member
  allocates on every call, and so does a `DirectFormatCodec` text over 500 bytes.
- A call that uses a thread's queue with other options, such as logging or `preallocate()`, throws
  `QuillError: This thread already uses other FrontendOptions values`. The options type is also a
  template argument of `quill::CsvWriter<Schema, AppFrontendOptions>`,
  `quill::BinaryWriter<AppFrontendOptions>` and `quill::PcapWriter<AppFrontendOptions>`:
  those of the threads that use the writer.
- The backend reports on stderr, through `BackendOptions::error_notifier`:
  `Quill INFO: Dropped 12 events from thread 4242`,
  `Quill INFO: Experienced 3 blocking occurrences on thread 4242` and
  `Quill INFO: Allocated a new SPSC queue with a capacity of 256 KiB (previously 128 KiB) from thread 4242`.
  The last one means that a larger `initial_queue_capacity` would avoid an allocation in a burst.
- The other members (`unbounded_queue_max_capacity`, `blocking_queue_retry_interval_ns`,
  `huge_pages_policy`, `enable_immediate_flush`, `check_runtime_log_level`, `clock_type`) are documented in
  `quill/core/FrontendOptions.h` and in
  [Frontend Options](https://quillcpp.readthedocs.io/en/latest/frontend_options.html).

## Backend thread

```cpp
quill::BackendOptions backend_options;
backend_options.cpu_affinity = {5};                               // pin away from the critical cores
backend_options.sleep_duration = std::chrono::nanoseconds{0};     // poll without sleeping (default 500 us)
backend_options.error_notifier = [](std::string const& message) { std::fprintf(stderr, "%s\n", message.c_str()); };
quill::Backend::start(backend_options);
```

| Member | Default | Change it when |
|---|---|---|
| `sleep_duration` | 500 us, 10 ms on Android. On Windows a sleep shorter than the timer tick, ~15.6 ms, lasts until the next tick, unless the process raises the timer resolution (`timeBeginPeriod`; with MinGW still ~11 ms) | `0` on a dedicated core for the shortest delay to the sinks; longer on battery or shared cores. `Backend::notify()` wakes a sleeping backend |
| `spin_wait_duration` | 10 us | with `sleep_duration = 0`, the pause when every queue is empty: `0` reads them again at once, which takes their cache lines from the threads that log |
| `cpu_affinity` | not pinned | the backend must stay off the cores of latency-critical threads; choose a core that shares their L3 cache. Windows ids are 0 to 63 of the backend's processor group |
| `evict_queue_from_cpu_cache` (v15) | `false` | on an AMD CPU, the backend runs on another socket (NUMA node), CCX or die than the threads that log: several log calls in a row and large records can then be several times faster on the calling thread. Leave it off when they share an L3 cache, where it makes log calls slower, and on Intel, where the other socket costs much less and the option changes little. x86-64 only |
| `sink_min_flush_interval` | 200 ms | files must be current sooner; `0` flushes whenever the backend is idle |
| `log_timestamp_ordering_grace_period` | 5 us | stderr shows `A record is N us out of timestamp order`; or set `ensure_monotonic_output_timestamps` |
| `wait_for_queues_to_empty_before_exit` | `true` | `stop()` may return without writing what is queued |
| `check_printable_char` | printable ASCII, `\n`, `\t`, `\r` and UTF-8, except U+0080 to U+009F | control characters must reach the sinks: `{}` disables the `\xNN` escaping |
| `error_notifier` | prints to stderr | Quill's own messages must go elsewhere; `{}` silences them |
| `synchronous` (v15) | `false` | every line must be written and flushed when the log call returns: in a small tool, a test or a debugger. There is then no backend thread, a call takes microseconds, and the options of the thread have no effect. Leave it off elsewhere: Quill is made for asynchronous logging. `enable_immediate_flush = false` in the frontend options removes this mode and `set_immediate_flush()` |

- `error_notifier`, sinks and filters run on the backend thread. They may log: a record they log
  into a full queue is dropped, and an immediate flush is skipped. `Backend::stop()` throws
  `QuillError` there, as `flush_log()` and `remove_logger_blocking()` do. A `ManualBackendWorker`
  with thread migration (`init(options, true)`) is not recognised as the backend: there a callback
  that logs through an immediate-flush logger, or into a full blocking queue, hangs.
- With `synchronous` these callbacks run on the threads that log, one at a time and not always on
  the one that logged the record, so do not read its thread-local state there. They must not lock a
  mutex that the program holds while it logs or forks, nor wait for another thread that logs.
  `Backend::stop()` does nothing there. The poll hooks do not run. `Backend::stop()` and
  `Backend::start()` with the other value change the mode at run time.
- To run the backend on a thread of your own, use `Backend::acquire_manual_backend_worker()` in
  place of `Backend::start()`:
  [Manual Backend Worker](https://quillcpp.readthedocs.io/en/latest/manual_backend_worker.html).
- Every member is documented in `quill/backend/BackendOptions.h` and in
  [Backend Options](https://quillcpp.readthedocs.io/en/latest/backend_options.html).

## Hot path

A `LOG_*` call checks the level, copies each argument into the queue and reads the clock.

| Do | Avoid |
|---|---|
| `LOG_*` macros with a literal format | `quill::info()`: arguments are evaluated when the level is off, and before C++20 the format is copied on every call |
| pass values: `LOG_INFO(l, "{} {:.2f}", id, px)` | pre-formatting with `fmtquill::format`, `std::to_string`, streams or concatenation |
| `DeferredFormatCodec` for user types | `DirectFormatCodec` and `QUILL_LOGGABLE_DIRECT_FORMAT`, which format on the caller |
| a stored `Logger*` | `Frontend::get_logger(name)` per call |
| `QUILL_COMPILE_ACTIVE_LOG_LEVEL` to drop debug statements from release builds | expensive arguments in function-API statements that are usually off |
| `Frontend::preallocate()` at thread start and a large enough `initial_queue_capacity` | queue growth or blocking in a burst |
| `METRIC` with registered metadata | `DYNAMIC_METRIC`, which copies name and labels |
| `LOG_<LEVEL>_LIMIT` for noisy statements | `logger->flush_log()` or `set_immediate_flush()` |

## Flushing, shutdown, crashes

| Call | Effect |
|---|---|
| none | an idle backend reads new records when it wakes, every `sleep_duration`; sinks are flushed when the backend is idle, at most every `sink_min_flush_interval`, and under constant load only when a file buffer fills |
| `logger->flush_log()` | blocks until the backend has written and flushed the records that the calling thread logged before it; a record of another thread can still be pending |
| `sink->set_flush_level(quill::LogLevel::Error)` (v15) | the backend flushes that sink right after each record at or above the level, and the log call does not wait. `LogLevel::None`, the default, turns it off |
| `logger->set_immediate_flush(1)` | every log call of that logger waits until the backend thread has written it, and an idle one first sleeps until the end of `sleep_duration`; `0` turns it off. Only to debug a logger; with `BackendOptions::synchronous` it has no effect |

- Without a running backend `flush_log()` returns at once and the records stay queued: before
  `Backend::start()`, after `Backend::stop()`, in a child process of `fork()` and in a DLL with its
  own copy of Quill.
- Normal exit (`return` from `main`, `std::exit`) drains the queues and flushes the sinks, with the
  limits of rule 7 of [SKILL.md](../SKILL.md#rules) (with MinGW also a sink's first `printf("%f")`):
  `Backend::stop()` before `main` returns drains earlier.
- Call `Backend::stop()` yourself only after the threads that log have stopped: it waits for empty
  queues. Afterwards log calls only queue, until the next `Backend::start()`.
- `abort()`, `_exit()`, `quick_exit()`, an uncaught exception or a fatal signal lose what is
  queued. Flush before a deliberate hard exit. For signals start the backend with the handler:

```cpp
// POSIX: SIGTERM, SIGINT, SIGABRT, SIGFPE, SIGILL, SIGSEGV, SIGBUS: logs the signal, flushes, re-raises it.
// It replaces the application's handlers for these signals. On a crash, e.g. SIGSEGV or SIGABRT, it then
// runs the one installed before Backend::start() (v15), such as that of a sanitizer or a crash reporter.
quill::Backend::start(quill::BackendOptions{}, quill::SignalHandlerOptions{});
```

- In your own signal handler, `quill::Backend::flush_from_signal_handler()` (v15) waits for
  the backend to write and flush queued records; `flush_from_signal_handler(signal_number)` also
  writes the built-in handler's crash message. On Windows, an own unhandled exception filter calls
  `flush_from_exception_filter(exception_code)` and an own console control handler
  `flush_from_console_handler()` (v15) for the messages of Quill's. They return `false` on the
  backend thread, with `synchronous` on a thread that was writing a record, with thread migration
  enabled, without a running backend or if the backend stops before serving it. A manual worker
  must poll. A lock held by the interrupted thread can block the backend indefinitely. Avoid
  logging and `flush_log()` in the handler.
- `BackendOptions::signal_handler_logger_name` and `signal_handler_excluded_logger_substrings`
  (v15) choose the logger of these messages, for the built-in handler and your own; a name that
  matches no logger goes to `error_notifier`. On POSIX the backend thread blocks
  `BackendOptions::blocked_signals` (v15), by default every signal except `SIGSEGV`, `SIGBUS`,
  `SIGFPE`, `SIGILL`, `SIGTRAP`, `SIGSYS`, `SIGPIPE`, `SIGXFSZ` and `SIGPROF`, so a `SIGTERM`
  handler runs on a thread that can wait for it; processes it starts inherit them, and an empty
  list leaves the mask it inherits.
- On Windows the built-in handler flushes on an unhandled exception and, with `SIGABRT` in
  `catchable_signals`, on `abort()` (v15), e.g. after an exception leaves a thread. The process
  then ends as without Quill, with the same exit code and crash report. It ignores the other
  signals of the list. While the backend runs, Ctrl+C and Ctrl+Break flush and exit with
  status 0 if the backend has a logger for the messages; otherwise Quill passes the event on
  after the flush. During `Backend::stop()`, console events can pass through before the final
  flush finishes.
- For the other signals of the MSVC CRT, call `quill::init_signal_handler()` (`quill/Backend.h`)
  once for `SIGINT` and `SIGTERM`, and on each application thread for `SIGSEGV`, `SIGFPE` and
  `SIGILL`. Quill exits with 0 on `SIGINT` and `SIGTERM`, and with 3 on a crash of a registered
  thread.
- `fork()` (v15): the child has the parent's loggers and sinks and no backend, so call
  `Backend::start()` again in a child that logs. A rotating file must have one writer: give the child
  its own. Before v15, start the backend only after the fork, in each process: in a child forked
  while it runs, `flush_log()` and `exit()` hang.

## Clocks

The clock is the fourth argument of `create_or_get_logger(name, sinks, pattern_options, clock)`.

| Clock | Argument | Use it when |
|---|---|---|
| TSC (default) | `quill::ClockSource::tsc()` | the cheapest read; the backend converts ticks to wall time |
| system | `quill::ClockSource::system()` | timestamps must equal `system_clock`, or in short programs: no 10 ms TSC calibration at the first log, as with `BackendOptions::synchronous` |
| yours | `quill::ClockSource::custom(clock)` | simulated or replayed time, a PTP or NIC clock |

```cpp
class SimulatedClock final : public quill::UserClockSource
{
public:
  uint64_t now() const noexcept override { return _ns.load(std::memory_order_relaxed); } // must not log

  void set(uint64_t ns_since_epoch) noexcept { _ns.store(ns_since_epoch, std::memory_order_relaxed); }

private:
  std::atomic<uint64_t> _ns{0};
};

quill::Logger* create_simulation_logger(std::shared_ptr<quill::Sink> sink, SimulatedClock& clock)
{
  // The clock is borrowed: it must outlive the last use of the logger
  return quill::Frontend::create_or_get_logger("sim", std::move(sink), quill::PatternFormatterOptions{},
                                               quill::ClockSource::custom(clock));
}
```

- A clock that follows real time overrides `quill::TimestampType timestamp_type() const noexcept`
  to return `quill::TimestampType::WallClockNanoseconds`, so that its records are ordered with the
  other loggers. The default `EpochNanoseconds` keeps a timeline of its own, for simulations. With
  `TscTicks`, `now()` returns `quill::rdtsc()` (v15, `quill/core/Rdtsc.h`).
- To inline `now()`, set `using clock_type = SimulatedClock;` in the frontend options; every logger
  then needs such a clock.
- The timestamp format and time zone belong to the pattern: [output.md](output.md). Details:
  [Timestamp Types](https://quillcpp.readthedocs.io/en/latest/timestamp_types.html).

## Unit tests

- Start the backend once per test process, not per test, and give tests their own logger and sink
  names: both registries are process-wide.
- Without a backend, log calls only fill the queue, which grows: tests that never read the output
  can skip it only when they log little.
- To assert on output, log to the `MemorySink` of [output.md](output.md), which stores each message
  without the pattern, and read it after each thread that logged has called `logger->flush_log()`. With
  `BackendOptions::synchronous` (v15) the message is there when the log call returns.
