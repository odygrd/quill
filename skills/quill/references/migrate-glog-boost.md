# glog and Boost.Log to Quill

Both are stream based. Every `<<` chain becomes one format string with a `{}` per value, and each
streamed user type needs `QUILL_LOGGABLE_DEFERRED_FORMAT(T)` or `QUILL_LOGGABLE_DIRECT_FORMAT(T)`
(`quill/HelperMacros.h`) once: [migrate-printf-iostream.md](migrate-printf-iostream.md) has the
manipulator table.

## glog

glog also asserts (`CHECK`) and terminates (`FATAL`). Quill does neither.

| glog | Quill |
|---|---|
| `LOG(INFO) << "Found " << n << " cookies";` | `LOG_INFO(logger, "Found {} cookies", n);` |
| `LOG(WARNING)`, `LOG(ERROR)` | `LOG_WARNING`, `LOG_ERROR` |
| `LOG(FATAL) << ...` | `LOG_CRITICAL(logger, ...); logger->flush_log(); std::abort();` |
| `LOG(DFATAL)` | where glog's `DCHECK_IS_ON()` holds (no `NDEBUG`, or `DCHECK_ALWAYS_ON`), the `LOG(FATAL)` form above, otherwise `LOG_ERROR` |
| `DLOG(INFO)` and the other `D` forms | the same statement at the same level, under that condition |
| `VLOG(1)`, `VLOG(2)`, `VLOG(3)` | `LOG_DEBUG`, `LOG_TRACE_L1`, `LOG_TRACE_L2`: fix one mapping for the project. `TRACE_L3` is the most verbose level |
| `VLOG_IS_ON(2)` | `logger->should_log_statement(quill::LogLevel::TraceL1)` |
| `--vmodule=net=2` | a logger per module, each with its own level |
| `LOG_IF(INFO, condition) << ...` | `if (condition) { LOG_INFO(logger, ...); }` |
| `LOG_EVERY_N(INFO, 10) << ...` | `LOG_INFO_LIMIT_EVERY_N(10, logger, ...)`; glog counts per call site, Quill per call site and thread |
| `LOG_EVERY_T(INFO, 2.5) << ...` | `LOG_INFO_LIMIT(std::chrono::milliseconds{2500}, logger, ...)` |
| `LOG_FIRST_N(INFO, 20) << ...` | a `static std::atomic<int>` counter around `LOG_INFO` |
| `PLOG(ERROR) << "open failed";` | `int const error = errno; LOG_ERROR(logger, "open failed: {} [{}]", std::generic_category().message(error), error);` |
| `RAW_LOG(INFO, "x=%d", x);` | in allocator, lock or signal-handler code keep a write to stderr that neither allocates nor locks: a thread's first Quill call allocates and a full queue blocks; elsewhere `LOG_INFO(logger, "x={}", x);` |
| `SYSLOG(INFO) << ...` | a logger with a `quill::SyslogSink` next to its usual sinks: glog writes both |
| `FLAGS_minloglevel = 1`, `FLAGS_v = 2` | `logger->set_log_level(quill::LogLevel::Warning)`, the level chosen for `VLOG(2)` |
| `FLAGS_logtostderr`, `FLAGS_alsologtostderr` | a `quill::ConsoleSink` with `set_stream("stderr")`, alone or next to the file sink |
| `FLAGS_stderrthreshold = 2` | `console_sink->set_log_level_filter(quill::LogLevel::Error)` |
| `FLAGS_log_dir`, `google::SetLogDestination(severity, prefix)` | the path of the `quill::FileSink`. glog writes a file per severity, and an error also to the files below it: use one file, or a sink per file with `set_log_level_filter` |
| `FLAGS_max_log_size` (MB), `FLAGS_logbufsecs` | `RotatingFileSinkConfig::set_rotation_max_file_size(bytes)`, `BackendOptions::sink_min_flush_interval`, which applies while the backend is idle (under constant load, a timer of yours that calls `flush_log()`) |
| `FLAGS_colorlogtostderr`, `FLAGS_log_prefix = false` | `ConsoleSinkConfig::set_colour_mode`, the pattern `"%(message)"` |
| `google::InitGoogleLogging(argv[0]);` | `quill::Backend::start();` and the loggers, in the setup |
| `google::ShutdownGoogleLogging();`, `google::FlushLogFiles(google::INFO);` | nothing (before a library that logs is unloaded: [setup.md](setup.md#shared-libraries-and-dlls)); `logger->flush_log();` on each thread that logged, or `Backend::stop()` once they have stopped |
| `google::InstallFailureSignalHandler();` | `quill::Backend::start<quill::FrontendOptions>(backend_options, quill::SignalHandlerOptions{});`, which flushes on fatal signals but prints no stack trace |
| `google::AddLogSink(&sink)` with a `google::LogSink` | a class derived from `quill::Sink` given to the logger |

glog's line `I20250131 10:15:00.123456 12345 file.cc:42] message` is the pattern
`"%(log_level_short_code)%(time) %(thread_id) %(short_source_location)] %(message)"` with the
timestamp pattern `"%Y%m%d %H:%M:%S.%Qus"` and
`backend_options.log_level_short_codes = {"I", "I", "I", "I", "I", "I", "W", "E", "F", "I", "_"};`.

`CHECK*` ends the process when the condition fails. Keep glog for the checks, or replace them:

```cpp
// Flushes before the abort, as glog writes the failure synchronously
#define APP_CHECK(logger, condition, fmt, ...)                                                     \
  do                                                                                               \
  {                                                                                                \
    if (!(condition))                                                                              \
    {                                                                                              \
      LOG_CRITICAL(logger, "Check failed: {}", #condition);                                        \
      LOG_CRITICAL(logger, fmt, ##__VA_ARGS__);                                                    \
      (logger)->flush_log();                                                                       \
      std::abort();                                                                                \
    }                                                                                              \
  } while (0)

void reserve(quill::Logger* logger, int size, int capacity)
{
  APP_CHECK(logger, size <= capacity, "size {} capacity {}", size, capacity);
}
```

It needs a message: `CHECK(p)` becomes `APP_CHECK(logger, p, "p is null")`. `DCHECK*` is the same
under that condition, and `PCHECK` adds `std::generic_category().message(errno)`. glog's and Quill's
macro names do not clash, so one file can use both during the migration; on Windows a setup source
that includes glog needs `GLOG_NO_ABBREVIATED_SEVERITIES`, as `<windows.h>` defines `ERROR`.

## Boost.Log

Map the part the project uses, usually `BOOST_LOG_TRIVIAL`, a severity logger and one or two
sinks. Attribute, filter and formatter expressions have no counterpart: express them as a pattern,
a level, a logger name, MDC or a `quill::Filter`.

| Boost.Log | Quill |
|---|---|
| `BOOST_LOG_TRIVIAL(info) << "x " << a;` | `LOG_INFO(logger, "x {}", a);` |
| `trace`, `debug`, `warning`, `error`, `fatal` | `LOG_TRACE_L1`, `LOG_DEBUG`, `LOG_WARNING`, `LOG_ERROR`, `LOG_CRITICAL` (neither library aborts on fatal) |
| `BOOST_LOG_SEV(lg, warning) << ...`, `BOOST_LOG(lg) << ...` | `LOG_WARNING(logger, ...)`, `LOG_INFO(logger, ...)`; with a severity variable `LOG_DYNAMIC(logger, level, ...)` |
| `BOOST_LOG_CHANNEL_SEV(lg, "net", info) << ...`, `severity_channel_logger_mt<>` | a Quill logger per channel: `Frontend::create_or_get_logger("net", sink)` |
| `sources::severity_logger<> lg;` as a member of many objects | one `quill::Logger*` from the logging header; do not create a logger per object |
| `BOOST_LOG_INLINE_GLOBAL_LOGGER_DEFAULT(my_logger, ...)`, `my_logger::get()` | a function that returns the `quill::Logger*` |
| `<< boost::log::add_value("RequestId", id)` | a named argument `{request_id}`, or MDC |
| `boost::log::add_common_attributes();` | nothing: time, thread and process ids are pattern attributes |
| `%TimeStamp%`, `%ThreadID%`, `%ProcessID%`, `%Severity%`, `%Channel%`, `%Message%` | `%(time)`, `%(thread_id)`, `%(process_id)`, `%(log_level)`, `%(logger)`, `%(message)`; `%LineID%` has none |
| `BOOST_LOG_NAMED_SCOPE("x")`, `BOOST_LOG_FUNCTION()`, `%Scope%` | `%(caller_function)` and `%(short_source_location)`; MDC for a logical scope |
| `BOOST_LOG_SCOPED_THREAD_TAG("Tag", value)`, thread attributes | MDC with the guard below; nested guards behave as in Boost |
| a severity enum of the project | map each value to a `quill::LogLevel`; rename the words with `BackendOptions::log_level_descriptions` |
| `add_console_log(std::clog, keywords::format = "...")` | a `quill::ConsoleSink` (`set_stream("stderr")`) and the logger's pattern |
| `add_file_log(keywords::file_name = "app_%N.log", keywords::rotation_size = n, keywords::time_based_rotation = ..., keywords::max_files = m)` | a `quill::RotatingFileSink` for `"app.log"` with `set_rotation_max_file_size(n)`, `set_rotation_time_daily("00:00")`, `set_max_backup_files(m)` |
| `keywords::open_mode = std::ios::app`, `keywords::auto_flush = true` | `set_open_mode('a')` (the default); nothing, or `logger->flush_log()` where the code depends on it |
| `keywords::format = "[%TimeStamp%] [%Severity%] %Message%"` | `quill::PatternFormatterOptions{"[%(time)] [%(log_level)] %(message)", "%Y-%m-%d %H:%M:%S.%Qus"}` |
| `core::get()->set_filter(trivial::severity >= trivial::info)` | `logger->set_log_level(quill::LogLevel::Info)` on each logger |
| `sink->set_filter(...)` | attach the sink only to the loggers it serves, `sink->set_log_level_filter(...)`, or a `quill::Filter` |
| `sinks::asynchronous_sink<...>`, `sinks::synchronous_sink<...>` | nothing: every sink runs on the backend thread |
| `sinks::text_ostream_backend`, `sinks::debug_output_backend`, `sinks::event_log_backend`, `sinks::syslog_backend` | a class derived from `quill::Sink`, `quill::SyslogSink` |
| `core::get()->flush();` | `logger->flush_log();` on each thread that logged, as it writes the calling thread's records, or `Backend::stop()` once they have stopped |
| `core::get()->set_logging_enabled(false)` | a `std::atomic<bool>` that the project's logging macros check first: `set_log_level(quill::LogLevel::None)` covers one logger and loses its level |

```cpp
#include <set>
#include <string>
#include <utility>

// Replaces BOOST_LOG_SCOPED_THREAD_TAG; set these keys only through it. As in Boost, a guard for a
// key that a guard of this thread already set changes nothing, and a guard erases only the key it set
class ScopedMdc
{
public:
  template <typename T>
  ScopedMdc(quill::Logger* logger, std::string key, T const& value)
    : _logger(logger), _key(std::move(key)), _owner(keys().count(_key) == 0)
  {
    if (_owner)
    {
      _logger->set_mdc(_key, value); // reserve the key only once this has not thrown
      keys().insert(_key);
    }
  }

  ~ScopedMdc()
  {
    if (_owner)
    {
      _logger->erase_mdc(_key);
      keys().erase(_key);
    }
  }

  ScopedMdc(ScopedMdc const&) = delete;
  ScopedMdc& operator=(ScopedMdc const&) = delete;

private:
  static std::set<std::string>& keys()
  {
    thread_local std::set<std::string> thread_keys;
    return thread_keys;
  }

  quill::Logger* _logger;
  std::string _key;
  bool _owner;
};

void handle_request(quill::Logger* logger, int request_id)
{
  ScopedMdc const scope{logger, "request_id", request_id};
  LOG_INFO(logger, "started"); // "started [request_id: 42]" where the pattern has %(mdc)
}
```

- Without any setup Boost.Log prints every `BOOST_LOG_TRIVIAL` record, `trace` included, to the
  console. Quill needs its setup and starts at `Info`.
- An attribute is evaluated for each record; an MDC value is copied when it is set.
- To keep Boost's level words, set `backend_options.log_level_descriptions` to
  `{"trace", "trace", "trace", "debug", "info", "info", "warning", "error", "fatal", "backtrace", "none"}`.
- Remove `Boost::log`, `Boost::log_setup` and `BOOST_LOG_DYN_LINK` from the build last, with the
  Boost components that only logging needed.
