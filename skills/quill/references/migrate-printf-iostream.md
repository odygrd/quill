# printf, iostream, syslog and other loggers to Quill

## What to convert, at which level

Convert diagnostics only. Results, tables, `--help`, prompts, progress bars and data written to
stdout for a pipe are program output: leave them. A `printf` return value or a stream state that
the code tests is program logic, not logging.

| Clue | Level |
|---|---|
| `stderr`, `perror`, "error", "failed", "cannot" | `LOG_ERROR` |
| "warning", "retry", "deprecated", "falling back" | `LOG_WARNING` |
| status lines on `stdout` | `LOG_INFO` |
| under `#ifdef DEBUG`, `if (verbose)`, `if (debug_level > n)` | `LOG_DEBUG` or `LOG_TRACE_L1`. Remove the guard only where the logger's level then expresses the same condition in every build: `LOG_DEBUG` is compiled into release builds, and a separate verbosity setting may control more than these lines |
| printed before `abort()` or `exit(1)` | `LOG_CRITICAL`, then `logger->flush_log()` before the exit |

## Call sites

| Before | After |
|---|---|
| `printf("loaded %d items in %.2f s\n", n, secs);` | `LOG_INFO(logger, "loaded {} items in {:.2f} s", n, secs);` |
| `fprintf(stderr, "cannot open %s: %s\n", path, strerror(errno));` | `LOG_ERROR(logger, "cannot open {}: {}", path, std::generic_category().message(errno));` |
| `perror("bind");` | `LOG_ERROR(logger, "bind: {}", std::generic_category().message(errno));` |
| `printf(message);`, `puts(message);` | `LOG_INFO(logger, "{}", message);` |
| one line built by several `printf` calls or `<<` statements | one statement with all the values |
| `std::cout << "loaded " << n << " items\n";` | `LOG_INFO(logger, "loaded {} items", n);` |
| `std::cerr << "error: " << e.what() << std::endl;` | `LOG_ERROR(logger, "error: {}", e.what());` |
| `std::clog << object << '\n';` with an `operator<<` | `QUILL_LOGGABLE_DEFERRED_FORMAT(T)` or `QUILL_LOGGABLE_DIRECT_FORMAT(T)` once (`quill/HelperMacros.h`), then `LOG_INFO(logger, "{}", object);` |
| `std::ostringstream os; os << ...; log(os.str());`, `log(std::format("x {}", x));` | one `LOG_*` with the values as arguments: do not format on the calling thread |
| `fflush(stdout);`, `std::endl`, `std::flush` | delete; where the code waits for the output, `logger->flush_log()` on each thread that wrote it: it covers the calling thread's records |
| `syslog(LOG_ERR, "x %d", a);` | `QUILL_LOG_ERROR(logger, "x {}", a);` on a logger with a `quill::SyslogSink` |
| `LOG_DEBUG`, `LOG_INFO`, `LOG_NOTICE`, `LOG_WARNING`, `LOG_ERR`, `LOG_CRIT` and above as priorities | `QUILL_LOG_DEBUG`, `QUILL_LOG_INFO`, `QUILL_LOG_NOTICE`, `QUILL_LOG_WARNING`, `QUILL_LOG_ERROR`, `QUILL_LOG_CRITICAL`; `LOG_ALERT` and `LOG_EMERG` then reach syslog as `LOG_CRIT` |
| `openlog("app", LOG_PID, LOG_DAEMON);` | `quill::SyslogSinkConfig` with `set_identifier("app")`, `set_options(LOG_PID)`, `set_facility(LOG_DAEMON)` |

- Remove the trailing `\n`: Quill ends each record with one.
- Double the `{` and `}` that are part of the text. `%` is an ordinary character.
- Read `errno` before anything else in the statement can change it. MSVC deprecates `strerror`
  (C4996): `std::generic_category().message(error)` from `<system_error>` replaces it.
- `char` buffers and `char const*` are copied by the call, so stack buffers are safe. A null
  `char const*` prints as an empty string, not `(null)`.
- `<syslog.h>` defines `LOG_INFO`, `LOG_DEBUG`, `LOG_NOTICE` and `LOG_WARNING` as numbers. In a file
  that includes it define `QUILL_DISABLE_NON_PREFIXED_MACROS` before `quill/LogMacros.h` and use
  the `QUILL_LOG_*` names; elsewhere remove the include with the last `syslog()` call.

## printf specifiers

Length modifiers (`h`, `l`, `ll`, `z`, `j`, `t`, `PRIu64`) disappear: the argument's type decides,
so cast where the code relied on printf's conversion (`%hhu` prints 257 as 1).

