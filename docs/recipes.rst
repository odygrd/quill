.. title:: Recipes: Logging STL and User-Defined Types

.. meta::
   :description: Worked C++ logging examples with Quill: log STL containers, enums and user-defined types, write formatters and codecs, log from a real-time thread, check logs in unit tests, log simulation time, and choose compile-time settings.

.. _recipes:
.. _cheat_sheet:

Recipes
=======

Find an example for the type you want to log, a custom formatter or codec, or a compile-time setting.

.. contents:: On this page
   :local:
   :depth: 1
   :backlinks: none
   :class: quill-page-index

Introduction
------------
``LOG_*`` accepts `{fmt} format strings <https://fmt.dev/latest/syntax>`_ with ``{}`` placeholders. The
:doc:`overview` describes how arguments reach the backend. For example, a vector's elements are encoded
into contiguous queue storage without calling the vector's copy constructor.

Preprocessor Configuration Flags
--------------------------------
Set the flags you need in the build system.

.. code:: cmake

    add_compile_definitions(QUILL_NO_EXCEPTIONS)

Build Quill without exception support. With GCC and Clang, ``-fno-exceptions`` is enough: Quill then defines it.
Compile every file that includes Quill in the same way.

.. code:: cmake

    add_compile_definitions(QUILL_NO_THREAD_NAME_SUPPORT)

Build without thread names, for a toolchain that does not support them. Android and old Windows versions do not
need it: ``%(thread_name)`` prints ``ThreadNameDisabled`` where the system has no thread names to read.

.. code:: cmake

    add_compile_definitions(QUILL_USE_SEQUENTIAL_THREAD_ID)

Assign each thread a sequential ID on first use and retain it for the thread's lifetime. Reproducible IDs
require threads to initialize in the same order. When using the headers, place the definition below in
exactly one ``.cpp`` file. Any shared library that references the counter or cache must resolve both to
that definition.

.. code:: c++

    #include "quill/Utility.h"

    QUILL_DEFINE_SEQUENTIAL_THREAD_ID

The C++20 module supplies its own counter and cache. On Linux, an executable and a shared library linked
at startup can share both through normal dynamic symbol resolution when each links the static module.

.. code:: cmake

    add_compile_definitions(QUILL_ENABLE_ASSERTIONS)

Enable internal assertions in release builds. By default they run only when ``NDEBUG`` is undefined.

.. code:: cmake

    add_compile_definitions(QUILL_DISABLE_NON_PREFIXED_MACROS)

Keep only ``QUILL_LOG_<LEVEL>`` macros to avoid name collisions.

.. code:: cmake

    add_compile_definitions(QUILL_DISABLE_FUNCTION_NAME)

Omit ``__FUNCTION__`` if the output pattern omits ``%(caller_function)``. This also avoids Clang-Tidy warnings
for log calls in lambdas.

.. code:: cmake

    add_compile_definitions(QUILL_DISABLE_FILE_INFO)

Omit ``__FILE__`` and ``__LINE__`` if you do not use ``%(file_name)``, ``%(line_number)``, ``%(short_source_location)``
or ``%(source_location)``.

.. code:: cmake

    add_compile_definitions(QUILL_DETAILED_FUNCTION_NAME)

Use ``__PRETTY_FUNCTION__`` (GCC/Clang) or ``__FUNCSIG__`` (MSVC) for ``%(caller_function)``. See
:ref:`formatters:advanced pattern formatter configuration` for ``PatternFormatterOptions::process_function_name``.

**Immediate flush.** CSV rows follow their logger's flush policy. Internal control events never trigger it.
The following example compiles out the check, making runtime ``set_immediate_flush()`` calls and
``BackendOptions::synchronous`` ineffective. See :ref:`overview:logging modes` for both.

.. literalinclude:: snippets/quill_docs_immediate_flush.cpp
   :language: cpp
   :linenos:

.. code:: cmake

    add_compile_definitions(QUILL_COMPILE_ACTIVE_LOG_LEVEL=QUILL_COMPILE_ACTIVE_LOG_LEVEL_<ACTIVE_LEVEL>)

Set the lowest compiled severity. For example, keep Warning and above.

.. code:: cmake

    add_compile_definitions(QUILL_COMPILE_ACTIVE_LOG_LEVEL=QUILL_COMPILE_ACTIVE_LOG_LEVEL_WARNING)

Hiding File Names and Functions From Build Binaries
---------------------------------------------------
Use both ``-DQUILL_DISABLE_FUNCTION_NAME`` and ``-DQUILL_DISABLE_FILE_INFO`` to keep Quill call sites from
embedding function signatures and source paths that reveal your codebase layout.

