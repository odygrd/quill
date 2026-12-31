# Old Quill APIs and their v15 form

Code recalled from memory or copied from an old answer is usually a left-hand form below: a removed
name, a changed signature, or valid code that now behaves differently.

## Which version is installed

| Evidence | Version |
|---|---|
| `#define QUILL_VERSION_MAJOR` in `quill/core/Attributes.h` | v14 or later |
| `VersionMajor{N}` in `quill/Backend.h` and no `QUILL_VERSION_MAJOR` | v4 to v13; `N` is the major version |
| `quill/Quill.h` exists, a compiled `libquill` | v1 to v3 |
| `GIT_TAG` of `FetchContent_Declare(quill ...)`, `quill` in `vcpkg.json` or a Conan file | that version; its headers are in the build tree or the package cache |

Do not upgrade Quill as a side effect of another task. For an older Quill, write code from its
installed headers and the examples of its tag, and take a form from this skill only after checking
that those headers have it. `LOG_BINARY`, `BinaryWriter`, `PcapWriter`, `MemberwiseCodec`,
`set_file_header`, `ClockSource` and `LogRecord` do not exist before v14; metrics, MDC and
`Frontend::create_logger` before v12; `quill/SimpleSetup.h` before v11; `quill/LogFunctions.h`,
`quill/HelperMacros.h` and `set_immediate_flush` before v10.

## v1 to v3: the `quill::start()` API

