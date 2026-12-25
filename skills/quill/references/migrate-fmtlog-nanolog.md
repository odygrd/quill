# fmtlog and NanoLog to Quill

`ROOT` is the project's own `quill::Logger*`: these libraries have one global logger.

## fmtlog

fmtlog has the same design as Quill (a queue per thread, {fmt} formatting on a polling thread), so
format strings carry over, except named arguments: see the row below. Setup and pointer arguments
differ.

| fmtlog | Quill |
|---|---|
| `logd(...)`, `logi(...)`, `logw(...)`, `loge(...)` | `LOG_DEBUG(ROOT, ...)`, `LOG_INFO`, `LOG_WARNING`, `LOG_ERROR` |
| `FMTLOG(fmtlog::INF, "x {}", a);` | `LOG_INFO(ROOT, "x {}", a);`; with a level variable `LOG_DYNAMIC(ROOT, level, "x {}", a);` |
| `logil(1000000000, "x {}", a);` (interval in ns) | `LOG_INFO_LIMIT(std::chrono::seconds{1}, ROOT, "x {}", a);` |
| `logio("x {}", a);`, `logdo`, `logwo`, `logeo` (each call logs; formatted on the caller) | `LOG_INFO(ROOT, "x {}", a);`, `LOG_DEBUG`, `LOG_WARNING`, `LOG_ERROR` |
| `logi(FMT_STRING("{:d}"), a);` | `LOG_INFO(ROOT, "{:d}", a);`; the compile-time check is lost |
| `logi("{name}", fmt::arg("name", a));` | `LOG_INFO(ROOT, "{name}", a);`: names are positional labels, one value per placeholder, and `fmt::arg` is not loggable |
| `fmtlog::checkLogLevel(fmtlog::DBG)` | `ROOT->should_log_statement(quill::LogLevel::Debug)` |
| `fmtlog::DBG`, `INF`, `WRN`, `ERR`, `OFF` | `quill::LogLevel::Debug`, `Info`, `Warning`, `Error`, `None` |
| `fmtlog::setLogLevel(level)`, `fmtlog::getLogLevel()` | `ROOT->set_log_level(level)`, `ROOT->get_log_level()`; both start at info |
| `FMTLOG_ACTIVE_LEVEL=FMTLOG_LEVEL_INF` | `QUILL_COMPILE_ACTIVE_LOG_LEVEL=QUILL_COMPILE_ACTIVE_LOG_LEVEL_INFO` |
| `fmtlog::setLogFile("app.log", truncate);` | a `quill::FileSink` with `FileSinkConfig::set_open_mode(truncate ? 'w' : 'a')` |
| `fmtlog::setLogFile(stderr, false);`, the default stdout | `quill::ConsoleSink`, with `ConsoleSinkConfig::set_stream("stderr")` |
| `fmtlog::startPollingThread(interval_ns);` | `quill::Backend::start(backend_options);` with `backend_options.sleep_duration` |
| `fmtlog::poll();` in the application's loop | `Backend::start()`, and delete the calls. To keep polling on your own thread: `quill::Backend::acquire_manual_backend_worker()`, then `init(quill::BackendOptions{})`, `poll()`, `shutdown()` on it |
| `fmtlog::poll(true);` | `ROOT->flush_log();` on each thread that logged, or `Backend::stop()` once they have stopped; with the manual worker, its `poll()`, with `BackendOptions::sink_min_flush_interval` 0 so that `poll()` also flushes the file |
| `fmtlog::stopPollingThread();` | nothing at exit; earlier `quill::Backend::stop()`, which keeps `ROOT` for a later `Backend::start()` |
| `fmtlog::closeLogFile();` | release the application's pointers to the sink, then `quill::Frontend::remove_logger_blocking(ROOT)` while the backend runs and after the last use of `ROOT`; on the manual worker's polling thread, `quill::Frontend::remove_logger(ROOT)` then `poll()`. The file closes once no other logger holds the sink |
| `fmtlog::preallocate();` | `quill::Frontend::preallocate();` |
| `fmtlog::setThreadName("worker");` | name the OS thread before Quill creates its queue, including before `preallocate()`, for `%(thread_name)` |
| `fmtlog::setFlushDelay(ns)`, `setFlushBufSize(bytes)`, `flushOn(level)` | `BackendOptions::sink_min_flush_interval`, which applies while the backend is idle (under constant load, a timer of yours that calls `flush_log()`), `FileSinkConfig::set_write_buffer_size`, `sink->set_flush_level(level)` |
| `fmtlog::setLogCB(callback, min_level)` | a class derived from `quill::Sink`, with `sink->set_log_level_filter(min_level)` |
| `fmtlog::setLogQFullCB(callback, data)` | `BackendOptions::error_notifier` reports drops and blocking |
| `FMTLOG_QUEUE_SIZE` (1 MiB per thread), full queue drops | `FrontendOptions::initial_queue_capacity` with `QueueType::BoundedDropping`; Quill's default grows, then blocks |
| `FMTLOG_BLOCK=1` | `QueueType::BoundedBlocking`, or the default |

**Pointer arguments change meaning.** fmtlog prints the pointee of `&object`, a `std::shared_ptr`
or a `std::unique_ptr` as it is when the polling thread formats it. In Quill a `T*` or smart
pointer is not loggable (`Missing Codec`): pass the object, which is copied at the call. The line
then shows the value when logged, not when written. For a string that never changes and outlives
the logging, `quill::utility::StringRef{text}` (`quill/StringRef.h`) avoids the copy.

The header pattern `fmtlog::setHeaderPattern("{HMSf} {s:<16} {l}[{t:<6}] ")` (the default) becomes
the logger's `quill::PatternFormatterOptions`:

| fmtlog | Quill |
|---|---|
| `{l}`, `{s}`, `{g}`, `{t}` | `%(log_level)`, `%(short_source_location)`, `%(source_location)`, `%(thread_id)` or `%(thread_name)` |
| `{s:<16}` | `%(short_source_location:<16)` |
| `{HMS}`, `{HMSe}`, `{HMSf}`, `{HMSF}` | `%(time)` with the timestamp pattern `%H:%M:%S`, `%H:%M:%S.%Qms`, `%H:%M:%S.%Qus`, `%H:%M:%S.%Qns` |
| `{Ymd}`, `{Y} {C} {m} {d} {H} {M} {S} {a} {b}` | `%Y-%m-%d`, `%Y %y %m %d %H %M %S %a %b` in the timestamp pattern |
| `{e}`, `{f}`, `{F}` | `%Qms`, `%Qus`, `%Qns`, one per pattern |
| level text `DBG`, `INF`, `WRN`, `ERR` | set `BackendOptions::log_level_descriptions` |

```cpp
#include "quill/sinks/FileSink.h"

void init_fmtlog_compatible_logging()
{
  quill::BackendOptions backend_options;
  backend_options.log_level_descriptions = {"DBG", "DBG", "DBG", "DBG", "INF", "INF", "WRN", "ERR", "ERR", "BT", "OFF"};
  quill::Backend::start(backend_options);

  // "{HMSf} {s:<16} {l}[{t:<6}] " followed by the message
  quill::PatternFormatterOptions pattern{
    "%(time) %(short_source_location:<16) %(log_level)[%(thread_id:<6)] %(message)", "%H:%M:%S.%Qus"};

  auto sink = quill::Frontend::create_or_get_sink<quill::FileSink>("app.log");
  quill::Logger* logger = quill::Frontend::create_or_get_logger("root", sink, pattern);
  LOG_INFO(logger, "started");
}
```

`fmt::formatter<T>` specialisations need a `fmtquill` twin and a codec, as for spdlog:
[migrate-spdlog.md](migrate-spdlog.md). fmtlog's macro names do not clash with Quill's.

## NanoLog

Two unrelated libraries share the name. PlatformLab's has `NanoLogCpp17.h`, `NANO_LOG(NOTICE, ...)`
calls with `printf` formats and binary output. Iyengar's has `NanoLog.hpp`, `LOG_INFO << ...`
streams and text output.

### PlatformLab NanoLog

| NanoLog | Quill |
|---|---|
| `NANO_LOG(DEBUG, "x %d", a);` | `LOG_DEBUG(ROOT, "x {}", a);` |
| `NANO_LOG(NOTICE, "x %d %lf\r\n", a, b);` | `LOG_NOTICE(ROOT, "x {} {:f}", a, b);` or `LOG_INFO`: decide once |
| `NANO_LOG(WARNING, ...)`, `NANO_LOG(ERROR, ...)` | `LOG_WARNING(ROOT, ...)`, `LOG_ERROR(ROOT, ...)` |
| `NanoLog::setLogLevel(NOTICE);` | `ROOT->set_log_level(quill::LogLevel::Notice);` |
| `NanoLog::setLogFile("/tmp/logFile");` | a `quill::FileSink` for the logger |
| `NanoLog::preallocate();` | `quill::Frontend::preallocate();` |
| `NanoLog::sync();` (every thread's records) | `ROOT->flush_log();` writes the calling thread's: call it on each thread that logged, or `Backend::stop()` once they have stopped |
| `NanoLog::getStats()`, `NanoLog::printConfig()` | none |

- Convert every `printf` specifier ([migrate-printf-iostream.md](migrate-printf-iostream.md)) and
  drop the trailing `\r\n`: Quill ends each record with a newline.
- The log becomes text, several times larger than NanoLog's compressed binary. Remove the
  `decompressor` step from tooling, check every consumer of the decompressed layout, and plan
  rotation where disk space was sized for the binary format. `LOG_BINARY` writes bytes you supply;
  it does not produce NanoLog's format.

### Iyengar NanoLog

| NanoLog | Quill |
|---|---|
| `LOG_INFO << "x " << a;`, `LOG_WARN << ...;`, `LOG_CRIT << ...;` | `LOG_INFO(ROOT, "x {}", a);`, `LOG_WARNING(ROOT, ...);`, `LOG_CRITICAL(ROOT, ...);` |
| `nanolog::set_log_level(nanolog::LogLevel::WARN);` | `ROOT->set_log_level(quill::LogLevel::Warning);` |
| `nanolog::initialize(nanolog::GuaranteedLogger(), "/tmp/", "app", 1);` (directory, name, roll size in MB) | `quill::Backend::start();` and a `quill::RotatingFileSink` for `"/tmp/app.log"` with `set_rotation_max_file_size(1024 * 1024)`; the default queue blocks instead of dropping |
| `nanolog::NonGuaranteedLogger(3)` (a ring of 3 MB that overwrites old lines) | `QueueType::BoundedDropping`, which drops the new record instead |

- This library defines `LOG_INFO`, `LOG_WARN` and `LOG_CRIT` as stream objects, so a file cannot
  include both headers. Convert file by file, removing `NanoLog.hpp` from each, or define
  `QUILL_DISABLE_NON_PREFIXED_MACROS` and write `QUILL_LOG_INFO(...)` until it is gone.
- Stream chains: [migrate-printf-iostream.md](migrate-printf-iostream.md).
- Its line `[2016-10-13 00:01:23.528514] [INFO] [140350945208064] [file.cpp:func:25] msg` is the
  pattern `"[%(time)] [%(log_level)] [%(thread_id)] [%(file_name):%(caller_function):%(line_number)] %(message)"`
  with the timestamp pattern `"%Y-%m-%d %H:%M:%S.%Qus"`.