LOGV Macros
-----------
``LOGV_*`` logs l-values with their names. It builds a fixed format for up to 26 arguments. Use ``LOG_*`` for
{fmt} placeholders. Avoid brace initialization inside a ``LOGV_*`` argument, as shown below.

.. code:: cpp

    std::string s{"test"};
    LOGV_INFO(logger, "Answer", s);

Outputs:

.. code-block:: text

    Answer [s: test]

**Brace initialization in a macro argument fails**

.. code:: cpp

    LOGV_INFO(logger, "The answer is", std::string{"test"});

**Parenthesized construction works**

.. code:: cpp

    LOGV_INFO(logger, "The answer is", std::string("test"));

Logging Built-in Types and Strings
----------------------------------
Log arithmetic types, ``std::string``, ``std::string_view``, C strings, C character arrays and ``void const*``
without extra codec headers.

.. code:: cpp

    double a = 123.4567;
    LOG_INFO(logger, "number {:.2f}", a);
    LOGV_INFO(logger, "number", a);

Outputs:

.. code-block:: text

    number 123.46
    number [a: 123.4567]

Logging Arithmetic C-style Arrays
---------------------------------
Include ``quill/std/Array.h`` for arithmetic C arrays.

.. code:: cpp

    #include "quill/std/Array.h"

    int a[3] = {1, 2, 3};
    LOG_INFO(logger, "array {}", a);
    LOGV_INFO(logger, "array", a);

Outputs:

.. code-block:: text

    array [1, 2, 3]
    array [a: [1, 2, 3]]

Logging Enums
-------------
Define ``format_as`` to map an enum to a string or its underlying type. You can also specialize
``fmtquill::formatter`` or cast the value to its underlying type.

**Using format_as**

.. code:: cpp

    #include "quill/bundled/fmt/format.h"

    enum class LogColour
    {
      Red,
      Green,
      Blue
    };

    inline auto format_as(LogColour c) -> std::string_view
    {
      switch (c)
      {
      case LogColour::Red:
        return "Red";
      case LogColour::Green:
        return "Green";
      case LogColour::Blue:
        return "Blue";
      }
      return "Unknown";
    }

    LogColour c {LogColour::Green};
    LOG_INFO(logger, "Colour {}", c);
    LOGV_INFO(logger, "Colour", c);

Outputs:

.. code-block:: text

    Colour Green
    Colour [c: Green]

**Alternative: Using ostream_formatter**

.. code:: cpp

    #include "quill/bundled/fmt/format.h"
    #include "quill/bundled/fmt/ostream.h"

    enum class LogColour
    {
      Red,
      Green,
      Blue
    };

    std::ostream& operator<<(std::ostream& os, LogColour c)
    {
      switch (c)
      {
      case LogColour::Red:
        os << "Red";
        break;
      case LogColour::Green:
        os << "Green";
        break;
      case LogColour::Blue:
        os << "Blue";
        break;
      }
      return os;
    }

    template <>
    struct fmtquill::formatter<LogColour> : fmtquill::ostream_formatter
    {
    };

    LogColour c {LogColour::Green};
    LOG_INFO(logger, "Colour {}", c);
    LOGV_INFO(logger, "Colour", c);

Outputs:

.. code-block:: text

    Colour Green
    Colour [c: Green]

Logging Strings Without Additional Copy
---------------------------------------
Use ``quill::utility::StringRef`` to skip the default deep copy for an immutable string that stays valid
until the backend reads it, such as a literal or static string.
Pass a temporary ``std::string`` directly to the logging call so Quill copies it.

.. code:: cpp

    #include "quill/StringRef.h"

    static constexpr std::string_view s {"Test String"};
    LOG_INFO(logger, "The answer is {}", quill::utility::StringRef {s});

    auto sref = quill::utility::StringRef {s};
    LOGV_INFO(logger, "The answer is", sref);

Outputs:

.. code-block:: text

    The answer is Test String
    The answer is [sref: Test String]

Logging STL Library Types
-------------------------
Include the matching ``quill/std/`` header. Quill supplies codecs for most standard containers.

.. note::

   The backend builds a temporary container with default-constructed allocators, comparators, hash and
   equality functions. Their original state is discarded. They must accept decoded elements, e.g.
   ``std::string_view`` for ``std::string`` keys. Quill rebinds ``std::less<Key>`` and ``std::greater<Key>``
   to the decoded key type.

.. code:: cpp

    #include "quill/std/Vector.h"

    std::vector<std::string> v1 {"One", "Two", "Three"};
    std::vector<std::string> v2 {"Four", "Five", "Six"};
    std::vector<std::vector<std::string>> vv {v1, v2};

    LOG_INFO(logger, "Two vectors {} {} and a vector of vectors {}", v1, v2, vv);
    LOGV_INFO(logger, "Two vectors and a vector of vectors", v1, v2, vv);

