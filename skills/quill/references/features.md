# Statement features

Every macro also exists with a `QUILL_` prefix (`QUILL_LOG_INFO`). A macro is one statement; when
its level is off it evaluates none of the arguments after the logger.

## Named arguments, LOGV, LOGJ

```cpp
std::string method{"POST"};
int status{200};

LOG_INFO(logger, "{method} returned {status} in {elapsed_ms} ms", method, status, 12.5);
LOGJ_INFO(logger, "request done", method, status); // the names are the argument texts
```

- A placeholder name can be UTF-8. Arguments are still matched by position, one per
  placeholder: `"{x}:{x}"` takes two. Names become the keys of JSON sinks ([output.md](output.md))
  and the content of `%(named_args)`.
- An argument of a `{}` next to named placeholders, or beyond the placeholders, gets its zero-based
  index as key: `_2` for a third argument.
- `fmtquill::arg("name", value)` is not loggable.
- `LOGV_` and `LOGJ_` take up to 26 arguments and name each after its source text, so pass plain
  variables. Both have `_LIMIT`, `_LIMIT_AT`, `_LIMIT_EVERY_N`, `_TAGS` and `_DYNAMIC` forms.
- `LOGJ_` with `config::port`, `*ptr` or `(x)` can make an invalid format string (a formatting
  error, fatal with `QUILL_NO_EXCEPTIONS`); write `LOG_INFO(logger, "port {port}", config::port)`.
  Members such as `request.id` work.

## Levels, rate limits, tags

```cpp
if (logger->should_log_statement(quill::LogLevel::Debug))
{
  // preparation for LOG_DEBUG; it runs even if QUILL_COMPILE_ACTIVE_LOG_LEVEL removes LOG_DEBUG,
  // so put an expensive value that is one expression in the macro's arguments instead
}

LOG_WARNING_LIMIT(std::chrono::seconds{1}, logger, "queue is full, depth {}", 12); // "... depth 12 (4x)"
unsigned long long replay_ms{2500};
LOG_INFO_LIMIT_AT(1000, replay_ms, logger, "processed replay event");
LOG_INFO_LIMIT_EVERY_N(100, logger, "processed {} items", 300);                     // calls 0, 100, 200, ...
LOG_ERROR_TAGS(logger, TAGS("net", "tls"), "handshake failed");                     // "#net #tls handshake failed"
```

- Rate-limit state is per call site and per thread. Both `_LIMIT` and `_LIMIT_AT` append the occurrence count,
  `(1x)` when no calls were suppressed. `_LIMIT` uses the steady clock and needs `<chrono>`.
- `_LIMIT_AT` takes the interval and clock reading as non-negative integer counts in the same units.
  Each call site should use one timeline per thread.
- `TAGS(...)` takes up to 6 string literals, shown by `%(tags)` in a text pattern and as `tags` in
  JSON and logfmt records (v15). A tag must not contain a space followed by `#`. Tags chosen at run
  time: `quill::Tags` of the function API, or their text (`"#net "`) as the `tags` argument of
  `QUILL_LOG_RUNTIME_METADATA_DEEP` or `_HYBRID`.
- `LOG_DYNAMIC(logger, level, fmt, ...)` keeps the format string by pointer: pass a literal.

## MDC: fields for every record of a thread

```cpp
logger->set_mdc("request_id", 42, "user", "alice"); // key, value pairs; values are copied now
LOG_INFO(logger, "request started");                // "request started [request_id: 42, user: alice]"
logger->erase_mdc("user");
logger->clear_mdc();
```

- The fields belong to the calling thread, whichever logger sets them. A thread it starts and a task it
  hands to a thread pool do not have them: pass the values and call `scoped_mdc()` there.
- `auto request = logger->scoped_mdc("request_id", 42);` restores all previous fields on scope
  exit. Keep guards local, nested and on the same thread. End them before logger removal or backend stop.
  Not in a sink or another backend callback: add the values to the message there.
- The default pattern, `simple_logger()` and `simple_logger_with_signal_handler()` print the fields
  after the message. Include `%(mdc)` in custom patterns and use `BackendOptions::mdc_format` for the layout.

## Backtrace: recent statements, written when an error occurs

```cpp
logger->init_backtrace(64, quill::LogLevel::Error); // a ring of 64 records, written when an error is logged

LOG_BACKTRACE(logger, "step {} state {}", 3, "connecting"); // stored, not written
LOG_ERROR(logger, "connect failed");                        // written, then the stored records
logger->flush_backtrace();                                  // or write them on demand
```

- Only `LOG_BACKTRACE` statements are stored, not other statements below the logger's level.
- Without `init_backtrace()` the records are lost and stderr shows
  `logger->init_backtrace(...) needs to be called first`. With the default second argument
  (`LogLevel::None`) only `flush_backtrace()` writes them.
