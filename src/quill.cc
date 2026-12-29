module;

#ifndef QUILL_HAS_INCLUDE
  #ifdef __has_include
    #define QUILL_HAS_INCLUDE(x) __has_include(x)
  #else
    #define QUILL_HAS_INCLUDE(x) 0
  #endif
#endif

// Put implementation-provided declarations into the global module fragment
// to prevent them from being attached to the Quill module.
#ifndef QUILL_IMPORT_STD
  #include <algorithm>
  #include <array>
  #include <atomic>
  #include <bitset>
  #include <cctype>
  #include <cerrno>
  #include <charconv>
  #include <chrono>
  #include <cmath>
  #include <codecvt>
  #include <complex>
  #include <condition_variable>
  #include <csignal>
  #include <cstddef>
  #include <cstdint>
  #include <cstdio>
  #include <cstdlib>
  #include <cstring>
  #include <ctime>
  #include <cwchar>
  #include <deque>
  #include <exception>
  #include <filesystem>
  #include <forward_list>
  #include <fstream>
  #include <functional>
  #include <initializer_list>
  #include <ios>
  #include <iostream>
  #include <iterator>
  #include <limits>
  #include <list>
  #include <locale>
  #include <map>
  #include <memory>
  #include <mutex>
  #include <new>
  #include <optional>
  #include <ostream>
  #include <set>
  #include <source_location>
  #include <span>
  #include <stdexcept>
  #include <string>
  #include <string_view>
  #include <system_error>
  #include <thread>
  #include <tuple>
  #include <type_traits>
  #include <typeinfo>
  #include <unordered_map>
  #include <unordered_set>
  #include <utility>
  #include <variant>
  #include <vector>

  // C++23 only, as in bundled/fmt/std.h: MSVC's <expected> warns STL4038 in C++20
  #if QUILL_HAS_INCLUDE(<expected>) &&                                                             \
    ((__cplusplus > 202002L) || (defined(_MSVC_LANG) && (_MSVC_LANG > 202002L)))
    #include <expected>
  #endif
  #if QUILL_HAS_INCLUDE(<stacktrace>) &&                                                           \
    ((__cplusplus > 202002L) || (defined(_MSVC_LANG) && (_MSVC_LANG > 202002L)))
    #include <stacktrace>
  #endif
#else
  // import std does not provide C macros or global C declarations.
  #include <cerrno>
  #include <ctype.h>
  #include <math.h>
  #include <signal.h>
  #include <stddef.h>
  #include <stdint.h>
  #include <stdio.h>
  #include <stdlib.h>
  #include <string.h>
  #include <time.h>
  #include <wchar.h>
#endif

#include <climits>
#include <version>

#if QUILL_HAS_INCLUDE(<cxxabi.h>)
  #include <cxxabi.h>
#endif
#if defined(_MSC_VER) || defined(__MINGW32__)
  #include <intrin.h>
#endif
#if defined(_WIN32)
  #if !defined(WIN32_LEAN_AND_MEAN)
    #define WIN32_LEAN_AND_MEAN
  #endif
  #if !defined(NOMINMAX)
    #define NOMINMAX
  #endif
  // import std does not provide these Windows runtime declarations.
  #include <fcntl.h>
  #include <io.h>
  #include <malloc.h>
  #include <share.h>
  #include <windows.h>
  #if defined(_MSVC_STL_VERSION)
    #include <xtimec.h>
  #endif
#endif
#if !defined(_M_ARM64EC) && (defined(__SSE2__) || defined(_M_X64))
  #include <emmintrin.h>
#endif
#if !defined(__INTEL_COMPILER)
  #if QUILL_HAS_INCLUDE(<x86gprintrin.h>)
    #include <x86gprintrin.h>
  #elif QUILL_HAS_INCLUDE(<x86intrin.h>)
    #include <x86intrin.h>
  #endif
#endif
#if defined __APPLE__ || defined(__FreeBSD__)
  #include <xlocale.h>
#endif
#if QUILL_HAS_INCLUDE(<winapifamily.h>)
  #include <winapifamily.h>
#endif
#if defined(__unix__) || defined(__APPLE__) || defined(__linux__)
  #include <fcntl.h>
  #include <pthread.h>
  #include <sched.h>
  #include <sys/file.h>
  #include <sys/mman.h>
  #include <sys/select.h>
  #include <sys/stat.h>
  #include <unistd.h>
  // clang-format adds spaces to the path in the check, which then never finds the header
  // clang-format off
  #if QUILL_HAS_INCLUDE(<sys/syscall.h>)
    #include <sys/syscall.h>
  #endif
// clang-format on
#endif
// The headers of BackendUtilities.h and ThreadUtilities.h for each platform
#if defined(__APPLE__)
  #include <mach/mach_error.h>
  #include <mach/thread_act.h>
  #include <mach/thread_policy.h>
#elif defined(__NetBSD__)
  #include <lwp.h>
#elif defined(__FreeBSD__)
  #include <pthread_np.h>
  #include <sys/thr.h>
#elif defined(__DragonFly__)
  #include <pthread_np.h>
  #include <sys/lwp.h>
#elif defined(__OpenBSD__)
  #include <pthread_np.h>