Outputs:

.. code-block:: text

    Two vectors ["One", "Two", "Three"] ["Four", "Five", "Six"] and a vector of vectors [["One", "Two", "Three"], ["Four", "Five", "Six"]]
    Two vectors and a vector of vectors [v1: ["One", "Two", "Three"], v2: ["Four", "Five", "Six"], vv: [["One", "Two", "Three"], ["Four", "Five", "Six"]]]

With C++20, ``quill/std/Span.h`` copies the elements of a ``std::span``, e.g. the bytes of a buffer:

.. code:: cpp

    #include "quill/std/Span.h"

    LOG_INFO(logger, "Received {::02x}", std::span<std::byte const>{buffer, size});

Logging Atomic Values
---------------------
Include ``quill/std/Atomic.h`` for ``std::atomic<T>`` with arithmetic ``T`` (bool, integer or floating point).
The caller takes a relaxed load and the formatter prints the underlying value.

.. code:: cpp

    #include "quill/std/Atomic.h"

    std::atomic<unsigned> counter{42};
    LOG_INFO(logger, "Count {}", counter);

For a C array or ``std::array`` of arithmetic atomics, also include ``quill/std/Array.h``.
The caller loads each element separately. Concurrent updates can occur between loads.

Logging Nested STL Library Types
--------------------------------
Include each nested type's codec. A vector of pairs needs both ``quill/std/Vector.h`` and ``quill/std/Pair.h``.

.. code:: cpp

    #include "quill/std/Vector.h"
    #include "quill/std/Pair.h"

    std::vector<std::pair<int, std::string>> v1 {{1, "One"}, {2, "Two"}, {3, "Three"}};
    LOG_INFO(logger, "Vector {}", v1);
    LOGV_INFO(logger, "Vector", v1);

Outputs:

.. code-block:: text

    Vector [(1, "One"), (2, "Two"), (3, "Three")]
    Vector [v1: [(1, "One"), (2, "Two"), (3, "Three")]]

The same rule applies at any nesting depth.

.. code:: cpp

    #include "quill/std/Chrono.h"
    #include "quill/std/Optional.h"
    #include "quill/std/Pair.h"
    #include "quill/std/Vector.h"

    std::vector<std::pair<std::chrono::system_clock::time_point, std::optional<std::string>>> v1{
      {std::chrono::system_clock::now(), "One"}, {std::chrono::system_clock::now(), "Two"}};

    LOG_INFO(logger, "Vector {}", v1);
    LOGV_INFO(logger, "Vector", v1);

Outputs:

.. code-block:: text

    Vector [(2024-07-27 10:14:32.851648339, optional("One")), (2024-07-27 10:14:32.851648405, optional("Two"))]
    Vector [v1: [(2024-07-27 10:14:32.851648339, optional("One")), (2024-07-27 10:14:32.851648405, optional("Two"))]]

Logging Wide Strings
--------------------
On Windows, include ``quill/std/WideString.h``. See :doc:`wide_strings` for output and container support.

.. code:: cpp

    #include "quill/std/WideString.h"
    #include "quill/std/Vector.h"

    std::wstring w {L"wide"};
    std::vector<std::wstring> wv {L"wide", L"string"};
    LOG_INFO(logger, "string {} and vector {}", w, wv);
    LOGV_INFO(logger, "string and vector", w, wv);

Outputs:

.. code-block:: text

    string wide and vector ["wide", "string"]
    string and vector [w: wide, wv: ["wide", "string"]]

Logging Other Standard Library Types
------------------------------------
Include the matching ``quill/std/`` header for these non-container types. ``std::expected`` needs C++23.

.. code:: cpp

    #include "quill/std/Variant.h"
    #include "quill/std/Bitset.h"
    #include "quill/std/Complex.h"
    #include "quill/std/Expected.h"
    #include "quill/std/FilesystemPath.h"
    #include "quill/std/SystemError.h"
    #include "quill/std/ThreadId.h"

    std::variant<int, std::string> v{"active"};
    std::bitset<8> flags{0b10110010};
    std::complex<double> z{1.5, -2.0};
    std::error_code ec = std::make_error_code(std::errc::timed_out);
    std::expected<int, std::string> result = std::unexpected{"no connection"};

    LOG_INFO(logger, "variant {} bitset {} complex {} error {}", v, flags, z, ec);
    LOG_INFO(logger, "result {} on thread {}", result, std::this_thread::get_id());