| Old | v15 |
|---|---|
| `#include "quill/Quill.h"`, linking `libquill` | `quill/Backend.h`, `quill/Frontend.h`, `quill/sinks/*.h` in the setup file, `quill/Logger.h` and `quill/LogMacros.h` where logging; header-only target `quill::quill` |
| `quill::start();` | `quill::Backend::start();` |
| `quill::start(true);` (signal handler) | `quill::Backend::start(quill::BackendOptions{}, quill::SignalHandlerOptions{});` |
| `quill::Config cfg; quill::configure(cfg);` | `quill::BackendOptions` passed to `Backend::start()`; queue settings in a `FrontendOptions` type |
| `cfg.backend_thread_sleep_duration`, `cfg.backend_thread_cpu_affinity`, `cfg.backend_thread_name` | `BackendOptions::sleep_duration`, `cpu_affinity` (a `std::vector<uint16_t>`), `thread_name` |
| `cfg.default_handlers`, `quill::set_default_logger_handler(h)` | no default logger: pass sinks to `Frontend::create_or_get_logger` |
| `cfg.enable_console_colours`, `quill::enable_console_colours()` | on by default; `ConsoleSinkConfig::set_colour_mode` |
| `quill::get_logger()`, `quill::get_root_logger()` | no root logger: keep the `quill::Logger*` you created |
| `quill::get_logger("name")` | `quill::Frontend::get_logger("name")`, `nullptr` when missing |
| `quill::create_logger("name", handler)` | `quill::Frontend::create_or_get_logger("name", sink)` |
| `quill::Handler*`, `std::shared_ptr<quill::Handler>` | `std::shared_ptr<quill::Sink>` |
| `quill::stdout_handler()`, `quill::stderr_handler()` | `Frontend::create_or_get_sink<quill::ConsoleSink>("id")`; stderr with `ConsoleSinkConfig::set_stream("stderr")` |
| `quill::file_handler("f.log", "w")`, `quill::FileHandlerConfig` | `Frontend::create_or_get_sink<quill::FileSink>("f.log", config)`, `quill::FileSinkConfig` |
| `quill::rotating_file_handler(...)`, `quill::time_rotating_file_handler(...)` | `quill::RotatingFileSink`, `quill::RotatingFileSinkConfig` |
| `quill::json_file_handler(...)`, `quill::null_handler()`, `quill::create_handler<T>(...)` | `quill::JsonFileSink`, `quill::NullSink`, `Frontend::create_or_get_sink<T>(...)` |
| `handler->set_pattern("%(ascii_time) ...", "%H:%M:%S.%Qns", quill::Timezone::GmtTime)` | `quill::PatternFormatterOptions{...}` as an argument of `create_or_get_logger` |
| `%(ascii_time)`, `%(filename)`, `%(pathname)`, `%(function_name)`, `%(level_name)`, `%(level_id)`, `%(lineno)`, `%(logger_name)`, `%(thread)`, `%(process)`, `%(fileline)`, `%(custom_tags)`, `%(structured_keys)` | `%(time)`, `%(file_name)`, `%(full_path)`, `%(caller_function)`, `%(log_level)`, `%(log_level_short_code)`, `%(line_number)`, `%(logger)`, `%(thread_id)`, `%(process_id)`, `%(short_source_location)`, `%(tags)`, `%(named_args)` |
| `quill::flush()`, `quill::preallocate()`, `quill::wake_up_logging_thread()` | `logger->flush_log()`, `quill::Frontend::preallocate()`, `quill::Backend::notify()` |
| `quill::remove_logger(logger)` | `quill::Frontend::remove_logger(logger)` or `remove_logger_blocking(logger)` |
| `quill::TimestampClock`, `quill::TimestampClockType::Custom` | `quill::UserClockSource`, `quill::ClockSource::custom(clock)` |
| `LOG_INFO_CFORMAT(logger, "%d", x)`, `LOG_INFO_NOFN(...)` | `LOG_INFO(logger, "{}", x)` |
| `QUILL_DYNAMIC_LOG(logger, level, ...)` | `LOG_DYNAMIC(logger, level, ...)` |
| `QUILL_ROOT_LOGGER_ONLY`, `LOG_INFO("text")` without a logger | wrap `QUILL_LOG_INFO` in a macro of your own: [setup.md](setup.md) |
| `QUILL_ACTIVE_LOG_LEVEL QUILL_LOG_LEVEL_INFO` | `QUILL_COMPILE_ACTIVE_LOG_LEVEL=QUILL_COMPILE_ACTIVE_LOG_LEVEL_INFO` |
| `QUILL_USE_BOUNDED_QUEUE` | `FrontendOptions::queue_type` |
| `fmt::formatter<T>` | `fmtquill::formatter<T>`. v15 has `QUILL_FMT_EXTERNAL` again, for [{fmt} 12](types.md#a-type-that-already-has-a-formatter) |
| `QUILL_COPY_LOGGABLE`, `quill::copy_loggable<T>`, any type with `operator<<` | a formatter and a `quill::Codec<T>`: [types.md](types.md) |

## v4 to v14: same shape, changed details

`Backend::start()` and `Frontend::create_or_get_logger()` exist since v4. "Since" is the version
that introduced the right-hand form.

| Old | Since | v15 |
|---|---|---|
| `create_or_get_logger("n", sink, "%(time) ...", "%H:%M:%S", quill::Timezone::GmtTime)` | v7 | `create_or_get_logger("n", sink, quill::PatternFormatterOptions{"%(time) ...", "%H:%M:%S", quill::Timezone::GmtTime})` |
| `..., pattern_options, quill::ClockSourceType::System)` | v14 | `..., pattern_options, quill::ClockSource::system())` |
| `..., pattern_options, quill::ClockSourceType::User, &clock)` | v14 | `..., pattern_options, quill::ClockSource::custom(clock)` |
| `uint64_t now() const override` in a user clock | v14 | `uint64_t now() const noexcept override` |
| `quill::Backend::start_with_signal_handler<quill::FrontendOptions>()` | v15 | `quill::Backend::start(quill::BackendOptions{}, quill::SignalHandlerOptions{})` |
| `quill::Backend::start<quill::FrontendOptions>(backend_options, signal_handler_options)` | v15 | `quill::Backend::start(backend_options, signal_handler_options)`. Keep the signals and timeout. v7.3 to v14.1 need the `<quill::FrontendOptions>` form. |
| `quill/Backend.h` alone for `quill::Logger` or `quill::FrontendOptions` | v15 | include `quill/Logger.h` or `quill/Frontend.h` |
| `quill::init_signal_handler<quill::FrontendOptions>()` on Windows | v15 | `quill::init_signal_handler()` |
| `quill::SignalHandlerOptions::logger_name`, `excluded_logger_substrings` | v15 | `quill::BackendOptions::signal_handler_logger_name`, `signal_handler_excluded_logger_substrings` |
| `quill::PatternFormatterOptions("%(message)", ...)` with parentheses | v15 | `quill::PatternFormatterOptions{"%(message)", ...}`: an aggregate without a constructor |
| `backend_options.mdc_format_pattern = " [{}={}, ]"` | v15 | `backend_options.mdc_format = {" [", "=", ", ", "]"}`: prefix, key/value separator, field separator, suffix |
| `quill::detail::rdtsc()` | v15 | `quill::rdtsc()` from `quill/core/Rdtsc.h` |
| `std::static_pointer_cast<quill::FileSink>(Frontend::create_or_get_sink<quill::FileSink>(...))` | v14 | no cast: `create_or_get_sink<T>` returns `std::shared_ptr<T>` |
| `void write_log(MacroMetadata const*, uint64_t, std::string_view, ...)` or `write_log_message(...)` in a sink | v14 | `void write_log(quill::LogRecord const& record) override` |
| `void flush_sink() override` | v14 | `void flush_sink(quill::SinkFlushReason) override`; since v15 without `final` and `noexcept` in the `MyFileSink` of a `quill::RotatingSink<MyFileSink>` |
| `bool filter(MacroMetadata const*, uint64_t, ...) noexcept` | v14 | `bool filter(quill::LogRecord const& record) noexcept override`; since v15 without `noexcept` if it can throw |
| `write_metric(MetricMetadata const*, ...)` | v14 | `void write_metric(quill::MetricRecord const& record) override` |
| `std::initializer_list<std::pair<std::string_view, std::string_view>>` passed as `publish_dynamic_metric` labels | v15 | `std::initializer_list<quill::MetricLabelView>`; inline `{{"method", method}}` is unchanged |
| `generate_json_message(...)` with many parameters | v14 | `generate_json_message(quill::LogRecord const& record, char const* message_format)` |
| `struct MyOptions { /* every member */ };` | v14 | `struct MyOptions : quill::FrontendOptions { /* only what changes */ };` |
| `quill::loglevel_from_string("info")` | v14 | `quill::log_level_from_string("info")` |
| `quill::detail::SizeCacheVector` in a codec | v14 | `quill::SizeCacheVector` |
| `-DQUILL_ENABLE_IMMEDIATE_FLUSH=0`, `QUILL_IMMEDIATE_FLUSH` | v14, v10 | `logger->set_immediate_flush(n)` at run time; `static constexpr bool enable_immediate_flush = false;` in the frontend options compiles the check out |
| `ConsoleSinkConfig::Colours::set_colours_enabled(false)` | v9 | `ConsoleSinkConfig::set_colour_mode(quill::ConsoleSinkConfig::ColourMode::Never)` |
| `quill::BinaryWriter writer{...}`, `quill::PcapWriter writer{...}` | v15 | `quill::BinaryWriter<quill::FrontendOptions> writer{...}`, `quill::PcapWriter<quill::FrontendOptions> writer{...}` |
| `quill::BinaryWriterImpl<Options>`, `quill::PcapWriterImpl<Options>` | v15 | `quill::BinaryWriter<Options>`, `quill::PcapWriter<Options>` |
| `void` return from `CsvWriter::append_row(...)` or `write_header()` | v15 | `bool` for queue acceptance. Drop `return` in void forwarding functions and change exact member pointer types. |
| `csv_writer.write_header(file)` in a `FileEventNotifier::after_open` callback | v15 | `sink_config.set_file_header(std::string{Schema::header} + "\n")`, which a `CsvWriter` given a file name calls itself |
| `quill::MacroMetadata::contains_named_args(format)` | v15 | `has_named_args()` of the `quill::MacroMetadata` built with that format |
| `quill::CsvWriter<S, O> writer{"f.csv"}` truncating the file | v14 | it appends; pass `'w'` to truncate |
| `FileSinkConfig::set_open_mode("r+")` and other modes | v14 | only `'a'`, `'w'`, `"ab"`, `"wb"`; others throw |
| `quill::info(logger, local_char_array, ...)` in C++20 | v14 | `quill::info(logger, +local_char_array, ...)` |
| `quill::TriviallyCopyableTypeCodec<T>` | v8.2 | `quill::DeferredFormatCodec<T>` |
| `quill::ConsoleColours`, `create_or_get_sink<quill::ConsoleSink>("id", colours, "stderr")` | v9 | `quill::ConsoleSinkConfig` with `set_colours`, `set_colour_mode`, `set_stream` |
| `FrontendOptions::huge_pages_enabled`, `QueueType::UnboundedUnlimited` | v9 | `huge_pages_policy`, `UnboundedBlocking` with `unbounded_queue_max_capacity` |
| `quill/sinks/JsonFileSink.h`, `quill/sinks/JsonConsoleSink.h`, `quill::JsonFileSinkConfig` | v8 | `quill/sinks/JsonSink.h`, `quill::FileSinkConfig` |
| `BackendOptions::backend_cpu_affinity` | v7 | `cpu_affinity` |
| `BackendOptions::cpu_affinity = 5`, a number | v12 | `cpu_affinity = {5}`, a `std::vector<uint16_t>` |
| `LOG_INFO_WITH_TAGS(logger, quill::Tags{...}, ...)` | v7 | `LOG_INFO_TAGS(logger, TAGS("a", "b"), ...)` |
| `ArgSizeCalculator<T>`, `Encoder<T>`, `Decoder<T>` | v6 | one `quill::Codec<T>` |
| `logger->should_log_message<level>()`, `%(log_level_id)` | v5 | `should_log_statement`, `%(log_level_short_code)` |
| `BackendOptions::enable_strict_log_timestamp_order`, `QUILL_COMPILE_OUT_LOG_LEVEL` | v4.4, v4.2 | `log_timestamp_ordering_grace_period`, `QUILL_COMPILE_ACTIVE_LOG_LEVEL` |

## Upgrading v14 to v15

Apply the rows marked v15, then re-check behaviour that changed without a compile error: a logger
set to `LogLevel::None` also stops its `LOG_BINARY` records and CSV rows, unless
`FrontendOptions::check_runtime_log_level` is `false`; the loggers of `CsvWriter`, `BinaryWriter`
and `PcapWriter` start at `LogLevel::Info`, `get_valid_logger()` no longer returns them, and code
that logs to every logger of `get_all_loggers()` must skip their `__csv__` and `__binary__` names
(`Frontend::set_log_level()` sets the level of the others); every `Backend::start()` on POSIX blocks
`BackendOptions::blocked_signals` on the backend thread; with `SignalHandlerOptions` the backend
writes the signal message after the queued records, with its own timestamp, a crash on POSIX also
runs the handler installed before `Backend::start()`, a sink writing to a
closed pipe or past the file size limit ends the program by `SIGPIPE` or `SIGXFSZ` unless the
application ignores them, and on Windows Ctrl+C exits with status 0 only when the backend has a
logger for the message, and `abort()` flushes and ends as without Quill, not with exit code 3 as after `init_signal_handler()`; a rotating
sink with rotation configured throws `QuillError` when its file name is a symbolic link; with
`add_metadata_to_multi_line_logs`, the default, a multi-line message with named arguments gets the
metadata on every line, unless the pattern has `%(named_args)`; the JSON `message` is the formatted
message, not the format string, which `JsonSinkConfig::set_template_key()` adds; the JSON key of
the level is `level`, not `log_level`, the time is in RFC 3339, not in nanoseconds since epoch, and
named arguments that are numbers or bools have no quotes; the JSON sinks write the thread's
MDC fields as the object `mdc` and the logfmt sinks as keys after the named arguments; JSON and logfmt
records have the tags of a statement as `tags`, and an argument of that name as `tags_1`; the default
timestamp starts with the date; a `StreamSink` given a `FILE*` keeps its first argument as a label, even `"stdout"`; UTF-8 in string arguments is written as it is, not
as `\xNN`. The full list is the v15.0.0 section of
[CHANGELOG.md](https://github.com/odygrd/quill/blob/master/CHANGELOG.md).

## Upgrading v13 to v14

Apply the rows marked v14, then re-check behaviour that changed without a compile error:
`BackendOptions::sleep_duration` defaults to 500 us, 10 ms on Android (was 100 us), and with `0`
the backend pauses `spin_wait_duration` (10 us) when every queue is empty; on POSIX the built-in
signal handler ends the process by the signal after flushing on Ctrl-C and `SIGTERM`; a custom
`check_printable_char` is called once per byte value at startup; each queued record is padded to
8 bytes, so a bounded queue holds fewer. The full list is the v14.0.0 section of
[CHANGELOG.md](https://github.com/odygrd/quill/blob/master/CHANGELOG.md).
