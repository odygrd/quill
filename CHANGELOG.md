- [v15.1.0](#v1510)
- [v15.0.0](#v1500)
- [v14.1.0](#v1410)
- [v14.0.0](#v1400)
- [v13.1.0](#v1310)
- [v13.0.0](#v1300)
- [v12.2.2](#v1222)
- [v12.2.1](#v1221)
- [v12.2.0](#v1220)
- [v12.1.0](#v1210)
- [v12.0.0](#v1200)
- [v11.1.0](#v1110)
- [v11.0.2](#v1102)
- [v11.0.1](#v1101)
- [v11.0.0](#v1100)
- [v10.2.0](#v1020)
- [v10.1.0](#v1010)
- [v10.0.1](#v1001)
- [v10.0.0](#v1000)
- [v9.0.3](#v903)
- [v9.0.2](#v902)
- [v9.0.1](#v901)
- [v9.0.0](#v900)
- [v8.2.0](#v820)
- [v8.1.1](#v811)
- [v8.1.0](#v810)
- [v8.0.0](#v800)
- [v7.5.0](#v750)
- [v7.4.0](#v740)
- [v7.3.0](#v730)
- [v7.2.2](#v722)
- [v7.2.1](#v721)
- [v7.2.0](#v720)
- [v7.1.0](#v710)
- [v7.0.0](#v700)
- [v6.1.2](#v612)
- [v6.1.1](#v611)
- [v6.1.0](#v610)
- [v6.0.0](#v600)
- [v5.1.0](#v510)
- [v5.0.0](#v500)
- [v4.5.0](#v450)
- [v4.4.1](#v441)
- [v4.4.0](#v440)
- [v4.3.0](#v430)
- [v4.2.1](#v421)
- [v4.2.0](#v420)
- [v4.1.0](#v410)
- [v4.0.0](#v400)
- [v3.9.0](#v390)
- [v3.8.0](#v380)
- [v3.7.0](#v370)
- [v3.6.0](#v360)
- [v3.5.1](#v351)
- [v3.5.0](#v350)
- [v3.4.1](#v341)
- [v3.4.0](#v340)
- [v3.3.1](#v331)
- [v3.3.0](#v330)
- [v3.2.0](#v320)
- [v3.1.0](#v310)
- [v3.0.2](#v302)
- [v3.0.1](#v301)
- [v3.0.0](#v300)
- [v2.9.2](#v292)
- [v2.9.1](#v291)
- [v2.9.0](#v290)
- [v2.8.0](#v280)
- [v2.7.0](#v270)
- [v2.6.0](#v260)
- [v2.5.1](#v251)
- [v2.5.0](#v250)
- [v2.4.2](#v242)
- [v2.4.1](#v241)
- [v2.4.0](#v240)
- [v2.3.4](#v234)
- [v2.3.3](#v233)
- [v2.3.2](#v232)
- [v2.3.1](#v231)
- [v2.3.0](#v230)
- [v2.2.0](#v220)
- [v2.1.0](#v210)
- [v2.0.2](#v202)
- [v2.0.1](#v201)
- [v2.0.0](#v200)
- [v1.7.3](#v173)
- [v1.7.2](#v172)
- [v1.7.1](#v171)
- [v1.7.0](#v170)
- [v1.6.3](#v163)
- [v1.6.2](#v162)
- [v1.6.1](#v161)
- [v1.6.0](#v160)
- [v1.5.2](#v152)
- [v1.5.1](#v151)
- [v1.5.0](#v150)
- [v1.4.1](#v141)
- [v1.4.0](#v140)
- [v1.3.3](#v133)
- [v1.3.2](#v132)
- [v1.3.1](#v131)
- [v1.3.0](#v130)
- [v1.2.3](#v123)
- [v1.2.2](#v122)
- [v1.2.1](#v121)
- [v1.2.0](#v120)
- [v1.1.0](#v110)
- [v1.0.0](#v100)

## v15.1.0

### New Features

- C code can now log too: with `quill/c/c_api.h`, `QUILL_LOG_INFO(logger, "Request {} took {:.2f} ms", 42, 12.5)` writes
  through the same loggers and sinks as C++. One C++ file of the program includes `quill/c/c_api_impl.h`; as a shared
  library, it also lets other languages log.
- Python programs can now log through the C API. The new example,
  [Logging from Python](https://quillcpp.readthedocs.io/en/latest/python.html), writes more than three times as many
  messages per second as `structlog`, `logging` and `loguru`.

### Bug Fixes

- With a damaged compact log, `quill-cat --json` and `CompactLogReader` could give the `occurred` field of a rate-limited
  statement, e.g. of `LOG_INFO_LIMIT`, with the digits of another value in front of it.

## v15.0.0

Quill now fits more kinds of applications: it can log without a backend thread, in forked processes, to a Qt widget, to
the Output window of Visual Studio and to the Windows Event Log. JSON and logfmt records now have every argument value,
the MDC fields and the tags, and logging tools read the JSON as it is.

Most applications only need to be recompiled. Breaking Changes lists the code that must change, and API and Behaviour
Changes what still compiles but works differently.

### Breaking Changes

- `Backend::start()` with `SignalHandlerOptions` and, on Windows, `init_signal_handler()` no longer take the
  `FrontendOptions` type as a template argument: remove `<quill::FrontendOptions>` from these calls.
- `quill/Backend.h` no longer includes `quill/Logger.h` or `quill/core/FrontendOptions.h`: code that uses
  `quill::Logger` or `quill::FrontendOptions` must include `quill/Logger.h` or `quill/Frontend.h`.
- `SignalHandlerOptions::logger_name` is now `BackendOptions::signal_handler_logger_name`, and
  `SignalHandlerOptions::excluded_logger_substrings` is `BackendOptions::signal_handler_excluded_logger_substrings`. The
  list is now empty by default, as the loggers of `CsvWriter`, `BinaryWriter` and `PcapWriter` are always skipped.
- `PatternFormatterOptions` no longer has a constructor: write `PatternFormatterOptions{"%(message)"}`, with braces.
  Parentheses compile only in C++20, with a recent compiler. C++20 code can now set any member by name, e.g.
  `PatternFormatterOptions{.format_pattern = "%(message)", .timestamp_timezone = quill::Timezone::GmtTime}`.
- `BinaryWriter` and `PcapWriter` take the `FrontendOptions` type as a template argument, as `CsvWriter` does. Write
  `quill::BinaryWriter<quill::FrontendOptions>` instead of `quill::BinaryWriter`, and
  `BinaryWriter<CustomFrontendOptions>` instead of `BinaryWriterImpl<CustomFrontendOptions>`.
- A log statement with more `{}` fields than arguments, e.g. `LOG_INFO(logger, "{} {}", a)`, no longer compiles. It
  printed `[Could not format log statement ...]` instead of its message.
- `MyFileSink::flush_sink()` must not be `final` or `noexcept` any more when the class is used in a
  `RotatingSink<MyFileSink>`, which now overrides it to report a rotation that failed.
- `BackendOptions::mdc_format_pattern` is replaced by `BackendOptions::mdc_format`, whose `prefix`,
  `key_value_separator`, `field_separator` and `suffix` are written as they are: `mdc_format_pattern = " <{} = {} | >"`
  becomes `mdc_format = {" <", " = ", " | ", ">"}`.
- `CsvWriter::append_row()` and `write_header()` now return `bool`, `false` for a row that was dropped or skipped. Only
  code that takes the address of these functions, or returns their result from a `void` function, must change.
- Removed `CsvWriter::write_header(FileEventNotifierHandle)`, for callbacks that write the header of each new file. A
  `CsvWriter` that is given a file name does this itself, and `FileSinkConfig::set_file_header()` does it for other file
  sinks.
- `Logger::publish_dynamic_metric()` takes its labels as `std::initializer_list<MetricLabelView>` instead of a list of
  `std::pair`. Inline labels such as `{{"method", method}}` are unchanged.
- Removed `MacroMetadata::contains_named_args(format)`. Code that builds a `MacroMetadata` for `Logger::log_statement()`
  can call its `has_named_args()` instead.

### API and Behaviour Changes

- `%(time)` now has the date by default, so each line of the default pattern and of `simple_logger()` starts with it,
  `2027-01-12 20:07:18.423476231 [48917] ...`. To write only the time, set `PatternFormatterOptions::timestamp_pattern`
  to `"%H:%M:%S.%Qns"`.
- UTF-8 text in string arguments is now written as it is, not as `\xNN`: the default
  `BackendOptions::check_printable_char` only escapes control characters. To escape all UTF-8 text again, set it to
  `[](char c) { return (c >= ' ' && c <= '~') || (c == '\n') || (c == '\t') || (c == '\r'); }`.
- The default layout of the JSON sinks, such as `JsonFileSink`, is now one that logging tools read as it is.
  `LOG_INFO(logger, "Request {id} done", 42)` gives `"timestamp":"2027-01-12T20:07:18.423476231Z"`, `"level":"INFO"`,
  `"message":"Request 42 done"` and `"id":42`. Before, the time was in nanoseconds since epoch, the level had the key
  `log_level`, numbers and bools had quotes, and `message` was the format string, so that the values of `{}` arguments
  were lost. To keep the old level key, time and quotes, call `set_log_level_key("log_level")`,
  `set_timestamp_format(JsonSinkConfig::TimestampFormat::EpochNanoseconds)` and `set_typed_values(false)` on a
  `JsonSinkConfig`. To keep the format string in `message` when the arguments have names, e.g. to group records by it,
  call `set_message_key("text")` and `set_template_key("message")`. A record without named arguments then has `text` and
  no `message`.
- A class that overrides `generate_json_message()` to change named arguments, e.g. to mask a password, and then calls
  the function of `JsonFileSink` must now also set `log_message = message_format` and `unquoted_named_args = 0` in its
  copy of the `LogRecord`. Otherwise `message` still shows the original value, and a masked number is not valid JSON.
- The JSON and logfmt sinks now also write the fields of `Logger::set_mdc()`, `"mdc":{"request_id":"42"}` or
  `request_id=42`, and the tags of a log statement, e.g. of `LOG_INFO_TAGS`, `"tags":["net","tls"]` or `tags=net,tls`.
  `JsonSinkConfig::set_mdc_key()` and `set_tags_key()` rename the JSON keys, or leave them out when the key is empty.
- A named argument called `level`, `tags` or `mdc`, e.g. of `LOG_INFO(logger, "Saved {tags}", count)`, now has the key
  `level_1`, `tags_1` or `mdc_1` in the JSON sinks, and `tags_1` in the logfmt sinks, because the sinks write these keys
  themselves. To keep the old JSON key, give the sink's field another one, e.g. `JsonSinkConfig::set_tags_key("labels")`.
- In a log statement with both `{}` and `{name}`, the value of a `{}` now has its position as the key, `"_0":42`, in
  the JSON and logfmt sinks and in `%(named_args)`. Before, its JSON key was empty, which some log systems reject.
- A multi-line message with named arguments, e.g. `{text}` instead of `{}`, now also starts each line with the metadata,
  unless the pattern has `%(named_args)`. Set `PatternFormatterOptions::add_metadata_to_multi_line_logs` to `false` to
  write the metadata on the first line only.
- Setting a logger to `LogLevel::None` now also stops its CSV rows and binary records. Code that sets the level of every
  logger of `Frontend::get_all_loggers()` can call the new `Frontend::set_log_level()` instead, which skips the loggers
  of `CsvWriter`, `BinaryWriter` and `PcapWriter`, as `Frontend::get_valid_logger()` now does.
- The loggers of `BinaryWriter` and `PcapWriter` now start at `LogLevel::Info`, not `LogLevel::None`: code that logs
  text to every logger of `Frontend::get_all_loggers()` now also writes it into their files. Skip the loggers whose
  names start with `__binary__`, and those of `CsvWriter`, which start with `__csv__`.
- With `SignalHandlerOptions`, the backend now writes the crash message itself, after the records logged before the
  crash. This also works when the crashing thread never logged or the program is already exiting.
  ([#1042](https://github.com/odygrd/quill/issues/1042))
- On Windows, `SignalHandlerOptions` now also flushes the records and writes the crash message when the program calls
  `abort()` or an exception leaves a thread, unless `catchable_signals` lacks `SIGABRT`. The program then ends as
  without Quill: its own `SIGABRT` handler runs and Windows reports the crash.
- On POSIX, `SignalHandlerOptions` now also runs the crash handler that was installed before `Backend::start()`, as on
  Windows. AddressSanitizer and crash reporters did not report a crash such as a null pointer access before.
- On POSIX, the backend thread now blocks the signals of `BackendOptions::blocked_signals`, by default all except crash
  signals, `SIGPIPE`, `SIGXFSZ` and `SIGPROF`, so that an application's own `SIGTERM` handler runs on a thread that can
  wait for the backend. With `SignalHandlerOptions`, a sink writing to a closed pipe or past the file size limit now
  ends the program, unless the application ignores `SIGPIPE` and `SIGXFSZ`.
- A `Filter` that throws, e.g. while parsing the message, no longer ends the program: the exception is reported through
  `BackendOptions::error_notifier` and that sink skips the record. `Filter::filter()` is no longer `noexcept`, so remove
  `noexcept` from an override that can throw.
- A `RotatingFileSink` or other rotating sink with rotation configured now throws `QuillError` when its file name is a
  symbolic link, which a rotation renamed instead of the file.
- A `StreamSink` that is given an open `FILE*` now always writes to it, and its first argument is only a label:
  `"stdout"` no longer replaces the file, and no directory is created for a label such as `"group/child"`.

### New Features

- `CompactFileSink` and `RotatingCompactFileSink` write the arguments of each log statement in binary, for large logs and
  for devices that upload their logs: in our throughput benchmarks the file is 5 to 8 times smaller than text and
  written 1.6 to 2 times faster. The new program `quill-cat` prints, filters and follows it, as text with any pattern
  or as JSON, and `CompactLogReader` reads it from C++, both without your application or its types.
- Set `BackendOptions::synchronous` to log without a backend thread, e.g. in a small tool, a test or a debugger: each
  log call writes its record and flushes the sinks before it returns, unless `FrontendOptions::enable_immediate_flush`
  is `false`. Custom sinks get these flushes with the new `SinkFlushReason::AfterRecord`.
- `simple_logger()` and `simple_logger_with_signal_handler()` take `BackendOptions` as an optional last argument, e.g.
  with `synchronous` set. The first call, which starts the backend, uses them.
- A process that is forked while the backend runs, e.g. by a pre-forking server, `daemon()` or a GoogleTest death test,
  can now log: it has the loggers and sinks of its parent and only calls `Backend::start()` again. Before, it hung in
  `Logger::flush_log()` and at `exit()`. `fork()` now waits until the backend has written the queued records, for 5
  seconds at most, so that the child does not write them again.
- Log a C++23 `std::stacktrace` or `std::expected`, a C++20 `std::span`, or a `std::thread::id` by including
  `quill/std/Stacktrace.h`, `Expected.h`, `Span.h` or `ThreadId.h`. A C array or `std::array` of atomics, e.g. of
  counters, can be logged with `quill/std/Array.h` and `quill/std/Atomic.h`.
- `Logger::scoped_mdc()` sets MDC fields, e.g. a request id, until the end of a scope, also after an early return or an
  exception. Custom sinks can read the MDC fields of a record from `LogRecord::mdc_fields`.
- `QtSink` shows the log in a `QPlainTextEdit` or a `QTextEdit` of a Qt application, each log level in its colour, or
  hands the lines to a function of your own on the thread of another object.
- On Windows, `WindowsDebuggerSink` writes to the Output window of Visual Studio or to another debugger, and
  `WindowsEventLogSink` writes to the Event Log.
- `Sink::set_flush_level(LogLevel::Error)` flushes a sink as soon as the backend has written an error, so that it is in
  the log file if the program is killed later. The thread that logs does not wait.
- `Frontend::set_log_level()` sets the log level of every logger, and of the loggers created later. `QUILL_LOG_LEVEL`
  can also set the level of single loggers, e.g. `QUILL_LOG_LEVEL=info,net=debug` for the logger named `net`, and
  accepts spdlog's `trace`, for `TraceL3`, and `off`, as does `log_level_from_string()`.
- `QUILL_FMT_EXTERNAL` makes Quill use your application's {fmt} 12 with any build system, so a type that already has an
  `fmt::formatter` needs only a `quill::Codec`. The bundled {fmt} stays the default and the recommended one.
- `ConsoleSinkConfig::set_colour_log_level_only(true)` colours only the log level on the console, not the whole line.
- `JsonConsoleSink` and `LogfmtConsoleSink` can write to `stderr`, e.g. in a program whose `stdout` another program
  reads: pass `"stderr"` to `create_or_get_sink()` after the name of the sink.
- Call `Backend::flush_from_signal_handler()` in your own signal handler, or on Windows `flush_from_exception_filter()`
  or `flush_from_console_handler()` in your own exception filter or console handler, to wait until the backend has
  written and flushed the records logged so far.
- Loggers of different `FrontendOptions` can now be used in one application, e.g. `LoggerImpl<CustomFrontendOptions>` on
  latency-critical threads and `quill::Logger` on the others. Each thread must use one of them: logging with the other
  one throws `QuillError`. ([#1067](https://github.com/odygrd/quill/issues/1067))
- On AMD CPUs, set `BackendOptions::evict_queue_from_cpu_cache` when the backend runs on another CPU socket, CCX or die
  than the threads that log: several log calls in a row, or a large record, then take much less time.
- Set `FrontendOptions::check_runtime_log_level` to `false` to remove the logger's log level check from `LOG_INFO` and
  the other named macros, and from binary writes, when `QUILL_COMPILE_ACTIVE_LOG_LEVEL` alone decides which statements
  run.
- Call `disable()` to stop a `CsvWriter`, `BinaryWriter` or `PcapWriter` at runtime, also while other threads write to
  it, or define `QUILL_DISABLE_LOG_BINARY` to compile out `LOG_BINARY` calls, including their arguments.
- `quill::rdtsc()` reads the counter of `ClockSource::tsc()`, e.g. for a `UserClockSource` that returns
  `TimestampType::TscTicks`.
- Logging an enum without `format_as()`, a pointer or another type that Quill cannot print gives a compile error that
  says what to add, or what to log instead.
- `LOG_INFO(logger, text)` with a `std::string` gives a compile error that says to write `LOG_INFO(logger, "{}", text)`,
  or to use `QUILL_LOG_RUNTIME_METADATA` when the format string is known only at run time.
- Quill compiles to WebAssembly with Emscripten, with the backend thread when built with `-pthread`, or without threads
  when `BackendOptions::synchronous` is set.
- Quill compiles with GCC's and Clang's `-fno-exceptions` without defining `QUILL_NO_EXCEPTIONS`.
- clang-tidy's `misc-include-cleaner` and include-what-you-use accept code that includes only Quill's public headers,
  e.g. `quill/Backend.h` for `quill::BackendOptions`. ([#1063](https://github.com/odygrd/quill/issues/1063))
- `LOG_INFO` and the other macros no longer trigger `cppcoreguidelines-pro-bounds-array-to-pointer-decay` of clang-tidy
  17 and older.

### Performance

- Improved backend throughput for log statements without arguments, such as `LOG_INFO(logger, "Connected")`, and
  slightly for the default pattern, for custom patterns with the same fields and for JSON sinks with named arguments.
- With MSVC, reduced the time that `LOG_INFO` and the other macros take on the calling thread when they log a
  `std::string`, a `std::string_view` or a container of strings, most of all in programs with many log statements.
- On ARM64 with GCC and C++20, reduced the time that `quill::info()` and the other functions of `quill/LogFunctions.h`
  take on the calling thread, in programs with many log statements.
- With GCC 14 at `-O2`, as in CMake's `RelWithDebInfo` build type, reduced the latency of log statements with the
  unbounded queue types of `FrontendOptions::queue_type`, which include the default.
- On Intel processors, reduced the latency of several log statements in a row with the bounded queue types.
- On ARM64, improved backend throughput for logfmt sinks, and slightly for JSON sinks.

### Bug Fixes

- A static or global object that logs in its destructor could crash the program at exit. When the backend started before
  the object was constructed, its messages are now written.
- `BackendOptions::error_notifier` now reports every dropped event and blocking occurrence, at most once per second,
  also while the backend is continuously busy.
- `Logger::flush_log()`, `Frontend::remove_logger_blocking()` or a log record could wait indefinitely while other
  threads kept updating their MDC, with a backlog of records or a low `BackendOptions::transit_events_soft_limit`.
- Records of different threads could be written out of order after a large `Logger::set_mdc()`, after some calls of
  `Frontend::shrink_thread_local_queue()`, or with `BackendOptions::log_timestamp_ordering_grace_period` when the newer
  record reached its deadline first.
- With the default TSC clock, log lines could be dated 1970-01-01, or drift from the system clock by seconds per hour, on
  a machine where the system clock is slow to read, such as an emulated or overloaded virtual machine.
- When the system clock is set back by a second or more, `BackendOptions::error_notifier` no longer suggests a
  `log_timestamp_ordering_grace_period` of that length.
- A program could crash at exit and lose its last records when the `UserClockSource` of a logger, e.g. a local variable
  of `main()`, was destroyed before the backend had written them.
- With a long `BackendOptions::sleep_duration`, a record logged soon after another one stayed in the write buffer of
  its file until the next `Backend::notify()`, although `notify()` was called for it too.
- `Backend::start()` threw "Duplicate backend worker thread detected" in the second of two applications that run as
  process 1 of their containers and share `/tmp`, e.g. in a Kubernetes pod.
- An application that is process 1 of a container did not end on `SIGHUP` or `SIGQUIT` when
  `SignalHandlerOptions::catchable_signals` had the signal.
- `BackendOptions::check_printable_char` now also applies to the values of `Logger::set_mdc()`, e.g. to a terminal
  escape sequence in a user name.
- A line break in a value of `Logger::set_mdc()`, e.g. in a request path, is now written as `\n` or `\r` in text logs.
  The rest of the value started a line of its own, which could look like another record.
- `simple_logger()` and `simple_logger_with_signal_handler()` now print the calling thread's MDC fields after the
  message.
- `ConsoleSink` did not colour its output by default in terminals such as foot or contour, which set `COLORTERM`.
- A UTF-8 placeholder that begins with a non-ASCII character, e.g. `{étage}` or a variable named `étage` in `LOGJ_INFO`,
  could cause a formatting error and lose the JSON field. Without exceptions the error ended the program.
- A message that ends with CRLF no longer overwrites the beginning of its line on a console when the pattern has
  trailing metadata such as `%(mdc)`.
- Calling `Logger::init_backtrace()` again right after an error could suppress the backtrace of that error, or print one
  intended for manual release.
- With a small bounded queue, `Frontend::remove_logger_blocking()` and a writer's `close()` could throw for a long
  logger name or file name even after flushing successfully.
- In append mode, a `RotatingFileSink` never rotated by time in an application that is not running at the rotation time,
  e.g. with `set_rotation_time_daily()` on a device switched off every night, or with
  `set_rotation_frequency_and_interval('H', 1)` in a short job that runs several times an hour. The missed rotation is
  now done before the first record of the next run.
- A `RotatingFileSink` that cannot rename its file, e.g. because the application may not write to the directory, now
  reports it through `BackendOptions::error_notifier`. The file grew past its limit without an error.
- On POSIX, a `RotatingFileSink` keeps its file open when the application may write neither to the file nor to its
  directory any more, e.g. because it has given up its root rights, or has no free file descriptor. It closed the file
  to rotate it, and lost the records that followed.
- Creating a `RotatingFileSink` with `set_rotation_frequency_and_interval()` in local time could throw "mktime failed."
  shortly before a country moved its standard time forward, e.g. Greenland in March 2023.
- On Windows, a log viewer or another process that holds the log file or a backup open no longer makes a
  `RotatingFileSink` block the backend for 250 ms at each rotation attempt, overwrite a backup despite
  `set_overwrite_rolled_files(false)`, or keep an expired backup past the `max_backup_files` limit for good.
- On Windows, a program with `SignalHandlerOptions` could hang after a crash or Ctrl+C when the backend could not write
  the records, e.g. after a crash inside `printf()` with a `ConsoleSink`. It now ends after
  `SignalHandlerOptions::timeout_seconds`, as on the other platforms.
- On Windows, a program with `SignalHandlerOptions` lost the queued records when its console window was closed.
- On Windows, a Debug build that defines `_CRTDBG_MAP_ALLOC`, e.g. to find memory leaks, could not include
  `quill/Backend.h`.
- On Windows, a `FileSink` whose file name got a time with a `:`, e.g. with the pattern `_%H:%M` for
  `FileSinkConfig::set_filename_append_option()`, left an empty log file. Creating it now throws `QuillError`.
- When a Windows program runs under Wine, creating a `FileSink` or another file sink no longer throws "Cannot query file
  sink directory case sensitivity".
- On NetBSD, creating a `RotatingFileSink` could throw "Cannot list the directory of the rotating sink" when another
  process changed the log directory at the same time.
- A `StreamSink` with a line-buffered stream now reports a write that fails, e.g. at a disk quota, through
  `BackendOptions::error_notifier` instead of losing the record silently.
- `AndroidSink` cut every message at 1 KiB, e.g. a stack trace or a JSON document. It now writes up to about 4 KB, the
  limit of the Android log.
- `PrometheusSink::register_gauge_family()` and the other `register_*_family()` functions now apply their settings to a
  family's new runtime labels also when a metric of that name was registered by pointer first.
- On Windows, `quill::init_signal_handler()` did not flush the logs after a `Backend::start()` without
  `SignalHandlerOptions`, and a backend thread that aborted while writing the last records hung the exit. The crash
  message of an uncaught C++ exception now says so, instead of `Unrecognized Exception`.
- With MinGW, `%(thread_name)` printed `ThreadNameDisabled` and `BackendOptions::thread_name` did not name the backend
  thread. Thread names now work as with MSVC.
- A log macro inside a GoogleTest death test, e.g. `EXPECT_DEATH({ LOG_INFO(logger, "Closing"); std::abort(); }, "")`,
  or in the argument of another macro that passes it on, failed to compile.
- With MSVC in C++17 mode, several log statements in a lambda such as `std::thread worker([&] { ... })` could fail to
  compile with "undeclared identifier" for a captured variable.
- Logging a map with a const key type, such as `std::map<std::string const, int>`, or a copy-only object with a deleted
  move constructor through `MemberwiseCodec` or `DeferredFormatCodec`, failed to compile. `DeferredFormatCodec` no
  longer calls the overloaded `operator&` of a trivially copyable type, such as a handle wrapper.
- Quill's headers failed to compile after the C `<complex.h>` or cpprestsdk, which define macros `I` and `U`, and
  `LOG_DYNAMIC` and `LOG_BINARY` when X11 headers, which define `None`, were included after Quill.
- Quill's headers no longer give warnings with GCC's `-Wnull-dereference`, `-fsanitize=thread` or
  `-std=c++17 -pedantic`, with `-Wsign-conversion`, `-Wshadow` or `-Wredundant-decls` on MinGW, or with MSVC's `/W4` in
  a program that has a global variable named `logger`.
- In programs that import the C++20 module, `Logger::flush_log()` could return before the records were written, e.g.
  with Clang 17 and optimisations, and `QUILL_LOGGABLE_DEFERRED_FORMAT` and `QUILL_LOGGABLE_DIRECT_FORMAT` failed to
  compile. With MSVC, `quill::init_signal_handler()` failed with error C1605, `JsonFileSink`, the rotating file sinks
  and `CsvWriter` did not compile, and the `quill_module` target did not link with `BUILD_SHARED_LIBS=ON`.
- On Windows, a project that takes Quill's compiler flags from pkg-config could not find the headers when Quill was
  installed under a path with spaces, such as `C:/Program Files/quill`.

## v14.1.0

### API and Behaviour Changes

- `FileSink` and the sinks built on it, such as `RotatingFileSink`, now default to a 256 KiB write
  buffer on every platform, up from 64 KiB outside Windows, which increases backend throughput. Each
  open file sink allocates it; `FileSinkConfig::set_write_buffer_size()` sets another size, or 0 for
  none.
- `BackendOptions::transit_events_hard_limit` now defaults to 16,384 records per logging thread, down
  from 65,536, which increases backend throughput, but while the backend falls behind the logging
  thread's queue grows sooner, or a bounded queue blocks or drops sooner. A
  `transit_events_soft_limit` or `transit_event_buffer_initial_capacity` above 16,384 now makes
  `Backend::start()` and `ManualBackendWorker::init()` fail unless the hard limit is raised too, e.g.
  to 65,536, the previous default.
- `quill::utility::StringRef` can no longer be constructed from a temporary `std::string`, e.g.
  `StringRef{std::to_string(id)}`, which compiled and left the backend reading a destroyed string.

### New Features

- `LOG_*_LIMIT_AT`, `LOGV_*_LIMIT_AT` and `LOGJ_*_LIMIT_AT` can throttle on simulated or replay time.
  Pass the interval and the current reading as integer counts in the same units.
- `QUILL_LOGGABLE_DEFERRED_FORMAT` and `QUILL_LOGGABLE_DIRECT_FORMAT` (`quill/HelperMacros.h`) accept a
  type whose name has commas, such as `QUILL_LOGGABLE_DIRECT_FORMAT(ns::Pair<int, int>)`, without an
  alias.
- Added `LogfmtFileSink` and `LogfmtConsoleSink`, which write each record as one logfmt line of
  space-separated `key=value` pairs, with the formatted message and each named argument as a key, e.g.
  `msg="Request 7 done" request_id=7`.
- Added `JsonSinkConfig`, which renames or leaves out the keys of `JsonFileSink`, `JsonConsoleSink` and
  `RotatingJsonFileSink` records, e.g. `ts` and `severity`, names their log levels and can write RFC 3339
  timestamps, so the records match what a log pipeline expects without a custom sink.
- `SystemdSink` sends the records to journald itself, in the journal's native protocol, so existing users
  can drop the `libsystemd` headers and link dependency. Code that used the declarations of
  `<systemd/sd-journal.h>` through `SystemdSink.h` includes that header itself.
- `QUILL_BENCHMARK_DIVISOR_HOT_PATH` and `QUILL_BENCHMARK_DIVISOR_BACKEND_THROUGHPUT` divide the
  iterations of the hot path latency and the backend throughput benchmarks, e.g. a divisor of 10
  runs each benchmark with a tenth of its iterations. The default of 1 keeps the full workload.

### Performance

- Increased backend throughput when formatting log statements with the default pattern and with
  custom patterns, including their timestamps and padded or truncated attributes such as
  `%(logger:<12)`.
- Increased backend throughput when logging string and character arguments, especially with format
  strings of printable ASCII that have only `{}` fields and a `BackendOptions::check_printable_char`
  that accepts printable ASCII, such as the default one.
- Increased backend throughput when records of several logging threads are waiting to be written.
- Increased backend throughput for the macro-free functions such as `quill::info()` with a literal
  format string in C++20, especially when several threads log.
- Increased backend throughput when logging named arguments, with `{name}` fields in format strings,
  the `LOGJ_*` macros or the macro-free functions, and with the `%(named_args)` pattern attribute.
- Increased the throughput of `JsonFileSink` and `JsonConsoleSink` on x86-64. The format string of a
  logging macro such as `LOG_INFO` is no longer escaped for each record when it is printable ASCII
  without double quotes or backslashes.
- Increased backend throughput for `CsvWriter` and for sinks using `%(message)` alone with the default
  new line suffix.
- With clang-cl, the log macros and the backend now give the compiler their branch hints, as with
  clang and GCC on other platforms.
- Reduced the latency of log statements with the unbounded queue types of `FrontendOptions::queue_type`,
  which include the default, most of all on a thread that has not logged for a while.
- Reduced the latency of log statements with a string literal or `char` array argument of up to 32
  bytes, such as `LOG_INFO(logger, "{}", "connection accepted")`, which is now copied whole without
  measuring its string. Such a `char[N]` argument now takes `N + 1` bytes in the queue, also when its
  string is shorter.
- The macro-free logging functions, such as `quill::info()`, generate less code at each call site.
- With MSVC on Windows ARM64, the TSC clock reads the ARM generic timer, as GCC and Clang builds do,
  instead of `std::chrono::steady_clock`, which reduces the cost of timestamping each log statement.
  ([#1048](https://github.com/odygrd/quill/issues/1048))

### Bug Fixes

- Maps with const values, such as `std::map<int, int const>`, `std::map<int, std::string const>` or
  the equivalent unordered maps, now compile when passed to a log statement.
- Maps whose key `Codec` decodes to a type that can be moved but not copied now compile when passed
  to a log statement.
- A `Codec` built on the `Codec` of a `std::variant`, `std::tuple`, `std::array` or C array, e.g. by
  deriving from it, now compiles when the `Codec` of an element type is declared after it.
- In C++20, sets and maps of `std::error_code` ordered with `std::greater`, such as
  `std::set<std::error_code, std::greater<>>`, now compile when passed to a log statement.
- The `quill/std/` headers, such as `quill/std/Vector.h`, and the bundled fmt `ranges.h` and `std.h`
  now compile after a function-like `check` macro, such as the ones Unreal Engine and Apple's
  `<AssertMacros.h>` define.
- If decoding a record throws, for example in a custom `Codec` or when an allocation fails, the
  backend reports it through `BackendOptions::error_notifier` and skips that record, instead of
  decoding it again on every poll, which stopped that thread's logging when the failure repeated.
- A `FileSink` whose file was removed or renamed by another process and could not be opened again
  retries during writes, so a busy backend resumes logging once the file can be opened.
- A `RotatingFileSink` recovering from an unlinked file remains attached to the original target
  when its configured symlink is retargeted.
- A `FileSink` or `RotatingFileSink` whose file is removed after its configured symlink was
  retargeted reports through `BackendOptions::error_notifier` that it cannot open the file again.
  Before, its records were lost without an error.
- `FileSinkConfig::set_minimum_fsync_interval()` with a very large interval, such as
  `std::chrono::milliseconds::max()`, no longer syncs on every periodic flush.
- `JsonFileSink` and `JsonConsoleSink` no longer cut the `message` field at an embedded NUL byte
  when `BackendOptions::check_printable_char` lets it through, which also lost the occurrence count
  of a rate-limited statement without named arguments.
- `Backend::stop()` preserves the manual worker's exclusive claim, so another component cannot
  acquire it again while the original caller still owns it, and a later `Backend::start()` still has
  no effect.
- A `MemberwiseCodec` type with a valueless `std::variant` member that cannot be copied no longer
  stops the backend from writing that thread's records. The formatter sees the member with the value
  the type's default constructor gives it.
- When Quill rebuilds a `std::array` or C array with its declared `std::variant` element type, a
  valueless element that cannot be copied now takes its default value if the variant type is
  default-constructible. The backend can then continue writing that thread's records.
- `Logger::set_mdc()`, `erase_mdc()`, `clear_mdc()`, `init_backtrace()` and `flush_backtrace()`
  return when a dropping queue is full and no backend runs, e.g. before `Backend::start()` or after
  `Backend::stop()`, and drop the event. Before, they never returned.
- On Windows, the same calls waiting for room in a full dropping queue, and
  `Frontend::create_or_get_sink()` waiting while another thread creates that sink, sleep between
  checks as `Logger::flush_log()` does. Before, the waiting thread kept a CPU core busy.
- `LOG_DYNAMIC`, `LOG_RUNTIME_METADATA` and `quill::log()` no longer write a statement with
  `LogLevel::None`, which was written at any logger level, also by a logger set to `LogLevel::None`.
- On Windows, with Quill in a DLL whose backend thread was terminated before `Backend::stop()`, a
  sink or error notifier that logs with immediate flush, or into a full blocking queue, during the
  final drain of `Backend::stop()` no longer makes it wait forever.
- A named argument with a brace in its name, such as `"{name, id={id}}"` or the width in
  `"{v:{w{x}}}"`, now logs the format error instead of a record that silently left out arguments.
- A rate-limited statement, e.g. `LOG_INFO_LIMIT`, with fewer arguments than named arguments no
  longer writes its occurrence count as the value of a named argument in `%(named_args)` and JSON
  sinks, and writes it in `occurred`, also when one of its values cannot be formatted.
- `LOG_INFO_LIMIT_EVERY_N` and the other rate-limited macros compile in a program that imports the
  `quill` C++20 module without declaring `uint64_t` itself.
- With `SignalHandlerOptions::timeout_seconds` set to 0, the signal handler no longer cancels an
  `alarm()` of the application. A signal in `SignalHandlerOptions::catchable_signals` whose default
  action is to ignore it, such as `SIGWINCH`, no longer ends the process `timeout_seconds` later,
  and the handler handles the next signal, including one another thread received while the
  handler was running.
- The signal handler can log after a stack overflow when the affected thread has an alternate stack
  set with `sigaltstack()`.
- With `QUILL_NO_EXCEPTIONS`, `Backend::start()` no longer aborts on Windows versions without
  `SetThreadDescription`, before Windows 10 1607 and Windows Server 2016, where the backend thread is
  now left unnamed.
- With MinGW builds that use `msvcrt.dll` rather than the Universal C runtime, such as MSYS2's
  `mingw64`, a timestamp pattern with a C99 directive it lacks, such as `%e` or `%F`, is reported as
  a `QuillError` instead of ending the process.
- On 32-bit ARM and PowerPC, where the TSC clock reads the steady clock, the first
  `StopWatchTsc`, and the backend at the first record with the TSC clock, no longer wait 10 ms to
  calibrate it.
- With `QUILL_USE_SEQUENTIAL_THREAD_ID` and `-fvisibility=hidden`, an executable that contains
  `QUILL_DEFINE_SEQUENTIAL_THREAD_ID` links with a shared library that logs, where it failed with
  "hidden symbol `g_cached_thread_id` ... is referenced by DSO".
- A `StreamSink`, such as a `ConsoleSink` writing to a pipe, reports a flush interrupted by a signal
  through `BackendOptions::error_notifier`. Before, the records that the stream discarded were lost
  without an error.
- On Windows, what `FileEventNotifier::before_close` writes to a `FileSink` in append mode follows
  the existing file when the sink has no `after_open` callback. Before, when no record was written
  to the file, it overwrote the start of the file.
- On Windows, a `FileSink` writing to a named pipe, e.g. `\\.\pipe\app_logs`, keeps writing after
  its first flush. Before, it closed the pipe there and dropped every later record.
- `Frontend::get_sink()` and `Frontend::create_or_get_sink()` keep finding a live `FileSink` of a file
  when a second sink opens the same file through a date suffix, e.g. `app.log` with
  `FilenameAppendOption::StartDate` while a sink of `app_20261202.log` exists. Before, once either
  sink was destroyed, `create_or_get_sink()` could open the file again while the other still wrote to it.
- `Frontend::get_sink()` finds only a file sink by another spelling of its name, e.g. `./app.log`.
  Before, it could return a sink of another kind, such as a `NullSink`, named with the absolute path
  of `app.log`.
- `PrometheusSink::register_counter_family()` and the other `register_*_family()` functions take the
  samples of labels whose metric was removed with `unregister_metric()`. Before, those samples were
  dropped until a metric with the same labels was registered again.
- The `quill.pc` file that the Meson build installs adds the include directory that
  `#include "quill/Logger.h"` needs and links with `-pthread`. Before, it added `include/quill`
  instead, and `-pthread` only with `pkg-config --static`.
- The C++20 module of `QUILL_BUILD_MODULE` includes the system headers that Quill uses, such as
  `<unistd.h>` and the thread headers of macOS and the BSDs, before `export module quill;`, so that
  their declarations are not attached to the module.
- On 32-bit targets without 64-bit atomic instructions, such as ARMv5, the `quill::quill` CMake
  target and the installed `quill.pc` link `libatomic`, which every program that logs needs there.
  Bazel builds for Android no longer link `-lpthread`, which Android does not have.
- A project that adds Quill with `add_subdirectory()` or `FetchContent` keeps an empty
  `CMAKE_BUILD_TYPE`, and gets no CPack configuration from Quill in its build directory. Before,
  Quill set the build type of every target of the project to `Release`.
- The CMake package that Quill installs finds its headers in the directory that `QUILL_INC_DIR` sets.
  A target that links `quill::quill` or `quill::fmtquill` is compiled with C++17 or later.
- Configuring with CMake 3.12 or 3.13 and `QUILL_BUILD_EXAMPLES=ON` no longer fails with
  `install TARGETS given no RUNTIME DESTINATION`.
- A `RotatingFileSink` or `RotatingJsonFileSink` named `stdout` or `stderr` whose file fails to open
  when it is created no longer closes the standard output or error stream of the process.
- A `BackendOptions::error_notifier` that logs through `simple_logger()` or
  `simple_logger_with_signal_handler()` while the backend starts, e.g. after it fails to set
  `cpu_affinity`, no longer deadlocks `Backend::start()`.
- On POSIX, creating a `FileSink` through a symlink whose target does not exist yet, while another thread
  creates the sink of that target, returns the same sink. Before, the second sink to open the file
  with open mode `'w'` truncated the records the first one had written.
- A `FileSink` whose file is renamed and replaced by a new file at its path, e.g. by logrotate
  without `copytruncate`, writes the next records to the new file. Before, it kept writing to the
  renamed file, and only a removed file was replaced.
- Records of a `UserClockSource` returning `TimestampType::EpochNanoseconds` that runs ahead of system
  time are written while a record of another clock waits for `log_timestamp_ordering_grace_period` and
  the backend writes a backlog. Before, they waited until that record was written.
- The value of a named argument with a format spec, e.g. `{price:}` or `{ratio:.{digits}f}`, in
  `%(named_args)`, `JsonFileSink` and `LogfmtFileSink` records matches the message when its
  `fmtquill::formatter` reads an earlier argument of the statement, such as a precision. Before, the
  formatter saw only the arguments from its own onwards.
- `ManualBackendWorker::poll(std::chrono::microseconds::max())` drains the queues. Before, the timeout
  overflowed when it was compared with the steady clock, and the call returned after one poll.
- A `std::map`, `std::set`, `std::unordered_map` or `std::unordered_set` with `std::variant` keys, e.g.
  `std::map<std::variant<int, std::string>, int>`, now compiles when passed to a log statement with
  `quill/std/Variant.h` and the header of the container.
- On Windows, a signal raised on a thread that is already running the handler of
  `init_signal_handler()`, e.g. by `abort()` while the handler logs, no longer hangs the process: the
  handler restores the default action of the signal and returns, as it does on Linux and macOS.
- After the built-in signal handler returned from a signal whose default action is to ignore it, such
  as `SIGWINCH`, a later `SIGALRM` ended the process with an exit status instead of being reported as
  terminated by `SIGALRM`, when `SignalHandlerOptions::timeout_seconds` is not 0.
- The C++20 module of `QUILL_BUILD_MODULE` with `QUILL_IMPORT_STD` no longer includes `<ctime>` in the
  module purview on Linux and macOS.
- Building the `quill::quill_module` CMake target with MSVC in C++20 no longer prints
  `warning STL4038` for `<expected>`, which only C++23 provides.
- `Backend::start()` with `SignalHandlerOptions` blocks the signals of the calling thread with
  `pthread_sigmask()` while it starts the backend thread. Before, it used `sigprocmask()`, whose effect
  in a process with several threads POSIX leaves unspecified.
- `quill/sinks/LogfmtSink.h` compiles with GCC's `-Wcast-align=strict -Werror` on x86-64.
- With GCC 8.5, the compiler of RHEL 8, logging an empty type with `DeferredFormatCodec` no longer
  triggers `-Wmaybe-uninitialized`, which failed builds with `-Werror`.
- On 32-bit RISC-V, loggers using `ClockSourceType::Tsc`, the default, read the full 64-bit time counter.
  Before, they read its low 32 bits only, which wrap within minutes and made the backend write wrong
  timestamps.
- On Windows, both overloads of `Frontend::get_sink()` find a file sink by the name it was
  created with when the file id of the requested path cannot be queried, e.g. after the directory of an
  extended-length path was renamed. Before, the lookup reported that the sink does not exist, or failed
  with the error of the query.
- On Windows, `Frontend::create_or_get_sink<FileSink>()` accepts a device path such as `\\.\NUL`.
  Before, it threw `Cannot inspect file sink directory`.
- `JsonFileSink`, `JsonConsoleSink` and `RotatingJsonFileSink` records stay valid JSON when a key, value or
  format string has bytes that are not valid UTF-8, e.g. Latin-1 text: each such byte is replaced
  with U+FFFD. Valid UTF-8 is written as before.
- With `QUILL_NO_EXCEPTIONS` and clang-cl, the `quill::quill_module` CMake target and Quill's tests and
  examples are built with `/GR- /EHs-c-`, which clang-cl takes, instead of `-fno-exceptions -fno-rtti`,
  which it ignores. With Clang's GNU command line on Windows, Quill's tests and examples are no longer
  given the MSVC options `/bigobj /WX /W4`, which it read as file names.
- Configuring Quill with CMake no longer needs a C compiler. Before, its first `project()` call enabled C
  as well as C++, which failed on a system or toolchain without one.
- The `quill.pc` file that the CMake build installs gives the include directory that `QUILL_INC_DIR`
  sets, and stays correct with `cmake --install --prefix` even when `QUILL_PKGCONFIG_DIR` names
  an absolute Windows path with backslashes.
  Before, it gave the default include directory of the prefix set when configuring.
- The `quill_dep` dependency and the `quill.pc` file of the Meson build link `libatomic` on targets whose
  programs need it for `std::atomic<uint64_t>`, e.g. ARMv5, as the CMake build does. Bazel builds for such a
  target set `--@quill//:link_libatomic`.
- A `char` array of unknown bound, such as a flexible array member like `inotify_event::name` or an
  `extern char const version[];` from a C header, is logged as a C string. Before, it was logged as an
  empty string, e.g. by `LOG_DYNAMIC`, or the statement failed to compile, e.g. with `LOG_INFO`.
- With 32-bit MinGW, including Quill's headers no longer fails to compile because `<intrin.h>` conflicts
  with `<x86intrin.h>`. ([#1047](https://github.com/odygrd/quill/issues/1047))
- Quill compiles on Cygwin, where it failed because `<sys/syscall.h>` is missing. `%(thread_id)` shows
  the Windows thread id of each thread there, as on Windows. ([#1049](https://github.com/odygrd/quill/issues/1049))
- Quill's headers compile in CUDA sources (`.cu` files) with nvcc from CUDA 12.0, the version that Ubuntu 24.04's
  `nvidia-cuda-toolkit` installs, without warnings. Before, `quill/Backend.h` failed to compile in C++17 and crashed
  nvcc 12.0, `quill/LogFunctions.h` crashed nvcc in C++20, nvcc 12.0 and 12.1 rejected the bundled fmt in C++20, and
  each `.cu` file got nvcc warnings.

## v14.0.0

### Breaking Changes

- With C++20, the `const char[N]` format string of a macro-free call such as `quill::info()` must be
  a string literal or a `constexpr` array with static storage, so a local array no longer compiles:

  ```cpp
  char const fmt[] = "Request {}";
  quill::info(logger, +fmt, id); // was quill::info(logger, fmt, id)
  // or alternatively: quill::info(logger, &fmt[0], id);
  ```
- GCC 8 is the oldest supported GCC. The `<experimental/filesystem>` fallback for GCC 7, which no
  longer compiled, is removed with the `QUILL_HAS_FILESYSTEM` and
  `QUILL_HAS_EXPERIMENTAL_FILESYSTEM` macros.
- `Sink::write_log()`, `Sink::write_metric()`, `Filter::filter()` and the protected
  `StreamSink::estimate_write_size()` take a single `LogRecord` or `MetricRecord`, and a custom JSON
  sink overrides `generate_json_message(LogRecord const& record, char const* message_format)`. The
  members of `LogRecord` have the names of the previous parameters, e.g. `record.log_message`. Sinks
  implement one `flush_sink(SinkFlushReason)`, and record fields added later will not break custom
  sinks and filters again.
- Logger creation takes its clock as `ClockSource::tsc()`, `ClockSource::system()` or
  `ClockSource::custom(clock)`, in place of the `ClockSourceType` and `UserClockSource*` arguments.
- `loglevel_from_string()` is renamed to `log_level_from_string()`.
- `UserClockSource::now()` is `noexcept`. Add `noexcept` to existing overrides and keep them free of
  Quill logging calls, since they run while a record occupies the calling thread's queue.
- Custom frontend options must derive from `quill::FrontendOptions`; a standalone struct no longer
  compiles. Options added in later versions are then inherited.
- `QUILL_ENABLE_IMMEDIATE_FLUSH` is no longer read: to compile out the immediate-flush check, set
  `enable_immediate_flush = false` in custom frontend options instead of defining
  `QUILL_ENABLE_IMMEDIATE_FLUSH=0`. `Logger::log_statement()` and `log_statement_runtime_metadata()`
  no longer take the flag as a template argument, and CSV and signal-handler messages follow the
  logger's flush policy.
- `FileSinkConfig::set_open_mode()` throws `QuillError` for modes other than `"a"` and `"w"` (or
  `"ab"` and `"wb"`), which previously failed to open on POSIX or, for `"r+"` on Windows, overwrote
  the file from its start.
- Custom codecs use `quill::SizeCacheVector` instead of `quill::detail::SizeCacheVector`, whose
  `assign()` is removed; no Quill codec used it.
- The protected `FileSink` helpers `format_datetime_string()` and `append_datetime_to_filename()`
  are free functions in `quill::detail`, and `extract_stem_and_extension()` is removed: use
  `path.parent_path() / path.stem()` and `path.extension()`. The protected
  `JsonSink::_append_json_escaped()` is renamed to `append_json_escaped()`.
- The protected `FileSink::open_file()`, `close_file()` and `fsync_file()` return `bool`, which is
  `false` when the call failed in a `QUILL_NO_EXCEPTIONS` build. A class derived from `FileSink`
  that hides them must return `bool` too, to be the base of a `RotatingSink`.
- Custom sinks that derive from `RotatingSink` and use its protected list of rotated files,
  `_created_files`, now get a `std::vector` instead of a `std::deque`.
- Removed `ConsoleSinkConfig::Colours::set_colours_enabled()` and `colours_enabled()`, which had no
  effect, and `PrometheusSink::Options`, which no constructor accepted. Use
  `ConsoleSinkConfig::set_colour_mode()` to disable colours.
- `LoggerBase::mark_invalid()` is now protected; remove loggers with `Frontend::remove_logger()` or
  `Frontend::remove_logger_blocking()`. The unused macros `QUILL_CPLUSPLUS`, `QUILL_HAS_INCLUDE`,
  `QUILL_HAS_CPP_ATTRIBUTE` and `QUILL_MAGIC_SEPARATOR` are removed.

### API and Behaviour Changes

- Quill's own CMake, Meson and Bazel builds, e.g. of its tests and examples, use C++20 when no
  standard is set, and projects that add Quill keep their own standard. C++17 is still supported:
  set `CMAKE_CXX_STANDARD=17`, `cpp_std=c++17` or `--cxxopt=-std=c++17`.
- With a `BackendOptions::sleep_duration` of 0, the backend now pauses for
  `BackendOptions::spin_wait_duration`, 10 μs by default, each time it finds every queue empty,
  which lowers the latency of the logging threads. Set it to 0 to read the queues again without a
  pause.
- Each record in a frontend queue is padded to a multiple of 8 bytes, so a bounded queue holds
  fewer of the records whose size was not one already before it blocks or drops, e.g. about a
  tenth fewer of a statement with one `int` or one short string argument.
- With Clang, an untagged macro-free call that spans several lines can report the line of its
  format string.
- On Windows, a blocked producer using a `BoundedBlocking` or `UnboundedBlocking` queue yields
  between retries when `FrontendOptions::blocking_queue_retry_interval_ns` is below 1 ms
  (800 ns by default). The previous `Sleep()` calls cut throughput by about two thirds when a
  producer filled its queue.
- `BackendOptions::sleep_duration` defaults to 500 μs instead of 100 μs, and to 10 ms on Android,
  so an idle backend thread wakes up less often on a shared core and on battery-powered devices. A
  record logged while the backend sleeps reaches the sinks when it wakes up, or at once after
  `Backend::notify()`.
- Creating loggers whose `FrontendOptions` values differ throws `QuillError`, as does passing
  options with other values to `Backend::start<TFrontendOptions>()` with `SignalHandlerOptions` or,
  on Windows, to `init_signal_handler<TFrontendOptions>()`. Mixing queue types previously crashed on
  the first log call from a thread that used both loggers.
- `Frontend::create_sink<TSink>()` and `Frontend::create_or_get_sink<TSink>()` return
  `std::shared_ptr<TSink>`, so configuring the created sink no longer needs a cast. Code that
  relied on both returning `std::shared_ptr<Sink>`, such as a conditional expression that selects
  between two sink types, needs an explicit conversion.
- `FileSink` buffers records in a write buffer of its own on every platform, as it already did on
  Windows, by default 64 KiB, or 256 KiB on Windows, where it was 64 KiB. Pass `0` to
  `FileSinkConfig::set_write_buffer_size()` to write each record through the handle that the
  `FileEventNotifier` callbacks receive, e.g. to buffer it with `setvbuf()`; on Windows `0` used to
  select the default size.
- When a write to the file fails, e.g. on a full disk, a `FileSink` keeps the records in its write
  buffer, and the rest of a record larger than the buffer, and writes them once a later write
  succeeds, unless a `RotatingFileSink` rotates the file in the meantime; on Linux and macOS the C
  library could discard them.
- `CsvWriter(filename)` appends by default instead of truncating the file. Pass `'w'` to truncate
  an existing file.
- With a `RotatingFileSinkConfig`, the header of a `CsvWriter` counts towards
  `rotation_max_file_size` in every file, and a time rotation skips a file that was opened empty
  and holds only the header.
- A `CsvWriter` with `should_write_header=true` throws `QuillError` when its file already has a
  sink that does not write that header, e.g. the one of a writer with `should_write_header=false`.
  Create the writer that writes the header first.
- A `RotatingFileSink` throws `QuillError` when its startup cleanup or recovery needs to list the
  directory of its file and cannot, e.g. one that the process may write to but not read. Before,
  it was created with rotation disabled and wrote one file without a size limit.
- With open mode `'a'`, a `RotatingFileSink` recovers the backups of an earlier run only when their
  names are spelled as the configured file name, also on a filesystem that ignores case or Unicode
  normalization. With `set_overwrite_rolled_files(false)`, a rotation no longer renames a file over
  a backup that the sink does not track: the sink keeps writing to its current file instead.
- A timestamp pattern that repeats `%Qms`, `%Qus` or `%Qns`, such as `"%S.%Qms %Qms"`, is rejected
  like one that mixes them: the logger's records are not written and the error is reported through
  `BackendOptions::error_notifier`, and in `QUILL_NO_EXCEPTIONS` builds the process aborts. Before,
  the repeated specifier was printed as written on Linux and failed every record on Windows.
- In `QUILL_NO_EXCEPTIONS` builds, an I/O failure of a `FileSink`, `RotatingFileSink`, `StreamSink`
  or `SystemdSink` on the backend thread, such as a full disk or a log directory that was removed,
  and `LOG_BACKTRACE` without `init_backtrace()`, are reported through
  `BackendOptions::error_notifier` instead of ending the process. A sink that cannot open its file
  when it is created still ends the process.
- `Frontend::get_valid_logger()` is no longer `noexcept`: for a logger created with another
  `FrontendOptions` type it throws `QuillError`, as `get_logger()` does, instead of calling
  `std::terminate()`.
- On POSIX, with the built-in signal handler, Ctrl-C and `SIGTERM` still flush the logs but now
  terminate the process by the signal, so shell loops and supervisors see the interruption. As PID 1
  of a container, where the kernel ignores that signal, the process exits with status
  `128 + signal`.
- `SIGBUS` is one of the default `SignalHandlerOptions::catchable_signals`, and `Backend::stop()`
  restores the signal handlers installed before `Backend::start()` instead of resetting them to the
  default.
- File sinks on POSIX create files with permissions from the process umask, as `fopen()` does,
  instead of always 0644.
- With the default `Registry::InsertBehavior::Merge`, `PrometheusSink::unregister_metric()` leaves a
  family in the registry when it removes its last series, as the application may hold the same
  family, which it lost before. Registering that name again with another metric type or other
  constant labels then throws.
- An unbounded queue that cannot grow because memory is exhausted blocks or drops the message like
  a full queue, instead of throwing from the `LOG_*` call. A message or MDC update too large for the
  current queue is then dropped and reported separately through `BackendOptions::error_notifier`.
- Logging and metric calls take the timestamp of a record immediately before publishing it, so a
  call that copies a large payload or waits for queue space records the time after that work.
- The backend reports through `BackendOptions::error_notifier` when it writes a record out of
  timestamp order, e.g. one that a delayed thread published after a newer record of another thread,
  and suggests a larger `log_timestamp_ordering_grace_period`. It reports again only when it would
  suggest a larger value.
- A custom `BackendOptions::check_printable_char` is called once per byte value when the backend
  starts instead of once per character, so it must depend only on its argument.
- Logger patterns with a `}` inside an attribute's format spec, such as `%(logger:})`, are rejected
  as an invalid format specifier instead of printing a literal `}`; put the `}` after the attribute.
- `quill/std/Atomic.h` no longer includes `quill/bundled/fmt/format.h` and
  `quill/bundled/fmt/std.h`; include them directly if your code relied on that.

### New Features

- Added `LOG_BINARY(logger, data, size)` and `Logger::log_binary()`, which write bytes to the sinks
  of a logger as they are, e.g. to record a network or sensor feed to a `FileSink` or
  `RotatingFileSink`. Custom sinks receive the bytes in the new
  `Sink::write_binary(BinaryRecord const&)`.
- Added `quill::BinaryWriter`, which writes binary records with `writer.write(data, size)` to a
  file, a rotating file or custom sinks, and `quill::PcapWriter`, which writes captures that
  Wireshark and tcpdump can read, each rotated file a self-contained capture. The signal handler
  skips their loggers by default, through `"__binary__"` in
  `SignalHandlerOptions::excluded_logger_substrings`.
- Added `FileSinkConfig::set_binary_record_framing()`, which makes a file sink write the size of
  each binary record, or its timestamp and size, before its bytes, so that a reader can tell
  records of different sizes apart.
- Added `FileSinkConfig::set_file_header()`, which starts every file of a `FileSink` or
  `RotatingFileSink` with the given bytes, including each file a rotation creates, e.g. a CSV
  header row or the global header of a pcap file.
- Added `FrontendOptions::clock_type`, which defaults to `ClockSource` for runtime selection and can
  name a `UserClockSource` implementation so that the frontend inlines its timestamp reads. The
  `CsvWriter` constructors take the clock as a last argument, for frontend options with a
  `clock_type`. ([#1009](https://github.com/odygrd/quill/issues/1009))
- Added `UserClockSource::timestamp_type()`: a clock that follows real time, such as a PTP or NIC
  clock, returns `TimestampType::WallClockNanoseconds`, so its records wait for the grace period and
  are ordered with the other loggers like `ClockSource::system()`. A clock of raw TSC ticks returns
  `TscTicks`, and the default `EpochNanoseconds` is for simulated or replayed time.
- Added `std::filesystem::path` overloads of `Frontend::create_sink<TSink>()`,
  `Frontend::create_or_get_sink<TSink>()` and `Frontend::get_sink()` for file sinks, and of the
  constructors of `CsvWriter`, `BinaryWriter` and `PcapWriter`, so Windows applications can log to
  paths with characters outside the active code page.
  ([#354](https://github.com/odygrd/quill/issues/354))
- `ConsoleSink` honours the `NO_COLOR` environment variable: with the default
  `ColourMode::Automatic` it writes no colours when the variable has a value, while
  `ColourMode::Always` still writes them.
- Added `quill::MemberwiseCodec<T, &T::a, &T::b>`, which generates a codec from a list of data
  members.
- Added `PatternFormatter::format(LogRecord const&)` for custom sinks that format records.
- Added a `MacroMetadata` constructor that takes the source location and the format string as
  `std::string_view`, for metadata that an application builds at run time from `std::string`s, e.g.
  for `Logger::log_statement()`, so that their lengths are not measured again.
- Added `FileSink::config()`, which returns the `FileSinkConfig` that the sink was created with.
- `BackendOptions` is an aggregate in every language standard, so C++20 designated initializers
  such as `BackendOptions{.thread_name = "backend"}` compile.
- Added `QUILL_VERSION`, `QUILL_VERSION_MAJOR`, `QUILL_VERSION_MINOR` and `QUILL_VERSION_PATCH`.
- Updated bundled `libfmt` to `v12.2.1`.

### Performance

- Increased backend throughput, in formatting log messages for every sink and in writing to
  `FileSink`, `JsonFileSink` and `JsonConsoleSink`, including structured logging with named
  arguments and records from the macro-free logging functions.
- Faster `PatternFormatter` formatting of the default pattern, of patterns that pad or truncate
  ASCII attribute values, such as `%(logger:<10.10)`, and of `%(source_location)` with
  `source_location_path_strip_prefix` or `source_location_remove_relative_paths`.
- The backend's cost per record grows far less with the number of idle logging threads.
- Reduced idle backend CPU use, and contention with frontend logger lookups, in applications with
  many loggers and sinks.
- Reduced the cost of reading the system and user clocks and of checking string arguments with the
  default `BackendOptions::check_printable_char`. On x86, the TSC clock calibrates in 10 ms instead
  of busy-spinning for about 50 ms.
- Reduced the cost of logging C strings, `std::vector`s of arithmetic values, `std::forward_list`
  values and `std::bitset`s of more than 64 bits, which the logging thread no longer encodes bit by
  bit.
- `DYNAMIC_METRIC()` and `Logger::publish_dynamic_metric()` with an inline label list, such as
  `{{"method", method}, {"status", "200"}}`, no longer allocate a `std::vector` and a `std::string`
  for each label on every call.
- `Logger::flush_log()` and `Frontend::remove_logger_blocking()` return much sooner once the backend
  has handled the request, as they yield before they sleep. Each used to wait at least the shortest
  sleep the OS allows, also for every flush that `Logger::set_immediate_flush()` requests.
- A `ConsoleSink` with colours writes each record in one call instead of four, which on an
  unbuffered stream such as `stderr` is one system call per record, and on Windows keeps the output
  of other writers from landing between a colour code and its reset.
- Growing an unbounded queue no longer stalls the log call that triggers it while the whole new
  buffer is written, and the unused part of the buffer no longer takes up resident memory.
- Source files that use `LOG_*` typically compile in roughly 25–33% less time with GCC, Clang and
  MSVC, with the largest gains in files with few log statements. These statements also generate
  less code with Clang and with MSVC at `/O2`.
- Smaller binaries with GCC when `LOG_*` statements with the same argument types, or `METRIC`, are
  used in many source files, or when one source file logs many combinations of argument types.
- Reduced the compile time and code size of the source file that starts the backend and creates the
  sinks, more so with a `RotatingFileSink`.
- Reduced the latency of logging `std::string`, `std::string_view` and C string arguments of up to
  64 bytes with GCC and Clang, where the logging thread now copies them without calling `memcpy`.
- Log statements whose record takes more than 256 bytes of the queue, such as one with a
  `std::vector<std::string>`, request the record's cache lines before writing it, which lowers their
  latency, most with the default 128 KiB queue.
- With C++20, a macro-free call with a string literal format string and no tags, such as
  `quill::info(logger, "Request {} done", id)`, no longer copies the format string on every call,
  which brings it close to `LOG_INFO` on the logging thread, and the backend writes these records
  faster.

### Bug Fixes

- `Frontend::remove_logger_blocking()` and `CsvWriter::close()` return, and the queues of exited
  threads are freed, while other threads keep logging with advancing timestamps. Both used to wait
  for every queue to be empty at once, so short-lived threads grew the memory of an application
  that logs continuously.
- The backend keeps writing a backlog while new threads start logging. Before, an application that
  starts a few thousand short-lived logging threads per second could stop writing after a slow sink
  delayed the backend for a few seconds, with memory growing until it stopped logging.
- A transient allocation failure on the backend thread is reported through
  `BackendOptions::error_notifier` and retried, instead of terminating the process, writing a
  record with duplicated arguments, disabling a sink's filters or truncating `%(mdc)`. An argument
  of a type using `DeferredFormatCodec` is then no longer formatted from an object that was already
  destroyed, and a logger removed meanwhile is still released, where
  `Frontend::remove_logger_blocking()` never returned.
- `Frontend::create_or_get_sink()` and `Frontend::get_sink()` find a `FileSink` also through a
  symlink to the file it created, by the name of its file with the date or time suffix of
  `FileSinkConfig::set_filename_append_option()`, and on Windows by another spelling, such as
  `app.log.` for `app.log` or, with MinGW, a directory in another case. Before, a second sink could
  open the same file and truncate it in `'w'` mode.
- `Frontend::preallocate()` can be called again by a thread that has already logged, e.g. at the
  start of each job of a thread pool. With an unbounded queue it read memory that the backend
  thread could be freeing.
- The signal handler flushes the sinks of an application whose only loggers are those of
  `CsvWriter`s, so rows not yet flushed are no longer lost on `SIGINT`, `SIGTERM` or a crash.
- `Backend::stop()` and `ManualBackendWorker::shutdown()` destroy the callables of
  `BackendOptions`, such as `error_notifier`, and free the memory that the backend grew for MDC
  fields and dynamic metric labels. A shared library that provides the callables can then be
  unloaded, and an application that keeps running without the backend no longer holds the memory.
- `Logger::flush_log()` also flushes the sinks of loggers that wait to be removed.
- `Logger::flush_log()` and `Frontend::remove_logger_blocking()` return at once when no backend is
  running: before `Backend::start()`, after `Backend::stop()`, or in a DLL or shared library with
  its own copy of Quill. Before, they waited forever. The flushes of `set_immediate_flush()` are
  skipped in the same way, and the records stay queued until a backend starts.
- `Frontend::remove_logger_blocking()` returns when a backend started later removes the logger, also
  if the backend that read its request stopped before removing it, e.g. with
  `BackendOptions::wait_for_queues_to_empty_before_exit = false`. Before, the call waited forever.
- The backend thread sleeps while records wait for `log_timestamp_ordering_grace_period` instead of
  using a full core, e.g. while a thread logs at a steady high rate, unless `sleep_duration` is 0.
- `BackendOptions::sleep_duration = std::chrono::nanoseconds::max()` sleeps until
  `Backend::notify()` wakes the backend, or for at most 24 hours, instead of busy-spinning.
- With `BackendOptions::ensure_monotonic_output_timestamps`, the records of a logger with a custom
  epoch clock, such as the time of a simulation, keep their timestamps when another logger uses
  wall time, instead of taking the wall time of the other logger's last record.
- On Windows, a `ConsoleSink` in a process without a console, such as a GUI application or a
  service, discards its output, unless its standard handle is redirected, e.g. to a file. Before,
  every record was reported as a failed write, and the C runtime could end the process for an
  invalid file descriptor.
- On Windows, a `FileSink` in append mode can write to a pipe or a device, which `WriteFile`
  rejected with the end-of-file offset that a file on disk takes.
- On Windows, an unhandled-exception filter installed before `Backend::start()`, such as a crash
  reporter, runs again after Quill's filter.
- With the built-in signal handler, a second handled signal on the thread that is already handling
  one, such as `SIGINT` during `SIGTERM`, no longer stalls the shutdown until the handler timeout,
  and `SignalHandlerOptions::timeout_seconds = 0` leaves the application's `SIGALRM` handler
  installed.
- When `Backend::start()` cannot open its lock file in `/tmp`, outside Windows and Android, e.g.
  because `/tmp` is read-only or holds a stale lock file of another user, it skips the
  `BackendOptions::check_backend_singleton_instance` check at once instead of after 200 ms of
  retries.
- A `CsvWriter` defined at namespace scope gets the `__csv__` logger name prefix in GCC builds, so
  the signal handler no longer writes its messages to the CSV file.
- A `CsvWriter` created with a sink no longer leaves its logger registered when its constructor
  throws, e.g. for a header larger than a `BoundedBlocking` queue. Closing one `CsvWriter` no longer
  breaks another one with a different schema that writes to the same file, or one with the same
  name in another shared library.
- Builds with assertions enabled no longer abort when the system clock is set between a log call
  and the backend reading the record, e.g. from 1970 to the current time on a device that starts
  without a clock.
- With the TSC clock, timestamps keep following the system clock on hosts where reading it is slow,
  and drift less between resyncs. On ARM64, a resync sample that an interrupt delays is taken again,
  where with the 24 MHz counter of e.g. Apple Silicon it could shift timestamps by about 1 ms.
- With `HugePagesPolicy::Always` or `Try`, a queue of 1 MiB or more no longer requests one huge page
  too many, so a hugetlb pool sized from the queue capacity is enough.
- Logging more than 12 C strings in one statement, or a container of them, throws `std::bad_alloc`
  from the log call when the size cache cannot allocate, instead of calling `std::terminate()`.
- A `MacroMetadata` that an application builds for `Logger::log_statement()` can have a source
  location with a Windows drive and no line, such as `"C:\\src\\file.cpp"`. Before,
  `%(file_name)` read past the end of it.
- With Clang and `-Wpedantic`, the log macros no longer report
  `-Wgnu-zero-variadic-macro-arguments` in an application that is built without the compile
  options of the Quill CMake, Meson or Bazel target.
- With GCC and `-Wshadow`, a source file that includes `quill/Logger.h` no longer reports shadowed
  members of `PatternFormatterOptions`, and the Quill headers build without warnings under
  `-Wsign-conversion` and `-Wextra-semi` in an application that enables them for its own code.
- A type using `DirectFormatCodec` is formatted once per log statement instead of twice, so a
  formatter that reads concurrently changing state can no longer log truncated or stale text.
- Format strings that combine a dynamic width or precision with named arguments, such as
  `"{:{}} {unit}"`, no longer fail with "argument not found". Arguments beyond the named fields get
  unique keys in `LogRecord::named_args` and JSON output, so `LOG_INFO(logger, "{_1}", 31, 42)` no
  longer emits the key `_1` twice.
- Timestamp patterns with a flagged time specifier such as `%-H` or `%_M` print the current time
  instead of a stale cached one, `%X` and `%c` are accepted instead of throwing `QuillError`, and
  `%r` follows the locale instead of always printing `%I:%M:%S %p`, except with MinGW and the legacy
  MSVCRT, which has no `%r`. Such patterns are formatted with `strftime()` for every timestamp,
  which `BackendOptions::error_notifier` reports once.
- Windows builds, including MinGW ones, report a formatting error for a timestamp or file name
  pattern with a specifier the C runtime does not support, such as `%-H`, instead of terminating
  the process.
- A `%s` in the file name pattern of `FileSinkConfig::set_filename_append_option()` gives the epoch
  seconds with `Timezone::GmtTime` too, where it was shifted by the local UTC offset, and is
  accepted on Windows.
- The time at the start of the backend's `error_notifier` messages is `HH:MM:SS` in every locale,
  where a locale with a long `%X` could add unrelated bytes to it.
- `%(thread_name)` shows thread names longer than 15 characters in full on macOS, and thread
  descriptions longer than 256 UTF-16 code units in full on Windows, where they were cut, possibly
  inside a character. On macOS, a `BackendOptions::thread_name` of 64 bytes or more is truncated to
  63, as it is to 15 on Linux, instead of leaving the backend thread unnamed, and on NetBSD a `%`
  in it is no longer read as a printf conversion.
- On Cygwin, `%(process_id)` shows the id of the process instead of 0.
- `log_level_from_string()` and the `QUILL_LOG_LEVEL` environment variable accept upper-case
  names such as `INFO` under a Turkish or Azerbaijani locale, where they threw `QuillError`.
- In `QUILL_NO_EXCEPTIONS` builds, `Frontend::get_sink()` finds an existing sink whose name is not
  a valid file path, such as `"tcp://collector:4317"`, instead of aborting.
- `std::optional<T const>`, a `std::variant` with const alternatives, a `std::variant` passed by
  `const&` with an alternative whose copy constructor is deleted and that its codec decodes back
  into its own type, and on Windows a `std::tuple` or `std::variant` holding a wide string can be
  logged; they failed to compile.
- A `std::map`, `std::multimap`, `std::set` or `std::multiset` of strings with `std::greater<Key>`,
  and a `std::unordered_map` or `std::unordered_set` keyed by `std::error_code` with
  `quill/std/SystemError.h`, can be logged; they failed to compile.
- `decode_members()` can assign `std::variant` members whose alternatives are not strings, and a
  `std::variant` member with an alternative that has no formatter compiles with `encode_members()`
  and `decode_members()` when the type that holds it has a formatter of its own.
- A type with a `std::initializer_list` constructor, such as `nlohmann::json`, logged through
  `DeferredFormatCodec` or inside a `std::array` is no longer wrapped in a one-element list on GCC.
- `FileSink` with `minimum_fsync_interval` performs a skipped fsync once the interval elapses and on
  the final flush, so the last records are synced, also on a system up for less than the interval.
  `RotatingFileSink` no longer fsyncs during rotation when fsync is disabled.
- A missing log directory no longer stalls the backend for 400 ms on every flush while `FileSink`
  retries opening the file.
- `FileSinkConfig::set_filename_append_option()` and
  `RotatingFileSinkConfig::set_rotation_time_daily()` leave the configuration unchanged when they
  throw, and a `ConsoleSink` whose `ConsoleSinkConfig::set_stream()` name is not `stdout` or
  `stderr` throws before it creates the directories of a name such as `logs/console`.
- `RotatingFileSink` keeps rotating after a backup file is deleted or compressed outside Quill,
  instead of letting the active file grow without limit.
- `RotatingFileSink` ignores a file named with index zero or a zero-padded index, e.g. `app.0.log`
  or `app.01.log` next to `app.log`, which stopped rotation in append mode and was deleted by
  `remove_old_files`. In append mode it no longer takes a directory named like one of its backups,
  e.g. `app.1.log`, for a backup, which the next rotation renamed.
- With `RotationNamingScheme::Date` or `DateAndTime` and a file name without an extension, such as
  `requests`, a `RotatingFileSink` no longer takes `requests.20240102.1` for its backup
  `requests.1.20240102`. Startup with open mode `'w'` and `remove_old_files` enabled deleted such
  a file, and in append mode it counted towards `max_backup_files`, so the sink could delete its
  own backup.
- With `RotationNamingScheme::Date` or `DateAndTime`, `RotatingFileSink` names the first backup of
  a file that was opened empty after its first record, like every later backup, instead of after
  the sink's creation. With `DateAndTime`, a restart within the same second no longer overwrites
  the previous run's backup.
- A `RotatingFileSink` retries a rotation that failed, e.g. on a transient rename error or a failing
  fsync, after one second, instead of for every record or, for a time-based rotation, at the next
  scheduled rotation.
- `RotatingFileSink` counts what `FileEventNotifier::after_open` writes to a new file towards
  `rotation_max_file_size`, so a file after a rotation no longer exceeds the limit by those bytes.
- A `RotatingFileSink` with `Timezone::LocalTime` throws `QuillError`, as it does with
  `Timezone::GmtTime`, when the time of its next rotation cannot be represented, e.g. past 2038
  with a 32-bit `time_t`, instead of using the -1 that `mktime()` returns.
- In 32-bit builds, a `RotatingFileSink` reads the size of a file of 4 GiB or more correctly. Such a
  file could read as empty, so `set_rotation_on_creation(true)` skipped its backup and open mode
  `'w'` then truncated it.
- `PrometheusSink::register_summary()` and `register_summary_family()` throw `QuillError` for
  `age_buckets <= 0` or a `max_age` that is not positive or too long for a
  `std::chrono::steady_clock::duration`, and `linear_buckets()` and `exponential_buckets()` throw it
  for NaN or infinite arguments. `register_histogram()` and `register_histogram_family()` reject
  unsorted bucket boundaries before creating any state, so registering again with corrected
  buckets works.
- Fixed MSVC named module builds with `QUILL_IMPORT_STD=ON` failing with standard library
  redefinition errors or internal compiler errors
  ([#1012](https://github.com/odygrd/quill/issues/1012)).
- On FreeBSD, DragonFlyBSD and OpenBSD, the Quill headers include `pthread.h` themselves instead of
  relying on another header to, which fixes a DragonFlyBSD build error with
  `QUILL_USE_SEQUENTIAL_THREAD_ID`.
- With `QUILL_USE_SEQUENTIAL_THREAD_ID`, a program that imports the C++20 module links without
  `QUILL_DEFINE_SEQUENTIAL_THREAD_ID`. On Linux, an executable and a startup-linked shared library
  that both link the static module can share the counter even with hidden visibility.
- CMake consumers using MSVCRT-based MinGW no longer link against UCRT through `quill::quill`,
  avoiding crashes when memory is allocated and freed across incompatible C runtimes.

## v13.1.0

- Added `Logger::publish_dynamic_metric()` and `DYNAMIC_METRIC()` for runtime labels, sharing
  `PrometheusSink` series with pointer publishing; existing registrations configure both APIs.
- Added `PrometheusSink::register_*_family()` to configure a metric family without creating a series.
  Use `register_*_family()` when there is no initial metadata pointer to register.
- Added the opt-in `QUILL_IMPORT_STD` option for named module builds on toolchains supporting
  `import std`; standard library headers remain the default.
- Added the `--@quill//:std_module` Bazel flag to configure the standard library module target
  for `quill_module`, automatically enabling `QUILL_IMPORT_STD`.
- CMake and Bazel module targets now define `QUILL_USE_MODULE` automatically for consumers, while
  retaining compatibility with an explicit `#define QUILL_USE_MODULE` in source code.
- Uncaught exceptions from `Frontend` logger creation and sink lookup or creation no longer leave
  manager locks held, allowing crash handlers to look up loggers and flush pending logs.
- Added direct logging of arithmetic `std::atomic<T>` values via `quill/std/Atomic.h`, capturing each
  value on the calling thread.
- Added the experimental `quill_module` target for Bazel 9+ consumers using C++20 and
  `--experimental_cpp_modules`, while preserving ordinary header-only builds on older Bazel versions.
- Fixed C++20 module imports using separate logger state across translation units, which could
  prevent logger lookup and crash automatic backend shutdown.
- CMake, Meson, and Bazel consumers can use a separate `fmtquill` dependency for the bundled
  formatter without inheriting Quill's logging compile options, definitions, or link dependencies.
- Fixed `FileSink::open_file()` retaining the old filename when a subclass reopens a different path,
  which could redirect later logs back to the original file.
- `FileSink` now accepts custom filename timestamp formats that expand to an empty string, such as
  `%p` in locales without AM/PM markers.
- `StreamSink` can retry signal-interrupted writes to streams configured with `_IONBF` by passing
  `stream_is_unbuffered=true` to its constructor; short writes on buffered streams still report errors.
- Loggers using `ClockSourceType::System` no longer stall behind the timestamp-ordering grace check
  after a backward wall-clock correction.
- `RotatingFileSink` now recognizes existing backup filename aliases during startup, preserving
  append-mode backups when the base filename spelling changes on a case- or normalization-insensitive
  filesystem.
- On POSIX, `Frontend::create_or_get_sink<FileSink>()` now resolves existing file aliases, preventing
  duplicate sinks from truncating or reordering output to the same log file.
- `Backend` now retries thread discovery after a caught allocation failure, allowing a newly registered
  thread's pending logs to be processed.
- Fixed `FileSink` recovery after a deleted-file close callback throws, allowing later flushes to reopen
  the log.
- `%(process_id)` now contains the process ID when records are processed by `ManualBackendWorker`.
- With a dropping queue, `Logger::flush_log()` now reports outstanding drops through
  `BackendOptions::error_notifier` even when the thread that dropped the messages has exited.
- `Backend::stop()` now processes records logged by `FileEventNotifier::before_close` or
  `FileEventNotifier::after_close` while destroying removed loggers' sinks. This applies when
  `BackendOptions::wait_for_queues_to_empty_before_exit` is enabled.
- On Windows, `Frontend::create_or_get_sink<FileSink>()` now reuses an existing sink for equivalent casing or
  `\\?\` spellings of the same path. In `'w'` mode, this prevents a second sink from reopening and truncating
  that file.
- Fixed `FileSink` failing to open long Windows paths supplied with a `\\?\` prefix.
- On Windows, timestamp suffixes enabled by `FileSinkConfig::set_filename_append_option()` now preserve
  Unicode `fs::path` names outside the active code page. `RotatingFileSink` also preserves these names during
  rotation and backup discovery.
- Logging from an executable's `BackendOptions::error_notifier` no longer blocks with
  `Logger::set_immediate_flush()` enabled when Quill's backend runs in a Windows DLL.
- With shutdown draining enabled, `Backend::stop()` now processes records logged by
  `BackendOptions::error_notifier` when `Sink::flush_sink()` fails at shutdown. Further error notifications
  while processing those records go directly to stderr.
- After `Backend::stop()` followed by `Backend::start(new_options)`, existing threads now format their MDC
  fields using the new `BackendOptions::mdc_format_pattern`.
- On Windows, text written by `FileEventNotifier::after_open` now goes to the end of the file in append mode.
  `FileEventNotifier::before_close` now runs after pending `FileSink` writes have been flushed.
- `FileSink` now releases its Windows file handle even when a buffered write fails during destruction.
- `PrometheusSink::unregister_metric()` now allows a metric to be registered again with updated help text or a
  different type after the last metric with that name is removed.
- Fixed an assertion when logging threads exit concurrently in debug builds or builds with
  `QUILL_ENABLE_ASSERTIONS` enabled.
- `Frontend::remove_logger_blocking()` now flushes its sinks before returning even if the caller retains a
  `std::shared_ptr<Sink>`. Removal no longer loops when repeated `Sink::flush_sink()` failures trigger
  `BackendOptions::error_notifier` to log through another logger.
- With `Timezone::LocalTime`, `RotatingFileSink` now returns to the time set by
  `RotatingFileSinkConfig::set_rotation_time_daily()` on following days if a daylight-saving change skips the
  scheduled time.
- `LOG_INFO` with `"{amount:.{precision}f} {currency}"` now maps `currency` to the currency argument in JSON
  and `%(named_args)` output. It previously used the precision argument.
- `FileSink::flush_sink()` now retries a failed reopen after an external deletion, allowing logging to resume
  if the directory becomes available again. On Windows, this also handles files marked for deletion while the
  sink's handle is still open.
- `LOG_INFO(logger, "{}", std::tie(symbol))` now handles a referenced `char[N]` without a null terminator
  using its array length.
- When `Codec<T>` uses `DeferredFormatCodec<T>`, logging `std::tie(object)` or a temporary pair containing
  lvalue references no longer moves from those referenced objects.
- On Linux/macOS, `SignalHandlerOptions::timeout_seconds` now works when the alarm interrupts the thread
  already handling the signal during a stalled flush. The original signal's default termination and core-dump
  behavior is preserved.
- `Logger::set_mdc()` and `Logger::erase_mdc()` now reject requests larger than a `QueueType::BoundedDropping`
  queue rather than retrying indefinitely. Application threads still retry when the request fits but the queue
  is temporarily full.
- Fixed `DeferredFormatCodec` types that also convert implicitly to `std::string`, such as `nlohmann::json`,
  bypassing their formatter on the backend; the conversion was logged instead, or a throwing conversion produced
  "[Quill deferred decode failed]" (aborting in `QUILL_NO_EXCEPTIONS` builds).

## v13.0.0

- Added `quill::log()` to macro-free mode for logging with a runtime-selected log level.
- Added backend tag processing through `PatternFormatterOptions::process_tags` and support for
  constructing macro-free `quill::Tags` from `std::string` and `std::string_view`.
  ([#970](https://github.com/odygrd/quill/issues/970))
- Added opt-in thread migration to `ManualBackendWorker` for externally serialized executor and
  task-pool integrations. ([#972](https://github.com/odygrd/quill/issues/972))
- Avoided allocating physical pages for unused bounded queue scratch space until it is needed.
  (Related: [#979](https://github.com/odygrd/quill/issues/979))
- Precompiled `PatternFormatter` fields when the formatter is created instead of parsing the
  pattern for every log record.
- Added a backend fast path for applications with a single active frontend thread context.
- Added Android NDK compile coverage for API 24 on `arm64-v8a` and `x86_64`.
- Improvements to frontend throughput for macro-free logging and backend throughput
  for filtering, structured logging, and reusable transit-event data.

## v12.2.2

- Fixed a benchmark build failure on x86 caused by a missing include.
- Fixed inaccurate hot-path benchmark timing on AArch64.

## v12.2.1

- Fixed a frontend performance regression when logging variable-length arguments.
- Updated hot-path benchmark timing and producer pacing for more consistent measurements.
- Added Bazel 9 support by loading `cc_library` from `rules_cc` and updating the Bazel dependencies.

## v12.2.0

- Added `SinkFlushReason` and `Sink::flush_sink(SinkFlushReason)` so custom sinks can opt in to
  distinguishing periodic backend flushes, explicit `logger->flush_log()` flushes, and final
  backend shutdown flushes.
- Fixed the built-in signal handler suppressing core dumps for fatal signals. ([#962](https://github.com/odygrd/quill/issues/962))
- Improve frontend codegen.
- Added missing includes to quill module. ([#960](https://github.com/odygrd/quill/issues/960))
- Fixed indexed placeholders and JSON messages in interval rate-limited logs.
- Added overflow protection for backend duration settings and timestamp grace periods.
- Repeated backend error notifications are now rate-limited.
- Fixed duplicate flushes when multiple threads share a logger configured with
  `set_immediate_flush(N)` where `N > 1`.
- Removed the `QUILL_X86ARCH` build option along with the x86 cache-line flush and prefetch code it
  enabled. Benchmarks on Intel and AMD systems across several thread-pinning topologies showed the
  option consistently increased producer-side latency with no measurable benefit.

## v12.1.0

- Updated bundled `libfmt` to `v12.2.0`.
- Fixed append-mode `RotatingFileSink` recovery for base filenames without an extension, so `DateAndTime` rotated files
  such as `application.20260622_120000` are counted towards `max_backup_files` instead of accumulating across
  restarts. ([#938](https://github.com/odygrd/quill/discussions/938))
- Fixed Windows builds that include `<windows.h>` before Quill wide-string logging headers. ([#941](https://github.com/odygrd/quill/issues/941))
- Fixed size-based `RotatingFileSink` rotation after an externally deleted active file is reopened. ([#945](https://github.com/odygrd/quill/pull/945))
- Fixed bounded queue writes after the reader drains the queue without crossing the reader-position publish batch. ([#946](https://github.com/odygrd/quill/pull/946))
- Fixed `%s` timestamp formatting in `GmtTime` mode on non-UTC machines. ([#947](https://github.com/odygrd/quill/pull/947))
- Fixed a huge page mapping leak on Linux where `munmap` failed with `EINVAL` on queue destruction. Allocations now
  request `MAP_HUGE_2MB` explicitly and round the mapping size up to a 2 MiB multiple.
- Fixed the transit event buffer expanding to twice the configured `transit_events_hard_limit`.
- `Backend::start()` now throws on the caller thread when `transit_events_soft_limit` or `transit_events_hard_limit` is
  misconfigured, instead of terminating the process from the backend thread.
- Fixed `BackendTscClock` calls overlapping `Backend::stop()`. Backend restarts now reconfigure and republish one
  stable clock allocation, so a conversion already in progress can safely finish without unbounded retained clocks.
- Fixed potential queue corruption when logging `std::error_code` with locale-dependent or user-provided error
  categories. The category name and message are now snapshotted once and reused for encoding.
- Fixed `RotatingJsonFileSink` replaying a stale json payload after a failed size-based rotation.
- Literal `{` and `}` in `format_pattern` are now escaped, while existing doubled-brace spelling remains compatible.
  Invalid attribute format specifications are rejected during formatter construction.
- `timestamp_pattern` now rejects the time-of-day-embedding modifiers `%c`, `%Ec`, `%EX`, `%OH`, `%OI`, `%OM` and
  `%OS`, like `%X`, which silently froze at a cached value.
- Fixed logging of `std::pair`, `std::tuple` and `std::array` with const-qualified element types, most notably
  dereferenced `std::map` iterators (`std::pair<Key const, T>`), which previously failed to compile.
- The backend singleton lock file is now opened with `O_CLOEXEC` and `O_NOFOLLOW`.
- The `std::filesystem::path` codec now reads the path via `native()`, avoiding two temporary string allocations on
  the hot path.
- `Codec<std::tuple>` now fails with a clear `static_assert` when the decoded tuple is not formattable. A custom
  formatter for the complete tuple remains supported even when elements have no standalone formatter.
- `TransitEventBuffer` expansion now moves the existing events instead of default-constructing and discarding a
  `FormatBuffer` allocation for every slot.
- Fixed a C++ data race in `BackendTscClock` snapshot reads when resynchronization reused a slot concurrently.
- Fixed SIGTERM and SIGINT handling when the backend is running without a valid logger.
- Unbounded queue maximum capacities are now rounded up to the next power of two and validated against the initial capacity.
- Sink exceptions no longer prevent later sinks from receiving the same log or metric event.
- Logging macros now evaluate logger and runtime log-level expressions once per invocation.
- CPU-affinity failures are now reported on macOS, FreeBSD, and NetBSD instead of being silently ignored.
- Minutely and hourly rotation boundaries now stay wall-clock aligned after a late-triggered rotation, instead of
  permanently drifting off the initial rotation time point.
- Fixed a number of minor bugs and hardened edge cases across the frontend, backend, sinks and codecs, including
  transactional startup rotation recovery and console colour handling around trailing newlines.
- Clarified the custom-codec exception contract: sizing may throw before reservation, while encoding and decoding
  must not.
- Documented the `QUILL_LOG_LEVEL` environment variable. It is now validated during first logger creation; invalid
  values (including `backtrace`) throw `QuillError`, do not register a partial logger, and can be retried.
- `create_or_get_sink<TSink>()` now throws when a sink with the same name already exists with an incompatible type
  (in builds with RTTI), instead of returning it for an undefined-behaviour cast.
- Documented that `CsvWriter` writes fields verbatim and added an opt-in `quill::utility::csv_escape_field()`
  helper for RFC 4180 escaping of fields containing commas, quotes or line breaks.
- Backend callback logging no longer self-deadlocks when its own blocking queue is full; additional backend-thread records are dropped instead.
- Exceptions from custom sink periodic tasks are now reported through `error_notifier` instead of terminating the process.
- Concurrent `Backend::stop()` callers now wait for the in-progress shutdown to complete before returning.
- Default JSON sinks now suffix named arguments that collide with built-in JSON fields, avoiding duplicate object keys.
- Oversized runtime source paths are now truncated safely instead of overflowing metadata offsets.
- Negative backend and file-sync intervals are now rejected during configuration.
- Fixed Windows `std::filesystem::path` decoding when byte-packed arguments are not aligned for `wchar_t`.
- Fixed rotating `CsvWriter` header writes on Windows after failed rotation recovery, so the header is appended instead
  of overwriting the beginning of the active CSV file.

## v12.0.0

This release introduces asynchronous metrics, broadens codec coverage, and adds API and
reliability improvements across backend lifecycle handling, sinks, and platform-specific paths.

Quill can now offload both logs and metric samples through the same backend worker, with metric
metadata registered up front and each publish call enqueueing only a compact, fixed-size sample
record on the hot path.

- Added asynchronous metrics support, including metric registration APIs, `Logger::publish_metric()`,
  the `METRIC(...)` macro, and backend sink delivery through `Sink::write_metric()`.
- Added an optional `PrometheusSink` and examples for both a custom metric sink and Prometheus-backed
  export:
  [custom metric sink example](https://github.com/odygrd/quill/blob/master/docs/snippets/quill_docs_example_metric_publishing.cpp),
  [Prometheus sink example](https://github.com/odygrd/quill/blob/master/examples/metric_publishing_prometheus.cpp)
- Added per-thread mapped diagnostic context (MDC) support with `Logger::set_mdc()`, `Logger::erase_mdc()`,
  `Logger::clear_mdc()`, the `%(mdc)` pattern attribute, and `BackendOptions::mdc_format_pattern` for global MDC
  rendering.
- Added std codec support for `std::variant`, `std::bitset`, `std::complex`, and `std::error_code`.
- Extended `quill/std/Chrono.h` codec support to match bundled fmt's C++20 calendar formatters,
  including `std::chrono::year`, `month`, `day`, `weekday`, and `year_month_day` when available.
- Added C++20 module support groundwork, including export markers and macro cleanup.
- Switched to native file handles (`CreateFile`/`WriteFile`) on Windows for improved write throughput compared to
  `FILE*`. By default the lines of the files now end with `\n` instead of `\r\n`, and `after_open` and `before_close`
  of `FileEventNotifier` receive a `HANDLE` instead of a `FILE*`.
- Added strict `Frontend::create_sink()` and `Frontend::create_logger()` APIs for callers that want
  duplicate names to fail instead of reusing existing objects.
- Added `CsvWriter::close()` for deterministic logger removal and file closure before backend shutdown.
- Added `BackendOptions::ensure_monotonic_output_timestamps` to correct regular log and metric output timestamps that
  would otherwise move backwards. Backtrace records keep their original capture timestamps.
- `BackendOptions::cpu_affinity` is now a `std::vector<uint16_t>`, so the backend can be pinned to several CPUs. Leave
  it empty, instead of the previous default value 65535, not to pin the backend.
- Added a fallback to `fs::absolute` when `fs::canonical` fails on RAM
  disks. ([#910](https://github.com/odygrd/quill/issues/910))
- Hardened backend, signal-handler, manual-backend, and teardown paths with more robust startup and shutdown behavior.
- Fixed multiple codec, sink rotation, named-argument, queue, and platform-specific edge cases.
- Fixed an infinite loop in the backend when the user-provided `error_notifier`
  throws. ([#915](https://github.com/odygrd/quill/issues/915))
- Generated a Doxygen tag file for downstream documentation
  linking. ([#914](https://github.com/odygrd/quill/issues/914))
- Fix rotating sink reopen failure when the disk is full ([#919](https://github.com/odygrd/quill/issues/919))
- Fixes DLL unload on Windows, drain remaining log messages in stop() when backend thread was terminated
  externally ([#925](https://github.com/odygrd/quill/discussions/925))
- Fixed stale named arguments from a pooled `TransitEvent`. The `named_args` pointer is now consistently `nullptr` for
  log statements without named arguments instead of occasionally being an empty
  vector ([#926](https://github.com/odygrd/quill/issues/926))
- `StopWatch` now samples its elapsed time on the frontend at the log call site instead of when the backend formats the
  message, so logged values no longer include backend latency.
- `RotatingFileSink` in append mode now counts rotated files left behind by previous runs towards `max_backup_files`
  for all `RotationNamingScheme` values, removing the oldest files on startup when they exceed the limit instead of
  letting them accumulate across restarts. Previously only the `Index` scheme (and the `Date` scheme for same-day
  files) recovered existing files, so `Date` and `DateAndTime` files from earlier runs were never cleaned up. Recovered
  append-mode files are not removed when `overwrite_rolled_files` is set to `false`.
  ([#930](https://github.com/odygrd/quill/discussions/930))

## v11.1.0

- Fixed thread-local context duplication across shared libraries ([#890](https://github.com/odygrd/quill/issues/890))
- Added a `nullptr` check in macro-free log functions (`LogFunctions.h`) to allow calls with an uninitialized logger.
  Macro-based logging remains deliberately unchanged ([#894](https://github.com/odygrd/quill/issues/894))
- Suppress GCC false-positive warnings during LTO builds.
- Added backend worker poll loop hooks `backend_worker_on_poll_begin`/
  `backend_worker_on_poll_end` ([#897](https://github.com/odygrd/quill/issues/897))
- Added opt-in sequential thread IDs via `QUILL_USE_SEQUENTIAL_THREAD_ID` with
  `QUILL_DEFINE_SEQUENTIAL_THREAD_ID` ([#898](https://github.com/odygrd/quill/issues/898))

## v11.0.2

- Fixed UBSAN warning when logging empty `std::string_view` ([#885](https://github.com/odygrd/quill/issues/885))
- Updated `ConsoleSink` constructor to accept an optional `FileEventNotifier` parameter for consistency with other
  sinks ([#886](https://github.com/odygrd/quill/issues/886))

## v11.0.1

- Fix `BacktraceStorage` `index` reset to prevent `SIGSEGV` when using `LOG_BACKTRACE`

## v11.0.0

- Update bundled `libfmt` to `v12.1.0`
- Minor correction to `_last_sink_flush_time update` when `fflush()` fails
- Added retry logic and shared access handling for file open and rotation on Windows
- Use `::WriteFile` instead of `fwrite` to prevent `\r\r\n` line endings on Windows
- Avoid file descriptor leaks by setting `O_CLOEXEC` on Unix and `HANDLE_FLAG_INHERIT` on Windows
- Added `SimpleSetup.h` convenience header for trivial program cases to easily setup a logger. For example
   ```c++
    #include "quill/SimpleSetup.h"
    #include "quill/LogMacros.h"
  
    int main()
    {
      auto* logger = quill::simple_logger();
      LOG_INFO(logger, "Hello from {}!", "Quill");
  
      auto* logger2 = quill::simple_logger("test.log");
      LOG_INFO(logger2, "This message goes to a file");
    }
  ```
- Fixed argument forwarding when encoding user-defined types with `DeferredFormatCodec` or STL containers to properly
  handle rvalue references. For example, the following move-only type will now work correctly:
    ```c++
    class MoveOnlyType {
    public:
      MoveOnlyType(std::string name, std::string value, uint32_t count)
        : name(std::move(name)), value(std::move(value)), count(count) {}
      MoveOnlyType(MoveOnlyType&&) = default;
      MoveOnlyType(MoveOnlyType const&) = delete;
      std::string name;
      std::string value;
      uint32_t count;
    };

    template <>
    struct fmtquill::formatter<MoveOnlyType> {
      constexpr auto parse(format_parse_context& ctx) { return ctx.begin(); }
      auto format(MoveOnlyType const& obj, format_context& ctx) const {
        return fmtquill::format_to(ctx.out(), "MoveOnlyType(name: {}, value: {}, count: {})",
                                   obj.name, obj.value, obj.count);
      }
    };

    template <>
    struct quill::Codec<MoveOnlyType> : quill::DeferredFormatCodec<MoveOnlyType> {};

    MoveOnlyType obj{"Test", "Value1", 42};
    LOG_INFO(logger, "obj: {}", std::move(obj));  // Properly forwards and moves
    ```

## v10.2.0

- Added fuzzing tests to CI to catch memory and undefined behavior issues
- Fixed `PatternFormatter` automatic newline appending by making the suffix ('\n') configurable or optionally disabled
  via `PatternFormatterOptions`
- Fixed segmentation fault when `DirectFormatCodec` was used with enums
  types ([#848](https://github.com/odygrd/quill/issues/848))
- Fixed segmentation fault when `DirectFormatCodec` was used with STL containers of enums
- Fixed a compiler error when `LOG_DYNAMIC` is used with
  `QUILL_DISABLE_FILE_INFO` ([#847](https://github.com/odygrd/quill/issues/847))
- Fixed process ID capture in `BackendWorker` to support `fork()`
  correctly ([#860](https://github.com/odygrd/quill/issues/860))
- Fixed undefined behavior caused by passing `nullptr` to `memcpy` when encoding empty `std::vector`
- Updated `BackendOptions::check_printable_char` to allow tab (`\t`) and carriage return (`\r`) characters by
  default ([#856](https://github.com/odygrd/quill/issues/856))
- Increased `RdtscClock` resync lag thresholds to improve cross-system compatibility
- Added `QUILL_ENABLE_ASSERTIONS` CMake option and preprocessor flag to enable assertions in release builds
- Allow `RotatingSink` to rotate the file on creation with `rotation_on_creation()`
- Improved `SignalHandlerOptions` configurability by replacing hardcoded logger exclusion string with
  `excluded_logger_substrings` option
- Silence MSVC warnings (4324, 4996) in source code instead of CMake

## v10.1.0

- Fixed potential conflicts by adding unique prefixes to internal macro variables to prevent conflicts with user
  variable names in the same
  scope. ([#799](https://github.com/odygrd/quill/issues/799))
- Fixed potential `UBSan` warnings by adding overflow check when doubling resync interval in
  `RdtscClock::resync()` ([#809](https://github.com/odygrd/quill/issues/809))
- Minor improvements in `Utility::to_hex` function and `StringFromTime`
- Fixed an issue where `BackendWorker::_exit` was always executed during destruction, even when the backend thread had
  already stopped ([#815](https://github.com/odygrd/quill/issues/815))
- Fixed `RotatingFileSink` to correctly handle `FilenameAppendOption::StartDate`
  configuration ([#822](https://github.com/odygrd/quill/issues/822))
- Fixed unnecessary allocation caused by empty `std::vector` while `BackendWorker` is idle on
  Windows ([#827](https://github.com/odygrd/quill/issues/827))
- Fixed `FileSink::open_mode` string comparison for file mode flags
- Adjusted default `BackendOptions` values for broader system compatibility and typical usage patterns

## v10.0.1

- Fixed PatternFormatter test to work with any repository name instead of hardcoded
  `quill` ([#795](https://github.com/odygrd/quill/issues/795))
- Fixed Windows compiler warnings when clang-cl >= 19 is used

## v10.0.0

### New Features

- There is a new macro-free mode that allows logging without macros. You have two options: either
  `#include "quill/LogMacros.h"` or `#include "quill/LogFunctions.h"`. The macro mode still remains the recommended and
  main method for logging. The new macro-free log has higher overhead than using macros. To use the macro-free mode, for
  example:

  ```cpp
  quill::debug(logger, "A {} message with number {}", "test", 123);
  ```

  See macro-free mode documentation [here](https://quillcpp.readthedocs.io/en/latest/macro_free_mode.html) for details.

- Added `BinaryDataDeferredFormatCodec` for efficient binary data logging. This codec allows efficient logging of
  variable-sized binary data by copying the raw bytes on the hot path and deferring the formatting to the backend
  thread. This is particularly useful for logging binary protocol messages (like SBE or custom binary formats),
  network packets, and raw binary data without impacting application performance. See the
  example [sbe_logging](https://github.com/odygrd/quill/blob/master/examples/sbe_binary_data/sbe_logging.cpp) and
  [binary_protocol_logging](https://github.com/odygrd/quill/blob/master/examples/binary_protocol_logging.cpp)
  for details.
  For documentation, see [here](https://quillcpp.readthedocs.io/en/latest/binary_protocols.html).

- The immediate flush feature has been enhanced to support interval-based flushing and moved to runtime. This feature
  helps with debugging by ensuring log statements are flushed to the sink, blocking the caller
  thread. ([#660](https://github.com/odygrd/quill/issues/660))

- Added `source_location_path_strip_prefix` option in `PatternFormatterOptions` to customize the display of the
  `%(source_location)` attribute of `PatternFormatter`. When set, any paths that contain this prefix will have
  the prefix and everything before it stripped from the displayed path. For example, with prefix "projects",
  a source location like "/home/user/projects/app/main.cpp:5" would be displayed as "app/main.cpp:
  5". ([#772](https://github.com/odygrd/quill/issues/772))

- Added `source_location_remove_relative_paths` option in `PatternFormatterOptions` to remove relative path
  components from the `%(source_location)` attribute of `PatternFormatter`. When enabled, relative path
  components like "../" are processed and removed, simplifying paths from `__FILE__` which might contain
  relative paths like "../../../test/main.cpp". ([#778](https://github.com/odygrd/quill/issues/778))

- Added the `QUILL_DISABLE_FILE_INFO` preprocessor flag and CMake option.  
  This disables `__FILE__` and `__LINE__` information in log statements at compile time when location-related patterns
  (`%(file_name)`, `%(line_number)`, `%(short_source_location)`, `%(source_location)`)
  are not needed in the `PatternFormatter`. This removes embedded source path strings from built binaries from the
  security viewpoint.

- Added the `QUILL_DETAILED_FUNCTION_NAME` CMake option. When enabled, this option uses compiler-specific detailed
  function signatures (such as `__PRETTY_FUNCTION__` on GCC/Clang or `__FUNCSIG__` on MSVC) instead of the standard
  `__FUNCTION__` in log macros. This provides more complete function information, including return types, namespaces,
  and parameter types. This option is only relevant when `%(caller_function)` is used in the pattern
  formatter. ([#785](https://github.com/odygrd/quill/issues/785))

- Added `process_function_name` customisation point in `PatternFormatterOptions`. This function allows custom processing
  of the function signature before it's displayed in logs. This makes more sense to use when
  `QUILL_DETAILED_FUNCTION_NAME` is used. This provides flexibility to trim, format, or otherwise modify function
  signatures to improve readability in log output when using the `%(caller_function)`
  pattern. ([#785](https://github.com/odygrd/quill/issues/785))

- Added helper macros for easy logging of user-defined types. Two new macros are available in `quill/HelperMacros.h`:
  - `QUILL_LOGGABLE_DIRECT_FORMAT(Type)`: For types that contain pointers or have lifetime dependencies
  - `QUILL_LOGGABLE_DEFERRED_FORMAT(Type)`: For types that only contain value types and are safe to copy

  Note that these macros require you to provide either an `operator<<` for your type and they are just shortcuts to
  existing functionality. ([#777](https://github.com/odygrd/quill/issues/777))

  Example usage:
  ```cpp
  class User { /* ... */ };
  std::ostream& operator<<(std::ostream& os, User const& user) { /* ... */ }
  
  // For types with pointers - will format immediately
  QUILL_LOGGABLE_DIRECT_FORMAT(User)
  
  class Product { /* ... */ };
  std::ostream& operator<<(std::ostream& os, Product const& product) { /* ... */ }
  
  // For types with only value members - can format asynchronously
  QUILL_LOGGABLE_DEFERRED_FORMAT(Product)
  ```

### Improvements

- Internally, refactored how runtime metadata are handled for more flexibility, providing three macros for logging with
  runtime metadata:
  - `QUILL_LOG_RUNTIME_METADATA_DEEP` - Takes a deep copy of `fmt`, `file`, `function` and `tags`. Most flexible
    option, useful for forwarding logs from another logging library.
  - `QUILL_LOG_RUNTIME_METADATA_HYBRID` - Will take a deep copy of `fmt` and `tags` and will take `file` and
    `function` as reference. This is used for the new macro-free mode.
  - `QUILL_LOG_RUNTIME_METADATA_SHALLOW` - Will take everything as reference. This is used when logging with
    compile-time metadata and using, for example, a dynamic log-level such as `LOG_DYNAMIC`.

- When using a sink with overridden `PatternFormatterOptions`, the option `add_metadata_to_multi_line_logs` will now be
  correctly applied at the Sink level. Previously, this option was only available and effective at the Logger level
  `PatternFormatter`.

- When a Sink with override `PatternFormatterOptions` is used and if no other sink exists using the `Logger`
  `PatternFormatterOptions`, then the backend thread will no longer perform a redundant format log statement.

- When using a sink with overridden `PatternFormatterOptions`, the `log_statement` that is passed to the
  `Filter::filter()` will now be formatted based on the overridden options instead of using the `Logger`
  `PatternFormatterOptions`.

- Update bundled `libfmt` to `v11.2.0`

### API Changes

- If you were previously setting `QUILL_ENABLE_IMMEDIATE_FLUSH` to `1`, this functionality has been moved to runtime
  with more flexibility. Instead of using a boolean flag, you can now specify the flush interval by calling
  `logger->set_immediate_flush(flush_every_n_messages)` on each logger instance. Set it to `1` for per-message flushing,
  or to a higher value to flush after that many messages. Setting it to `0` disables
  flushing which is the default behaviour. `QUILL_ENABLE_IMMEDIATE_FLUSH` still exists as a compile-time preprocessor
  flag and is set to `1` by default. Setting `QUILL_ENABLE_IMMEDIATE_FLUSH 0` in the preprocessor will eliminate the
  `if` branch from the hot path and disable this feature entirely, regardless of the value passed to
  `set_immediate_flush(flush_every_n_messages)`.

- The `QUILL_LOG_RUNTIME_METADATA` macro requires `file`, `function` and `fmt` to be passed as `char const*` and
  `line_number` as `uint32_t`. This is a breaking change from the previous version.

## v9.0.3

- Add support for `void*` formatting ([#759](https://github.com/odygrd/quill/issues/759))
- Fix a bug in `RotatingJsonFileSink.h` where file size-based rotation wasn't triggering
  properly ([#767](https://github.com/odygrd/quill/issues/767))
- Fix false positive `-Wstringop-overread` warning in GCC ([#766](https://github.com/odygrd/quill/issues/766))

## v9.0.2

- Add missing namespace in `QUILL_LOG_RUNTIME_METADATA` ([#743](https://github.com/odygrd/quill/issues/743))

## v9.0.1

- Fix crash when `LOG_BACKTRACE` is used ([#744](https://github.com/odygrd/quill/issues/744))
- Add missing namespace in `QUILL_LOG_RUNTIME_METADATA` ([#743](https://github.com/odygrd/quill/issues/743))
- Check for `nullptr` `Logger*` before setting log level via `QUILL_LOG_LEVEL` environment
  variable ([#749](https://github.com/odygrd/quill/issues/749))
- Change default mode of `FileSink` `fopen` to `a` to avoid overwriting existing files

## v9.0.0

### API Changes

- Replaced the `bool huge_pages_enabled` flag in `FrontendOptions` with `quill::HugePagesPolicy huge_pages_policy` enum,
  allowing huge page allocation to be attempted with a fallback to normal pages if unavailable. If you are using a
  custom `FrontendOptions` type, you will need to update it to use the new
  flag. ([#707](https://github.com/odygrd/quill/issues/707))
- Previously, `QueueType::UnboundedDropping` and `QueueType::UnboundedBlocking` could grow up to 2 GB in size. This
  limit is now configurable via `FrontendOptions::unbounded_queue_max_capacity`, which defaults to 2 GB.
- `QueueType::UnboundedUnlimited` has been removed, as the same behavior can now be achieved by setting
  `FrontendOptions::unbounded_queue_max_capacity` to the maximum value.
- The `ConsoleSink` constructor now optionally accepts a `ConsoleSinkConfig`, similar to other sinks. If no
  `ConsoleSinkConfig` is provided, a default one is used, logging to `stdout` with `ColourMode::Automatic`. For example:
    ```c++
    Frontend::create_or_get_sink<ConsoleSink>("console_sink",
                                              []()
                                              {
                                                ConsoleSinkConfig config;
                                                config.set_colour_mode(ConsoleSinkConfig::ColourMode::Never);
                                                config.set_stream("stderr");
                                                return config;
                                              }());
    ```

### New Features

- The default log level for each `Logger` can now be configured using the environment variable `QUILL_LOG_LEVEL`.
  Supported values: `"tracel3"`, `"tracel2"`, `"tracel1"`, `"debug"`, `"info"`, `"notice"`, `"warning"`, `"error"`,
  `"critical"`, `"none"`. When set, the logger is initialized with the corresponding log level. If
  `logger->set_log_level(level)` is explicitly called in code, it will override the log level set via the environment
  variable.
- Added the `LOG_RUNTIME_METADATA(logger, log_level, file, line_number, function, fmt, ...)` macro.  
  This enables passing runtime metadata (such as file, line number, and function) along with a log message,  
  providing greater flexibility when forwarding logs from other logging
  libraries. ([#696](https://github.com/odygrd/quill/issues/696))

    ```c++
    LOG_RUNTIME_METADATA(logger, quill::LogLevel::Info, "main.cpp", 20, "foo()", "Hello number {}", 8);
    ```
- Added a runtime check to detect duplicate backend worker threads caused by inconsistent linkage  
  (e.g., mixing static and shared libraries). If needed, this check can be disabled using the  
  `check_backend_singleton_instance` flag in
  `BackendOptions`. ([#687](https://github.com/odygrd/quill/discussions/687#discussioncomment-12349621))
- Added the `QUILL_DISABLE_FUNCTION_NAME` preprocessor flag and CMake option.  
  This allows disabling `__FUNCTION__` in `LOG_*` macros when `%(caller_function)` is not used in `PatternFormatter`,  
  eliminating Clang-Tidy warnings when logging inside lambdas.
- It is now possible to override a logger's `PatternFormatter` on a per-sink basis. This allows the same logger to
  output different formats for different sinks. Previously, achieving this required creating a custom sink type, but
  this functionality is now built-in. See the
  example: [sink_formatter_override](https://github.com/odygrd/quill/blob/master/examples/sink_formatter_override.cpp).
- Added `Frontend::remove_logger_blocking(...)`, which blocks the caller thread until the specified logger is fully
  removed.
- Added `Frontend::shrink_thread_local_queue(capacity)` and `Frontend::get_thread_local_queue_capacity()`.
  These functions allow dynamic management of thread-local SPSC queues when using an unbounded queue configuration. They
  enable on-demand shrinking of a queue that has grown due to bursty logging, helping to reduce memory usage, although
  in typical scenarios they won't be required.
- Added the `SyslogSink`, which logs messages to the system's syslog.

    ```c++
    auto sink = quill::Frontend::create_or_get_sink<quill::SyslogSink>(
      "app", []()
      {
        quill::SyslogSinkConfig config;
        config.set_identifier("app");
        return config;
      }());
    ```
- Added the `SystemdSink`, which logs messages to systemd.

    ```c++
    auto sink = quill::Frontend::create_or_get_sink<quill::SystemdSink>(
      "app", []()
      {
        quill::SystemdSinkConfig config;
        config.set_identifier("app");
        return config;
      }());
    ```  
- Added the `AndroidSink`, which integrates with Android's logging system.

    ```c++
    auto sink = quill::Frontend::create_or_get_sink<quill::AndroidSink>(
      "s1", []()
      {
        quill::AndroidSinkConfig config;
        config.set_tag("app");
        config.set_format_message(true);
        return config;
      }());
    ```

### Improvements

- Updated bundled `libfmt` to `11.1.4`.
- When `add_metadata_to_multi_line_logs` in the `PatternFormatter` was set to false, fixed a bug where the last
  character of the log message was dropped and added protection for empty messages.
- Updated `LOG_EVERY_N` macros to log on the first occurrence (0th call) instead of waiting until the Nth call.
- Added a `nullptr` check for `char*` and `const char*` during encoding, ensuring the library handles `nullptr` values
  gracefully ([#735](https://github.com/odygrd/quill/discussions/735))
- The `CsvWriter` could previously be used with `RotatingFileSink` via the constructor that accepted  
  `std::shared_ptr<Sink>`, but rotated files did not include the CSV header.  
  This has now been improved—when using the new constructor that accepts `quill::RotatingFileSinkConfig`,  
  the CSV header is written at the start of each new rotated
  file. ([#700](https://github.com/odygrd/quill/discussions/700))

    ```c++
    quill::RotatingFileSinkConfig sink_config;
    sink_config.set_open_mode('w');
    sink_config.set_filename_append_option(FilenameAppendOption::None);
    sink_config.set_rotation_max_file_size(512);
    sink_config.set_rotation_naming_scheme(RotatingFileSinkConfig::RotationNamingScheme::Index);
    
    quill::CsvWriter<OrderCsvSchema, quill::FrontendOptions> csv_writer{"orders.csv", sink_config};
    for (size_t i = 0; i < 40; ++i)
    {
      csv_writer.append_row(132121122 + i, "AAPL", i, 100.1, "BUY");
    }
    ```
- When using `CsvWriter` with `open_mode == 'a'`, the header will no longer be rewritten if the file already exists.
- On Linux, setting a long backend thread name now truncates it instead of
  failing. ([#691](https://github.com/odygrd/quill/issues/691))
- Fixed BSD builds. ([#688](https://github.com/odygrd/quill/issues/688))
- Added adaptive termination for stable measurements in `rdtsc` calibration during init
- Fixed `QUILL_ATTRIBUTE_HOT` and `QUILL_ATTRIBUTE_COLD` clang detection
- CMake improvements: switched to range syntax for minimum required version and bumped minimum required CMake version to
  `3.12`. ([#686](https://github.com/odygrd/quill/issues/686))
- Correct the installation location of pkg-config files. They are now properly placed in `/usr/local/lib`.
  ([#715](https://github.com/odygrd/quill/issues/715))
- Removed deprecated `TriviallyCopyableTypeCodec`

## v8.2.0

- Added `DeferredFormatCodec` and `DirectFormatCodec` for easier logging of user-defined types and smoother migration
  from pre-`v4` versions. Previously, users had to define a custom `Codec` for every non-trivially copyable user-defined
  type they wanted to log.

   ```c++
   template <>
   struct quill::Codec<UserTypeA> : quill::DeferredFormatCodec<UserTypeA>
   {
   };
      
   template <>
   struct quill::Codec<UserTypeB> : quill::DirectFormatCodec<UserTypeB>
   {
   };
   ```

    - `DeferredFormatCodec` now supports both trivially and non-trivially copyable types:
        - For trivially copyable types, it behaves the same as `TriviallyCopyableTypeCodec`.
        - For non-trivially copyable types, it works similarly to pre-`v4` by taking a copy of the object using the copy
          constructor and placement new.
    - `DirectFormatCodec` formats the object immediately in the hot path, serving as a shortcut to explicitly formatting
      the object when logging.
    - For advanced use cases, a custom `Codec` can still be defined for finer control over encoding/decoding.

  See:
    - [DeferredFormatCodec Usage](https://github.com/odygrd/quill/blob/master/examples/user_defined_types_logging_deferred_format.cpp)
    - [DirectFormatCodec Usage](https://github.com/odygrd/quill/blob/master/examples/user_defined_types_logging_direct_format.cpp)
    - [Documentation](https://quillcpp.readthedocs.io/en/latest/recipes.html#logging-user-defined-types)

- Added codec support for C-style arrays of user-defined types in `std/Array.h`
- Fixed warnings: `-Wimplicit-int-float-conversion`, `-Wfloat-equal`, and `-Wdocumentation`.
- Marked `TriviallyCopyableTypeCodec` as deprecated. `DeferredFormatCodec` should be used instead, requiring no further
  changes.
- Raised minimum `CMake` required version from `3.8` to `3.10` to avoid deprecation warnings.

## v8.1.1

- Updated bazel `rules_cc` to `0.1.1` ([#664](https://github.com/odygrd/quill/issues/664))

## v8.1.0

- Updated bundled `libfmt` to `11.1.3`
- Suppressed clang-19 warning when building the tests with C++17. ([#646](https://github.com/odygrd/quill/issues/646))
- Fixed windows linkage error when shared library is used.
- Fixed redefinition of `struct fmt_detail::time_zone` error ([#649](https://github.com/odygrd/quill/issues/649))

## v8.0.0

- Unified `JsonFileSink.h` and `JsonConsoleSink.h` into a single header, `JsonSink.h`, with both classes now sharing a
  common implementation
- Users can now inherit from `JsonFileSink` or `JsonConsoleSink` and override the `generate_json_message(...)` function
  to implement their own custom JSON log formats
- Removed `JsonFileSinkConfig`. Please rename it to `FileSinkConfig`, which retains the same API and is fully
  compatible.
- Added `RotatingJsonFileSink`. Functions like `RotatingFileSink`, but specifically designed for rotating JSON log
  files. ([#637](https://github.com/odygrd/quill/issues/637))
- Simplified `ConsoleSink` by applying ANSI colour codes universally across all platforms, including Windows. The
  previous Windows-specific implementation has been removed. Note that `quill::ConsoleColours` has been replaced with
  `quill::ConsoleSink::Colours`, and `quill::ConsoleColours::ColourMode` has been renamed to
  `quill::ConsoleSink::ColourMode`.
- Changed class member visibility in `FileSink`, `JsonSink`, and `RotatingSink` from private to protected, enabling
  easier customization through inheritance for user-defined implementations.
- Added a new `sink_min_flush_interval` option in `BackendOptions`, which specifies the minimum time interval (in
  milliseconds) before the backend thread flushes the output buffers calling `flush_sink()` for all sinks, with a
  default value of 200ms; The backend thread ensures sinks aren't flushed more frequently than this interval, while
  explicit calls to `logger->flush_log()` trigger an immediate flush, and flushing may occur less frequently if the
  backend thread is busy, with this setting applying globally to all
  sinks. Setting this value to 0 disables the feature. ([#641](https://github.com/odygrd/quill/issues/641))
- Updated bundled `libfmt` to `11.1.2`
- Added a `StopWatch` utility for easy logging of elapsed time. It can log the time elapsed since construction in
  various formats. You can use either `quill::StopWatchTsc` for high-resolution TSC-based timing or
  `quill::StopWatchChrono` for standard std::chrono-based timing. ([#640](https://github.com/odygrd/quill/issues/640))

  For example:
  ```c++
    #include "quill/StopWatch.h"

    quill::StopWatchTsc swt;
    std::this_thread::sleep_for(std::chrono::seconds(1));
    LOG_INFO(logger, "After 1s, elapsed: {:.6}s", swt); // => After 1s, elapsed: 1.00849s
    std::this_thread::sleep_for(std::chrono::milliseconds(500));
    LOG_INFO(logger, "After 500ms, elapsed: {}s", swt); // => After 500ms, elapsed: 1.521880274s
    LOG_INFO(logger, "elapsed: {}", swt.elapsed_as<std::chrono::nanoseconds>()); // => elapsed: 1521807324ns
  ```
- Suppress `-Wredundant-decls` warning in GCC builds.
- Remove `-Wno-gnu-zero-variadic-macro-arguments` for GCC in CMake.

## v7.5.0

- In previous versions, logging on Windows automatically included `windows.h` in all components. The frontend will no
  longer include `windows.h`. By following the recommended usage example
  provided [here](https://github.com/odygrd/quill/blob/master/examples/recommended_usage/recommended_usage.cpp) as
  guidance, you can create a wrapper library around Quill for the backend, allowing you to
  log on Windows without including `windows.h` in the frontend or main
  program. ([#618](https://github.com/odygrd/quill/issues/618))

- The `LOG_LEVEL_LIMIT` time-based rate-limiting macros now log the count of how many times a message would be logged
  when throttled. For example, a log message may appear as `A log message with number 123 (21x)` to indicate that the
  message would have been logged 21 times. ([#616](https://github.com/odygrd/quill/issues/616))

- New macros `LOG_LEVEL_LIMIT_EVERY_N` have been added, allowing for count-based rate limiting and giving developers
  greater control over logging frequency. ([#616](https://github.com/odygrd/quill/issues/616))

- Renamed `PACKED` used in `libfmt` to `QUILLPACKED` to avoid naming
  collisions. ([#620](https://github.com/odygrd/quill/issues/620))

- The `set_thread_name` function has been fixed to provide accurate error reporting, ensuring that the correct error
  message is displayed in the event of a failure.

## v7.4.0

- Fixed a build issue when compiling with `-fno-rtti`. This ensures compatibility with projects that disable
  `RTTI`. ([#604](https://github.com/odygrd/quill/issues/604))
- Fixed an incorrectly triggered assertion in debug builds when `BackendOptions::log_timestamp_ordering_grace_period` is
  set to 0 ([#605](https://github.com/odygrd/quill/issues/605))
- Fixed a compile-time error in `CsvWriter` that occurred when passing a custom `FrontendOptions` type as a template
  parameter. ([#609](https://github.com/odygrd/quill/issues/609))
- Added accessors to `Logger` for sinks, user clock source, clock source type, and pattern formatter options that can be
  used to create another `Logger` with similar configuration.
- Added `ConsoleColours::ColourMode` to `ConsoleSink`, allowing colors to be explicitly forced or conditionally enabled
  based on the environment. Previously, colors were only conditionally
  enabled. ([#611](https://github.com/odygrd/quill/issues/611)).

  For example:
  ```cpp
    quill::Frontend::create_or_get_sink<quill::ConsoleSink>(
      "sink_id_1", quill::ConsoleColours::ColourMode::Automatic);
   ```

## v7.3.0

- Added the option to explicitly specify the `Logger` used by the built-in `SignalHandler` for logging errors during
  application crashes. ([#590](https://github.com/odygrd/quill/issues/590))
- Prevented error logs from the `SignalHandler` from being output to CSV files when a `CsvWriter` is in
  use. ([#588](https://github.com/odygrd/quill/issues/588))
- Introduced `SignalHandlerOptions` to simplify and unify the API. `Backend::start_with_signal_handler` is now
  deprecated, replaced by a new `Backend::start` overload that accepts `SignalHandlerOptions` for enabling signal
  handling.
- Added a new `create_or_get_logger` overload that accepts a `std::vector<std::shared_ptr<Sink>>`, improving flexibility
  by allowing a variable number of sinks to be passed at runtime when creating a logger.
- Added a new overload to `create_or_get_logger` to create a logger that inherits configuration options from a specified
  logger. ([#596](https://github.com/odygrd/quill/issues/596))
- Implemented a workaround to resolve false positive warnings from `clang-tidy` on Windows.

## v7.2.2

- Fixed race condition during DLL unload by ensuring safe cleanup of `ThreadContext` when
  calling `flush_log()` ([#586](https://github.com/odygrd/quill/issues/586))

## v7.2.1

- Fixed an unused variable warning treated as an error on MSVC.

## v7.2.0

**Bug Fixes:**

- Fixed compile error in `BackendTscClock` ([#577](https://github.com/odygrd/quill/issues/577))
- Added a missing header include in `TriviallyCopyableCodec.h`. ([#560](https://github.com/odygrd/quill/issues/560))
- Fixed incorrect log level short codes introduced in v7 after adding the new log level `NOTICE`. Using
  `%(log_level_short_code)` in the pattern formatter could incorrectly map `LOG_ERROR` to `"C"` and LOG_WARNING
  to `"E"`. ([#564](https://github.com/odygrd/quill/issues/564))
- Fixed an overflow issue when logging more than `uint32_t::max()` bytes in a single log message. For example,
  attempting to log `std::string s(std::numeric_limits<uint32_t>::max(), 'a');` would previously cause a crash.

**Improvements:**

- Optimised dynamic log level handling and size calculation for fundamental types, `std::string` and `std::
  string_view` on the hot path.
- Several enhancements to the backend worker thread, resulting in an overall 10% backend throughput increase.
  Key optimizations include the simplification of `TransitEventBuffer`, reducing the memory footprint of `TransitEvent`,
  introducing support for custom buffer sizes in file streams and tuning `transit_events_soft_limit`
  and `transit_events_hard_limit` default values
- Improved readability of queue allocation notification messages. Capacities are now displayed in KiB,
  e.g.,
  `20:59:25 Quill INFO: Allocated a new SPSC queue with a capacity of 1024 KB (previously 512 KB) from thread 31158`.

**New Features:**

- Introduced support for custom buffer sizes in file streams for `FileSink` and `RotatingFileSink`. Buffer size is
  now configurable via `FileSinkConfig::set_write_buffer_size(size_value)` with a default of 64 KB.
- Added an optional `fsync` interval to control the minimum time between consecutive `fsync` calls, reducing disk wear
  from frequent fsync operations. This option is only applicable when `fsync` is
  enabled. ([#557](https://github.com/odygrd/quill/issues/557))
- Implemented support for appending a custom timestamp format to log filenames via `StartCustomTimestampFormat`.
  Example usage:
  ```cpp
  auto file_sink = quill::Frontend::create_or_get_sink<quill::FileSink>("logfile.log", []()
  {
    quill::FileSinkConfig cfg;
    cfg.set_filename_append_option(quill::FilenameAppendOption::StartCustomTimestampFormat, "%m%d");
    return cfg;
  }());
  ```
  This will create a log file named `logfile0919.log`, where `0919` represents the month and day.
- When using `%(named_args)` in the pattern formatter or logging in JSON format, extra
  arguments without key names are now included in JSON output with keys corresponding to their positional indexes.
  This allows additional details to be included in the JSON while keeping the log message clean. For
  example ([#563](https://github.com/odygrd/quill/discussions/563)):
  ```cpp
  LOG_INFO(hybrid_logger, "Operation {name} completed with code {code}", "Update", 123, "Data synced successfully");
  ```
  This will output:
  ```
  Operation Update completed with code 123
  ```
  And the corresponding JSON will be:
  ```
  {"timestamp":"1726582319816776867","file_name":"json_file_logging.cpp","line":"71","thread_id":"25462","logger":"hybrid_logger","log_level":"INFO","message":"Operation {name} completed with code {code}","name":"Update","code":"123","_2":"Data synced successfully"}
  ```

## v7.1.0

- Fixed crash when using `QueueType::BoundedDropping` or `QueueType::UnboundedDropping` after a message
  drops. ([#553](https://github.com/odygrd/quill/issues/553))
- Improved performance of `ForwardList` decoding.
- Corrected reported dropped message count; previously, log flush attempts were incorrectly included.
- Removed leftover files after running some unit tests.
- Stabilized regression tests.
- Suppressed false-positive `-Wstringop-overflow` warnings (e.g., with GCC 13).
- Fixed MinGW build and added MinGW builds to GitHub Actions.

## v7.0.0

- Simplified the log tags API. The `Tags` class has been removed. You now pass a `char const*` directly to the macros.
  Additionally, macros previously named `WITH_TAGS` have been renamed to `_TAGS`. For example, `LOG_INFO_WITH_TAGS` is
  now `LOG_INFO_TAGS`.
- Renamed `backend_cpu_affinity` to `cpu_affinity` in `BackendOptions` to improve consistency.
- Simplified project structure by removing the extra quill directory and made minor CMake improvements; `include/quill`
  is now directly in the root.
- Added support for `std::string` with custom allocator. ([#524](https://github.com/odygrd/quill/issues/524))
- Added a new log level `NOTICE`, for capturing significant events that aren't errors or warnings. It fits
  between `INFO` and `WARNING` for logging important runtime events that require
  attention. ([#526](https://github.com/odygrd/quill/pull/526))
- Enhanced static assert error message for unsupported codecs, providing clearer guidance for STL and user-defined
  types.
- Improved frontend performance by caching the `ThreadContext` pointer in `Logger` class to avoid repeated function
  calls. On Linux, this is now further optimised with `__thread` for thread-local storage, while other platforms still
  use `thread_local`.
- Minor performance enhancement in the frontend by replacing `std::vector<size_t>` with an `InlinedVector<uint32_t, 12>`
  for caching sizes (e.g. string arguments).
- Fixed order of evaluation for `Codec::pair<T1,T2>::compute_encoded_size()` to prevent side effects observed on MSVC
- Introduced the `add_metadata_to_multi_line_logs` option in `PatternFormatter`. This option, now enabled by default,
  appends metadata such as timestamps and log levels to every line of multiline log entries, ensuring consistent log
  output. To restore the previous behavior, set this option to false when creating a `Logger`
  using `Frontend::create_or_get_logger(...)`. Note that this option is ignored when logging JSON using named arguments
  in the format message. ([#534](https://github.com/odygrd/quill/pull/534))
- `JSON` sinks now automatically remove any `\n` characters from format messages, ensuring the emission of valid `JSON`
  messages even when `\n` is present in the format.
- Replaced `static` variables with `static constexpr` in the `ConsoleColours` class.
- Fixed compiler errors in a few rarely used macros. Added a comprehensive test for all macros to prevent similar issues
  in the future.
- Expanded terminal list for color detection in console applications on Linux
- Fixed an issue where `char*` and `char[]` types could be incorrectly selected by the Codec template in `Array.h`
- The library no longer defines `__STDC_WANT_LIB_EXT1__`, as the bounds-checking functions from the extensions are no
  longer needed.
- `StringFromTime` constructor no longer relies on the system's current time, improving performance in simulations where
  timestamps differ from system time. ([#541](https://github.com/odygrd/quill/issues/541))
- The `Frontend::create_or_get_logger(...)` function now accepts a `PatternFormatterOptions` parameter, simplifying the
  API. This is a breaking change. To migrate quickly, wrap the existing formatting parameters in a
  `PatternFormatterOptions` object.

  **Before:**
  ```c++
    quill::Logger* logger =
      quill::Frontend::create_or_get_logger("root", std::move(file_sink),
                                            "%(time) [%(thread_id)] %(short_source_location:<28) "
                                            "LOG_%(log_level:<9) %(logger:<12) %(message)",
                                            "%H:%M:%S.%Qns", quill::Timezone::GmtTime);
  ```

  **After:**

  ```c++
    quill::Logger* logger =
      quill::Frontend::create_or_get_logger("root", std::move(file_sink), quill::PatternFormatterOptions {
                                            "%(time) [%(thread_id)] %(short_source_location:<28) "
                                            "LOG_%(log_level:<9) %(logger:<12) %(message)",
                                            "%H:%M:%S.%Qns", quill::Timezone::GmtTime});
  ```

## v6.1.2

- Fix pkg-config file on windows

## v6.1.1

- Fix pkg-config file

## v6.1.0

- Fix various compiler warnings
- Minor serialisation improvements in `Array.h` and `Chrono.h`
- Introduced `Backend::acquire_manual_backend_worker()` as an advanced feature, enabling users to manage the backend
  worker on a custom thread. This feature is intended for advanced use cases where greater control over threading is
  required. ([#519](https://github.com/odygrd/quill/issues/519))
- Add new `CsvWriter` utility class for asynchronous CSV file writing. For example:
  ```c++
  #include "quill/Backend.h"
  #include "quill/core/FrontendOptions.h"
  #include "quill/CsvWriter.h"
  
  struct OrderCsvSchema
  {
    static constexpr char const* header = "order_id,symbol,quantity,price,side";
    static constexpr char const* format = "{},{},{},{:.2f},{}";
  };
  
  int main()
  {
    quill::BackendOptions backend_options;
    quill::Backend::start(backend_options);
    
    quill::CsvWriter<OrderCsvSchema, quill::FrontendOptions> csv_writer {"orders.csv"};
    csv_writer.append_row(13212123, "AAPL", 100, 210.32321, "BUY");
    csv_writer.append_row(132121123, "META", 300, 478.32321, "SELL");
    csv_writer.append_row(13212123, "AAPL", 120, 210.42321, "BUY");
  }
  ```

## v6.0.0

- Added a [Cheat Sheet](https://quillcpp.readthedocs.io/en/latest/recipes.html) to help users get the most out of
  the logging library

- Removed `ArgSizeCalculator<>`, `Encoder<>`, and `Decoder<>` classes. These have been consolidated into a
  single `Codec` class. Users who wish to pass user-defined objects should now specialize this single `Codec` class
  instead of managing three separate classes. For guidance, please refer to the updated advanced example

- Added `TriviallyCopyableCodec.h` to facilitate serialization for trivially copyable user-defined types. For example

  ```c++
    struct TCStruct
    {
      int a;
      double b;
      char c[12];
      
      friend std::ostream& operator<<(std::ostream& os, TCStruct const& arg)
      {
        os << "a: " << arg.a << ", b: " << arg.b << ", c: " << arg.c;
        return os;
      }
    };
    
    template <>
    struct fmtquill::formatter<TCStruct> : fmtquill::ostream_formatter
    {
    };
    
    template <>
    struct quill::Codec<TCStruct> : quill::TriviallyCopyableTypeCodec<TCStruct>
    {
    };
    
    int main()
    {
      // init code ...
      
      TCStruct tc;
      tc.a = 123;
      tc.b = 321;
      tc.c[0] = '\0';
      LOG_INFO(logger, "{}", tc);
    }
  ```

- Added support for passing arithmetic or enum c style arrays when `std/Array.h` is included. For example

  ```c++
    #include "quill/std/Array.h"
  
    int a[6] = {123, 456};
    LOG_INFO(logger, "a {}", a);
  ```

- Added support for `void const*` formatting. For example

  ```c++
      int a = 123;
      int* b = &a;
      LOG_INFO(logger, "{}", fmt::ptr(b));
  ```

- Added support for formatting `std::chrono::time_point` and `std::chrono::duration` with the inclusion
  of `quill/std/Chrono.h`

   ```c++
   #include "quill/std/Chrono.h"
  
   std::chrono::system_clock::time_point now = std::chrono::system_clock::now();
   LOG_INFO(logger, "time is {}", now);
   ```

- Removed unused method from `ConsoleSink`

## v5.1.0

- Fix unit tests on FreeBSD ([#496](https://github.com/odygrd/quill/issues/496))
- Resolved unused variable warning on MSVC.
- Updated CMake to avoid adding `-fno-exceptions` to the entire target
  when `QUILL_NO_EXCEPTIONS=ON` ([#499](https://github.com/odygrd/quill/issues/499))
- Fix an issue where timestamps were incorrectly calculated when using `quill::Timezone::LocalTime`. This bug affected
  timezones that did not have an exact hour difference from UTC, leading to incorrect timestamp
  calculations. ([#498](https://github.com/odygrd/quill/issues/498))
- The newline character `\n` is now considered printable by default and will no longer be sanitized. Users can now
  include new lines in their logs directly. In versions `4.4.1` and earlier, `\n` was not sanitized, and this behavior
  is restored in this update, eliminating the need for a custom `check_printable_char` function in `BackendOptions`.
- On Windows, when colors are enabled in `ConsoleSink`, `GetConsoleScreenBufferInfo` may fail in the debug console.
  Previously, this would result in an error being displayed but no logs being written. This issue is now resolved: the
  error is reported once, and logs will be written to the console without colors.
- Improved performance of `StringFromTime` and `TimestampFormatter` used by the backend worker thread.
- Replaced `std::mutex` with a spinlock, resulting in minor performance improvement for backend worker. This change
  also avoids including `<mutex>` in the frontend, particularly when following the
  [recommended_usage](https://github.com/odygrd/quill/blob/master/examples/recommended_usage/recommended_usage.cpp)
  example
- Update bundled `libfmt` to `11.0.2`

## v5.0.0

- Fix build failure on Windows Arm64 ([#485](https://github.com/odygrd/quill/issues/485))
- Previously, wide string support was included in `Codec.h`. Wide string functionality has now been moved to a separate
  header file, `WideStrings.h`. On Windows, logging wide strings now requires the inclusion
  of `quill/std/WideStrings.h`.
- Added `QUILL_IMMEDIATE_FLUSH` preprocessor variable. This variable can be defined before including `LogMacros.h` or
  passed as a compiler flag. When `QUILL_IMMEDIATE_FLUSH` is defined, the library will flush the log on each log
  statement. This causes the caller thread to wait for the log to be processed and written to the log file by the
  backend thread before continuing, significantly impacting performance. This feature is useful for debugging the
  application when synchronized logs are required. ([#488](https://github.com/odygrd/quill/issues/488))
- Introduced `log_level_descriptions` and `log_level_short_codes` in `BackendOptions` to allow customization
  of `LogLevel` descriptions and short codes, replacing previously hardcoded values. This enhancement enables users to
  define their own descriptions and short codes for each log level. For instance, instead of displaying `LOG_WARNING`,
  it can now be configured to show `LOG_WARN`. ([#489](https://github.com/odygrd/quill/issues/489))

    ```c++  
    quill::BackendOptions backend_options;
    backend_options.log_level_descriptions[static_cast<uint32_t>(quill::LogLevel::Warning)] = "WARN";
    quill::Backend::start(backend_options);
    ```

- Introduced `LOGV_LEVEL`, `LOGV_LEVEL_LIMIT`, and `LOGV_LEVEL_WITH_TAGS` macros. These new macros simplify logging by
  automatically printing variable names and values without explicitly specifying each variable name or using `{}`
  placeholders in the format string. Each macro can handle up to 26 arguments. The format string is concatenated at
  compile time, there is no runtime overhead for using these macros. For example:

  ```c++
    int a = 123;
    double b = 3.17;
    LOGV_INFO(logger, "A message with two variables", a, b)
  ```
  outputs `A message with two variables [a: 123, b: 3.17]`

- Introduced `LOGJ_LEVEL`, `LOGJ_LEVEL_LIMIT`, and `LOGJ_LEVEL_WITH_TAGS` macros. These new macros simplify JSON logging
  by automatically embedding the name of each passed variable as a named argument in the format string. Each macro can
  handle up to 26 arguments. The format string is concatenated at compile time, there is no runtime overhead for using
  these macros. For example:

  ```c++
    int var_a = 123;
    std::string var_b = "test";
    LOGJ_INFO(logger, "A json message", var_a, var_b);
  ```
  outputs `{"log_level":"INFO","message":"A json message {var_a}, {var_b}","var_a":"123","var_b":"test"}`

- Enhanced the `filter` function to also receive the formatted `log_message` alongside the log_statement, enabling the
  comparison and filtering of `log_message` while disregarding elements like timestamps from the
  full `log_statement`. ([#493](https://github.com/odygrd/quill/issues/493))

- Renamed `log_message` to `log_statement` and `should_log_message` to `should_log_statement` in `Logger`
- Replaced `%(log_level_id)` with `%(log_level_short_code)` in the `PatternFormatter`.

- Fix a `CMakeLists` error for old `CMake` versions prior
  to `3.19`. ([#491](https://github.com/odygrd/quill/issues/491))

## v4.5.0

- The backend now automatically sanitizes non-printable characters in log messages by converting them to
  their hexadecimal representation. This feature ensures logs contain only safe, readable characters. You can customize
  or disable this feature through the backend options by modifying the `check_printable_char` callback
  in `BackendOptions`.

  ```c++  
  std::function<bool(char c)> check_printable_char = [](char c) { return c >= ' ' && c <= '~'; };
  ```

- Added `StringRef`, a utility for passing string arguments by reference without copying. Suitable for string literals
  or immutable strings with a guaranteed persistent lifetime. For example

  ```c++  
  #include "quill/StringRef.h"
  
  static constexpr std::string_view sv {"string_view"};
  LOG_INFO(logger, "{} {}", quill::utility::StringRef{sv}, quill::utility::StringRef{"string_literal"});
  ```

- Renamed `write_log_message` to `write_log` in `Sink`. The formatted `log_message` and `process_id` are now also
  provided. This enhancement supports use cases where the formatted `log_statement` passed to the `Sink` can be ignored
  and overwritten with a custom format, allowing a single `Logger` to output different formats to various Sinks.
  ([#476](https://github.com/odygrd/quill/issues/476))

- Fixed a bug in JSON logging where previously cached named arguments could erroneously append to subsequent log
  statements. ([#482](https://github.com/odygrd/quill/issues/482))

## v4.4.1

- Fixed multiple definitions of `quill::detail::get_error_message` ([#469](https://github.com/odygrd/quill/issues/469))
- Fixed an issue causing a `SIGABRT` when creating directories with a symlink folder path using GCC versions 8 or
  9 ([#468](https://github.com/odygrd/quill/issues/468))
- Added an assertion to prevent the use of custom `FrontendOptions` together with
  default `FrontendOptions` ([#453](https://github.com/odygrd/quill/issues/453))

## v4.4.0

- Introduced `log_timestamp_ordering_grace_period parameter`, replacing `enable_strict_log_timestamp_order` in
  `BackendOptions`. Enables strict timestamp ordering with configurable grace period.
- Fixed an issue where symbols were not properly exported with hidden visibility when compiling as a shared
  library. ([#463](https://github.com/odygrd/quill/issues/463))
- Move version info into quill namespace ([#465](https://github.com/odygrd/quill/issues/465))
- Upstreamed `Meson` build integration. See details [here](https://github.com/odygrd/quill?tab=readme-ov-file#meson)
- Upstreamed `Bazel` build integration. See details [here](https://github.com/odygrd/quill?tab=readme-ov-file#bazel)

## v4.3.0

- Refactored `BacktraceStorage` to simplify the code.
- Fixed multiple definitions of `on_alarm` in `SignalHandler.h`
- Fixed a bug in the backend thread where `flush()` and `run_periodic_tasks()` were skipped for certain sinks. All sinks
  are now correctly processed.

## v4.2.1

- Added `-Wno-gnu-zero-variadic-macro-arguments` as an interface compiler flag in CMake

## v4.2.0

- Fixed the compile-time exclusion of log levels. Renamed the `QUILL_COMPILE_OUT_LOG_LEVEL` preprocessor
  flag to `QUILL_COMPILE_ACTIVE_LOG_LEVEL`.
- Fixed build error when `UnboundedDropping` queue is used.
- Fixed a bug introduced in `v4.1.0`, which resulted in messages being logged out of order when
  the `transit_events_soft_limit` was reached. Additionally, this issue affected the behavior of `flush_log()`,
  prematurely unblocking the thread before all messages were flushed.
- Fixed `-Wno-unused-parameter` and `-Wdocumentation` warnings.
- Improved backend worker `_exit()` functionality and reduced code duplication in other areas of the backend worker
  code.
- Added `signal_handler_timeout_seconds` parameter, which controls the timeout duration for the signal handler. Only
  available on Linux platforms.
- Added `sleep_duration_ns` parameter to the `flush_log(...)` function. This parameter specifies the duration in
  nanoseconds to sleep between retries between checks for the flush completion and when a blocking queue is used,
  and it is full. The default sleep duration is 100 nanoseconds, but users can now customize this duration according to
  their needs. If a zero sleep duration is passed, the thread might yield instead.
- Removed uses of `std::this_thread::sleep_for(...)`, `std::string`, `std::vector` in the signal handler when waiting
  for
  the log to be flushed.

## v4.1.0

- Following the transition from a compiled to a header-only library, the `target_compile_options` previously applied to
  the compiled library were mistakenly propagated to all programs linking against the header-only library.
  This issue is now fixed by removing those flags and explicitly adding them to tests and examples. As a result,
  executable targets no longer inherit flags from the library.
- Removed unnecessary template specializations and merged their logic into the primary template
  for `ArgSizeCalculator`, `Encoder`, and `Decoder` using if constexpr.
- Eliminated `<functional>` header dependency in the frontend
- Replaced `%(structured_keys)` with `%(named_args)` in the `PatternFormatter`. This change now appends the
  entire key-value pair of named args to the message, not just the names.
- Relocated certain classes to the `detail` namespace
- Replaced `sprintf` with `snprintf` to fix macOS warning.
- Reviewed and removed gcc cold attribute from a few functions.
- Minor backend thread optimisations when logging c style strings or char arrays
- Improved backend thread variable and function names and fixed a bug for an edge case when the transit event hard limit
  is reached

## v4.0.0

This version represents a major revamp of the library, aiming to simplify and modernize it, resulting in the removal
of a few features. Please read through the changes carefully before upgrading, as it is not backwards compatible with
previous versions and some effort will be required to migrate.

I understand that these changes may inconvenience some existing users. However, they have been made with good
intentions, aiming to improve and refine the logging library. This involved significant effort and dedication.

Bug fixes and releases for `v3` will continue to be supported under the `v3.x.x` branch.

#### Comparison

- This version significantly improves compile times. Taking a look at some compiler profiling for a `Release` build with
  clang 15, we can see the difference. Below are the two compiler flamegraphs for building the `recommended_usage`
  example from the new version and the `wrapper_lib` example from the previous version.

The below flamegraph shows the difference in included headers between the two versions

| Version |                                                          Compiler FlameGraph                                                           |
|---------|:--------------------------------------------------------------------------------------------------------------------------------------:|
| v4.0.0  | ![quill_v4_compiler_profile.speedscope.png](https://github.com/odygrd/quill/blob/master/docs/quill_v4_compiler_profile.speedscope.png) |
| v3.8.0  | ![quill_v3_compiler_profile.speedscope.png](https://github.com/odygrd/quill/blob/master/docs/quill_v3_compiler_profile.speedscope.png) |

A new compiler benchmark has been introduced. A Python script generates 2000 distinct log statements with various
arguments. You can find the
benchmark [here](https://github.com/odygrd/quill/blob/master/benchmarks/compile_time/compile_time_bench.cpp).
Compilation now takes only about 30 seconds, whereas the previous version required over 4 minutes.

| Version |                                                         Compiler FlameGraph                                                          |
|---------|:------------------------------------------------------------------------------------------------------------------------------------:|
| v4.0.0  |  ![quill_v4_compiler_bench.speedscope.png](https://github.com/odygrd/quill/blob/master/docs/quill_v4_compiler_bench.speedscope.png)  |
| v3.8.0  | ![quill_v3_compiler_bench.speedscope.png](https://github.com/odygrd/quill/blob/master/docs/quill_v4_compiler_profile.speedscope.png) |

- Minor increase in backend thread throughput compared to the previous version.

| Version |                                 Backend Throughput                                 |
|---------|:----------------------------------------------------------------------------------:|
| v4.0.0  | 4.56 million msgs/sec average, total time elapsed: 876 ms for 4000000 log messages |
| v3.8.0  | 4.39 million msgs/sec average, total time elapsed: 910 ms for 4000000 log messages |

- Significant boost in hot path latency when logging complex types such as `std::vector`.
  The performance remains consistent when logging only primitive types or strings in both versions. Refer
  [here](https://github.com/odygrd/quill?tab=readme-ov-file#performance) for updated and detailed benchmarks.

#### Changes

- **Improved compile times**

The library has been restructured to minimize the number of required headers. Refactoring efforts have focused on
decoupling the frontend from the backend, resulting in reduced dependencies. Accessing the frontend logging functions
now does not demand inclusion of any backend logic components.

     "quill/Backend.h" - It can be included once to start the backend logging thread, typically in main.cpp 
                         or in a wrapper library.
     
     "quill/Frontend.h"` - Used to create or obtain a `Logger*` or a `Sink`. It can be included in limited 
                           files, since an obtained `Logger*` has pointer stability and can be passed around.
     
     "quill/Logger.h", "quill/LogMacros.h" - These two files are the only ones needed for logging and will have 
                                             to be included in every file that requires logging functionality.

- **Backend formatting for user-defined and standard library types**

One of the significant changes lies in the support for formatting both user-defined and standard library types.
Previously, the backend thread handled the formatting of these types sent by the frontend. It involved making a copy for
any object passed to the `LOG_` macros as an argument using the copy constructor of a complex type instead of directly
serializing the data to the SPSC queue. While this method facilitated logging copy-constructible user-defined types with
ease, it also posed numerous challenges for asynchronous logging:

- Error-Prone Asynchronous Logging: Copying and formatting user-defined types on the backend thread in an
  asynchronous logging setup could lead to errors. Previous versions attempted to address this issue with type
  trait checks, which incurred additional template instantiations and compile times.
- Uncertainty in Type Verification: It is challenging to confidently verify types, as some trivially copiable
  types, such as `struct A { int* m; }`, could still lead to issues due to potential modifications by the user
  before formatting.
- Hidden Performance Penalties: Logging non-trivially copiable types could introduce hidden cache coherence
  performance penalties due to memory allocations and deallocations across threads. For instance,
  consider `std::vector<int>` passed as a log argument. The vector is emplaced into the SPSC queue by the frontend,
  invoking the copy constructor dynamically allocating memory as the only members copied to SPSC queue
  are `size`, `capacity`, and `data*`. The backend thread reads the object, formats it, and then invokes the destructor,
  which in turn synchronizes the
  freed memory back to the frontend.

Additionally, after years of professional use and based on experience, it has been observed that user-defined types
are often logged during program initialization, with fewer occurrences on the hot path where mostly built-in types are
logged. In such scenarios, the overhead of string formatting on the frontend during initialization is not an issue.

In this new version, the use of the copy constructor for emplacing objects in the queue has been abandoned. Only POD
types are copied, ensuring that only raw, tangible data is handled without any underlying pointers pointing to other
memory locations. The only exception to this are the pointers to `Metadata`, `LoggerBase` and `DecodeFunction`
that are passed internally for each log message. Log arguments sent from the frontend must undergo
serialization beforehand. While this approach resolves the above issues, it does introduce more complexity when
dealing with user-defined or standard library types.

Built-in types and strings are logged by default, with the formatting being offloaded to the backend. Additionally,
there is built-in support for most standard library types, which can also be directly passed to the logger by
including the relevant header from `quill/std`.

The recommendation for user-defined types is to format them into strings before passing them to the `LOG_` macros using
your preferred method. You can find an example of
this [here](https://github.com/odygrd/quill/blob/master/examples/user_defined_types_logging.cpp).

It's also possible to extend the library by providing template specializations to serialize the user-defined types
and offload their formatting to the backend. However, this approach should only be pursued if you cannot tolerate the
formatting overhead in that part of your program. For further guidance, refer
to [this example](https://github.com/odygrd/quill/blob/master/examples/advanced/advanced.cpp).

- **Header-Only library**

The library is now header-only. This change simplifies exporting the library as a C++ module in the future. See
[here](https://github.com/odygrd/quill/blob/master/examples/recommended_usage/recommended_usage.cpp) on how to build a
wrapper static library which includes the backend and will minimise the compile times.

- **Preprocessor flags moved to template parameters**

Most preprocessor flags have been moved to template parameters, with only a few remaining as `CMake` options. This
change simplifies exporting the library as a C++ module in the future.

- **Renamed Handlers to Sinks**

To enhance clarity, handlers have been renamed to sinks.

- **PatternFormatter moved to Logger**

The `PatternFormatter` has been relocated from `Sink` to `Logger`, enabling a logger object to log in a specific
format. This allows for different formats within the same output file, a feature not previously possible.

- **Split Configuration**

The configuration settings have been divided into `FrontendOptions` and `BackendOptions`.

- **Refactoring of backend classes**

`MacroMetadata` and many backend classes have undergone refactoring, resulting in reduced memory requirements.

- **Improved wide strings handling on Windows**

The library now offers significant performance enhancements for handling wide strings on Windows platforms.
It's important to note that only wide strings containing ASCII characters are supported. Previously, wide strings were
converted to narrow strings at the frontend, impacting the critical path of the application.
With this update, the underlying wide char buffer is copied and the conversion to UTF-8 encoding is deferred to
the backend logging thread. Additionally, this update adds support for logging STL containers consisting of
wide strings

- **Default logger removal**

The default logger, along with the configuration inheritance feature during logger creation, has been removed. Now, when
creating a new logger instance, configurations such as the `Sink` and log pattern format must be explicitly specified
each time. This simplifies the codebase.

- **Global logger removal**

The static global logger* variable that was initialised during `quill::start()` used to obtain the default logger has
been removed. It is possible to add this on the user side. If you require a global logger you can have a look
at [this example](https://github.com/odygrd/quill/blob/master/examples/recommended_usage/recommended_usage.cpp)

- **Removal of printf style formatting support**

The support for `printf` style formatting has been removed due to its limited usage and the increased complexity. Users
requiring this feature should stay on `v3.x.x` versions to maintain compatibility.

- **Removal of external libfmt usage**

The option to build the library with external `libfmt` has been removed. It becomes difficult to maintain and backwards
support previous versions of `libfmt`. Instead, `libfmt` is now an internal component of the library, accessible under
the namespace `fmtquill`. You can use the bundled version of `fmtquill` by including the necessary headers from
`quill/bundled/fmt`. Alternatively, you have the freedom to integrate your own version. Since `libfmt` is encapsulated
within a distinct namespace, there are no conflicts even if you link your own `libfmt` alongside the logging library.

#### Migration Guidance

- Revise include files to accommodate the removal of `Quill.h`
- Update the code that starts the backend thread and the logger/sink creation. You can refer to any of the
  updated examples, such as [this one](https://github.com/odygrd/quill/blob/master/examples/file_logging.cpp)
- When logging statements involving user-defined types, make sure these types are formatted into strings using
  your preferred method. Refer to
  [this link](https://github.com/odygrd/quill/blob/master/examples/user_defined_types_logging.cpp) for guidance.
  Alternatively, if you prefer delaying the conversion to strings until the backend thread and only passing a
  binary copy of the user-defined type on the hot path, you can provide the necessary class template
  specializations for each user-defined type. See an example
  [here](https://github.com/odygrd/quill/blob/master/examples/advanced/user_quill_codec.h)

## v3.9.0

- Fix bug in `ConsoleHandler` when dynamic log level is used ([#421](https://github.com/odygrd/quill/pull/421))
- Fix bug in `TransitEvent` when dynamic log level is used ([#427](https://github.com/odygrd/quill/pull/427))
- Fix build error for Intel compiler classic ([#414](https://github.com/odygrd/quill/pull/414))
- Added `JsonConsoleHandler` ([#413](https://github.com/odygrd/quill/issues/413))
- Fix fold expression argument evaluation. This bug could occur when logging c style strings

## v3.8.0

- Refactored `MacroMetadata` class to reduce its size.
- Renamed some attributes in the `PatternFormatter` class for clarity. If you are using a custom format pattern, update
  the attribute names in your code to match the new names.
- Improved accuracy of log statement timestamps. Previously, the timestamp was taken after checking if the queue had
  enough space to push the message, which could make it less accurate. Additionally, in the case of a blocking queue,
  the timestamp could be later in time. Now, the timestamp is taken and stored right after the log statement is issued,
  before checking for the queue size.
- Reduced template instantiations during logging operations on the hot path. Fold expressions are now used for
  encoding/decoding arguments, minimizing template recursion overhead.
- Removed compile-time format checks due to their significant impact on template instantiations, especially considering
  that only a few cases are invalid. For instance, while `fmt::format("{}", 1, 2)` is considered valid,
  `fmt::format("{} {}", 1)` is deemed invalid. In cases where an invalid format string is detected, the backend worker
  thread catches the generated exception and logs an error.
- The throughput of the backend worker thread has been improved by approximately 5%. This enhancement is reflected in
  the new throughput value of 4.20 million msgs/sec, compared to the previous throughput of 3.98 million msgs/sec.
- Detect `tmux` as colour terminal. ([#410](https://github.com/odygrd/quill/issues/410))

## v3.7.0

- Fixed crash triggered by insufficient space in the queue upon invocation
  of ``flush()``. ([#398](https://github.com/odygrd/quill/pull/398))
- Fixed windows clang-cl build error. ([#400](https://github.com/odygrd/quill/pull/400))
- Fixed compilation errors encountered on FreeBSD and extended ``get_thread_id()`` support to various other BSD
  operating systems. ([#401](https://github.com/odygrd/quill/pull/401))
- Fix open_file in the FileHandler to also create the parent path before opening the
  file. ([#395](https://github.com/odygrd/quill/issues/395))
- Enhance logic for backend thread's flush() invocation; it now triggers only if the handler has previously written
  data. ([#395](https://github.com/odygrd/quill/issues/395))
- Address an uncaught exception in the backend thread that could occur when a user manually removes the log file from
  the terminal while the logger is running. ([#395](https://github.com/odygrd/quill/issues/395))
- Ensure that after a logger is removed, there are no subsequent calls to the Handler's flush() or run_loop(), provided
  the Handler is not shared. ([#395](https://github.com/odygrd/quill/issues/395))
- Ignore the virtual destructor missing warning for the `CustomTags`
  class. ([#402](https://github.com/odygrd/quill/pull/402))
- Update bundled `libfmt` to `v10.2.1`

## v3.6.0

- Fixed `QUILL_LOGGER_CALL_NOFN_LIMIT` macros. ([#381](https://github.com/odygrd/quill/pull/381))
- Resolved a bug that caused reading destructed arguments when structured logging format was used.
- Modified member access from `private` to `protected` in `ConsoleHandler` for potential inheritance purposes.
- Eliminated redundant whitespaces within `JsonFileHandler`.
- Fixed `JsonFileHandler` to notify the file event notifier before log message writes.
- Implemented a new attribute called `%(structured_keys)` within the `PatternFormatter` to facilitate the inclusion
  of keys in messages when using structured log formatting. This addition is useful for instances where logging occurs
  in both JSON and regular log formats, enabling the display of keys within the regular log-formatted messages.
  See
  updated [example_json_structured_log.cpp](https://github.com/odygrd/quill/blob/master/examples/example_json_structured_log.cpp)

## v3.5.1

- Resolved issue with accessing the `name()` method within the `Logger`
  class. ([#378](https://github.com/odygrd/quill/pull/378))
- Fixed a compilation error in `SignalHandler` specific to Windows when `QUILL_DISABLE_NON_PREFIXED_MACROS` is
  defined. ([#380](https://github.com/odygrd/quill/pull/380))

## v3.5.0

- Fixed `LOG_TRACE_CFORMAT` macros.
- Added support for compile-time custom tags in `quill::MacroMetadata` to enhance message filtering and incorporate
  static information. New log macros suffixed with `_WITH_TAGS` introduced for this feature.
  Additionally, `%(custom_tags)` parameter added
  to `PatternFormatter`. ([#349](https://github.com/odygrd/quill/issues/349))
  See [example_custom_tags.cpp](https://github.com/odygrd/quill/blob/master/examples/example_custom_tags.cpp)
- Improvements to reduce compilation time

## v3.4.1

- Reduce backend worker unnecessary allocation. ([#368](https://github.com/odygrd/quill/issues/368))
- Adjusted handling for empty `std::string_view` instances, addressing an issue where logging empty strings triggered an
  unintended `memcpy` with zero size and a nullptr, leading to address sanitizer warnings.
- Fix clang build error when using `-DQUILL_NO_EXCEPTIONS:BOOL=ON`. ([#357](https://github.com/odygrd/quill/issues/357))

## v3.4.0

- Resolved `bad_variant_access` error occurring when using Quill as a pre-compiled library with a distinct queue
  type. ([#276](https://github.com/odygrd/quill/pull/276))

- Resolved a bug in `RotatingFileHandler` associated with logfiles located outside the working directory,
  specifically when used with open_mode `a`. ([#340](https://github.com/odygrd/quill/pull/340))

- Added a `name()` method to the Logger class which provides the logger
  name. ([#345](https://github.com/odygrd/quill/pull/345))

- Fixed library and include paths in the pkg-config configuration. ([#352](https://github.com/odygrd/quill/pull/352))

- Move `get_root_logger()` definition from cpp to the header file ([#348](https://github.com/odygrd/quill/issues/348))

- Introduced support for logging character arrays. You can now log character arrays, even when they don't contain a
  null-terminating character.
  Additionally, character arrays with null characters in the middle are supported, and the logger will
  capture the content until the null character is encountered. ([#353](https://github.com/odygrd/quill/pull/353))

  For example

  ```c++
      union
    {
      char no_0[2];
      char mid_0[6]{'1', '2', '3', '4', '\0', 6};
    } char_arrays;

    // only output "12" even if there's no '\0' at the end
    LOG_INFO(logger, R"(This is a log info example for char array without '\0': {})", char_arrays.no_0);

    // output "1234" until the '\0'
    LOG_INFO(logger, R"(This is a log info example for char array with '\0' in middle: {})",
             char_arrays.mid_0);
  ```

- Minor improvements in the bounded queue and throughput. ([#362](https://github.com/odygrd/quill/pull/362))

  Previous: 2.21 million msgs/sec average, total time elapsed: 1809 ms for 4000000 log messages.

  New:      2.24 million msgs/sec average, total time elapsed: 1787 ms for 4000000 log messages.

- Disable `fmt::join(data, "")` at compile time. ([#356](https://github.com/odygrd/quill/issues/356))
- Fix compile error in Apple Clang 12. ([#360](https://github.com/odygrd/quill/issues/360))
- Add guards for redefined preprocessor variables.
- Fix `uint64_t` to `time_t` implicit conversion error in Clang 18.
- Update bundled `libfmt` to `v10.1.1`

## v3.3.1

- Fixed `RotatingFileHandler` to prevent accidental removal of non-log files when using open mode `w`
  and `set_remove_old_files(true)`

## v3.3.0

- Added a `quill::get_handler(handler_name)` function that allows easy lookup of an existing `Handler` by name. This
  function proves helpful when you want to retrieve a handler and pass it to a new logger.

- Fix build failure of Intel Compiler Classic. ([#332](https://github.com/odygrd/quill/pull/332))

- Introduced `QUILL_BLOCKING_QUEUE_RETRY_INTERVAL_NS` option for user-configurable retry interval in the blocking queue.
  Default value is 800 nanoseconds. ([#330](https://github.com/odygrd/quill/pull/330))

- Improved backend thread handling. Now verifies that all producer SPSC queues are empty before entering `sleep`.

- Fixed a race condition and potential crash in `quill::remove_logger(Logger*)` when called without
  prior `quill::flush()`.

- Added protection to prevent removal of the root logger with `quill::remove_logger(Logger*)`.

- Improved exception handling on the backend thread when calling `fmt::format()`.

  While compile-time checks ensure that the format string and arguments match, runtime errors can still occur.
  Previously, such exceptions would affect and drop subsequent log records. Now, exceptions are caught and logged
  in the log file and reported via the backend thread notification handler (default is `cerr`).

  For example, if a dynamic precision is used (`LOG_INFO(logger, "Support for floats {:.{}f}", 1.23456, 3.321312)`),
  the log file will show the following error message:

  ```
  LOG_INFO root [format: "Support for floats {:.{}f}", error: "precision is not integer"]
  ```

  Additionally, an error message will be printed to `cerr`

  ```
  Quill ERROR: [format: "Support for floats {:.{}f}", error: "precision is not integer"]
  ```

- Fixed a bug in timestamp formatting that occasionally displayed an hour component of 0 as
    24. ([#329](https://github.com/odygrd/quill/pull/329))

- Added support for specifying a runtime log level, allowing dynamic log level configuration at runtime.
  The new runtime log level feature provides flexibility when needed, with a minor overhead cost.
  It is recommended to continue using the existing static log level macros for optimal
  performance. ([#321](https://github.com/odygrd/quill/pull/321))

  For example

  ```c++
    std::array<quill::LogLevel, 4> const runtime_log_levels = {quill::LogLevel::Debug,
                                                               quill::LogLevel::Info,
                                                               quill::LogLevel::Warning,
                                                               quill::LogLevel::Error};
  
    for (auto const& log_level : runtime_log_levels)
    {
      LOG_DYNAMIC(logger, log_level, "Runtime {} {}", "log", "level");
    }
  ```

- Added support for printf-style formatting with `_CFORMAT` macros. These macros use the `printf` format string syntax,
  simplifying the migration of legacy codebases using `printf` statements.

  For example

  ```c++
    std::array<uint32_t, 4> arr = {1, 2, 3, 4};
    LOG_INFO(logger, "This is a log info example using fmt format {}", arr);
    
    LOG_INFO_CFORMAT(logger, "printf style %s supported %d %f", "also", 5, 2.32);
  ```

- Added a `metadata()` member function to the `TransitEvent` class. It provides access to the `Metadata` object
  associated with the log record, simplifying syntax for retrieving log record metadata in custom Handlers.

  For example

  ```c++
  void CustomHandler::write(fmt_buffer_t const& formatted_log_message, quill::TransitEvent const& log_event)
  {
    MacroMetadata const macro_metadata = log_event.metadata();
  }
  ```

- Simplified file handler configuration. Now, instead of passing multiple arguments to the constructor,
  you only need to provide a single `FileHandlerConfig` object. This change makes creating file handlers objects
  much easier and more flexible.

  For example

  ```c++
  quill::FileHandlerConfig file_handler_cfg;
  file_handler_cfg.set_open_mode('w');
  file_handler_cfg.set_append_to_filename(quill::FilenameAppend::StartDateTime);
  
  std::shared_ptr<quill::Handler> file_handler = quill::file_handler("application.log", file_handler_cfg);
  quill::Logger* logger_foo = quill::create_logger("my_logger", std::move(file_handler));
  
  LOG_INFO(my_logger, "Hello from {}", "application");
  ```

- Combined the functionalities of `RotatingFileHandler` (rotating based on file size) and `TimeRotatingFileHandler`
  (rotating on a time interval) into a single, more versatile `RotatingFileHandler`. Users can now conveniently rotate
  logs based on both file size and time intervals simultaneously. The updated `RotatingFileHandler` offers a variety of
  customization options for improved flexibility. For more information on available configurations,
  refer to the `RotatingFileHandlerConfig` documentation.

  For example

  ```c++
    // Create a rotating file handler which rotates daily at 18:30 or when the file size reaches 2GB
  std::shared_ptr<quill::Handler> file_handler =
    quill::rotating_file_handler(filename,
                                 []()
                                 {
                                   quill::RotatingFileHandlerConfig cfg;
                                   cfg.set_rotation_time_daily("18:30");
                                   cfg.set_rotation_max_file_size(2'000'000'000);
                                   return cfg;
                                 }());

  // Create a logger using this handler
  quill::Logger* logger_bar = quill::create_logger("daily_logger", std::move(file_handler));
  ```

- Improved compatibility with older versions of external `libfmt`. Quill now compiles for all versions
  of `libfmt >= 8.0.0`.

## v3.2.0

- Addition of std::is_trivially_copyable<T> to default copy loggable
  types. ([#318](https://github.com/odygrd/quill/pull/318))
- By default, the static library now builds with '-fPIC' to generate position-independent code.
  To disable this feature, you can use the CMake option 'QUILL_DISABLE_POSITION_INDEPENDENT_CODE'.
- The `LOG_<LEVEL>_LIMIT` macros now support using `std::chrono` duration types for specifying the log interval.
  Instead of providing a raw number, you can use:

  ```c++
      LOG_INFO_LIMIT(std::chrono::milliseconds {100} , quill::get_logger(), "log message");
  ```

## v3.1.0

- It is now possible to set a minimum logging interval for specific logs. For example:

  ```c++
    for (uint64_t i = 0; i < 10; ++i)
    {
      LOG_INFO_LIMIT(2000, default_logger, "log in a loop with limit 1 message every 2000 micros for i {}", i);
      std::this_thread::sleep_for(std::chrono::microseconds{1000});
    }
  ```

- `quill::utility::to_string()` now uses `fmt::to_string()`

- Quill now utilizes a custom namespace (`fmtquill`) for the bundled fmt library. This enables smooth integration with
  your own external fmt library, even if it's a different version.

## v3.0.2

- Add missing header on clang when `QUILL_X86ARCH` is defined.

## v3.0.1

- Enhanced the reported message for reallocation of the unbounded queue to include the thread id.

## v3.0.0

- The previous unbounded queue constantly reallocated memory, risking system memory exhaustion, especially when handling
  intensive logging from multiple threads. Starting from `v3.0.0`, the default behavior has been improved to limit
  the queue capacity to 2 GB. When this limit is reached, the queue blocks the hot thread instead of further
  reallocation.
  To modify the default behavior, there is no need to recompile the `quill` library. Recompile your application
  with one of the following header-only flags.

  ```shell
  # Previous behavior in v2.*.*: Reallocates new queues indefinitely when max capacity is reached
  -DCMAKE_CXX_FLAGS:STRING="-DQUILL_USE_UNBOUNDED_NO_MAX_LIMIT_QUEUE"
  
  # Default behavior in v3.*.*: Starts small, reallocates up to 2GB, then hot thread blocks
  -DCMAKE_CXX_FLAGS:STRING="-DQUILL_USE_UNBOUNDED_BLOCKING_QUEUE"
  
  # Starts small, reallocates up to 2GB, then hot thread drops log messages
  -DCMAKE_CXX_FLAGS:STRING="-DQUILL_USE_UNBOUNDED_DROPPING_QUEUE"
  
  # Fixed queue size, no reallocations, hot thread drops log messages
  -DCMAKE_CXX_FLAGS:STRING="-DQUILL_USE_BOUNDED_QUEUE"         
  
  # Fixed queue size, no reallocations, hot thread blocks
  -DCMAKE_CXX_FLAGS:STRING="-DQUILL_USE_BOUNDED_BLOCKING_QUEUE"
  ```

- Added support for huge pages on Linux. Enabling this feature allows bounded or unbounded queues to utilize huge pages,
  resulting in optimised memory allocation.

  ```c++
    quill::Config cfg;
    cfg.enable_huge_pages_hot_path = true;
    
    quill::configure(cfg);
    quill::start();
  ```

- Added support for logging `std::optional`, which is also now supported in `libfmt` `v10.0.0`.

  ```c++
    LOG_INFO(default_logger, "some optionals [{}, {}]", std::optional<std::string>{},
             std::optional<std::string>{"hello"});
  ```

- Introduced a new function `run_loop` in the `Handler` base class, which allows users to override and execute periodic
  tasks. This enhancement provides users with the flexibility to perform various actions at regular intervals,
  such as batch committing data to a database.
- In scenarios where a hot thread is blocked and unable to push messages to the queue in blocking mode, this situation
  will now be reported through the `backend_thread_notifications_handler` to the standard error stream `cerr`.

## v2.9.2

- Fix increased compile times due to `x86intrin` headers. ([#298](https://github.com/odygrd/quill/pull/298))
- Fix compile error when using `QUILL_X86ARCH` on windows.
- Fix bugs when quill is build as a shared library on windows. ([#302](https://github.com/odygrd/quill/pull/302))

## v2.9.1

- Removed `CMAKE_INSTALL_RPATH` from cmake. ([#284](https://github.com/odygrd/quill/pull/284))
- Fix compile warning on Apple M1. ([#291](https://github.com/odygrd/quill/pull/291))
- Update bundled `libfmt` to `v10.0.0`
- Fix for `CMAKE_MODULE_PATH` ([#295](https://github.com/odygrd/quill/pull/295))
- Fixed a bug in `TimeRotatingFileHandler` when `quill::FilenameAppend::None` is
  used. ([#296](https://github.com/odygrd/quill/pull/296))
- Fixed `TimeRotatingFileHandler` and `RotatingFileHandler` to work when `/dev/null` is used as a
  filename ([#297](https://github.com/odygrd/quill/pull/297))
- Added `NullHandler` that can be used to discard the logs. For example:

  ```c++
  int main()
  {
    quill::start();
    
    std::shared_ptr<quill::Handler> file_handler =
      quill::null_handler();
  
    quill::Logger* logger_bar = quill::create_logger("nullhandler", std::move(file_handler));
  
    for (uint32_t i = 0; i < 150; ++i)
    {
      LOG_INFO(logger_bar, "Hello");
    }
  ```

## v2.9.0

**Fixes**

- Fixed a bug in TimeRotatingFileHandler. ([#287](https://github.com/odygrd/quill/pull/287))

**Improvements**

- Renamed `backend_thread_error_handler` to `backend_thread_notifications_handler` in `Config.h`. Previously this
  handler was used only to report errors from the backend worker thread to the user. This callback will also now report
  info messages to the user.
- Report unbounded spsc queue reallocation via
  the `backend_thread_notifications_handler`. ([#286](https://github.com/odygrd/quill/pull/286))
- Report bounded spsc queue dropped messages via the `backend_thread_notifications_handler`.

## v2.8.0

**Breaking Changes**
(see `improvements` section for more details)

- If you were previously compiling with `-DQUILL_USE_BOUNDED_QUEUE` or `QUILL_X86ARCH` you should now pass the
  flag to you target as it is not propagated by CMake anymore.
- There is a change in the API in `Quill.h` instead of `quill::Handler*` you should now use
  `std::shared_ptr< quill::Handler >` and also move it to the created logger.

**Improvements**

- Add `append_to_filename` parameter when creating `quill::time_rotating_file_handler`
  and `quill::rotating_file_handler`
- Fix `Handlers` failing to find the file when the working directory of the application is changed in
  runtime. ([#247](https://github.com/odygrd/quill/pull/247))
- When the given output directory of a log file passed to a `Handler` does not exist, it will now get automatically
  created.
- Support Windows 10 LTSB 2016, 1607 and Server 2016. ([#251](https://github.com/odygrd/quill/pull/251))
- Add back `backend_thread_sleep_duration` in `Config.h` ([#256](https://github.com/odygrd/quill/pull/256))
- For `quill::rotating_file_handler(...)` and  `quill::time_rotating_file_handler(...)` the `backup_count` argument is
  now default to `std::numeric_limits<std::uint32_t>::max()`
- When the logging file is deleted from the command line while the logger is still using it, then a new file will be
  reopened for writing.
- Added `quill::Clock` which enables taking and converting TSC timestamps to system clock timestamps.
  When `TimestampClockType::Tsc` is used as the default clock type in `Config.h` this class
  can also be used to generate timestamps that are in sync with the timestamps in the log
  file. ([#264](https://github.com/odygrd/quill/pull/264))
- Both `Unbounded` and `Bounded` queue modes can now be used without having to recompile `quill` library. This is still
  not a runtime option, you still need to recompile your target and pass `QUILL_USE_BOUNDED_QUEUE` as a flag.
  See [example_bounded_queue_message_dropping.cpp](https://github.com/odygrd/quill/blob/master/examples/example_bounded_queue_message_dropping.cpp)
- Added `QUILL_USE_BOUNDED_BLOCKING_QUEUE` option that makes possible to use a bounded queue which blocks the hot
  thread rather than dropping messages ([#270](https://github.com/odygrd/quill/pull/270))
  See [example_bounded_queue_blocking.cpp](https://github.com/odygrd/quill/blob/master/examples/example_bounded_queue_blocking.cpp)
- Renamed `backend_thread_max_transit_events` to `backend_thread_transit_events_soft_limit` in
  Config.h ([#270](https://github.com/odygrd/quill/pull/270))
- Added `backend_thread_transit_events_hard_limit` in Config.h ([#270](https://github.com/odygrd/quill/pull/270))
- Added `backend_thread_use_transit_buffer` in Config.h ([#270](https://github.com/odygrd/quill/pull/270))
- CMake: `QUILL_X86ARCH` and `QUILL_USE_BOUNDED_QUEUE` options have been removed. The users can decide on enabling these
  options on their side and quill doesn't need to be recompiled as a library. For example :
  ```cmake
     target_compile_definitions(<target> PUBLIC QUILL_X86ARCH QUILL_USE_BOUNDED_QUEUE)
  ```
- Added `quill::remove_logger(Logger* logger)` in `Quill.h`. This makes it possible to remove a logger in a thread safe
  way. When a logger is removed any associated `FileHandlers` with that logger will also be removed and the files will
  also be closed as long as they are not being used by another logger. The logger is asynchronously removed by the
  logging
  thread after all the messages are written. To achieve this the API had to change to return a
  `std::shared_ptr< quill::Handler >` instead of `quill::Handler*`. See
  [example_file_callbacks.cpp](https://github.com/odygrd/quill/blob/master/examples/example_file_callbacks.cpp)
- Added `quill::wake_up_logging_thread()` in `Quill.h`. This thread safe function can be used to wake up the backend
  logging thread on demand. ([#280](https://github.com/odygrd/quill/pull/280))
- Round up queue capacity to the nearest power of 2. ([#282](https://github.com/odygrd/quill/pull/282))

## v2.7.0

**Fixes**

- Remove references to build directory path from the compiled library's
  symbols. ([#221](https://github.com/odygrd/quill/pull/221))
- Fix when compiled as shared library with hidden visibility. ([#222](https://github.com/odygrd/quill/pull/222))
- Fix equal timestamp log messages appearing out of order. ([#223](https://github.com/odygrd/quill/pull/223))
- Reduce padding in some structs.
- Fix 'rename_file' throwing an exception while being marked
  as `noexcept`. ([#230](https://github.com/odygrd/quill/pull/230))
- Fix crash with `std::bad_alloc` and compiler warnings in
  gcc `7.3.1`. ([#235](https://github.com/odygrd/quill/pull/235))
- The additional compiler definitions will now be propagated to the parent targets when enabling options in
  CMake. ([#235](https://github.com/odygrd/quill/pull/235))

**Improvements**

- Improved performance and throughput of the backend logging thread by approximately ~25%
- Add missing `quill::json_file_handler(...)` that creates a `JsonFileHandler` in `Quill.h`.
- Simplified and refactored the logic in `BoundedQueue`.
- Added the option `do_fsync` which also calls `fsync()` during the handler flush to all file handlers.
- Replace `backend_thread_sleep_duration` with `backend_thread_yield` in `Config.h`
- Remove trailing spaces in log levels strings. ([#237](https://github.com/odygrd/quill/pull/237))
- The default log pattern has changed
  to `"%(ascii_time) [%(thread)] %(fileline:<28) LOG_%(level_name:<9) %(logger_name:<12) %(message)")`
- Added file event notifiers, to get callbacks from quill before/after log file has been opened or
  closed. ([#193](https://github.com/odygrd/quill/pull/193))
  This is useful for cleanup procedures or for adding something to the start/end of the log files.
  for example

  ```c++
  int main()
  {
    quill::start();
  
    quill::FileEventNotifier fen;
  
    fen.before_open = [](quill::fs::path const& filename)
    { std::cout << "before opening " << filename << std::endl; };
  
    fen.after_open = [](quill::fs::path const& filename, FILE* f)
    { std::cout << "after opening " << filename << std::endl; };
  
    fen.before_close = [](quill::fs::path const& filename, FILE* f)
    { std::cout << "before closing " << filename << std::endl; };
  
    fen.after_close = [](quill::fs::path const& filename)
    { std::cout << "after closing " << filename << std::endl; };
  
    quill::Handler* file_handler =
      quill::file_handler("myfile.log", "w", quill::FilenameAppend::None, std::move(fen));
  
    quill::Logger* mylogger = quill::create_logger("mylogger", file_handler);
  
    LOG_INFO(mylogger, "Hello world");
  }
  ```

- Added `QUILL_X86ARCH` in `Tweakme.h`. When enabled it will attempt to minimize the cache pollution on x86 cpus that
  support the instructions `_mm_prefetch `, `_mm_clflush` and `_mm_clflushopt`.

  To compile when this flag is enabled you should also pass `-march` to the compiler which is required,
  you can set this to your oldest cpu architecture among your systems.

  To enable this option, `DQUILL_X86ARCH` must always be defined in quill library and also in your executable,
  for example

  ```shell
  cmake -DCMAKE_CXX_FLAGS:STRING="-DQUILL_X86ARCH -march=native"
  ```

- Added `quill:get_root_logger()` which gives quick access to the root logger object and can be used directly in the hot
  path.
  This gives applications that only wish to use the root logger the convenience of not having to store and
  pass `Logger*` objects anymore.
  for example quill existing log macros can be overwritten to not require a `Logger*` anymore

  ```c++
  #define MY_LOG_INFO(fmt, ...) QUILL_LOG_INFO(quill::get_root_logger(), fmt, ##__VA_ARGS__)
  ``````

- Added `QUILL_ROOT_LOGGER_ONLY` in `Tweakme.h`. Define ths if you only plan to use the single `root` logger object,
  When this is defined it will replace the LOG_ macros with the equivalent LOG_ macros but without the need of
  passing `Logger*` objects anymore.
  for example

  ```c++
  #define QUILL_ROOT_LOGGER_ONLY
  #include "quill/Quill.h"
  
  int main()
  {
    quill::start();
  
    // because we defined QUILL_ROOT_LOGGER_ONLY we do not have to pass a logger* anymore, the root logger is always used
    LOG_INFO("Hello {}", "world");
    LOG_ERROR("This is a log error example {}", 7);
  }
  ```

## v2.6.0

**Fixes**

- Fix filepath on Windows when MinGW is used. ([#212](https://github.com/odygrd/quill/pull/212))

**Improvements**

- Removed the creation of `static Metadata` objects during initialisation time.
- `#define QUILL_QUEUE_CAPACITY` has been removed.
- Added Config option `default_queue_capacity` that can be used to specify the initial capacity of the queue.
- When Unbounded queue is used the newly allocated queue will now have enough space to fit any
  object. ([#215](https://github.com/odygrd/quill/pull/215))

## v2.5.1

**Improvements**

- Reduced the allocations performed by the backend worker thread as the same objects are now being reused rather than
  destroyed.

**Summary of changes since v2.3.2**

In version `2.3.2` when multiple threads performed heavy logging, the backend logging thread incorrectly gave
priority to the logs of the same threads. That made logs from the remaining threads to appear much later or sometimes
never in the log files.

There was a series of fixes and releases to address this.

Below is the summary of the changes from `v2.3.2`

- Previously when multiple threads were logging, the backend logging thread would first try to read the log messages of
  the same thread until its queue was completely empty before reading the log messages of the next thread.
  When one of the threads was logging a lot, it could result in only displaying the log of that thread, hiding the
  logs of the other threads. This has now been fixed and all log messages from all threads are read fairly.

- Optimise the backend logging thread to read all log messages from each queue. Ensure all queues
  from all active threads are fairly read.

- `fmt::basic_memory_buffer` buffer stack size has been reduced. The backend thread shows better performance with
  a reduced stack size. This also reduces the risk of a stack overflow when too many log messages are cached.

- Reduced the allocations performed by the backend worker thread as the same objects are now being reused rather than
  destroyed.

- Added a config option `backend_thread_strict_log_timestamp_order`. This option enables an extra timestamp
  check on the backend logging thread when each message is popped from the queues. It prevents a rare
  situation where log messages from different threads could appear in the log file in the wrong order. This flag
  is now enabled by default.

- Added a config option `backend_thread_empty_all_queues_before_exit`. This option makes the backend logging thread
  to wait until all the queues are empty before exiting. This ensures no log messages are lost when the application
  exists. This flag is now enabled by default.

## v2.5.0

**Improvements**

- Performance improvements for the backend logging thread

## v2.4.2

**Fixes**

- Fixes an assertion that was triggered in debug mode due to changes in v2.4.1

## v2.4.1

**Improvements**

- Previously the backend worker thread would read all the log messages from the queue but not read the log messages when
  the buffer had wrapped around. It will now read all the messages.
- Removed the `min_available_bytes` cache from the SPSC queue as an optimisation. It is not needed anymore as we now
  read all messages at once instead of reading message by message.

## v2.4.0

**Improvements**

- Added a config option `backend_thread_strict_log_timestamp_order`. This option enables an extra timestamp
  check on the backend logging thread when each message is popped from the queues. It prevents a rare
  situation where log messages from different threads could appear in the log file in the wrong order. This flag
  is now enabled by default.

- Added a config option `backend_thread_empty_all_queues_before_exit`. This option makes the backend logging thread
  to wait until all the queues are empty before exiting. This ensures no log messages are lost when the application
  exists. This flag is now enabled by default.

## v2.3.4

**Improvements**

- Optimise the backend logging thread to read multiple log messages from the same queue, but still fairly read each
  queue from all active threads.

## v2.3.3

**Fixes**

- Previously when multiple threads were logging, Quill backend logging thread would first try reading the log messages
  of
  one thread until the queue was completely empty before reading the log messages of the next thread.
  When one of the threads was logging a lot, it could result in only displaying the log of that thread, hiding the
  logs of the other threads. This has now been fixed and all log messages from all threads are read fairly.

## v2.3.2

**Fixes**

- Fix code not compiling with treat warnings as errors set on
  Windows. ([#198](https://github.com/odygrd/quill/pull/198))

## v2.3.1

**Fixes**

- Optimise logging queue cache alignment of variables. It seems that v2.3.0 made the hot path slower by ~5 ns per
  message. This has been fixed in this version and the performance is now the same as in the previous versions.

## v2.3.0

**Improvements**

- Cache the available bytes for reading in the logging queue. This is meant to offer some minor performance
  improvement to the backend logging thread. [#185](https://github.com/odygrd/quill/issues/185)

- Fixed static code analysis and clang '-Wdocumentation' warnings.

- The `Handler.h` API has changed in this version to support structured logs. If you have implemented your own custom
  `Handler` you will have to change it to follow the new API.

- This version adds support for writing structured logs. Structured logs provide easier search through events.
  Structured logging is automatically enabled when named arguments are provided to the format string. Structured logs
  are only supported by the new `quill::JsonFileHandler` handler. The already existing `FileHandler` and
  `ConsoleHandler` are compatible with named arguments, but they will ignore them and output the log in its
  original format, as defined by the pattern formatter.
  Structured logs are not supported for wide characters at the moment.
  See [example_json_structured_log.cpp](https://github.com/odygrd/quill/blob/master/examples/example_json_structured_log.cpp)

For example :

```c++
  quill::start();

  quill::Handler* json_handler =
    quill::create_handler<quill::JsonFileHandler>("json_output.log", "w");

  // create another logger tha logs e.g. to stdout and to the json file at the same time
  quill::Logger* logger = quill::create_logger("dual_logger", {quill::stdout_handler(), json_handler});
  for (int i = 2; i < 4; ++i)
  {
    LOG_INFO(logger, "{method} to {endpoint} took {elapsed} ms", "POST", "http://", 10 * i);
  }
```

1) Will write to stdout (stdout_handler) :

````
23:37:19.850432433 [11811] example_json_structured_log.cpp:39 LOG_INFO      dual_logger  - POST to http:// took 20 ms
23:37:19.850440154 [11811] example_json_structured_log.cpp:39 LOG_INFO      dual_logger  - POST to http:// took 30 ms
````

2) Will produce a JSON file (json_handler) :

```
{ "timestamp": "23:37:19.850432433", "file": "example_json_structured_log.cpp", "line": "39", "thread_id": "11811", "logger": "dual_logger", "level": "Info", "message": "{method} to {endpoint} took {elapsed} ms", "method": "POST", "endpoint": "http://", "elapsed": "20" }
{ "timestamp": "23:37:19.850440154", "file": "example_json_structured_log.cpp", "line": "39", "thread_id": "11811", "logger": "dual_logger", "level": "Info", "message": "{method} to {endpoint} took {elapsed} ms", "method": "POST", "endpoint": "http://", "elapsed": "30" }
```

## v2.2.0

**Improvements**

- Previously storing the default root logger by calling `quill::get_logger()` followed by `quill::configure(cfg)`
  would invalidate the pointer to the default root logger returned by the former function. This has now been fixed and
  the obtained `Logger*` pointer is still valid.
- Disable `fmt::streamed()`. ([#189](https://github.com/odygrd/quill/issues/189))
- Update bundled fmt to 9.1.0
- `logger->should_log(level)` is removed. A compile time check was added to `logger->should_log<level>()`
  . ([#187](https://github.com/odygrd/quill/issues/187))

## v2.1.0

**Improvements**

This version includes breaking changes to the API. Those changes are related to how quill is configured,
before calling `quill::start()` to start the backend thread.

Check the updated [examples](https://github.com/odygrd/quill/blob/master/examples).

[Config.h](https://github.com/odygrd/quill/blob/master/quill/include/quill/Config.h) - contains runtime configuration
options

[TweakMe.h](https://github.com/odygrd/quill/blob/master/quill/include/quill/TweakMe.h) - contains compile time
configuration

For example `quill::set_default_logger_handler(...)` has been removed. To set a default filehandler :

```cpp
  // create a handler
  quill::Handler* file_handler = quill::file_handler("test.log", "w");

  file_handler->set_pattern(
    "%(ascii_time) [%(thread)] %(fileline:<28) %(level_name) %(logger_name:<12) - %(message)",
    "%Y-%m-%d %H:%M:%S.%Qms", quill::Timezone::GmtTime);

  // set the handler as the default handler for any newly created logger in the config
  quill::Config cfg;
  cfg.default_handlers.emplace_back(file_handler);

  // configure must always be called prior to `start()`
  quill::configure(cfg);
  quill::start();
```

- Removed some API functions from `Quill.h` that were previously used for configuration. Instead, `quill::Config` object
  has to be created. For example `quill::config::set_backend_thread_cpu_affinity(1);` has been removed and instead the
  following code is needed :

```cpp
  quill::Config cfg;
  cfg.backend_thread_cpu_affinity = 1;
  quill::configure(cfg);
```

- `QUILL_CHRONO_CLOCK` has been moved from `TweakMe.h` to `Config.h`. It is now possible to switch between `rdtsc`
  and `system`
  clocks without re-compiling.
  See [example_trivial_system_clock.cpp](https://github.com/odygrd/quill/blob/master/examples/example_trivial_system_clock.cpp)
- `QUILL_RDTSC_RESYNC_INTERVAL` has been moved from `TweakMe.h` to `Config.h`.
- It is now possible to log user timestamps rather than the system's. This feature is useful for time simulations.
  See [example_custom_clock.cpp](https://github.com/odygrd/quill/blob/master/examples/example_custom_clock.cpp)
  and [example_custom_clock_advanced.cpp](https://github.com/odygrd/quill/blob/master/examples/example_custom_clock_advanced.cpp)
- Previously the logger names were limited to a maximum of 22 characters. This limitation has been removed.
- Added support for gcc 7.5.0. ([#178](https://github.com/odygrd/quill/issues/178))
- Updated bundled fmt to 9.0.0

## v2.0.2

**Fixes**

- Fix crash when a `std::string` containing null-terminated characters is passed to the
  logger. ([#176](https://github.com/odygrd/quill/issues/176))

## v2.0.1

**Improvements**

- Add a flag to RotatingFileHandler to disable removing the old files when `w` mode is used.

## v2.0.0

From version `v2` and onwards only c++17 is supported.

This version is a major refactor.

**Fixes**

- RotatingFileHandler will now correctly rotate the files when append mode is
  used ([#123](https://github.com/odygrd/quill/issues/123))

**Improvements**

- Reduced and simplified codebase.
- Improved backend worker thread performance.
- `QUILL_DUAL_QUEUE_MODE` has been removed. A single queue now handles every case.
- `QUILL_STRING` has been removed. That macro is no longer required when passing a format string to the
  PatternFormatter.

**Differences**

- `v1.7` compiles with c++14, `v2` only compiles for c++17.
- `v1.7` on Windows supports wide character logging, `v2` has limited wide character support such as logging `wchar_t`
  , `std::wstring`, `std::wstring_view`. For example, logging `std::vector<std::wstring>` is not supported.
- `v1.7` on Windows requires the filepath used for the handlers as a wide strings, `v2` supports only filenames as
  narrow strings.

## v1.7.3

**Improvements/Fixes**

- Fix crash on windows when a long wstring (>500 chars) is logged ([#173](https://github.com/odygrd/quill/issues/173))
- Fix compiler error when trying to compile with
  -DQUILL_DISABLE_NON_PREFIXED_MACROS ([#174](https://github.com/odygrd/quill/issues/174))
- Fix a compile warning in clang ([#175](https://github.com/odygrd/quill/issues/175))

## v1.7.2

**Improvements/Fixes**

- Fix compile error when C++20 is used on windows ([#162](https://github.com/odygrd/quill/issues/162))

## v1.7.1

**Improvements/Fixes**

- Fix support for wide characters on Windows ([#168](https://github.com/odygrd/quill/issues/168))
- Fix compilation error when `Quill::Logger*` is stored as a class member in templated classes
- Add `FilenameAppend::DateTime` as an option when creating a file handler

## v1.7.0

**New Features**

- Add a new function `quill::get_all_loggers()` that returns all the existing
  loggers. ([#114](https://github.com/odygrd/quill/issues/114))
- Add `%(level_id)` to pattern formatter. ([#136](https://github.com/odygrd/quill/issues/136))
- Users can now specialise `copy_loggable<T>` to mark user defined types as safe to
  copy. ([#132](https://github.com/odygrd/quill/issues/132))

**Improvements/Fixes**

- Fix initializations for C++17.
- Fix compiler warning in `check_format()` function.
- Replace `QUILL_DUAL_QUEUE_MODE` with `QUILL_DISABLE_DUAL_QUEUE_MODE`.
- Update bundled fmt to 8.1.1
- Minor performance and accuracy improvements to rdtsc clock used by the backend thread.
- Fix compile error when C++20 is used. ([#162](https://github.com/odygrd/quill/issues/162))
- Fix `get_page_size()` to only call sysconf once. ([#160](https://github.com/odygrd/quill/issues/160))
- Fix incorrect timestamps in the log file when the system clock is
  updated. ([#127](https://github.com/odygrd/quill/issues/127))
- Previously if `quill:start(true)` was called more than once in the application, the signal handlers would get
  initialised again. Now any subsequent calls to `quill:start(true)` will now have no effect
  ([#167](https://github.com/odygrd/quill/issues/167))
- Previously when the max limit of rotated files in `RotatingFileHandler` was reached, quill would stop rotating and
  instead keep logging everything into the last log file. Now when the maximum limit of files is reached,
  quill will now keep rotating by replacing the oldest logs. ([#157](https://github.com/odygrd/quill/issues/157))
- Improve the backend logging thread responsiveness when variables are logged in loops without any delay
  from multiple threads. ([#116](https://github.com/odygrd/quill/issues/116))
- Fix some undefined behaviour issues reported via the AddressSantizer on the backend logging
  thread. ([#166](https://github.com/odygrd/quill/issues/166))

## v1.6.3

**Improvements/Fixes**

- Add support for `%(thread_name)` in PatternFormatter. ([#97](https://github.com/odygrd/quill/issues/97))
- Add missing header needed for recent versions of fmt. ([#95](https://github.com/odygrd/quill/issues/95))
- Force flush all active handlers on application exit.
- Update bundled fmt to 8.0.1

## v1.6.2

**Fixes**

- Fix WIN32 compilation error when `NOMINMAX` is already defined.
- Fix `string` to `wstring` MinGW conversion. ([#92](https://github.com/odygrd/quill/issues/92))
- Log enums via the main queue. ([#90](https://github.com/odygrd/quill/issues/90))
- Fix windows compiler error when `min/max` macros are defined. ([#94](https://github.com/odygrd/quill/issues/94))

## v1.6.1

**Improvements/Fixes**

- Fix windows C++20 build. ([#83](https://github.com/odygrd/quill/issues/83))
- Fix ARM build on windows.
- Fix `example_backtrace` and minor bug when destructing with empty backtrace.

## v1.6.0

**New Features**

- Dual queue mode offering even lower latencies on hot paths.
  See [Dual Queue Mode](https://github.com/odygrd/quill/wiki/9.-Dual-Queue-Mode).
- Added a signal handler for linux and windows. The signal handler flushes the log when the app crashes or
  exits. ([#1](https://github.com/odygrd/quill/issues/1))
- Added support for custom handlers. ([#75](https://github.com/odygrd/quill/issues/75))
- Quill now compiles and runs on Cygwin.

**Improvements/Fixes**

- The queue from the caller to the backend worker thread has been reworked. The new queue generates slightly better
  assembly than the previous one. Quill does no longer depend on mapping the same region of physical memory twice.
- Replaced an assertion check that could trigger incorrectly. ([#68](https://github.com/odygrd/quill/issues/68))
- Fixed build on `ARM_ARCH < 6`. ([#78](https://github.com/odygrd/quill/issues/78))
- Fixed compile errors when `QUILL_NOEXCEPTIONS`, `CMAKE_CXX_STANDARD 20`, `QUILL_USE_BOUNDED_QUEUE` are set.
- The unit tests have been moved to a separate binary with their own `main()`. This increased build times when building
  the tests, but the failures are now easier to debug on different CI platforms and the tests can also run faster in
  parallel.
- Fixed minor compiler warnings on windows.
- Upgraded bundled libfmt to `7.1.3`

**Note**

- If a custom queue capacity is defined using `#define QUILL_QUEUE_CAPACITY` after `1.6.0` the whole library needs to be
  recompiled.

## v1.5.2

- Removed the use of `fmt::format()` in `FileUtilities.cpp` as a workaround to the link errors in fmt v7. Use the header
  only version of libfmt when external libfmt is defiend is no longer required.

## v1.5.1

- When QUILL_FMT_EXTERNAL is defined, `quill` will use the header only version of `libfmt`. This is a workaround to the
  link errors after libftm v7

## v1.5.0

- Upgraded bundled libfmt to `7.1.2`
- Added `Filters`. The filter class can be used for filtering log records. Filters can be added to handler instances.
  See [example_filters.cpp](https://github.com/odygrd/quill/blob/master/examples/example_filters.cpp)
- It is now possible to set the log level severity on the handler objects.
  See [example_filters.cpp](https://github.com/odygrd/quill/blob/master/examples/example_handler_log_levels.cpp) ([#49](https://github.com/odygrd/quill/issues/49))
- Timestamp formatting optimisation for the backend worker thread.
- Free list allocator optimisation for the backend worker thread.
- Fixed PatternFormatter ignoring a portion of the pattern was ignored, when no format specifiers were
  present. ([#56](https://github.com/odygrd/quill/issues/56))
- When `%(function_name)` is used in PatternFormatter the namespace delimiter is replaced from `::` to `.` (Windows
  only). ([#61](https://github.com/odygrd/quill/issues/61))
- Arguments passed to the logger are no longer being evaluated when the log statement is not
  logged. ([#67](https://github.com/odygrd/quill/issues/67))
- PatternFormatter enhancement. It is now possible to pass [{fmt} string syntax](https://fmt.dev/latest/syntax.html)
  to `QUILL_STRING`. The default PatternFormatter string has been changed
  to: `"%(ascii_time) [%(thread)] %(fileline:<28) LOG_%(level_name) %(logger_name:<12) - %(message)"`. This results to
  the following log being properly aligned despite the different lengths of each filename and logger name.

```
22:31:07.995438465 [2666041] file1.h:11                   LOG_INFO      logger1      - Log from file.
22:31:07.995445699 [2666041] long_file2.h:11              LOG_INFO      logger_fl2   - Log from other file.
22:31:07.995457144 [2666041] a_longer_file_3.hpp:11       LOG_INFO      logger_fl2_l - Log from other file.
22:31:07.995462471 [2666041] example_trivial.cpp:30       LOG_TRACE_L3  root         - This is a log trace l3 example 1
```

## v1.4.1

- Do not force `quill` to always build as `static` library in cmake.
- Minor fix when `quill` is compiled with no exceptions.
- Add the option to disable the non prefixed macro definitions if `QUILL_DISABLE_NON_PREFIXED_MACROS` is
  defined. ([#40](https://github.com/odygrd/quill/issues/40))

## v1.4.0

- Added support for printing colour codes in the terminal.
  See [ConsoleHandler](https://github.com/odygrd/quill/wiki/2.-Handlers#consolehandler)
- RotatingFileHandler improvements and minor change in API.
  See [RotatingFileHandler](https://github.com/odygrd/quill/wiki/2.-Handlers#rotatingfilehandler)
- DailyFileHandler is removed and replaced by TimeRotatingFileHandler.
  See [TimeRotatingFileHandler](https://github.com/odygrd/quill/wiki/2.-Handlers#timerotatingfilehandler)
- Added backtrace logging. Log messages can be stored in a buffer and flushed later on demand.
  See [Backtrace Logging](https://github.com/odygrd/quill/wiki/6.-Backtrace-Logging)
- Added bundled `doctest` `2.4.0`
- Migrated all tests from `gtest` to `doctest`.
- Upgraded bundled libfmt to `7.0.3`

## v1.3.3

- Upgraded bundled libfmt to `7.0.2`
- Fixed compile error with libfmt versions > `7.0.0`

## v1.3.2

- Add a CMake option `QUILL_USE_BOUNDED_QUEUE` for bounded queue.
- Fixed a clang 10 warning
- Fixed MinGw build

## v1.3.1

- Minor CMake fixes when `QUILL_FMT_EXTERNAL` option is used.

## v1.3.0

**New Features**

- Added option `QUILL_NO_EXCEPTIONS` to disable exceptions, std::abort() is called instead of an
  exception. ([#16](https://github.com/odygrd/quill/issues/16))
- Exceptions thrown in the backend worker thread, will now call a user provided error handler callback to handle the
  error. ([#21](https://github.com/odygrd/quill/issues/21))
- Compile time checks for unsafe to copy user defined types. Non trivial user defined types must be explicitly tagged as
  safe to copy with the use of `QUILL_COPY_LOGGABLE;`. Otherwise they have to be formatted and passed as a string to the
  logger by the user. The old unsafe mode is still usable
  by `#define QUILL_MODE_UNSAFE` ([#20](https://github.com/odygrd/quill/issues/20))
- Added `QUILL_USE_BOUNDED_QUEUE`. In this mode no new queues get allocated but instead log messages get lost. Number of
  lost messages is reported to stderr.
- Minor hot path optimisation. The pointer to the metadata for each log message is no logger copied to the queue but
  passed as a template argument instead.
- Added a latency benchmark, easily extendable for any logger

**Improvements/Fixes**

- `QUILL_RDTSC_CLOCK` option is replaced by `QUILL_CHRONO_CLOCK` which is by OFF by default.
- Improve compiler error message when trying to log a non copy constructible user defined type
- Fix buffer reallocation bug on TimestampFormatter. In previous versions any timestamp format set to 'set_pattern'
  expanding to a string longer than 32 bytes would cause a crash. ([#24](https://github.com/odygrd/quill/issues/24))
- The backend logging thread will now copy all messages from the SPSC queue to a local priority queue. This keeps the
  SPSC less empty avoiding a potential allocation on the hot path.
- `std::string_view` is now promoted to `std::string` to take a deep copy
- The queue capacity has been moved from `config` to `Tweakme.h`.
- Multiple formats patterns support for `stdout` and `stderr` handlers.
  See [example_stdout_multiple_formatters.cpp](https://github.com/odygrd/quill/blob/master/examples/example_custom_formatter.cpp)
- `quill::start()` will now block until the backend worker has started.
- Upgraded bundled libfmt to `6.2.1`

## v1.2.3

- CMake changes to support package installation in conan.

## v1.2.2

- Support for `arm/arm64`. ([#19](https://github.com/odygrd/quill/issues/19))
- Add a cmake option `QUILL_ENABLE_INSTALL` to enable cpack.

## v1.2.1

- Improved `QUILL_RDTSC_CLOCK` tweak option. It is now possible to switch between using `rdtsc` or `std::chrono` clock
  without having to recompile quill as library.

## v1.2.0

- Linking and including an external version of `fmt` is now supported. See `TweakMe.h`
- Fixed compiler warnings when using clang's `-Wdocumentation`. ([#12](https://github.com/odygrd/quill/issues/12))
- Fixed a bug that wouldn't report a compile-time error for invalid format
  strings. ([#13](https://github.com/odygrd/quill/issues/13))
- Added process ID to Formatter. ([#14](https://github.com/odygrd/quill/issues/14))
- Enhanced timestamp formatting. The `timestamp_format` string passed
  in `handler->set_pattern(format_pattern, timestamp_format, timezone)` now accepts three additional specifiers `%Qms`
  , `%Qus`, `%Qus` that can be used to format the fractional seconds.
  See [here](https://github.com/odygrd/quill/wiki/3.-Formatters). ([#15](https://github.com/odygrd/quill/issues/15))

## v1.1.0

- Daily file handler. The file handler rollover every 24 hours
- Rotating file handler. The file handler will rollover based on the size of the file
- MinGW compatibility
- Added a CMake option `QUILL_VERBOSE_MAKEFILE`. Building Quill as a master project now defaults to non verbose makefile
  output unless `-DQUILL_VERBOSE_MAKEFILE=ON` is passed to CMake. ([#6](https://github.com/odygrd/quill/issues/6))
- Flush policy improvement. Previously Quill backend worker thread would never `flush`. This made watching the live log
  of the application harder because the user has to wait for the operating system to flush or `quill::flush()` had to be
  called on the caller threads. This has now been fixed, when the backend thread worker has no more log messages to
  process it will automatically `flush`. ([#8](https://github.com/odygrd/quill/issues/8))
- The log level names have been changed from `"LOG_INFO"`, `"LOG_DEBUG"`, etc to `"INFO"`, `"DEBUG"`, etc .. The default
  formatter string is now using `"LOG_"%(level_name)` instead of `%(level_name)` therefore there is now change in the
  behaviour. This change gives a lot of more flexibility to users who prefer to see e.g. `INFO` instead of `LOG_INFO` in
  the logs. ([#7](https://github.com/odygrd/quill/issues/7))
- An option has been added to append the date to the filename when using a
  FileHandler `quill::file_handler(filename, mode, FilenameAppend);`. ([#7](https://github.com/odygrd/quill/issues/7))
- It is now possible to specify the timezone of each handler timestamp. A new parameter is added
  to `file_handler->set_pattern(...)`. See `PatternFormatter::Timezone`
  . ([#7](https://github.com/odygrd/quill/issues/7))
- Rename `emit` as it can conflict with Qt macros. ([#4](https://github.com/odygrd/quill/issues/4))
- Upgraded `libfmt` to `6.2.0`.

## v1.0.0

- Initial release.
- Using `libfmt` to `6.1.2`.