Their codecs also work inside supported containers, e.g. ``std::vector<std::variant<...>>``. A ``std::error_code``
prints as ``generic:110``, or as its message with ``{:s}``, a ``std::expected`` as ``expected(5)`` or
``unexpected("no connection")``, and a ``std::thread::id`` as with ``operator<<``, which on Linux is not the number of
``%(thread_id)``.

Logging errno
-------------
Log the message of an ``errno`` value with ``std::generic_category()`` from ``<system_error>``, and that of
``::GetLastError()`` on Windows with ``std::system_category()``.

.. code:: cpp

    if (std::rename(old_name, new_name) != 0)
    {
      LOG_ERROR(logger, "Cannot rename {}: {}", old_name, std::generic_category().message(errno));
    }

Outputs:

.. code-block:: text

    Cannot rename report.tmp: No such file or directory

Logging a C++23 Stacktrace
--------------------------

With a standard library that defines ``__cpp_lib_stacktrace``, capture the stack at the point of failure.
The macro skips capture when the log level is disabled. The calling thread also formats the trace. The first one
loads the symbols of the program, which takes tens of milliseconds with GCC and hundreds with MSVC.

.. code-block:: cpp

    #include <stacktrace>
    #include "quill/std/Stacktrace.h"

    LOG_ERROR(logger, "Request failed\n{stack}", std::stacktrace::current(0, 16));

The named field also includes the trace in JSON. With libstdc++, linking may require ``-lstdc++exp``
or, on older releases, ``-lstdc++_libbacktrace``. Do not capture a stacktrace in a signal handler.
For a history of recent log messages, see :doc:`backtrace_logging`.

Logging std::chrono Types
-------------------------
``quill/std/Chrono.h`` supports ``std::chrono::system_clock::time_point``, ``std::chrono::duration`` and
``std::tm``. Use {fmt} chrono specifiers such as ``{:%Y-%m-%d %H:%M:%S}`` and ``{:%Q %q}``.

C++20 libraries defining ``__cpp_lib_chrono >= 201907L`` also support ``std::chrono::year``, ``month``, ``day``,
``weekday`` and ``year_month_day``. Libraries reporting an older value, including GCC 13's libstdc++, lack
the bundled {fmt} formatters for those calendar types. Other chrono types, including
``std::chrono::steady_clock`` time points, need their own support.

.. code:: cpp

    #include "quill/std/Chrono.h"

    auto now = std::chrono::system_clock::now();
    LOG_INFO(logger, "now is {:%Y-%m-%d %H:%M:%S}", now);

Logging User Defined Types
--------------------------
Choose how to format the type and how to carry it to the backend. The formatter describes its text.
The codec determines which data the originating thread must copy or format.

Quick Decision Guide
~~~~~~~~~~~~~~~~~~~~

- **Deferred.** Use ``DeferredFormatCodec<T>`` for objects safe to transfer across threads. This includes
  trivial types and copy-only types, even with an explicitly deleted move constructor. Pass move-only
  types as temporaries or with ``std::move()``.
  Non-trivial types need a copy or move constructor. Copied members must stay safe to read, including
  state reached through a ``std::shared_ptr``.
- **Direct.** Use ``DirectFormatCodec<T>`` to format once on the caller with {fmt}, for example when raw
  pointers, references or non-copyable resources make deferred access unsafe. This costs caller time but
  captures the text even if the source state later changes.
- **Custom.** Specialize ``quill::Codec<T>`` to encode selected fields or choose a binary layout.
- **Shared formatting.** Use ``format_as(T)`` to share formatting with standalone ``fmt``.

Logging Requirements
~~~~~~~~~~~~~~~~~~~~

Provide a ``quill::Codec<T>`` specialization (directly or through a helper) and either a
``fmtquill::formatter<T>`` specialization in ``fmtquill`` or a discoverable ``format_as(T)``.

Codec Exception Contract
~~~~~~~~~~~~~~~~~~~~~~~~

``compute_encoded_size()`` may throw before queue reservation. ``encode()`` must complete without throwing.
Consider two deferred arguments.

.. code-block:: cpp

    LOG_INFO(logger, "{} {}", first, second);

If the first copy succeeds and the second throws, the record is incomplete.

.. code-block:: text

    first:  constructed but never destroyed
    second: construction failed
    record: never committed

The unpublished record never reaches the backend and the queue stays usable. The first copy's destructor
does not run, so it can retain resources. Constructors and destructors used by ``DeferredFormatCodec`` must
return normally. ``DirectFormatCodec`` formats during size calculation, so a throwing formatter fails the
call before anything is queued.

A custom decoder should consume its entire payload without throwing. Catch recoverable errors and supply a
fallback value where possible.

