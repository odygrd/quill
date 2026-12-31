# Sinks, filters and patterns

A sink is one destination. A logger gets its sinks when it is created and keeps them; loggers can
share a sink. To change the output at run time, write a
[sink that passes its records on](https://quillcpp.readthedocs.io/en/latest/sinks.html#changing-the-output-at-run-time).
The backend thread writes and flushes; a file sink opens its file on the thread that creates it.

## Sinks

`quill::Frontend::create_or_get_sink<TSink>(name, constructor_arguments...)` returns a
`std::shared_ptr<TSink>`.

- File sinks share a normalized configured path. For a generated date suffix, use the same base path
  everywhere. Opening the generated filename first can lead to a second open and truncation in write mode.
  On Windows a `std::string` path uses the ANSI code page. Pass other characters as
  `std::filesystem::path{L"..."}`. For every other sink the name is only an id.
- A choice between two sink types needs the base type:
  `std::shared_ptr<quill::Sink> sink = to_file ? std::shared_ptr<quill::Sink>{file} : console;`

| Sink | Header under `quill/sinks/` | Arguments after the name |
|---|---|---|
| `ConsoleSink` | `ConsoleSink.h` | `ConsoleSinkConfig` (optional); `set_colour_log_level_only(true)` colours only the level, not the whole line |
| `FileSink` | `FileSink.h` | `FileSinkConfig` (optional) |
| `RotatingFileSink` | `RotatingFileSink.h` | `RotatingFileSinkConfig` |
| `CompactFileSink`, `RotatingCompactFileSink` | `CompactFileSink.h`, `RotatingCompactFileSink.h` | `FileSinkConfig` (optional), `RotatingFileSinkConfig` (v15) |
| `JsonConsoleSink`, `JsonFileSink` | `JsonSink.h` | `JsonSinkConfig` (optional), then `"stdout"` or `"stderr"` (optional, v15); `FileSinkConfig`, then `JsonSinkConfig` (optional) |
| `RotatingJsonFileSink` | `RotatingJsonFileSink.h` | `RotatingFileSinkConfig`, then `JsonSinkConfig` (optional) |
| `LogfmtConsoleSink`, `LogfmtFileSink` | `LogfmtSink.h` | `"stdout"` or `"stderr"` (optional, v15), `FileSinkConfig` (optional) |
| `SyslogSink`, `SystemdSink` | `SyslogSink.h`, `SystemdSink.h` | their config (optional); not on Windows, and `SystemdSink` on Linux only, without libsystemd. `<syslog.h>`, which both include, defines `LOG_INFO` and others as numbers: include these headers only in a setup `.cpp` that defines `QUILL_DISABLE_NON_PREFIXED_MACROS` before any include and logs with `QUILL_LOG_*` |
| `AndroidSink`, `NullSink` | `AndroidSink.h`, `NullSink.h` | config (optional; link the NDK `log` library), none |
| `QtSink` | `QtSink.h` | a `QPlainTextEdit*` or `QTextEdit*`, or a `QObject*` and a `std::function<void(std::vector<quill::QtLogLine> const&)>` called on the thread that the object has when the sink is created; then `QtSinkConfig` (optional). Qt 5.10 or later, link Qt Widgets. The event loop shows the lines, so `flush_log()` does not wait for them. Limit the lines with `setMaximumBlockCount()` on the `document()` of the widget |
| `WindowsDebuggerSink` | `WindowsDebuggerSink.h` | `WindowsDebuggerSinkConfig` (optional). Windows only (v15): the Output window of Visual Studio. Writes only while a debugger is attached, unless `set_check_debugger_present(false)` |
| `WindowsEventLogSink` | `WindowsEventLogSink.h` | the event source, usually the program name, then `WindowsEventLogSinkConfig` (optional). Windows only (v15). Call `set_log_level_filter(quill::LogLevel::Warning)` on it, and have the installer register the source: `New-EventLog -LogName Application -Source <name>` |
| `StreamSink` | `StreamSink.h` | `"stdout"`, `"stderr"`, or a label and a `FILE*` that you own; the label is only a name |

```cpp
#include "quill/sinks/ConsoleSink.h"
#include "quill/sinks/RotatingFileSink.h"

quill::Logger* create_app_logger()
{
  quill::ConsoleSinkConfig console_config;
  console_config.set_stream("stderr");                                         // default "stdout"
  console_config.set_colour_mode(quill::ConsoleSinkConfig::ColourMode::Never); // default Automatic
  auto console = quill::Frontend::create_or_get_sink<quill::ConsoleSink>("console", console_config);
  console->set_log_level_filter(quill::LogLevel::Warning); // this sink only; default TraceL3

  quill::RotatingFileSinkConfig file_config;
  file_config.set_open_mode('a');                               // 'a' (default) or 'w'
  file_config.set_rotation_max_file_size(50 * 1024 * 1024);     // bytes
  file_config.set_rotation_time_daily("00:00");                 // or set_rotation_frequency_and_interval('H', 1)
  file_config.set_max_backup_files(10);                         // app.1.log, app.2.log, ...
  file_config.set_override_pattern_formatter_options(           // a pattern for this sink only
    quill::PatternFormatterOptions{"%(time) %(log_level) %(message)", "%Y-%m-%d %H:%M:%S.%Qms"});
  auto file = quill::Frontend::create_or_get_sink<quill::RotatingFileSink>("logs/app.log", file_config);

  return quill::Frontend::create_or_get_logger("app", {console, file});
}
```

- A named text macro passes the compile-time cutoff, the logger's runtime level and then each
  sink's backend filters. Declare `static constexpr bool check_runtime_log_level = false;` in custom
  frontend options to skip the logger's log level check for text macros governed by
  `QUILL_COMPILE_ACTIVE_LOG_LEVEL` and for binary writes. Macro-free functions, dynamic macros
  and backtrace macros always honor the logger's level.
- A sink has no setter for its pattern: set it on the config before creating the sink.
- Directories of a file path are created. A file sink has a 256 KiB write buffer and is
  flushed when the backend is idle, at most every `BackendOptions::sink_min_flush_interval` (200 ms).
- Windows: rotation renames the file, which fails while another program holds it open without
  `FILE_SHARE_DELETE`; the file then grows past its limit until a rename succeeds, and
  `BackendOptions::error_notifier` reports it.
  Compile UTF-8 sources with MSVC `/utf-8`. A console shows UTF-8 after
  `SetConsoleOutputCP(CP_UTF8)`. A GUI program or a service may have no console.
- Several processes can append to the same `FileSink` file on a local disk without mixing lines, unless
  the system cuts a write short, such as on a full disk. Give each process its own file on a network drive,
  with open mode `'w'`, or with a rotating sink, which loses lines.
- In append mode keep the same filename spelling across runs, even on a case-insensitive volume.
  Rotation only recovers backups whose names match exactly.
- A rotating sink (`RotatingFileSink`, `RotatingJsonFileSink`, `RotatingSink<LogfmtFileSink>`) with
  rotation configured throws `QuillError` when created for a path whose file name is a symbolic link;
  pass the path of the file. A linked directory in the path is fine.
- `FileSinkConfig` also has `set_filename_append_option(quill::FilenameAppendOption::StartDateTime)`
  for a suffix with one-second resolution, `set_fsync_enabled`, `set_write_buffer_size` and `set_file_header`.
  Every setter is documented in `quill/sinks/FileSink.h` and `RotatingSink.h`, and in
  [Sink Types](https://quillcpp.readthedocs.io/en/latest/sink_types.html).

## Filters and custom sinks

```cpp
#include "quill/filters/Filter.h"
#include "quill/sinks/Sink.h"

class DropHealthChecks final : public quill::Filter
{
public:
  DropHealthChecks() : quill::Filter("drop_health_checks") {} // the name is unique per sink

  bool filter(quill::LogRecord const& record) noexcept override // true keeps the record
  {
    return record.log_message.find("/healthz") == std::string_view::npos;
  }
};

class MemorySink final : public quill::Sink
{
public:
  void write_log(quill::LogRecord const& record) override
  {
    messages.emplace_back(record.log_message); // views in `record` are valid only during the call
  }

  void flush_sink(quill::SinkFlushReason) override {}

  std::vector<std::string> messages; // read it after each thread that logged called flush_log()
};

quill::Logger* create_memory_logger()
{
  auto sink = quill::Frontend::create_or_get_sink<MemorySink>("memory");
  sink->add_filter(std::make_unique<DropHealthChecks>());
  return quill::Frontend::create_or_get_logger("memory", sink);
}
```

- `record.log_statement` is the line formatted with the pattern, ending with `\n` (`pattern_suffix`), and
  `record.log_message` the message alone. The other fields (`log_level`, `logger_name`,
  `log_timestamp`, `named_args`, `mdc`, `mdc_fields`, `log_metadata->tags()`, ...) are in `quill/sinks/LogRecord.h`.
- `record.log_metadata->has_no_braces()` reports a format known to contain no braces. Use
  `record.log_message` for the rendered text, which can also include a rate-limit count.
- `flush_sink` gets the reason: `Periodic` from an idle backend, `Explicit` for `flush_log()`,
  `Final` for `Backend::stop()`, `AfterRecord` (v15) after a record, with
  `Sink::set_flush_level()` or `BackendOptions::synchronous`.
- Optional overrides: `write_metric(quill::MetricRecord const&)`,
  `write_binary(quill::BinaryRecord const&)`, `run_periodic_tasks()`.
- One thread at a time calls a sink or filter: no mutex is needed for these functions. If a filter
  throws, the backend reports it through `BackendOptions::error_notifier` and skips the record for
  that sink.

## Patterns

`quill::PatternFormatterOptions{format_pattern, timestamp_pattern, timezone}` is the third
argument of `create_or_get_logger`. It is an aggregate: C++20 code can name any member,
`{.format_pattern = "%(message)", .source_location_path_strip_prefix = "src/"}`. The defaults are
`"%(time) [%(thread_id)] %(short_source_location:<28) LOG_%(log_level:<9) %(logger:<12) %(message)%(mdc)"`,
`"%Y-%m-%d %H:%M:%S.%Qns"` (before v15 without the date) and `quill::Timezone::LocalTime`.

- Attributes: `%(time)`, `%(message)`, `%(log_level)`, `%(log_level_short_code)`, `%(logger)`,
  `%(thread_id)`, `%(thread_name)`, `%(process_id)`, `%(file_name)`, `%(line_number)`,
  `%(short_source_location)` (`main.cpp:42`), `%(full_path)`, `%(source_location)`,
  `%(caller_function)`, `%(tags)`, `%(mdc)`, `%(named_args)`. Each at most once. `%(thread_name)` is
  the OS thread name captured when the queue is created, including by `Frontend::preallocate()`
  or `Frontend::get_thread_local_queue_capacity()`.
- Width and alignment follow a colon, in {fmt} syntax: `%(log_level:<9)`, `%(logger:>12)`,
  `%(logger:<10.10)` to pad and truncate.
- `%(tags)` ends with a space and `%(mdc)` starts with one: write `%(tags)%(message)%(mdc)`.
- The timestamp pattern is `strftime()` plus at most one of `%Qms`, `%Qus`, `%Qns`; two of them
  silence the logger like an invalid pattern.
- A multi-line message gets the prefix on every line unless
  `options.add_metadata_to_multi_line_logs = false`, or it has named arguments and the pattern
  `%(named_args)`, which then print once.
- Level names are set for the backend, so for every logger: `BackendOptions::log_level_descriptions`
  and `log_level_short_codes`, arrays indexed by `quill::LogLevel`. A `JsonSinkConfig` can rename
  them for one JSON sink.
- More fields and examples: [Formatters](https://quillcpp.readthedocs.io/en/latest/formatters.html).

## JSON

`JsonFileSink` and `JsonConsoleSink` write one object per line:
`{"timestamp":"2026-12-02T09:30:15.123456789Z","file_name":"main.cpp","line":"25","thread_id":"546036","logger":"app","level":"INFO","message":"POST returned 200","method":"POST","status":200}`.

- `message` is the formatted message, and each named argument has a field. Before v15 `message` was
  the format string, the level key was `log_level`, the time was in nanoseconds since epoch and
  every value was a string.
  Statements and argument names: [features.md](features.md).
- Grafana Loki, Elasticsearch, Vector and other tools read this layout through their collector, with
  the configurations of [Logging Tools](https://quillcpp.readthedocs.io/en/latest/logging_tools.html).
  Do not write a network sink for them. A logger can have a text sink and a JSON sink.
- JSON sinks ignore the pattern. Give a logger that has only JSON sinks
  `quill::PatternFormatterOptions{""}`, so that no unused text line is formatted.
- For other field names pass a `quill::JsonSinkConfig`, after the `FileSinkConfig` of
  `JsonFileSink` or the `RotatingFileSinkConfig` of `RotatingJsonFileSink`, or alone to
  `JsonConsoleSink`:
  - `set_timestamp_key`, `set_file_name_key`, `set_line_key`, `set_thread_id_key`,
    `set_logger_key`, `set_log_level_key`, `set_message_key` rename a field, read back by
    `timestamp_key()` to `message_key()`. An empty key leaves the field out. An empty message
    key, or two equal keys that are written, make the sink constructor throw `QuillError`.
  - `set_template_key("template")` (v15) adds the format string of a statement with named
    arguments, to group its records by. `template_key()` defaults to empty, which leaves it out.
  - `set_mdc_key("context")` renames the nested object of the thread's MDC fields, whose values are
    strings. `mdc_key()` defaults to `mdc` (v15; before, JSON had no MDC fields). An empty key leaves
    it out.
  - `set_tags_key("labels")` (v15) renames the array of the statement's tags, `"tags":["net","tls"]`.
    `tags_key()` defaults to `tags`. An empty key leaves it out.
  - `set_typed_values(false)` (v15) writes every value as a string, `"status":"200"`. By default,
    `typed_values()` is `true`, numbers and bools have no quotes: only a precision and `d`, `e`, `f`
    or `g` keep a value a number, `{ratio:.2f}`; with any other format, `{status:x}`, it stays a
    string, as do `nan` and `inf`. `1.0` is written as `1`: use `{ratio:.2f}` where the log store
    takes a field's type from its first value. `{id:<}` keeps a 64-bit id a string.
  - `set_log_level_description(quill::LogLevel::Warning, "WARN")` and
    `log_level_description(level)`: the name of a level in this sink; an empty one keeps the
    backend's name.
  - `set_timestamp_format()` and `timestamp_format()`: `JsonSinkConfig::TimestampFormat::Rfc3339Utc`
    (default since v15), which assumes Unix-epoch timestamps, or `EpochNanoseconds`,
    `1796203815123456789`.
- An argument named like a key of the record gets the first free suffix of `_1`, `_2`, ...
- For another layout derive from the sink and override
  `generate_json_message(quill::LogRecord const& record, char const* message_format)`:
  [JSON Logging](https://quillcpp.readthedocs.io/en/latest/json_logging.html). `message_format` is
  the format string and `record.log_message` the formatted message.
- To mask a named argument, call the base function with a copy of the record that has other
  `named_args`, `log_message = message_format` and `unquoted_named_args = 0`. Without the last two,
  `message` shows the original value and a masked number is not valid JSON (v15).
- In such an override, write `record.log_metadata->message_format()` unescaped only when
  `record.log_metadata->has_json_safe_format()` is true; escape any other string, including a
  `message_format` argument that is not that pointer, with `append_json_escaped`.
- `LogfmtFileSink` and `LogfmtConsoleSink` write the same records as logfmt lines, with the
  formatted message in `msg` and then the tags, `tags=net,tls`, and the named arguments and the
  thread's MDC fields as keys:
  `time=2026-12-02T09:30:15.123456789Z level=INFO logger=app caller=main.cpp:25 thread=546036 msg="POST returned 200" method=POST status=200`.
  They ignore the pattern too. `quill::RotatingSink<quill::LogfmtFileSink>`, from
  `quill/sinks/RotatingSink.h`, takes a `RotatingFileSinkConfig` and rotates the file.
- `CompactFileSink` (v15) writes the arguments in binary, 5 to 8 times smaller than text in Quill's
  benchmarks, for large logs that are seldom read and for devices with little CPU time, disk or
  bandwidth, whose files are read on another computer. `grep`, `tail` and log collectors cannot read the
  file: print it with `quill-cat app.qlog` (`--json`, `--follow`, `--level`, `--lines`, `--pattern`,
  `--since` and `--until` with e.g. `"2026-12-28 09:30"` or `10m`, `--raw` for control characters as
  logged and not as `\x1B`), with `-` as the file for a pipe, e.g.
  `ssh host tail -c +1 -F app.qlog | quill-cat -` (`tail` needs `-c`), or read it with
  `quill::CompactLogReader` from `quill/CompactLogReader.h`, whose `next()` returns a
  `quill::LogRecord const*`, or `nullptr` at the end; without a file name, give it the bytes with
  `append()`. `quill-cat --json` has the default JSON fields: for others, pass each record to
  `write_log()` of a `quill::JsonConsoleSink` with a `JsonSinkConfig`. Get `quill-cat` by compiling the one file
  `share/quill/quill_cat.cpp` of an installed Quill (`tools/quill_cat.cpp` in the repository), with
  the CMake option `QUILL_BUILD_TOOLS`, or with
  `bazel run @quill//:quill-cat -- /full/path/app.qlog`. The sink ignores the pattern, `LOG_BINARY`
  and metrics, and throws for a file header, `set_write_buffer_size(0)` or `before_write`. One
  process writes each file, so a child of `fork()` that logs needs a sink for another one. A filter
  on the sink, or a text or JSON sink of the logger without `set_log_level_filter()`, makes the
  backend format every message again.