#elif defined(__CYGWIN__)
  #if !defined(WIN32_LEAN_AND_MEAN)
    #define WIN32_LEAN_AND_MEAN
  #endif
  #if !defined(NOMINMAX)
    #define NOMINMAX
  #endif
  #include <windows.h>
#endif
#ifdef QUILL_FMT_EXTERNAL
  #ifdef FMT_HEADER_ONLY
    // GCC 16 would define the static members of {fmt} here and in the files that include {fmt}
    #error "The Quill module needs the compiled {fmt}, without FMT_HEADER_ONLY"
  #endif
  // `import fmt;` cannot replace these headers: it exports only the public API of {fmt}, and Quill also
  // uses its internals, e.g. fmt::detail::buffer and fmt::detail::write. They are included here, not
  // attached to the module, so that it is the same {fmt} as in its library and in your own files
  #include "quill/bundled/fmt/base.h"
  #include "quill/bundled/fmt/chrono.h"
  #include "quill/bundled/fmt/format.h"
  #include "quill/bundled/fmt/ostream.h"
  #include "quill/bundled/fmt/ranges.h"
  #include "quill/bundled/fmt/std.h"
#endif

export module quill;

#ifdef QUILL_IMPORT_STD
import std;
  #define FMTQUILL_IMPORT_STD
#endif

// Quill headers skip standard includes in module builds; both paths above supply them.
#define QUILL_MODULE
#define FMTQUILL_MODULE
#define FMTQUILL_EXPORT export
#define FMTQUILL_BEGIN_EXPORT export {
#define FMTQUILL_END_EXPORT }

// libstdc++ C forwarding headers may be re-entered after the global module fragment.
// Their declarations are guarded; suppress Clang's include-only diagnostic here.
#if defined(__clang__) && defined(__GLIBCXX__)
  #if __has_warning("-Winclude-angled-in-module-purview")
    #pragma clang diagnostic push
    #pragma clang diagnostic ignored "-Winclude-angled-in-module-purview"
  #endif
#endif

#ifdef QUILL_FMT_EXTERNAL
export namespace fmtquill = fmt;

// The names that the macros of quill/HelperMacros.h use
export namespace fmt
{
using fmt::formatter;
using fmt::ostream_formatter;
} // namespace fmt
#else
  #include "quill/bundled/fmt/ostream.h"
  #include "quill/bundled/fmt/ranges.h"

// Bundled {fmt} does not export it, and the macros of quill/HelperMacros.h derive from it
export namespace fmtquill
{
using ostream_formatter = basic_ostream_formatter<char>;
}
#endif

#include "quill/Backend.h"
#include "quill/BackendTscClock.h"
#include "quill/BinaryDataDeferredFormatCodec.h"
#include "quill/BinaryWriter.h"
#include "quill/CompactLogReader.h"
#include "quill/CsvWriter.h"
#include "quill/DeferredFormatCodec.h"
#include "quill/DirectFormatCodec.h"
#include "quill/Frontend.h"
#include "quill/LogFunctions.h"
#include "quill/Logger.h"
#include "quill/MemberwiseCodec.h"
#include "quill/PcapWriter.h"
#include "quill/SimpleSetup.h"
#include "quill/StopWatch.h"
#include "quill/StringRef.h"
#include "quill/UserClockSource.h"
#include "quill/Utility.h"
#include "quill/filters/Filter.h"
#include "quill/sinks/BinaryRecord.h"
#include "quill/sinks/CompactFileSink.h"
#include "quill/sinks/ConsoleSink.h"
#include "quill/sinks/FileSink.h"
#include "quill/sinks/JsonSink.h"
#include "quill/sinks/LogRecord.h"
#include "quill/sinks/LogfmtSink.h"
#include "quill/sinks/MetricRecord.h"
#include "quill/sinks/NullSink.h"
#include "quill/sinks/RotatingCompactFileSink.h"
#include "quill/sinks/RotatingFileSink.h"
#include "quill/sinks/RotatingJsonFileSink.h"
#include "quill/sinks/RotatingSink.h"
#include "quill/sinks/Sink.h"
#include "quill/sinks/StreamSink.h"
#if defined(_WIN32)
  #include "quill/sinks/WindowsDebuggerSink.h"
  #include "quill/sinks/WindowsEventLogSink.h"
#endif
#include "quill/std/Array.h"
#include "quill/std/Atomic.h"
#include "quill/std/Bitset.h"
#include "quill/std/Chrono.h"
#include "quill/std/Complex.h"
#include "quill/std/Deque.h"
#include "quill/std/Expected.h"
#include "quill/std/FilesystemPath.h"
#include "quill/std/ForwardList.h"
#include "quill/std/List.h"
#include "quill/std/Map.h"
#include "quill/std/Optional.h"
#include "quill/std/Pair.h"
#include "quill/std/Set.h"
#include "quill/std/Span.h"
#include "quill/std/Stacktrace.h"
#include "quill/std/SystemError.h"
#include "quill/std/ThreadId.h"
#include "quill/std/Tuple.h"
#include "quill/std/UnorderedMap.h"
#include "quill/std/UnorderedSet.h"
#include "quill/std/Variant.h"
#include "quill/std/Vector.h"
#include "quill/std/WideString.h"

#if defined(__clang__) && defined(__GLIBCXX__)
  #if __has_warning("-Winclude-angled-in-module-purview")
    #pragma clang diagnostic pop
  #endif
#endif