If decoding a record throws (e.g. a custom decoder, or allocating a ``std::vector`` fails), the backend reports
the exception through ``BackendOptions::error_notifier`` and skips the record. Objects of the record that were
not decoded yet, such as a later ``DeferredFormatCodec`` argument, are not destroyed, and what they own leaks.
This is by design: decoders are not expected to throw, and Quill does not track queued objects to release them.
A ``set_mdc()`` or ``erase_mdc()`` call that fails after its arguments are decoded is reported and not
retried either, see :doc:`mdc`.

No Logging Inside a Codec
~~~~~~~~~~~~~~~~~~~~~~~~~

Never log through Quill inside ``compute_encoded_size()``, ``encode()``, a ``DirectFormatCodec`` formatter,
or a ``DeferredFormatCodec`` copy/move constructor. Even a different logger uses the same thread's queue
and cached sizes. A nested call can corrupt the record being written.

Logging User-Defined Types in STL Containers
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

For ``std::vector<UserType>`` or another supported container, provide the element codec and formatter, then
include the matching container header from ``quill/std/``.

DeferredFormatCodec
~~~~~~~~~~~~~~~~~~~

Basic Example
^^^^^^^^^^^^^

.. literalinclude:: snippets/quill_docs_deferred_format_codec.cpp
   :language: cpp
   :linenos:

Outputs:

.. code-block:: text

    User is [Name: Super, Surname: User, Age: 1, Favorite Colors: ["red", "blue", "green"]]

Serialising Trivially Copyable Types With Non-Default Constructor
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

.. literalinclude:: snippets/quill_docs_trivially_copyable_codec.cpp
   :language: cpp
   :linenos:

Outputs:

.. code-block:: text

    Order is timestamp=17395040124686356 price=220.1 quantity=100

DirectFormatCodec
~~~~~~~~~~~~~~~~~

The caller caches the formatted bytes until it copies them to the queue. Long values can allocate.
Capacity lasts until the thread context is destroyed, so one large record can increase a thread's retained memory.

.. literalinclude:: snippets/quill_docs_direct_format_codec.cpp
   :language: cpp
   :linenos:

Outputs:

.. code-block:: text

    User is [Name: Super, Surname: User, Age: 1, Favorite Colors: ["red", "blue", "green"]]

Writing Custom Codec
~~~~~~~~~~~~~~~~~~~~

Serialising Non Trivially Copyable User Defined Types With Public Members
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

For accessible members of a default-constructible type, list the fields once with ``MemberwiseCodec`` from
``quill/MemberwiseCodec.h``. A member such as ``std::vector<std::string>`` needs the hand-written codec below.

.. code:: cpp

    template <>
    struct quill::Codec<Order> : quill::MemberwiseCodec<Order, &Order::symbol, &Order::price, &Order::quantity>
    {
    };

The hand-written equivalent below is a starting point for a custom layout. Include each member type's
``quill/std/`` header before calling ``compute_total_encoded_size``, ``encode_members`` or ``decode_members``.

``decode_members`` assigns decoded values to members. When the decoded type cannot be assigned, decode
it explicitly in encoding order, with the codec of the type it was encoded as (``quill::Codec<char[N]>`` for a
``char[N]`` member, not ``quill::Codec<char const*>``). For example, ``std::vector<std::string>`` decodes to
``std::vector<std::string_view>``, and ``std::variant<int, std::string>`` to ``std::variant<int, std::string_view>``.

.. code:: cpp

    decode_members(buffer, order, order.symbol, order.price);

    auto const tags = quill::Codec<std::vector<std::string>>::decode_arg(buffer); // std::vector<std::string_view>
    order.tags.assign(tags.begin(), tags.end());

.. code:: cpp

    #include "quill/bundled/fmt/ostream.h"
    #include "quill/bundled/fmt/format.h"

    #include "quill/core/Codec.h"
    #include "quill/core/DynamicFormatArgStore.h"

    struct Order
    {
      std::string symbol;
      double price;
      int quantity;

      friend std::ostream& operator<<(std::ostream& os, Order const& order)
      {
        os << "symbol=" << order.symbol << " price=" << order.price << " quantity=" << order.quantity;
        return os;
      }
    };

    template <>
    struct fmtquill::formatter<Order> : fmtquill::ostream_formatter
    {
    };

    template <>
    struct quill::Codec<Order>
    {
      static size_t compute_encoded_size(quill::SizeCacheVector& conditional_arg_size_cache, ::Order const& order) noexcept
      {
        return compute_total_encoded_size(conditional_arg_size_cache, order.symbol, order.price, order.quantity);
      }

      static void encode(std::byte*& buffer, quill::SizeCacheVector const& conditional_arg_size_cache,
                         uint32_t& conditional_arg_size_cache_index, ::Order const& order) noexcept
      {
        encode_members(buffer, conditional_arg_size_cache, conditional_arg_size_cache_index, order.symbol,
                       order.price, order.quantity);
      }

      static ::Order decode_arg(std::byte*& buffer)
      {
        ::Order order;
        decode_members(buffer, order, order.symbol, order.price, order.quantity);
        return order;
      }

      static void decode_and_store_arg(std::byte*& buffer, DynamicFormatArgStore* args_store)
      {
        args_store->push_back(decode_arg(buffer));
      }
    };

    Order order {"AAPL", 220.10, 100};

    LOG_INFO(logger, "Order is {}", order);
    LOGV_INFO(logger, "Order", order);