- They are written after the record that triggered them, with level `BACKTRACE` and their original
  timestamps.

## Function API

```cpp
#include "quill/LogFunctions.h"

void log_with_functions(quill::Logger* logger)
{
  quill::info(logger, "user {} logged in from {}", "alice", "10.0.0.5");
  quill::log(logger, quill::LogLevel::Warning, "level chosen at run time: {}", 1);
  quill::error(logger, quill::Tags{"net", "tls"}, "handshake failed after {} ms", 30);

  char const format[] = "not a literal: {}";
  quill::debug(logger, +format, 5); // C++20: a format that is not a literal is passed as a pointer and copied
}
```

| | Macros | `quill::tracel3` ... `quill::critical`, `quill::backtrace`, `quill::log` |
|---|---|---|
| Arguments when the level is off | not evaluated | evaluated |
| Null logger | crash | no-op |
| `QUILL_COMPILE_ACTIVE_LOG_LEVEL` | removes the statement | no effect |
| Format string | a literal, never copied | a literal without tags in C++20: not copied; otherwise copied on each call |
| Rate limits, `LOGV`, `LOGJ` | yes | no |

Use the macros unless the project forbids macros. The functions are class templates used as
functions: call them as statements, do not store or wrap them.

## Records from another API

For a callback of a C library, a script engine or another logger, which supplies its own source
location and level:

```cpp
void on_vendor_log(quill::Logger* logger, int severity, char const* file, int line, char const* function, char const* text)
{
  quill::LogLevel const level = severity >= 3 ? quill::LogLevel::Error : quill::LogLevel::Info;
  QUILL_LOG_RUNTIME_METADATA(logger, level, file, static_cast<uint32_t>(line), function, "{}", text);
}
```

It copies `file`, `function` and the format, so the callback's buffers may be reused. Pass the
text as an argument of `"{}"`, never as the format. The `_DEEP` form takes tags before the format:
`QUILL_LOG_RUNTIME_METADATA_DEEP(logger, level, file, line, function, tags, fmt, ...)`.
`_HYBRID` copies the format and tags but keeps pointers to file and function, and `_SHALLOW` keeps
pointers to all four: a string kept by pointer must stay valid and unchanged until the record is
written.

## C code (v15.1)

C files include only `quill/c/c_api.h`. It has its own C versions of the `QUILL_LOG_` macros:
`quill/LogMacros.h` does not compile in C. Compile them as C11 or later (`/std:c11` with MSVC).
Exactly one C++ file of the program includes `quill/c/c_api_impl.h`, which defines the functions.

```c
#include "quill/c/c_api.h"

void log_request(quill_logger* logger, int id, double elapsed_ms)
{
  QUILL_LOG_INFO(logger, "Request {} took {:.2f} ms", id, elapsed_ms);
}
```

- `quill_simple_logger("stdout")`, or with a file name, starts the backend and returns a logger. For
  other sinks and options create the logger in C++, in an `extern "C"` function that C code calls once:
  `quill_get_logger("app")` returns it, or `NULL`. Reach other features, such as the MDC, in the same way.
- Up to 16 arguments: numbers, enums, `bool`, `char`, strings and `void` pointers. Anything else does
  not compile. `'x'` and `true` are `int` in C11: write `(char)'x'` and `(bool)true`.
- A wrong format string is an error at run time. A `NULL` logger logs nothing.
- Other languages call `quill_log()` of a shared library that compiles the C++ file with
  `QUILL_DLL_EXPORT`. Call `quill_stop()` before that library is unloaded, and on Windows also
  before the program exits.
- For Python start from `examples/c_api/log_from_python.py`, which loads that library with `ctypes`.
  Each worker process creates its own `Logger` and ends each task with `logger.flush()`: otherwise
  its last messages can be lost.
- Only for a shared library that exposes nothing but C functions and whose callers should log through
  it: `examples/c_api/mylib.cpp`. C++ callers share one Quill and use the C++ macros instead.

## StopWatch and StringRef

```cpp
#include "quill/StopWatch.h"
#include "quill/StringRef.h"

void log_step(quill::Logger* logger)
{
  quill::StopWatchTsc stopwatch;                   // or quill::StopWatchChrono
  LOG_INFO(logger, "step took {:.6}s", stopwatch); // elapsed seconds, read at the call

  static constexpr std::string_view build_id{"2025-01-31-a1b2c3"};
  LOG_INFO(logger, "build {}", quill::utility::StringRef{build_id}); // queues the pointer, not the text
}
```

Use `StringRef` only for strings that remain valid and unchanged until the backend reads them.
Pass temporary `std::string` values directly so Quill copies them.