| printf | {fmt} | Note |
|---|---|---|
| `%d` `%i` `%u` `%ld` `%zu` `%" PRIu64 "` | `{}` | |
| `%s` | `{}` | pass a `std::string` directly, without `.c_str()` |
| `%c` | `{}` for a `char`, `{:c}` for an `int` | |
| `%f`, `%.2f`, `%e`, `%g` | `{:f}`, `{:.2f}`, `{:e}`, `{:g}` | a plain `{}` prints the shortest exact form (`1.5`, not `1.500000`) |
| `%x`, `%X`, `%o`, `%#x` | `{:x}`, `{:X}`, `{:o}`, `{:#x}` | a negative value prints with a sign (`-ff`): cast to unsigned |
| `%p` | `{}` | with `static_cast<void const*>(p)` |
| `%5d`, `%-5d`, `%05d`, `%+d` | `{:5}`, `{:<5}`, `{:05}`, `{:+}` | |
| `%10s`, `%-10s` | `{:>10}`, `{:<10}` | strings are left-aligned by default in {fmt}, right-aligned in printf |
| `%*d` (width, value), `%.*f` (precision, value) | `{:{}}`, `{:.{}f}` (value first) | the argument order is reversed. A negative width means `{:<{}}` with its absolute value, a negative precision none (`{:f}`): Quill reports `width/precision is out of range` |
| `%.5s`, `%.*s` (length, pointer) | `{}` | with `std::string_view{pointer, strnlen(pointer, length)}` for a non-null pointer: printf reads at most `length` bytes, up to a NUL, while `{:.5}` reads the whole C string |
| `%1$s %2$d` | `{0} {1}` | zero-based; a string cannot mix them with plain `{}` |
| `%%` | `%` | |
| `%m` (glibc) | `{}` | with `std::generic_category().message(errno)` |
| `%d` on a `bool` or a `char`, `%d` on an enum | `{:d}`, `{}` with a cast or `format_as` | a plain `{}` prints `true` or `false`, or the character |
| `%hhu` on a `uint8_t` | `{}` | prints the number; only plain `char` prints as a character |

## Stream manipulators

`std::hex`, `std::fixed`, `std::setprecision`, `std::boolalpha`, `std::left` and `std::setfill` stay
in effect for the rest of the chain: repeat the spec in every field they applied to. `std::setw`
applies to the next value only.

| iostream | {fmt} |
|---|---|
| `<< std::hex << x`, with `std::uppercase`, with `std::showbase` | `{:x}`, `{:X}`, `{:#x}`; cast a negative `x` to unsigned, as for `%x` |
| `<< std::setw(8) << x`, with `std::left` | `{:>8}`, `{:<8}` |
| `<< std::setfill('0') << std::setw(8) << x` | `{:08}` for a number, `{:0>8}` for a string |
| `<< std::fixed << std::setprecision(2) << x`, `<< std::scientific << x` | `{:.2f}`, `{:e}` |
| `<< x` for a `double` (6 significant digits) | `{:g}` to keep the digits, `{}` for the shortest exact form |
| `<< std::boolalpha << flag`, `<< flag` | `{}`, `{:d}` |
| `<< c` for a `uint8_t` or `int8_t` (a character) | `{}` prints the number: decide which was meant |
| `<< pointer` | `{}`: a `char`, `signed char` or `unsigned char` pointer streams its text, so pass it as a `char const*` (`reinterpret_cast` the other two); any other pointer as `static_cast<void const*>(pointer)` |

## The project's own macros and functions

When the project funnels logging through its own macros, change the macro bodies and keep the call
sites; only their format strings change from `%` to `{}`. The source location comes from Quill's
pattern, so the macro no longer passes `__FILE__` and `__LINE__`.

```cpp
// file: project_log.h
#pragma once

// The project's macro names equal Quill's short names: keep only the prefixed ones
#define QUILL_DISABLE_NON_PREFIXED_MACROS
#include "quill/LogMacros.h"
#include "quill/Logger.h"

namespace project
{
extern quill::Logger* logger; // created in the setup file
}

// Before: #define LOG_INFO(fmt, ...) fprintf(stdout, "[INFO] %s:%d " fmt "\n", __FILE__, __LINE__, ##__VA_ARGS__)
#define LOG_INFO(fmt, ...) QUILL_LOG_INFO(project::logger, fmt, ##__VA_ARGS__)
#define LOG_WARN(fmt, ...) QUILL_LOG_WARNING(project::logger, fmt, ##__VA_ARGS__)
#define LOG_ERROR(fmt, ...) QUILL_LOG_ERROR(project::logger, fmt, ##__VA_ARGS__)
```

```cpp
// file: report.cpp
#include "project_log.h"

quill::Logger* project::logger{nullptr};

void report(int items, double seconds) { LOG_INFO("loaded {} items in {:.2f} s", items, seconds); }
```

A variadic function (`void log_info(const char* fmt, ...)` with a `va_list`) cannot forward to
Quill: its format is a run-time string and its arguments are untyped. Replace it with a macro of
the same name as above. As a bridge, format into a buffer with `vsnprintf` and log
`QUILL_LOG_INFO(logger, "{}", buffer)`: that formats on the calling thread and reports the bridge
as the source location.

## Other logging libraries

Build the mapping in four steps and then proceed as for the libraries above.

1. Call forms: list the macros and functions the code calls. Each is {fmt} style (carries over),
   `printf` style or stream style (tables above).
2. Levels: map each to a Quill level. One that ends the process becomes `LOG_CRITICAL`,
   `logger->flush_log()`, `std::abort()`.
3. Setup: destinations become sinks, the layout a pattern, initialisation the project's setup.
4. Checks and assertions are not logging: see `CHECK` in [migrate-glog-boost.md](migrate-glog-boost.md),
   which also fits Abseil logging, easylogging++ and g3log.

A dependency that logs through a callback keeps its own source location with
`QUILL_LOG_RUNTIME_METADATA`: [features.md](features.md).