Outputs:

.. code-block:: text

    Order is symbol=AAPL price=220.1 quantity=100
    Order [order: symbol=AAPL price=220.1 quantity=100]

Serialising Non Trivially Copyable User Defined Types With Private Members
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^
For private non-trivial members, declare ``quill::Codec<T>`` a friend and provide a private default
constructor if necessary. This example includes ``quill/std/Chrono.h`` for its
``std::chrono::system_clock::time_point`` member.

.. literalinclude:: snippets/quill_docs_custom_codec_private_members.cpp
   :language: cpp
   :linenos:

Outputs:

.. code-block:: text

    Order is timestamp=17220432928367021 symbol=AAPL price=220.1 quantity=100
    Order [order: timestamp=17220432928367021 symbol=AAPL price=220.1 quantity=100]

Sharing Formatting With External fmt
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Quill bundles {fmt} in ``fmtquill``. Put a free ``format_as(T)`` in the same namespace as ``T`` so both
``fmtquill`` and standalone ``fmt`` find it by argument-dependent lookup (ADL). When Quill uses
:ref:`your own fmt library <installing:using your own fmt library>`, keep your ``fmt::formatter<T>`` and add only the codec.

Preferred: Use ``format_as``
^^^^^^^^^^^^^^^^^^^^^^^^^^^^

.. code:: cpp

    namespace example
    {
    struct User
    {
      int id = 1;
      int age = 32;
    };

    inline auto format_as(User const& user) -> std::string
    {
      return "id: " + std::to_string(user.id) + ", age: " + std::to_string(user.age);
    }
    } // namespace example

    template <>
    struct quill::Codec<example::User> : quill::DeferredFormatCodec<example::User>
    {
    };

    // Works with Quill:
    // LOG_INFO(logger, "{}", example::User{});
    //
    // The same format_as() is also what standalone fmt would use:
    // fmt::format("{}", example::User{});

If you need a real formatter specialization
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

With the bundled {fmt}, provide separate ``fmtquill::formatter<T>`` and ``fmt::formatter<T>``
specializations with one shared body. Cross-library formatter inheritance can couple incompatible types.

.. code:: cpp

    struct User
    {
      int x = 42;
    };

    struct UserFormatterBase
    {
      template <typename ParseContext>
      constexpr auto parse(ParseContext& ctx) { return ctx.begin(); }

      template <typename FormatContext>
      auto format(User const& user, FormatContext& ctx) const -> decltype(ctx.out())
      {
        return fmtquill::format_to(ctx.out(), "x={}", user.x);
      }
    };

    template <>
    struct fmtquill::formatter<User> : UserFormatterBase
    {
    };

    template <>
    struct fmt::formatter<User> : UserFormatterBase
    {
    };

    template <>
    struct quill::Codec<User> : quill::DeferredFormatCodec<User>
    {
    };

For ``ostream_formatter``, keep one specialization per namespace.

.. code:: cpp

    template <>
    struct fmt::formatter<User> : fmt::ostream_formatter
    {
    };

    template <>
    struct fmtquill::formatter<User> : fmtquill::ostream_formatter
    {
    };

    template <>
    struct quill::Codec<User> : quill::DeferredFormatCodec<User>
    {
    };

Types With a std::formatter
~~~~~~~~~~~~~~~~~~~~~~~~~~~

Quill does not use ``std::formatter``. A formatter of your own can share its body with a ``fmtquill::formatter``, as
shown above for ``fmt``. For one that you cannot change, add a codec and a ``format_as`` that calls ``std::format``, or
``fmt::format`` for an ``fmt::formatter``. A format spec in the log statement, such as ``{:>12}``, then applies to the
text.

.. literalinclude:: snippets/quill_docs_std_formatter.cpp
   :language: cpp
   :linenos:

Outputs:

.. code-block:: text

    Moved to (3, 4)

Helper Macros for Logging User Defined Types
--------------------------------------------
Include ``quill/HelperMacros.h`` to generate a codec specialization for a streamable type.

