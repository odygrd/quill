# Setup: build, project layout, loggers, compile definitions, shared libraries, Windows

## Build

Quill is header-only and needs C++17 or later. `quill::quill` adds the include directory and the
thread library, and compiles a target below C++17 as C++17; a later standard is kept.

| Quill comes from | CMake |
|---|---|
| a directory in the project (copy, submodule) | `add_subdirectory(quill)` |
| FetchContent | `include(FetchContent)`, `FetchContent_Declare(quill GIT_REPOSITORY https://github.com/odygrd/quill.git GIT_TAG v15.1.0)`, `FetchContent_MakeAvailable(quill)` |
| an installed package: vcpkg, Conan, Homebrew, conda-forge, CMake's `install` target | `find_package(quill 15 REQUIRED)`; without the version an older package can be found |

Then `target_link_libraries(app PRIVATE quill::quill)`. For Bazel targets that need `libatomic`,
pass `--@quill//:link_libatomic`. CMake and Meson detect it automatically. [Installation guide](https://quillcpp.readthedocs.io/en/latest/installing.html).

On Windows:

- The setup headers include `<windows.h>` with `WIN32_LEAN_AND_MEAN` and `NOMINMAX`, the logging
  headers do not: a setup source that needs more of the Windows API includes `<windows.h>` first.
  Its `ERROR` macro does not clash with `LOG_ERROR` or `quill::LogLevel::Error`.
- Non-ASCII text in `"..."` and `L"..."` literals needs MSVC's `/utf-8`: without it, MSVC reads a
  source file without BOM in the ANSI code page and stores narrow literals in it.

## Project layout

The setup library, the logging header and the CMake are in [SKILL.md](../SKILL.md#setup). Also:

- `Backend::start()` registers `Backend::stop()` with `std::atexit`, so an executable needs no
  shutdown call. A Windows DLL does: [Shared libraries and DLLs](#shared-libraries-and-dlls).
- A second `Backend::start()` while the backend runs keeps the running backend and its options.
- With custom `FrontendOptions` ([runtime.md](runtime.md)) the logging header declares them and
  `using Logger = quill::LoggerImpl<Options>;` for the files that log, and the setup library
  exports a function that calls `quill::FrontendImpl<Options>::preallocate()`.
- To keep call sites free of the logger argument, wrap the prefixed macros as Quill's own macros
  forward: MSVC's default preprocessor passes a bare `__VA_ARGS__` on as one argument.

```cpp
namespace app
{
extern quill::Logger* logger;
}

#define APP_LOG_INFO(fmt, ...) QUILL_LOG_INFO(app::logger, fmt, ##__VA_ARGS__)

void on_tick(int id) { APP_LOG_INFO("tick {}", id); }
```

## Loggers

| `quill::Frontend::` | With an existing name | With a new name |
|---|---|---|
| `create_or_get_logger(name, sink_or_sinks, pattern_options, clock)` | returns it and ignores the arguments | creates it; sinks are one `shared_ptr`, a `{a, b}` list or a `std::vector` |
| `create_or_get_logger(name, source_logger)` | returns it | copies the sinks, pattern and clock of `source_logger`, not its level |
| `create_or_get_logger(name)` | returns it | throws `QuillError`: it creates nothing |
| `create_logger(...)` | throws `QuillError` | creates it |
| `get_logger(name)` | returns it | returns `nullptr` |

- Loggers can share a sink. Create one per subsystem, never one per object or per request.
- A `Logger*` is thread-safe and stays valid until the logger is removed. Pass it around or store
  it; `get_logger()` takes a lock and compares names, so never call it per log statement.
- `remove_logger(logger)` is asynchronous. `remove_logger_blocking(logger)` waits, with one calling
  thread per logger; without a running backend it only requests the removal. After either, no
  thread may use the pointer. A file closes when no logger and no `shared_ptr` holds its sink.
- `QUILL_LOG_LEVEL=debug ./app` sets the initial level of application loggers created afterwards,
  `QUILL_LOG_LEVEL=info,net=debug ./app` also that of the logger with the exact name `net`.
  `quill::log_level_from_string("warning")` converts a configuration value in any letter case
  (`tracel3`, `trace_l3` or `trace`, ..., `tracel1`, `debug`, `info`, `notice`, `warning` or `warn`,
  `error` or `err`, `critical`, `backtrace`, `none` or `off`) and throws `QuillError` for anything
  else. `set_log_level()` and `QUILL_LOG_LEVEL` reject `backtrace`.

## Compile definitions

Use `target_compile_definitions(app_log PUBLIC ...)` to pass definitions to every target that links
the setup library. The first three definitions can also be set before including `LogMacros.h` in
individual files. From `QUILL_DISABLE_NON_PREFIXED_MACROS` onward, the rows are also Quill CMake
options of the same name.

| Definition | Effect |
|---|---|
| `QUILL_COMPILE_ACTIVE_LOG_LEVEL=QUILL_COMPILE_ACTIVE_LOG_LEVEL_<LEVEL>` | removes the `LOG_<LEVEL>` macros below `<LEVEL>` and their arguments from the binary; `LOG_DYNAMIC` and `quill::info()` calls stay |
| `QUILL_DISABLE_LOG_BINARY` | removes both binary logging macros and their arguments; explicit `BinaryWriter::write()` and `Logger::log_binary()` calls stay |
| `QUILL_DISABLE_NON_PREFIXED_MACROS` | only `QUILL_LOG_*` names exist; needed next to `<syslog.h>` (included by `SyslogSink.h` and `SystemdSink.h`) or a library that defines `LOG_INFO` |
| `QUILL_NO_EXCEPTIONS` | defined by Quill with `-fno-exceptions`; with MSVC define it next to `/EHs-c- /D_HAS_EXCEPTIONS=0` in place of `/EHsc`: what would throw `QuillError` prints and aborts, an invalid format string included; an I/O error of a sink on the backend thread goes to `error_notifier` and the backend continues |
| `QUILL_DISABLE_FUNCTION_NAME`, `QUILL_DISABLE_FILE_INFO` | no function names, no file names and line numbers in the binary |
| `QUILL_DETAILED_FUNCTION_NAME` | `%(caller_function)` of the macros gets the full signature |
| `QUILL_USE_SEQUENTIAL_THREAD_ID` | thread ids 1, 2, 3; one `.cpp` must contain `QUILL_DEFINE_SEQUENTIAL_THREAD_ID` from `quill/Utility.h` (the C++20 module has it) |
| `QUILL_FMT_EXTERNAL` | Quill uses the {fmt} of the project instead of the bundled one. The bundled one is recommended. {fmt} 12 only, in every file of the program. CMake: `QUILL_FMT_EXTERNAL` for `fmt::fmt` or `QUILL_FMT_EXTERNAL_HO` for `fmt::fmt-header-only`, with an installed Quill define it and link `fmt::fmt`; Meson: define it and add `dependency('fmt')`; Bazel: `--@quill//:fmt_external=@fmt` |
| `QUILL_NO_THREAD_NAME_SUPPORT` | `%(thread_name)` prints `ThreadNameDisabled`, as it always does on Android and on Windows before 10 1607 and Server 2016 |

## C++20 module

Experimental: CMake 3.28+, a generator with module support (Ninja 1.11+, Visual Studio 2022),
`CMAKE_CXX_STANDARD 20`, `QUILL_BUILD_MODULE ON` before `add_subdirectory(quill)`, and link
`quill::quill_module`, which an installed package lacks. In the source: `import quill;`, then
`#include "quill/LogMacros.h"`, because a module cannot export macros (`quill/HelperMacros.h` is the
only other header allowed after the import). With GCC put `#include <new>`, `<typeinfo>` and
`<utility>` before the import, with MSVC `#include <filesystem>` in a file that creates a rotating
sink. A program uses either the module or the headers, never both.

## Shared libraries and DLLs

Recommend the static setup library of [SKILL.md](../SKILL.md#setup). Linked into several modules,
it gives each a copy of `app::logger`, null where `init_logging()` did not run, and on Windows and
macOS a copy of Quill whose records are never written. One shared library that logs alone, such as
a plugin, can link it with `POSITION_INDEPENDENT_CODE ON`. When the user asks for shared libraries
or the project requires them, the setup library is the one shared library that owns Quill, and
the executables and the libraries that log link it:

```cmake
add_library(app_log SHARED app_log.cpp) # the other lines as in SKILL.md
target_compile_definitions(app_log PRIVATE QUILL_DLL_EXPORT INTERFACE QUILL_DLL_IMPORT) # read by MSVC, clang-cl
```

- The logging header marks what it declares `QUILL_EXPORT`, as `examples/shared_library` does:
  `QUILL_EXPORT void init_logging(char const* log_file);`, `QUILL_EXPORT extern quill::Logger* logger;`
  and `QUILL_EXPORT void stop_logging();`, which calls `quill::Backend::stop()`.
- `main()` calls `std::atexit(app::stop_logging)` after `app::init_logging(...)`. On Windows the
  `std::atexit` handlers of a DLL, such as the one of `Backend::start()`, run after `ExitProcess`
  has ended the backend thread, and the exit can hang.
- Windows: put the DLL next to the executables (`CMAKE_RUNTIME_OUTPUT_DIRECTORY`) and build all
  modules with one dynamic CRT (`/MD`, CMake's default). With MinGW, `QUILL_DLL_EXPORT` and
  `QUILL_DLL_IMPORT` have no effect, so only one DLL or executable may contain Quill code: the
  others include no C++ header of Quill and log through functions that it exports, such as those of
  the C API ([features.md](features.md#c-code-v151)).
- Linux: do not link with `-Bsymbolic` or `-Bsymbolic-functions`, which give a library its own copy
  of Quill's state. With GCC, compile a library that is unloaded with `-fno-gnu-unique`: otherwise
  `dlclose()` can leave it loaded without an error, and loading its next build runs the old code.
- Linux plugins that each contain Quill share its state when GCC builds them, also with `RTLD_LOCAL`
  and `-fvisibility=hidden`: `Backend::stop()` in one stops the logging of the others. To give each
  its own, link it with `-Wl,--version-script=plugin.map`, a file with
  `{ global: plugin_*; local: *; };` that exports only its entry points, and set
  `BackendOptions::check_backend_singleton_instance = false`.
- Queued and backtrace records refer to metadata inside the library that logged them. Before a
  library is unloaded, from a function that it exports, not from `DllMain` or another unload
  callback: for the loggers it created, release its sink pointers,
  `Frontend::remove_logger_blocking()` each one and stop the backend if it started it (`FreeLibrary`
  does not unload a DLL whose backend runs; with MinGW it hangs); for a host logger, each thread that
  ran a log statement of the library calls `flush_log()` after its last one, then the unloading
  thread calls `flush_backtrace()` (if a backtrace is stored) and `flush_log()`. Never unload a
  library that created a `QtSink`: Qt can still have lines of it to show.
