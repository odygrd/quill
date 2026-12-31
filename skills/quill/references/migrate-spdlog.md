# spdlog to Quill

Format strings carry over: both use {fmt} syntax. Named arguments are positional in Quill: drop
`fmt::arg` and pass one value per placeholder, in order (`"{x}:{x}"` takes the value twice, or
write `"{0}:{0}"`). What changes:

| | spdlog | Quill |
|---|---|---|
| Call | function or macro, default logger implied | macro with the logger first |
| Logger | `std::shared_ptr<spdlog::logger>`, a default one exists | `quill::Logger*`, created in the setup; no default |
| Formatting | on the calling thread, also with `async_logger` | on the backend thread |
| Format check | compile time in C++20, run time in C++17 | run time |
| Threads | `_mt` and `_st` variants | everything is thread-safe: drop the suffix |
| Pattern | per sink or global, flags such as `%l` | per logger, attributes such as `%(log_level)` |

## Call sites

`ROOT` is the project's own logger pointer, which replaces spdlog's default logger.

| spdlog | Quill |
|---|---|
| `spdlog::info("x {}", a);`, `SPDLOG_INFO("x {}", a);` | `LOG_INFO(ROOT, "x {}", a);` |
| `logger->info("x {}", a);`, `SPDLOG_LOGGER_INFO(logger, "x {}", a);` | `LOG_INFO(logger, "x {}", a);` |
| `trace`, `debug`, `warn`, `error`, `critical` | `LOG_TRACE_L1`, `LOG_DEBUG`, `LOG_WARNING`, `LOG_ERROR`, `LOG_CRITICAL` |
| `logger->log(spdlog::level::warn, "x {}", a);` | `LOG_DYNAMIC(logger, quill::LogLevel::Warning, "x {}", a);` |
| `logger->log(spdlog::source_loc{file, line, func}, level, "x {}", a);` | `QUILL_LOG_RUNTIME_METADATA(logger, level, file, line, func, "x {}", a);` |
| `logger->info(text);` with a `std::string` | `LOG_INFO(logger, "{}", text);` |
| `logger->info(fmt::runtime(format), a);` | `quill::info(logger, format.c_str(), a);` (`quill/LogFunctions.h`; copies the format) |
| `logger->should_log(spdlog::level::debug)` | `logger->should_log_statement(quill::LogLevel::Debug)` |
| `spdlog::to_hex(buffer)` with `{}` | `quill::utility::to_hex(buffer.data(), buffer.size(), false)` with `{}` (`quill/Utility.h`; `true` for `{:X}`): one line, without spdlog's offsets |
| `spdlog::stopwatch sw; spdlog::info("{:.3}", sw);` | `quill::StopWatchChrono sw; LOG_INFO(ROOT, "{:.3}", sw);` (`quill/StopWatch.h`) |
| `spdlog::mdc::put("k", "v")`, `remove("k")`, `clear()` | `logger->set_mdc("k", "v")`, `erase_mdc("k")`, `clear_mdc()` |

A search and replace of the names leaves three cases to fix by hand: a first argument that is not
a literal (alone, add `"{}", `; with arguments it is a run-time format: the `fmt::runtime` row), a
log call used as an expression, and a call that runs before the setup, where spdlog's default
logger existed and the Quill pointer is still null.

## Levels

| spdlog | Quill |
|---|---|
| `trace`, `debug`, `info`, `warn`, `err`, `critical`, `off` | `LogLevel::TraceL1`, `Debug`, `Info`, `Warning`, `Error`, `Critical`, `None` (Quill adds `TraceL2`, `TraceL3`, `Notice`) |
| `logger->set_level(level)`, `logger->level()` | `logger->set_log_level(level)`, `logger->get_log_level()` |
| `spdlog::set_level(level)` | `quill::Frontend::set_log_level(level)`, also for the loggers created later |
| `sink->set_level(level)` | `sink->set_log_level_filter(level)` |
| `spdlog::level::from_str(text)` | `quill::log_level_from_string(text)`: accepts spdlog's names, `trace` as `TraceL3`; throws for unknown text, where spdlog returns `off` |
| `spdlog::cfg::load_env_levels()` with `SPDLOG_LEVEL=debug` | built in: `QUILL_LOG_LEVEL=debug`, also with levels of single loggers as in `info,net=debug` |
| `#define SPDLOG_ACTIVE_LEVEL SPDLOG_LEVEL_DEBUG` | `QUILL_COMPILE_ACTIVE_LOG_LEVEL=QUILL_COMPILE_ACTIVE_LOG_LEVEL_DEBUG` |