.. code:: cpp

    #include "quill/HelperMacros.h"

    // For types containing pointers or other unsafe members
    QUILL_LOGGABLE_DIRECT_FORMAT(Type);

    // For types that only contain value types and are safe to copy
    QUILL_LOGGABLE_DEFERRED_FORMAT(Type);

- ``QUILL_LOGGABLE_DIRECT_FORMAT`` formats immediately for pointer members or other lifetime dependencies.
- ``QUILL_LOGGABLE_DEFERRED_FORMAT`` copies a value-only type for backend formatting.
- Both take a type with commas, such as a template: ``QUILL_LOGGABLE_DIRECT_FORMAT(ns::Pair<int, int>)``.

.. code:: cpp

    class User
    {
    public:
      std::string name;
      uint64_t* value_ptr{nullptr};  // Contains a pointer - unsafe to copy
    };

    std::ostream& operator<<(std::ostream& os, User const& user)
    {
      os << "User(name: " << user.name << ", value: " << (user.value_ptr ? *user.value_ptr : 0) << ")";
      return os;
    }

    // Mark as unsafe type - will be formatted immediately
    QUILL_LOGGABLE_DIRECT_FORMAT(User)

    class Product
    {
    public:
      std::string name;      // Only contains value types
      double price{0.0};     // Safe to copy across threads
      int quantity{0};
    };

    std::ostream& operator<<(std::ostream& os, Product const& product)
    {
      os << "Product(name: " << product.name << ", price: $" << product.price
         << ", quantity: " << product.quantity << ")";
      return os;
    }

    // Mark as safe type - can be formatted asynchronously
    QUILL_LOGGABLE_DEFERRED_FORMAT(Product)

Both helpers require an ``operator<<`` for the type.

Checking Logs in Unit Tests
---------------------------
Log to a sink that keeps the messages, and start the backend once for the test program with
:ref:`synchronous logging <backend_options:synchronous logging>`. Each log call then writes its message before it
returns. With a backend thread, call ``logger->flush_log()`` before reading the messages. Give the logger of each test
its own name, as an existing name returns the existing logger with its sinks.

.. literalinclude:: snippets/quill_docs_unit_test_logs.cpp
   :language: cpp
   :linenos:

Logging With Simulation Time
----------------------------
A hardware model, testbench or discrete-event simulation can log its own time instead of wall time. Give the logger a
:ref:`custom clock <timestamp_types:providing a custom timestamp>` that returns it in nanoseconds.

.. literalinclude:: snippets/quill_docs_simulation_time.cpp
   :language: cpp
   :linenos:

Output:

.. code-block:: text

   00:00:00.000000000 INFO      fifo   Cycle 0 (1x)
   00:00:00.000001000 INFO      fifo   Cycle 250 (250x)
   00:00:00.000001200 WARNING   fifo   Almost full, level=14
   00:00:00.000002000 INFO      fifo   Cycle 500 (250x)

.. note::

   ``LOG_INFO_LIMIT`` and the other ``LOG_<LEVEL>_LIMIT`` macros measure real time, also with a custom clock: with a
   limit of one second, a simulated hour that takes one second to run logs only once or twice. Use the ``_LIMIT_AT``
   macros with the simulation time and the interval in the same unit, see
   :ref:`logging_macros:standard logging macros`.

**SystemC and Verilator.** Both count the time in steps, which are 1 ps unless the model sets another resolution.

.. code-block:: cpp

   class SystemCClock final : public quill::UserClockSource
   {
   public:
     uint64_t now() const noexcept override { return sc_core::sc_time_stamp().value() / 1000; }
   };

   class VerilatorClock final : public quill::UserClockSource
   {
   public:
     explicit VerilatorClock(VerilatedContext const& context) : _context(context) {}

     uint64_t now() const noexcept override { return _context.time() / 1000; }

   private:
     VerilatedContext const& _context;
   };

Types such as ``sc_lv`` and ``ap_uint`` need a formatter and a codec, see
:ref:`recipes:logging user defined types`.

**Picoseconds.** Return the picoseconds without the division and set the timestamp pattern to ``"%s.%Qns"``. The
timestamp is then in milliseconds with all its digits: 2.5 ns is ``0.000002500``.

**Several threads.** The records of one thread keep their order.

- The ordering grace period is real time and does not apply to simulation time. If the order between threads must be
  exact, call ``poll()`` of a :doc:`manual_backend_worker` at the end of each time step, when no thread logs.
- Simulation time is smaller than wall time, so its records are written before waiting records of other threads that
  use wall time. Give the two kinds of loggers different files, or call ``flush_log()`` between the phases of the
  program.

