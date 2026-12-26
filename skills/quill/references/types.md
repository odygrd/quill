# Logging STL and user-defined types

An argument needs a `quill::Codec<T>`, which copies it into the queue on the calling thread, and a
`fmtquill` formatter, which the backend thread uses to print it. Built-in types have both.

## Compile errors

| Error | Cause | Fix |
|---|---|---|
| `static assertion failed` ... `Missing Codec for Type 'Arg'` | no codec: an STL type without its `quill/std/` header, a class without a codec, a `T*`, a smart pointer | include the header, add a codec, or convert the argument |
| `Missing Formatter for Type 'T'`; in a `fmtquill` call of your own, `type_is_unformattable_for<T, char>` | codec found, formatter missing: an enum without `format_as`, a class without `fmtquill::formatter<T>` | add one of the two |
| in `quill::Codec<X> : quill::DeferredFormatCodec<X>`: `type/value mismatch at argument 1` (GCC), `must be a type` (Clang) or `is not a valid template type argument` (MSVC) for an `X` named `Version`; `cannot convert 'const X'` or `no viable conversion` for `Logger` or `Sink` | inside the specialisation `X` names a Quill entity | write `::X` or the qualified name |
| `'msg' is not a constant expression` or `call to non-'constexpr' function` (GCC), `constexpr variable 'quill_macro_metadata_' must be initialized by a constant expression` (Clang), `C2131: expression did not evaluate to a constant` (MSVC) | the format is a variable, not a literal | `LOG_INFO(logger, "{}", msg)` |

The compiler names the type in the `with Arg = ...` line, MSVC in `see reference to function template instantiation`.

## STL types

Include one header per type that occurs in the argument, nested types included:
`std::vector<std::pair<int, std::string>>` needs `Vector.h` and `Pair.h`. Under `quill/std/`:
`Array.h` (also `T[N]`), `Vector.h`, `Deque.h`, `List.h`, `ForwardList.h`, `Map.h`,
`UnorderedMap.h`, `Set.h`, `UnorderedSet.h`, `Pair.h`, `Tuple.h`, `Optional.h`, `Variant.h`,
`Chrono.h` (durations, `system_clock` time points, `std::tm`), `FilesystemPath.h`,
`SystemError.h` (`std::error_code`), `Atomic.h`, `Bitset.h`, `Complex.h`, `Span.h` (C++20; copies the elements),
`Expected.h` (C++23), `ThreadId.h` (`std::thread::id`; on Linux not the number of `%(thread_id)`) and `WideString.h`
(Windows: `std::wstring`, `std::wstring_view`, `wchar_t const*`; a wide literal as `std::wstring_view{L"..."}`; a
`wchar_t` is not loggable). Elements can be user types that have a codec.
For C arrays and `std::array` of arithmetic atomics, include both `Array.h` and `Atomic.h`.
Each element is loaded separately with relaxed ordering.

With C++23 `__cpp_lib_stacktrace`, include `quill/std/Stacktrace.h` and capture at the call site,
e.g. `LOG_ERROR(logger, "Failed\n{stack}", std::stacktrace::current(0, 16));`. The calling thread formats
the frames, and the first trace of a program takes tens to hundreds of milliseconds. With GCC, link
`-lstdc++exp`, or `-lstdc++_libbacktrace` on older releases. Never capture from a signal handler.

## Choosing a codec

| The type | Use | Cost of the log call |
|---|---|---|
| owns its data (numbers, `std::string`, containers of values) | `DeferredFormatCodec<T>` | a copy of the object, or a move of an rvalue |
| has a pointer, reference, `std::string_view` or iterator member, reads shared state when formatted, or cannot be copied | `DirectFormatCodec<T>` | formats on the calling thread |
| is large and only a few members are printed | `MemberwiseCodec<T, &T::a, &T::b>` (`quill/MemberwiseCodec.h`); `T` default constructible | a copy of those members |
| has only `operator<<` | `QUILL_LOGGABLE_DEFERRED_FORMAT(T)` or `QUILL_LOGGABLE_DIRECT_FORMAT(T)` at global scope; `T` may have commas, e.g. `ns::Pair<int, int>` | as the first two rows; stream formatting is the slowest |
| is logged rarely | no codec: `LOG_INFO(logger, "{}", to_string(obj))` | a string built on the caller |

