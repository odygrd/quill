---
name: quill
description: >-
  Quill v15 (odygrd/quill), the asynchronous C++ logging library: write, review and fix code that
  uses it, and migrate, convert or port a codebase to Quill from spdlog, glog, fmtlog, Boost.Log,
  NanoLog, printf or iostream logging. Use for quill/ includes, quill::Backend, quill::Frontend,
  quill::Logger, the LOG_INFO / LOG_DEBUG / LOG_ERROR / LOGV_ / LOGJ_ / LOG_BINARY macros,
  quill::info(), adding logging to C++ code that uses or should use Quill, sinks, file rotation,
  JSON logs, patterns, log levels, FrontendOptions queues, BackendOptions, logging STL or
  user-defined types (codecs), "Missing Codec for Type" and other Quill build errors, missing log
  output, and code written for an older Quill (quill::start, quill::get_logger, quill::Config,
  handlers).
license: MIT
---

# Quill v15

Header-only asynchronous C++17 logging: a log call copies its arguments into the calling thread's
lock-free queue, and one backend thread formats and writes them. Namespace `quill`; the bundled
{fmt} is `fmtquill`.

**Do not write Quill from memory.** The API changed in v4, v7, v10, v14 and v15, and models recall
the old forms (`quill::start()`, `quill::get_logger()`, handlers). Use the forms below. A project
that pins an older release (`GIT_TAG`, `vcpkg.json`, Conan) or whose `QUILL_VERSION_MAJOR` is
missing or below 15 uses an older Quill: read [references/stale-api.md](references/stale-api.md)
and keep its version unless asked to upgrade.

## Setup

Search the project for `Backend::start` first and reuse its setup library, loggers, macros and
`FrontendImpl<...>` aliases. New setup code in a project with more than one `.cpp` follows these
two rules; name and arrange the files to fit the project. When existing code breaks them, recommend
the change and why (compile time, one place to configure), and restructure only if the user agrees:

- **A small static library owns the setup**, linked into the executables and tests. Its sources
  are the only files that include `quill/Backend.h`, `quill/Frontend.h` and `quill/sinks/*.h`, the
  slow headers to compile. Static keeps one copy of Quill's state, and on Linux a log call in an
  executable needs no [TLS lookup](https://quillcpp.readthedocs.io/en/latest/faq.html#is-logging-from-a-shared-library-slower),
  which a call compiled into a shared library has: recommend it also where the project uses shared
  libraries. Only when the user asks or the project requires it, build the setup library as the
  one shared library that owns Quill:
  [references/setup.md](references/setup.md#shared-libraries-and-dlls). Never link the static one
  into several shared modules.
- **Files that log include the project's logging header** and the `quill/std/` headers of the STL
  types they log. The logging header includes only `quill/Logger.h` and `quill/LogMacros.h`
  (`quill/LogFunctions.h` for `quill::info()`). Never put the setup headers in a header.

One way, when the project has no setup yet:

```cpp
// file: app_log.h
#pragma once

#include "quill/LogMacros.h"
#include "quill/Logger.h"

namespace app
{
void init_logging(char const* log_file); // call once, first thing in main()
extern quill::Logger* logger;            // valid after init_logging()
} // namespace app
```

```cpp
// file: app_log.cpp
#include "app_log.h"

#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/sinks/ConsoleSink.h"
#include "quill/sinks/FileSink.h"

namespace app
{
quill::Logger* logger{nullptr};

void init_logging(char const* log_file)
{
  quill::Backend::start(); // once per process; a normal exit stops it and writes what is queued

  auto console = quill::Frontend::create_or_get_sink<quill::ConsoleSink>("console");
  auto file = quill::Frontend::create_or_get_sink<quill::FileSink>(log_file); // appends

  logger = quill::Frontend::create_or_get_logger(
    "app", {console, file},
    quill::PatternFormatterOptions{
      "%(time) [%(thread_id)] %(short_source_location:<28) %(log_level:<9) %(logger:<12) %(message)%(mdc)",
      "%Y-%m-%d %H:%M:%S.%Qus", quill::Timezone::GmtTime});
}
} // namespace app
```

```cpp
// file: main.cpp
#include "app_log.h"

int main()
{
  app::init_logging("app.log");
  LOG_INFO(app::logger, "Listening on port {}", 8080);
}
```

```cmake
add_library(app_log STATIC app_log.cpp)
target_compile_features(app_log PUBLIC cxx_std_17)
target_include_directories(app_log PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(app_log PUBLIC quill::quill)

target_link_libraries(app PRIVATE app_log) # every target that logs
```

- A program of one `.cpp`: put the body of `init_logging()` at the top of `main()`.
- Throwaway program: `quill/SimpleSetup.h` and `quill/LogMacros.h`, then `quill::simple_logger()`
  (stdout), `simple_logger("stderr")` or `simple_logger("app.log")`, which starts the backend. The
  first call can take a `quill::BackendOptions`, `simple_logger("app.log", backend_options)` (v15).
- Build: CMake target `quill::quill`, or `-std=c++17 -I<quill>/include -pthread`; MSVC
  `/std:c++17 /EHsc /I<quill>\include`.

## Log statements

`<LEVEL>` is `TRACE_L3` (most verbose), `TRACE_L2`, `TRACE_L1`, `DEBUG`, `INFO`, `NOTICE`,
`WARNING`, `ERROR` or `CRITICAL`. A logger starts at `Info`:
`logger->set_log_level(quill::LogLevel::Debug)`, or for every logger, also those created later,
`quill::Frontend::set_log_level(quill::LogLevel::Debug)` (v15).

| Statement | Result |
|---|---|
| `LOG_INFO(logger, "order {} px {:.2f}", id, px);` | {fmt} syntax, formatted on the backend thread |
| `LOGV_INFO(logger, "fill", id, px);` | `fill [id: 7, px: 1.5]` |
| `LOGJ_INFO(logger, "fill", id, px);` | fields `id` and `px` in JSON sinks, `fill 7, 1.5` as text |
| `LOG_WARNING_LIMIT(std::chrono::seconds{1}, logger, "slow {}", ms);` | at most once per steady-clock interval, per call site and thread |
| `LOG_INFO_LIMIT_AT(1000, replay_ms, logger, "tick {}", n);` | at most once per 1000 milliseconds of replay time |
| `LOG_DEBUG_LIMIT_EVERY_N(100, logger, "tick {}", n);` | every 100th call; with `0` only the first one, per call site and thread |
| `LOG_INFO_TAGS(logger, TAGS("net"), "connected");` | tags, printed by `%(tags)`, and in JSON as `"tags":["net"]` |
| `LOG_DYNAMIC(logger, level, "text {}", x);` | level is a run-time `quill::LogLevel` |
| `quill::info(logger, "text {}", x);` | no macro (`quill/LogFunctions.h`); arguments are evaluated even when the level is off |

## Arguments

| Type | Needs |
|---|---|
| Arithmetic, `bool`, `char`, `std::string`, `std::string_view`, `char const*`, `char[N]`, `void const*` | nothing; the call copies strings, so temporaries are safe |
| Enum | `format_as(E)` in the enum's namespace, or a cast at the call |
| `std::vector`, `std::map`, `std::optional`, `std::chrono` types and other STL types | `#include "quill/std/<Type>.h"` for each type in the nesting (`Vector.h`, `Map.h`, `Optional.h`, `Pair.h`, `Chrono.h`, ...) |
| Your type that owns its data | `fmtquill::formatter<T>` or `format_as(T)`, plus `template <> struct quill::Codec<T> : quill::DeferredFormatCodec<T> {};` (`quill/DeferredFormatCodec.h`) |
| Your type with pointer, reference or `std::string_view` members | the same with `quill::DirectFormatCodec<T>` (`quill/DirectFormatCodec.h`), which formats on the calling thread. A `DeferredFormatCodec` copies the object and the backend formats the copy later, when such members dangle |
| Your type with only `operator<<` | `QUILL_LOGGABLE_DEFERRED_FORMAT(T)` or `QUILL_LOGGABLE_DIRECT_FORMAT(T)` (`quill/HelperMacros.h`) |
| `T*`, smart pointers, exceptions | not loggable: pass `static_cast<void const*>(p)`, `*p`, `e.what()` |

## Decisions

| Decision | Default | Change it when |
|---|---|---|
| Full queue | grows from 128 KiB per thread to 2 GiB, then blocks | a log call must never block (`BoundedDropping`), or memory must stay fixed (`BoundedBlocking`) |
| Backend thread | sleeps 500 us when idle (10 ms on Android; on Windows until the timer tick, ~15.6 ms), not pinned | shorter delay to the sinks: `sleep_duration = 0` and `cpu_affinity` |
| Flushing | when the backend is idle, at most every 200 ms | the output is read right after: `logger->flush_log()` |
| Crashes | queued records are lost | start the backend with `quill::SignalHandlerOptions` |
| Clock | TSC | exact wall time, tests, simulated time |
| Loggers | one | a level, name or file per subsystem |
| Unused levels | checked at run time | compile them out: `QUILL_COMPILE_ACTIVE_LOG_LEVEL` |

Details: the first five in [references/runtime.md](references/runtime.md), the last two in [setup.md](references/setup.md).

## Rules

1. Nothing is written until `quill::Backend::start()` runs. One call per process.
2. Every binary, tests included, links the setup library, whose sources include `quill/Backend.h`:
   otherwise `quill::v<N>::detail::get_scoped_thread_context_impl` is undefined (MSVC `LNK2019`).
3. Create sinks and loggers once at startup and keep the `quill::Logger*`. `create_or_get_logger`
   and `create_or_get_sink` return an existing name unchanged, ignoring the new arguments (with
   RTTI, a sink type the existing sink does not derive from throws). A logger's sinks, pattern and
   clock never change: `Frontend::remove_logger_blocking(logger)` while the backend runs, then
   create it again.
4. The macros do not check the logger: a null or removed `Logger*` crashes.
5. Format strings are literals with `{}`. `%d` is printed as it is. In the macros, more `{}` than
   arguments is a compile error. The rest, e.g. a wrong format spec, and any mistake in a macro-free
   or `LOG_DYNAMIC` call prints `[Could not format log statement ...]` at run time.
6. `Missing Codec for Type` means the argument needs a row of the Arguments table;
   `Missing Formatter for Type` means its formatter or `format_as` is missing.
7. Never log inside a formatter, a codec, a copy constructor used by a codec, or a user clock. A
   `static` with a destructor that a sink or formatter uses must exist before `Backend::start()`:
   the drain at exit runs after the destructors of statics constructed later, and on Windows one
   first initialised during that drain hangs the exit.
8. One `FrontendOptions` type per thread: all loggers a thread uses share its queue. Other threads
   can use other options; look up each logger through the `FrontendImpl` it was created with
   (without RTTI another one returns it cast to the wrong type, and `get_all_loggers()` returns
   the loggers of every options type).
   Custom options derive from `quill::FrontendOptions`;
   files that log then use `quill::LoggerImpl<Options>`, and only the setup sources
   `quill::FrontendImpl<Options>`, which needs `quill/Frontend.h`.
9. `flush_log()` and `remove_logger_blocking()` wait for the backend. Called with no backend running
   they return at once, the removal only requested. Never call them from a sink, filter,
   `error_notifier` or the thread that polls a `ManualBackendWorker`: they throw, or hang.
10. A static or global object that logs in its destructor must be constructed after
    `Backend::start()`: in its constructor, call the one function that starts the backend, with all
    its options, and do not call `Backend::stop()`. In a Windows DLL, never start the backend in the
    constructor of a global object and never log from the destructor of a static object. After
    `fork()`, call `Backend::start()` again in a child that logs.
11. A pattern is checked on the backend. An unknown or repeated attribute only prints
    `Invalid format pattern` to stderr, and that logger then writes nothing.
12. In a message with a string, `char` or user-type argument, ASCII control characters other than
    tab, CR and LF, DEL and U+0080 to U+009F print as `\xNN` unless
    `backend_options.check_printable_char = {}`. Other UTF-8 is written as it is.
13. `<syslog.h>` and other libraries define `LOG_INFO`, `LOG_DEBUG`, `LOG_WARNING`. In such files
    define `QUILL_DISABLE_NON_PREFIXED_MACROS` and write `QUILL_LOG_INFO(...)`.
14. On a hot path use the macros, pass values, not pre-formatted strings, and never call `flush_log()`.
15. After a change, run once and read stderr: Quill reports invalid patterns, format errors,
    dropped records and queue growth there.

## Old forms that do not compile in v15

| Do not write | Write |
|---|---|
| `#include "quill/Quill.h"` | the logging header of the setup above |
| `quill::start()` | `quill::Backend::start()` |
| `quill::Config`, `quill::configure(cfg)` | `quill::BackendOptions` passed to `Backend::start()` |
| `quill::get_logger()`, `quill::create_logger()` | `quill::Frontend::create_or_get_logger("name", sink)`; there is no root logger |
| `quill::stdout_handler()`, `quill::file_handler()`, `Handler` | `Frontend::create_or_get_sink<quill::ConsoleSink>("id")`, `<quill::FileSink>("path")` |
| `handler->set_pattern(...)` | `quill::PatternFormatterOptions{...}` when creating the logger |
| `quill::flush()` | `logger->flush_log()` |
| `Backend::start_with_signal_handler<...>()` | `Backend::start(quill::BackendOptions{}, quill::SignalHandlerOptions{})` |
| `Backend::start<quill::FrontendOptions>(options, signal_options)` | `Backend::start(options, signal_options)`. Keep the configured signals and timeout. Move the logger selection to `options`. |
| a `quill::ClockSourceType` or `&clock` argument | `quill::ClockSource::system()`, `quill::ClockSource::custom(clock)` |
| `write_log(MacroMetadata const*, uint64_t, ...)` in a sink | `write_log(quill::LogRecord const& record)` |
| `LOG_WARN`, `LOG_TRACE`, `LOG_FATAL`, `LOG_INFO_WITH_TAGS`, `LOG_INFO_CFORMAT` | `LOG_WARNING`, `LOG_TRACE_L1`, `LOG_CRITICAL`, `LOG_INFO_TAGS`, `LOG_INFO` with `{}` |
| `fmt::formatter<T>` or `std::formatter<T>` for a logged type | `fmtquill::formatter<T>`, see [types.md](references/types.md#a-type-that-already-has-a-formatter) |
| `quill::loglevel_from_string` | `quill::log_level_from_string` |

## References

Read the one file that matches the task.

| File | Read it when |
|---|---|
| [setup.md](references/setup.md) | adding Quill to a build, the setup library's details, several loggers, compile definitions, the C++20 module, shared libraries and DLLs, Windows and MSVC |
| [types.md](references/types.md) | an argument is an STL type, an enum or a class, or a codec or formatter error appears |
| [output.md](references/output.md) | choosing or configuring sinks, rotation, JSON, filters, a custom sink, the line pattern |
| [runtime.md](references/runtime.md) | queues, `FrontendOptions`, `BackendOptions`, performance, flushing, shutdown, signals, `fork()`, clocks, unit tests |
| [features.md](references/features.md) | named arguments, rate limits, tags, MDC, backtrace, the function API, records from another API, C code |
| [data-files.md](references/data-files.md) | binary records, pcap captures, CSV files, metrics |
| [stale-api.md](references/stale-api.md) | code or an example does not match this skill, or Quill is being upgraded |
| [migrate.md](references/migrate.md) | replacing another logging library; it names the file with the mapping for each one |

Everything else is in the documentation: <https://quillcpp.readthedocs.io/llms.txt> lists the pages
and <https://quillcpp.readthedocs.io/llms-full.txt> holds them in one file. Each option is also
documented in the header that declares it.