Logging the Messages of Other Libraries
---------------------------------------
Many libraries hand their messages to a callback instead of printing them. Log them from it to have one log for the
whole program, in order and with one format. ``QUILL_LOG_RUNTIME_METADATA`` takes the file and line of the message at
run time, so the log shows the source of the library and not your callback:

.. literalinclude:: snippets/quill_docs_other_libraries.cpp
   :language: cpp
   :linenos:

Output:

.. code-block:: text

   2026-12-29 15:43:57.548365710 [1805772] quill_docs_other_libraries.cpp:73 LOG_INFO      app          Starting the engine
   2026-12-29 15:43:57.548366819 [1805772] model.cpp:112                LOG_DEBUG     engine       loading model {base}
   2026-12-29 15:43:57.548367102 [1805772] device.cpp:48                LOG_WARNING   engine       no GPU found, using the CPU
   2026-12-29 15:43:57.548367281 [1805772] quill_docs_other_libraries.cpp:75 LOG_INFO      app          The engine has stopped

The macro copies the file, the function and the text, so the library can free them after the call. See
:ref:`logging_macros:runtime metadata logging macro` for the variants, e.g. with tags.

When the library gives only a level and a text, use ``LOG_DYNAMIC(logger, level, "{}", message)``, which writes the file
and line of the callback. Leave them out with a pattern for that logger if you do not want them.

.. list-table::
   :header-rows: 1
   :widths: 30 42 28

   * - Library
     - Where to connect Quill
     - File and line
   * - Abseil, also for gRPC and Protobuf
     - ``absl::LogSink`` and ``absl::AddLogSink()``
     - Yes
   * - glog
     - ``google::LogSink`` and ``google::AddLogSink()``
     - Yes
   * - Qt
     - ``qInstallMessageHandler()``
     - In debug builds, or with ``QT_MESSAGELOGCONTEXT``
   * - FFmpeg
     - ``av_log_set_callback()``
     - No
   * - llama.cpp
     - ``llama_log_set()``
     - No
   * - SDL
     - ``SDL_SetLogOutputFunction()``
     - No
   * - TensorRT
     - ``log()`` of a ``nvinfer1::ILogger``
     - No

- llama.cpp and FFmpeg can send a line in several parts: collect the text until the new line.
- Call ``flush_log()`` after a message that ends the program, such as ``LOG(FATAL)`` of Abseil and ``qFatal()``.
- Keep the backend running until the library has stopped logging.

Logging Contract Violations
---------------------------
With the contracts of C++26, a program can replace the function that is called for a violation. Log it from there, with
the file and line of the contract:

.. literalinclude:: snippets/quill_docs_contracts.cpp
   :language: cpp
   :linenos:

Output, with GCC 16, ``-std=c++26`` and ``-fcontracts``:

.. code-block:: text

   2026-12-29 20:57:20.369900986 [115] quill_docs_contracts.cpp:37  LOG_INFO      root         Average: 2.5
   2026-12-29 20:57:20.369901568 [115] quill_docs_contracts.cpp:28  LOG_CRITICAL  root         Contract violated: count > 0

The program then ends. With ``-fcontract-evaluation-semantic=observe`` it continues after the message.

Logging From a Real-Time Thread
-------------------------------
An audio callback or a control loop must not allocate, lock or wait, and it can still log.

**CI checks this** with Clang's `RealtimeSanitizer <https://clang.llvm.org/docs/RealtimeSanitizer.html>`__, which ends
the program when a function marked ``[[clang::nonblocking]]`` allocates, locks or makes a system call that can block. The
test covers text, JSON, tagged, rate limited, backtrace and macro-free log calls, and ``set_mdc()``.

A log call is safe for a real-time thread when:

- The thread has called ``Frontend::preallocate()``, before its real-time work. Its first log call allocates its queue
  otherwise.
- The queue does not get full. The default queue then allocates a larger one, and a blocking queue waits. Give it a
  large enough ``initial_queue_capacity``, or use a ``BoundedDropping`` queue, which drops records instead, see
  :doc:`frontend_options`.
- A log statement has at most 12 C strings (``char const*`` or ``char`` arrays), e.g. in a ``std::vector``. The first
  one of a thread with more allocates. ``std::string`` and the other types have no such limit.
- Your own types do not allocate on the calling thread, where a ``DeferredFormatCodec`` copies them, e.g. with their
  ``std::string`` members, and a ``DirectFormatCodec`` formats them.

``flush_log()`` waits for the backend, and so do a logger with ``set_immediate_flush()`` and, when a dropping queue is
full, ``set_mdc()``. Synchronous logging writes the record on the calling thread. Do not use them there.

To check your own code in the same way, mark your callback ``[[clang::nonblocking]]`` and compile it with Clang 20 or
later and ``-fsanitize=realtime``.