```cpp
#include "quill/Backend.h"
#include "quill/DeferredFormatCodec.h"
#include "quill/DirectFormatCodec.h"
#include "quill/Frontend.h"
#include "quill/HelperMacros.h"
#include "quill/LogMacros.h"
#include "quill/Logger.h"
#include "quill/bundled/fmt/format.h"
#include "quill/sinks/ConsoleSink.h"
#include "quill/std/Vector.h"

#include <cstdint>
#include <ostream>
#include <string>
#include <string_view>
#include <vector>

namespace app
{
enum class Side : uint8_t { Buy, Sell };
inline std::string_view format_as(Side side) { return side == Side::Buy ? "BUY" : "SELL"; }

struct Order // owns its data
{
  std::string symbol;
  double price{0};
  Side side{Side::Buy};
};

struct Session // borrows its data
{
  std::string_view user;
  int const* retries{nullptr};
};

struct Point // only has operator<<
{
  int x{0};
  int y{0};
};
inline std::ostream& operator<<(std::ostream& os, Point const& p) { return os << p.x << ',' << p.y; }
} // namespace app

template <>
struct fmtquill::formatter<app::Order>
{
  constexpr auto parse(format_parse_context& ctx) { return ctx.begin(); }

  auto format(app::Order const& order, format_context& ctx) const
  {
    return fmtquill::format_to(ctx.out(), "{} {}@{}", order.side, order.symbol, order.price);
  }
};

template <>
struct quill::Codec<app::Order> : quill::DeferredFormatCodec<app::Order>
{
};

template <>
struct fmtquill::formatter<app::Session>
{
  constexpr auto parse(format_parse_context& ctx) { return ctx.begin(); }

  auto format(app::Session const& session, format_context& ctx) const
  {
    return fmtquill::format_to(ctx.out(), "{} retries={}", session.user, session.retries ? *session.retries : 0);
  }
};

template <>
struct quill::Codec<app::Session> : quill::DirectFormatCodec<app::Session>
{
};

QUILL_LOGGABLE_DEFERRED_FORMAT(app::Point)

int main()
{
  quill::Backend::start();
  quill::Logger* logger = quill::Frontend::create_or_get_logger(
    "root", quill::Frontend::create_or_get_sink<quill::ConsoleSink>("console"));

  std::string user{"alice"};
  int retries{2};
  std::vector<app::Order> orders{{"AAPL", 220.1, app::Side::Buy}, {"MSFT", 410.5, app::Side::Sell}};

  LOG_INFO(logger, "side {} orders {}", app::Side::Sell, orders);
  LOG_INFO(logger, "session {} at {}", app::Session{user, &retries}, app::Point{3, 4});
}
```

- Put the formatter and the codec in the header that defines the type: both must be visible at
  every log statement, and two different codecs for one type are an ODR violation.
- `format_as(T)` next to the type replaces the formatter; it also serves an external `fmt`.
- With `DirectFormatCodec` the backend receives text, so only string specs work in the log
  statement (`{:>12}`). With `DeferredFormatCodec` the specs of the formatter's `parse()` work.
- `DeferredFormatCodec` uses `memcpy` for a trivially copyable, default constructible type, and
  the copy or move constructor otherwise. They and the destructor must not throw. A
  `std::shared_ptr` member keeps the pointee alive but not unchanged.
- `MemberwiseCodec`: a member that decodes to another type, such as `std::vector<std::string>`,
  cannot be assigned back and needs a hand-written codec.
- A decoder should not throw: after reading the whole argument, catch and store a fallback. If it
  cannot read the whole argument, let the exception propagate: the backend reports it and skips the
  record, and the record's objects not decoded yet leak, by design.
- Hand-written codecs, a private default constructor and the exception contract:
  [Recipes](https://quillcpp.readthedocs.io/en/latest/recipes.html#logging-user-defined-types).

## A type that already has a formatter

Quill formats with its bundled {fmt}, `fmtquill`, so it does not see an `fmt::formatter<T>` or a
`std::formatter<T>`. Only when the user wants one {fmt} in the program, set `QUILL_FMT_EXTERNAL`
([setup.md](setup.md#compile-definitions)): `fmtquill` is then another name for `fmt`, and a type with an
`fmt::formatter<T>` needs only the codec.

| The type has | Do |
|---|---|
| `format_as(T)` | nothing for formatting; add the codec |
| `fmt::formatter<T>` or `std::formatter<T>` | move the body to a struct with templated `parse` and `format`, derive the formatter and `fmtquill::formatter<T>` from it, add the codec |
| one of them that you cannot change | add `inline std::string format_as(T const& value) { return std::format("{}", value); }`, with `fmt::format` for `fmt`, to the namespace of `T`; add the codec |
| `operator<<` | `QUILL_LOGGABLE_*` above |

## Arguments that are not loggable

| Argument | Write |
|---|---|
| `T*` other than `char*`, a smart pointer | `static_cast<void const*>(p)` for the address (`p.get()` for a smart pointer), `*p` for the value |
| another range, `fmt::join` | `fmtquill::join(range, ", ")` with `quill/DirectFormatCodec.h` and `quill/bundled/fmt/ranges.h`, or a `std::vector` |
| `std::chrono::steady_clock::time_point` | a duration, such as `time_since_epoch()`; with `Chrono.h` the error is `Missing Formatter for Type` |
| `std::wstring` outside Windows | a UTF-8 `std::string` |

`int8_t` and `uint8_t` print as numbers and `char` as a character; `{:d}` prints a `char` or a
`bool` as a number. A null `char const*` prints as an empty string.
