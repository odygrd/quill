# Migrating a codebase to Quill

Read this file, then the mapping for the library in use:

| From | Read |
|---|---|
| spdlog | [migrate-spdlog.md](migrate-spdlog.md) |
| fmtlog, NanoLog | [migrate-fmtlog-nanolog.md](migrate-fmtlog-nanolog.md) |
| glog, Boost.Log, other stream-style libraries | [migrate-glog-boost.md](migrate-glog-boost.md), and for the `<<` chains [migrate-printf-iostream.md](migrate-printf-iostream.md) |
| `printf`, `std::cout`, `syslog()`, the project's own macros, any other library | [migrate-printf-iostream.md](migrate-printf-iostream.md) |

## Inventory

```sh
rg -n 'spdlog/|\bspdlog::|\bSPDLOG_[A-Z_]+'
rg -n 'fmtlog|\bFMTLOG|\blog[diwe][ol]?\s*\('
rg -n 'glog/|google::(InitGoogleLogging|InstallFailureSignalHandler|SetLogDestination|AddLogSink)|\bFLAGS_(log|alsolog|minloglevel|stderrthreshold|v\b)|\b(D|P|V|DV|SYS)?LOG(_IF|_EVERY_N|_FIRST_N|_EVERY_T)?\s*\(\s*(INFO|WARNING|ERROR|FATAL|DFATAL|[0-9])|\bD?P?CHECK(_[A-Z]+)?\s*\('
rg -n 'boost/log/|\bBOOST_LOG|\bboost::log::'
rg -n 'NanoLog|\bNANO_LOG\s*\(|\bnanolog::|\bLOG_(INFO|WARN|CRIT)\s*<<'
rg -n '\bv?f?printf\s*\(|\bf?puts\s*\(|\bperror\s*\(|\b(v?syslog|openlog)\s*\(|\b(std::)?(cout|cerr|clog)\b'
rg -n '^\s*#\s*define\s+\w*(LOG|TRACE|DEBUG|DBG|INFO|WARN|ERR|FATAL)\w*\s*\('
rg -n 'fmt::formatter<|std::formatter<|operator<<\s*\(\s*std::ostream|fmt/ostr\.h|\bfmt::(streamed|join|ptr|runtime|arg)\b'
rg -n -i 'spdlog|fmtlog|glog|nanolog|boost(::|_)log|COMPONENTS.*\blog\b' -g 'CMakeLists.txt' -g '*.cmake' -g 'conanfile.*' -g 'vcpkg.json' -g 'BUILD*' -g 'meson.build'
```

Line 7 finds the project's own logging macros and line 8 the logged types that need a codec. The
migration is done when lines 1 to 6 and 9 find nothing but deliberate program output.

## Decide before converting

- **The setup first.** Write Quill's setup as [SKILL.md](../SKILL.md#setup) says before converting
  a call site; converted files include only the logging header. Moving the project's existing setup
  code into a new library is a restructuring: recommend it, and do it only if the user agrees.
- **Wrappers first.** When call sites go through the project's own macros, reimplement those on
  `QUILL_LOG_*` in the logging header and keep the call sites: [setup.md](setup.md) shows the macro.
- **The default logger.** Quill has none. Keep a `quill::Logger*` in a namespace of the project's
  logging header (`app::logger`) and pass it where the old code logged without a logger.
- **The line layout.** If other tools parse the logs, reproduce the old layout with
  `PatternFormatterOptions` and `BackendOptions::log_level_descriptions`; each mapping shows how.
- **What is not a log.** Program output, prompts, `--help`, data written to stdout for a pipe and
  anything read synchronously by a person stay as they are.
- **The queue.** The default blocks the caller rather than drop a record. Choose a dropping queue
  only where the old setup dropped too: [runtime.md](runtime.md).

## What changes with Quill

Besides the rules and tables of [SKILL.md](../SKILL.md):

| Topic | Quill | Do |
|---|---|---|
| Fatal levels | no level ends the process | `LOG_CRITICAL(...); logger->flush_log(); std::abort();` where the old library terminated |
| Argument evaluation | macros skip the arguments when the level is off and evaluate them in an unspecified order | where the old call evaluated them always (functions, `SPDLOG_*` at or above `SPDLOG_ACTIVE_LEVEL`, glog's `LOG()`, `printf`, streams), move side effects (`next_id()`) into locals before the statement, in their old order |
| Statements | a `LOG_*` macro is a statement | rewrite uses as an expression (`cond ? log(a) : log(b)`); `LOG_INFO(logger, "{}", text)` for run-time text |
| Startup order | no default logger | the `quill::Logger*` must exist before the first statement runs, static initialisers included |
| Timestamps | time without date, local time, nanoseconds | set `timestamp_pattern` and the time zone |
| Multi-line messages | every line gets the prefix, unless the message has named arguments and the pattern `%(named_args)` | `add_metadata_to_multi_line_logs = false` to prefix only the first |
| Build | header-only: nothing to link | remove the old package, link lines and definitions last |

During an incremental migration both libraries can be linked. Give Quill its own file until the
old library is gone: two writers to one file interleave and break rotation.

## Verify

1. Build every configuration. `Missing Codec for Type` and `Missing Formatter for Type` appear only
   where a type is logged: [types.md](types.md).
2. Run a representative scenario with the old and the new build and compare level and message of
   every line, after `flush_log()` or a normal exit.
3. In the new output: `grep -c 'Could not format log statement'` must print 0, and
   `grep -nE '%[-+ #0-9.]*[diouxXeEfgGscp]'` finds `printf` specifiers that were not converted.
4. Read stderr of the new run: invalid patterns, dropped records and queue growth are reported only
   there, and format errors there too.
5. Check the edges the application has: the last lines at normal exit, on `SIGTERM` and on a crash;
   `fork()`; logging before `main()` and from destructors of globals; file names and level words
   that log shippers and alerts expect.