spdlog compiles `SPDLOG_TRACE` and `SPDLOG_DEBUG` out unless `SPDLOG_ACTIVE_LEVEL` is lowered, but
not the functions such as `spdlog::debug()`. Quill compiles every level in: define
`QUILL_COMPILE_ACTIVE_LOG_LEVEL=QUILL_COMPILE_ACTIVE_LOG_LEVEL_INFO` to keep the old binary, with the
trace and debug functions ported to `quill::tracel1(logger, ...)` and `quill::debug(logger, ...)`,
which it keeps; or accept that those statements can now be enabled at run time.

## Setup, loggers, registry

| spdlog | Quill |
|---|---|
| nothing | `quill::Backend::start();` and the loggers, in the setup |
| `spdlog::stdout_color_mt("console")` and the other factories | `Frontend::create_or_get_sink<Sink>(...)`, then `Frontend::create_or_get_logger("console", sink)` |
| `std::make_shared<spdlog::logger>("name", sinks.begin(), sinks.end())` | `Frontend::create_or_get_logger("name", {sink_a, sink_b})` |
| `spdlog::register_logger(l)` | automatic |
| `spdlog::get("name")` | `quill::Frontend::get_logger("name")`: also null when missing; call it once |
| `spdlog::default_logger()`, `spdlog::set_default_logger(l)` | the project's own pointer |
| `logger->clone("other")` | `Frontend::create_or_get_logger("other", logger)`: same sinks, pattern and clock; copy the level with `set_log_level(logger->get_log_level())` |
| `logger->name()` | `logger->get_logger_name()` |
| `spdlog::apply_all(fn)` | `for (quill::Logger* l : quill::Frontend::get_all_loggers()) { fn(l); }`, skipping the writers' loggers (names starting with `__csv__` or `__binary__`); with several `FrontendOptions` types, repeat it with the `FrontendImpl` of each |
| `spdlog::drop("name")`, `spdlog::drop_all()` | `quill::Frontend::remove_logger(logger)`; no thread may use the pointer afterwards |
| `logger->sinks().push_back(sink)` | create the logger with all its sinks; to change the output at run time, a [sink that passes its records on](https://quillcpp.readthedocs.io/en/latest/sinks.html#changing-the-output-at-run-time) |

## Sinks

| spdlog | Quill |
|---|---|
| `stdout_color_sink_mt`, `stdout_color_mt`, `wincolor_stdout_sink_mt` | `quill::ConsoleSink`; it colours the whole line, or only the level (spdlog's default) with `ConsoleSinkConfig::set_colour_log_level_only(true)`, not a `%^...%$` range |
| `stderr_color_sink_mt`, `wincolor_stderr_sink_mt` | `ConsoleSink` with `ConsoleSinkConfig::set_stream("stderr")` |
| `stdout_sink_mt` | `ConsoleSink` with `set_colour_mode(quill::ConsoleSinkConfig::ColourMode::Never)` |
| `basic_file_sink_mt(path, truncate)` | `quill::FileSink`; `FileSinkConfig::set_open_mode('w')` when `truncate`. Both append by default |
| `rotating_file_sink_mt(path, max_size, max_files, rotate_on_open)` | `quill::RotatingFileSink` with `set_rotation_max_file_size(max_size)` (at least 512), `set_max_backup_files(max_files)`, `set_rotation_on_creation(rotate_on_open)`; same names (`app.1.log`) |
| `daily_file_sink_mt(path, hour, minute)` | `RotatingFileSink` with `set_rotation_time_daily("HH:MM")`. Names differ: spdlog writes `app_2025-01-31.log`; Quill writes `app.log` and renames it at rotation (`RotationNamingScheme::Date`: `app.20250131.log`). Adjust log shippers |
| `hourly_file_sink_mt` | `set_rotation_frequency_and_interval('H', 1)`. spdlog writes `app_2025-01-31_13.log`; Quill writes `app.log` and renames it at rotation, with `RotationNamingScheme::DateAndTime` after the time it was opened (`app.20250131_130002.log`) |
| `null_sink_mt`, `syslog_sink_mt`, `systemd_sink_mt`, `android_sink_mt` | `quill::NullSink`, `SyslogSink`, `SystemdSink`, `AndroidSink` |
| `qt_sink_mt(object, "method")`, `qt_color_sink_mt(text_edit, max_lines)` | `quill::QtSink` with the widget, which shows each level in its colour, and `text_edit->document()->setMaximumBlockCount(max_lines)`; another object: `QtSink(object, function)` |
| `dist_sink_mt` | a logger with several sinks; for `add_sink()` and `set_sinks()` at run time, a [sink that passes its records on](https://quillcpp.readthedocs.io/en/latest/sinks.html#changing-the-output-at-run-time) |
| `dup_filter_sink_mt` | a `quill::Filter` that drops a record whose `log_message` repeats the previous one within the interval, without spdlog's `Skipped N duplicate messages..` line |
| `msvc_sink_mt(check_debugger_present)`, `windebug_sink_mt` | `quill::WindowsDebuggerSink`; `WindowsDebuggerSinkConfig::set_check_debugger_present(false)` for `false` |
| `win_eventlog_sink_mt(source, event_id)` | `quill::WindowsEventLogSink` with `source`; `WindowsEventLogSinkConfig::set_event_id(event_id)` unless 1000, and `set_format_message(true)`, as spdlog writes the whole line and Quill only the message |
| `ostream_sink_mt`, `callback_sink_mt`, `ringbuffer_sink_mt`, `tcp_sink`, `udp_sink` and other sinks | a class derived from `quill::Sink` |
| `sink->set_pattern(pattern)` | `set_override_pattern_formatter_options(options)` on the sink's config |
| `async_logger`, `spdlog::thread_pool`, `spdlog::async_factory` | delete: every logger is asynchronous, unless `BackendOptions::synchronous` is set |

In a custom sink `sink_it_(msg)` becomes `write_log(quill::LogRecord const& record)` and `flush_()`
becomes `flush_sink(quill::SinkFlushReason)`, without a mutex. `msg.payload` is
`record.log_message`; the line formatted with the pattern is `record.log_statement`; `msg.level`,
`msg.logger_name` and `msg.time` are `record.log_level`, `record.logger_name` and
`record.log_timestamp` (nanoseconds since epoch); `msg.source` is `record.log_metadata->file_name()`,
`->line()` (as text) and `->caller_function()`. Signatures: [output.md](output.md).

## Patterns

spdlog sets one pattern string on sinks. Quill sets a format pattern and a timestamp pattern on
the logger: `quill::PatternFormatterOptions{format_pattern, timestamp_pattern, timezone}`. All date
and time parts go into the timestamp pattern, which `%(time)` prints, so a pattern with time fields
in two places cannot be reproduced.

| spdlog | Quill |
|---|---|
| `%v`, `%n`, `%l`, `%L` | `%(message)`, `%(logger)`, `%(log_level)`, `%(log_level_short_code)` (`T1` for trace) |
| `%t`, `%P` | `%(thread_id)`, `%(process_id)` |
| `%s`, `%#`, `%!`, `%g`, `%@` | `%(file_name)`, `%(line_number)`, `%(caller_function)`, `%(full_path)`, `%(source_location)`; `%s:%#` is `%(short_source_location)` |
| `%&` | `%(mdc)`, which adds its own ` [k: v]` |
| `%Y %m %d %H %M %S %D %T %R %I %p %a %A %b %B` | the same letters, in the timestamp pattern |
| `%c`, `%r`, `%X` | `%a %b %e %H:%M:%S %Y`, `%I:%M:%S %p`, `%H:%M:%S`: the same letters work, but then every timestamp is formatted with `strftime()` and stderr shows a warning |
| `%C` (two-digit year), `%E` (epoch seconds) | `%y`, `%s`, in the timestamp pattern |
| `%e`, `%f`, `%F` | `%Qms`, `%Qus`, `%Qns`, at most one of them |
| `%z` (`+02:00`) | `%z`, which prints `+0200` |
| `%8l`, `%-8l`, `%=8l`, `%-5!l` | `%(log_level:>8)`, `%(log_level:<8)`, `%(log_level:^8)`, `%(log_level:<5.5)` |
| `%^`, `%$`, `%o`, `%i`, `%u`, `%O` | none: drop them |
| `%+` | spell it out, as below |

MinGW with `msvcrt.dll` (MSYS2 `mingw64`, not `ucrt64`) has only the C89 `strftime()` letters: there
`%e` and `%D` are rejected, so write `%d` and `%m/%d/%y`.

spdlog's default line, `[2025-01-31 10:15:00.123] [net] [info] message`:

```cpp
#include "quill/sinks/ConsoleSink.h"

void init_spdlog_compatible_logging()
{
  quill::BackendOptions backend_options;
  // spdlog's level names, indexed by quill::LogLevel: TraceL3, TraceL2, TraceL1, Debug, Info, Notice,
  // Warning, Error, Critical, Backtrace, None
  backend_options.log_level_descriptions = {"trace", "trace", "trace", "debug", "info", "notice",
                                            "warning", "error", "critical", "backtrace", "off"};
  backend_options.check_printable_char = {}; // spdlog writes bytes as they are
  quill::Backend::start(backend_options);

  quill::PatternFormatterOptions pattern{"[%(time)] [%(logger)] [%(log_level)] %(message)",
                                         "%Y-%m-%d %H:%M:%S.%Qms", quill::Timezone::LocalTime};
  pattern.add_metadata_to_multi_line_logs = false; // spdlog prefixes only the first line

  auto sink = quill::Frontend::create_or_get_sink<quill::ConsoleSink>("console");
  quill::Logger* net = quill::Frontend::create_or_get_logger("net", sink, pattern);
  LOG_INFO(net, "message");
}
```

spdlog's unnamed default logger prints no `[name]`: drop `[%(logger)]` for it.

## Flush, shutdown, errors

| spdlog | Quill |
|---|---|
| `logger->flush()` | `logger->flush_log()`, which covers the calling thread's records: for other threads', each calls it after its last record, or join them and `Backend::stop()` ([runtime.md](runtime.md#flushing-shutdown-crashes)) |
| `spdlog::flush_every(interval)` | `BackendOptions::sink_min_flush_interval`, which applies while the backend is idle; under constant load, a timer of yours that calls `logger->flush_log()` |
| `logger->flush_on(spdlog::level::err)` | `sink->set_flush_level(quill::LogLevel::Error)` on each of its sinks: the backend flushes the sink right after such a record |
| `spdlog::shutdown()` | delete: the backend stops at exit (in a DLL: [setup.md](setup.md#shared-libraries-and-dlls)). `quill::Backend::stop()` stops it earlier |
| `spdlog::set_error_handler(fn)` | `backend_options.error_notifier = [](std::string const& message) { ... };` |
| `spdlog::enable_backtrace(32)`, `spdlog::dump_backtrace()` | `logger->init_backtrace(32)`, `logger->flush_backtrace()`. spdlog stores every message, Quill only `LOG_BACKTRACE(...)` statements: convert the statements that belong in the ring |

## Async settings

| spdlog | Quill |
|---|---|
| `spdlog::init_thread_pool(8192, 1)`: one queue of 8192 messages for all threads | one queue per thread, sized in bytes: `FrontendOptions::initial_queue_capacity` (128 KiB) |
| `async_overflow_policy::block` | the default `UnboundedBlocking` grows first, then blocks; `BoundedBlocking` blocks at a fixed size |
| `async_overflow_policy::discard_new` | `QueueType::BoundedDropping` |
| `async_overflow_policy::overrun_oldest` | no equivalent: `BoundedDropping` drops the newest record, and reports the count |
| a thread pool with several threads | one backend thread; output is ordered by timestamp |
| thread pool start callback | `BackendOptions::cpu_affinity`, `thread_name` |

Queue types are compile-time options: [runtime.md](runtime.md).

## User types and fmt helpers

Each logged type needs a formatter in namespace `fmtquill` and a `quill::Codec<T>`
([types.md](types.md)). spdlog formats before the call returns, so a type with pointer, reference
or `std::string_view` members was safe there: give it a `DirectFormatCodec`.

| spdlog / fmt | Quill |
|---|---|
| `fmt::formatter<T>`, and the project keeps using `fmt` | one body for both, below; add the codec |
| `fmt::formatter<T>`, and `fmt` was only used for logging | rename it to `fmtquill::formatter<T>` and `fmtquill::format_to`; add the codec |
| `format_as(T)` | unchanged; add the codec (an enum needs none) |
| `operator<<` with `spdlog/fmt/ostr.h`, `fmt::ostream_formatter` or `fmt::streamed(x)` | `QUILL_LOGGABLE_DEFERRED_FORMAT(T)` or `QUILL_LOGGABLE_DIRECT_FORMAT(T)` (`quill/HelperMacros.h`) |
| `fmt::ptr(p)` | `static_cast<void const*>(p)` |
| `fmt::join(range, ", ")` | log the container with its `quill/std/` header, or `fmtquill::join(range, ", ")` with `quill/DirectFormatCodec.h` and `quill/bundled/fmt/ranges.h` |
| `fmt::format(...)` to build an argument | pass the pieces as arguments |
| `spdlog/fmt/ranges.h`, `chrono.h`, `std.h` | `quill/std/Vector.h`, `Map.h`, ..., `Chrono.h`, `Optional.h`, `Variant.h`, `FilesystemPath.h`, `SystemError.h`, `ThreadId.h`: one per type |
| `std::exception` through `fmt/std.h` | not loggable, `e.what()` |

```cpp
#include "quill/DeferredFormatCodec.h"
#include "quill/bundled/fmt/format.h"

struct Endpoint
{
  std::string host;
  uint16_t port{0};
};

// One body for both libraries. Also write: template <> struct fmt::formatter<Endpoint> : EndpointFormatter {};
struct EndpointFormatter
{
  template <typename ParseContext>
  constexpr auto parse(ParseContext& ctx) { return ctx.begin(); }

  template <typename FormatContext>
  auto format(Endpoint const& endpoint, FormatContext& ctx) const -> decltype(ctx.out())
  {
    return fmtquill::format_to(ctx.out(), "{}:{}", endpoint.host, endpoint.port);
  }
};

template <>
struct fmtquill::formatter<Endpoint> : EndpointFormatter
{
};

template <>
struct quill::Codec<Endpoint> : quill::DeferredFormatCodec<Endpoint>
{
};

void log_peer(quill::Logger* logger, Endpoint const& peer) { LOG_INFO(logger, "peer {}", peer); }
```

## Build

| spdlog | Quill |
|---|---|
| `find_package(spdlog REQUIRED)`, `spdlog::spdlog`, `spdlog::spdlog_header_only` | `find_package(quill 15 REQUIRED)`, `quill::quill` |
| `SPDLOG_COMPILED_LIB`, `SPDLOG_HEADER_ONLY`, `SPDLOG_USE_STD_FORMAT` | none: header-only, {fmt} bundled as `fmtquill` |
| `SPDLOG_FMT_EXTERNAL`, `SPDLOG_FMT_EXTERNAL_HO` | none, or `QUILL_FMT_EXTERNAL`, `QUILL_FMT_EXTERNAL_HO` with {fmt} 12: [setup.md](setup.md#compile-definitions) |
| `SPDLOG_NO_EXCEPTIONS`, `SPDLOG_ACTIVE_LEVEL` | `QUILL_NO_EXCEPTIONS`, `QUILL_COMPILE_ACTIVE_LOG_LEVEL` |
| `SPDLOG_WCHAR_TO_UTF8_SUPPORT`, `SPDLOG_WCHAR_FILENAMES` | `quill/std/WideString.h` ([types.md](types.md)); a `std::filesystem::path` file name ([output.md](output.md)) |
| `#include <spdlog/spdlog.h>` | the project's logging header ([SKILL.md](../SKILL.md#setup)) |

Keep `fmt` as a dependency when the code calls `fmt::format` outside logging.
