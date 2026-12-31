.. title:: Quill vs spdlog: Which to Use and How to Migrate

.. meta::
   :description: Quill or spdlog? What each C++ logging library offers, when to use which, and how to move a project from spdlog to Quill: most log statements change only in name, and tables map the rest of the API.

Quill vs spdlog
===============

Quill suits most applications written in C++17 or later. One call sets up a console or file logger, and a backend
thread formats the messages and writes them, so your threads do not:

.. code-block:: cpp

   auto* logger = quill::simple_logger(); // or quill::simple_logger("app.log")
   LOG_INFO(logger, "Request {} done", 42);

With spdlog the calling thread formats each message, even with an asynchronous logger. Compare
:doc:`log call latency <benchmarks_latency>` and :doc:`file throughput <benchmarks_throughput>` on Linux and Windows.

Quill v15 adds features that spdlog already had: synchronous logging without a second thread, sinks for Qt, the Windows
debugger and the Windows Event Log, flushing by severity, and levels per logger from an environment variable.

**Choose Quill** for a new application, above all if

- formatting and file I/O should stay off a thread, such as the UI thread of a desktop application, a game loop or a
  request handler,
- several threads log at the same time: each has its own queue, while spdlog's thread-safe sinks take one message at a
  time and its asynchronous loggers share the queue of their thread pool,
- you need the messages right before a crash, which the optional signal handler tries to write,
- other programs read the logs, as JSON and logfmt are built in.

**Choose spdlog** if

- you use C++11 or C++14, or want a distribution package on Debian 13 or Ubuntu 26.04,
- executable size comes first: 0.25 MB instead of 0.40 MB with a file logger (GCC 14 on Linux),
- plugins that each bring their own logger are unloaded at run time,
- a slow destination must not delay the others, as all sinks of Quill share one backend thread.

This table compares Quill v15 with spdlog v1.17, in December 2026:

.. list-table::
   :header-rows: 1
   :widths: 24 38 38

   * -
     - Quill
     - spdlog
   * - Setup
     - One call for the console or a file, ``simple_logger()``
     - None for the console, one call for a file
   * - Log file after a crash, by default
     - Queued and buffered messages can be lost. The backend flushes about every 200 ms when it is idle
     - Buffered messages can be lost, up to a whole small file; ``flush_on()`` and ``flush_every()`` reduce this
   * - Each message written before the call returns
     - ``BackendOptions::synchronous``
     - ``flush_on(spdlog::level::trace)``
   * - JSON and logfmt
     - A sink for each, with named arguments, tags and MDC fields
     - A formatter of your own, as patterns do not escape the values
   * - Your own types
     - One line for a type with an ``operator<<``, or a formatter and a ``Codec``
     - An {fmt} formatter
   * - Console, files, rotation, syslog, systemd, Android, Qt, the Windows debugger and Event Log
     - Yes
     - Yes
   * - TCP and UDP
     - A sink of your own
     - Yes
   * - Metrics, CSV files, raw binary files, packet captures
     - Yes
     - No
   * - Format strings checked by the compiler
     - Missing arguments in the macros; the rest at run time
     - Literals, in C++20

What Changes
------------

Both libraries use {fmt} format strings, so most log statements change only in name. The tables below map the rest
of spdlog's API to Quill's. The :doc:`Quill agent skill <ai_agents>` holds the same mapping, so a coding agent can
migrate a project for you.

.. list-table::
   :header-rows: 1
   :widths: 20 40 40

   * -
     - spdlog
     - Quill
   * - Call
     - a function or a macro, the default logger implied
     - a macro with the logger first
   * - Logger
     - ``std::shared_ptr<spdlog::logger>``, and a default one exists
     - ``quill::Logger*``, from ``simple_logger()`` or your setup; each log call names it
   * - Threads
     - ``_mt`` and ``_st`` variants
     - everything is thread-safe: drop the suffix
   * - Pattern
     - per sink or global, with flags such as ``%l``
     - per logger, with attributes such as ``%(log_level)``

Setup
-----

``quill::simple_logger()`` takes the place of spdlog's default logger: it starts the backend thread and returns a
console logger, or a file logger when given a file name. For any other setup, start the backend and create your loggers
once, early in ``main()``, as the :doc:`quick_start` shows. To keep spdlog's default output,
``[2025-01-31 10:15:00.123] [net] [info] message`` with only the level in colour, set its level names, pattern and
colours:

.. literalinclude:: snippets/quill_docs_spdlog_migration.cpp
   :language: cpp
   :linenos:

spdlog's unnamed default logger prints no ``[name]``: drop ``[%(logger)]`` for it.

Log Calls
---------

Keep a ``quill::Logger*`` of your own, here ``root``, in place of spdlog's default logger.

.. list-table::
   :header-rows: 1
   :widths: 45 55

   * - spdlog
     - Quill
   * - ``spdlog::info("x {}", a);``, ``SPDLOG_INFO("x {}", a);``
     - ``LOG_INFO(root, "x {}", a);``
   * - ``logger->info("x {}", a);``, ``SPDLOG_LOGGER_INFO(logger, "x {}", a);``
     - ``LOG_INFO(logger, "x {}", a);``
   * - ``trace``, ``debug``, ``warn``, ``error``, ``critical``
     - ``LOG_TRACE_L1``, ``LOG_DEBUG``, ``LOG_WARNING``, ``LOG_ERROR``, ``LOG_CRITICAL``
   * - ``logger->log(spdlog::level::warn, "x {}", a);``
     - ``LOG_DYNAMIC(logger, quill::LogLevel::Warning, "x {}", a);``
   * - ``logger->info(text);`` with a ``std::string``
     - ``LOG_INFO(logger, "{}", text);``
   * - ``logger->info(fmt::runtime(format), a);``
     - ``quill::info(logger, format.c_str(), a);``, from ``quill/LogFunctions.h``
   * - ``logger->should_log(spdlog::level::debug)``
     - ``logger->should_log_statement(quill::LogLevel::Debug)``
   * - ``spdlog::mdc::put("k", "v")``, ``remove("k")``, ``clear()``
     - ``logger->set_mdc("k", "v")``, ``erase_mdc("k")``, ``clear_mdc()``
   * - ``spdlog::stopwatch``
     - ``quill::StopWatchChrono``, from ``quill/StopWatch.h``
   * - ``spdlog::to_hex(buffer)``
     - ``quill::utility::to_hex(buffer.data(), buffer.size(), false)``, from ``quill/Utility.h``: one line, without
       offsets. ``true`` gives upper case, spdlog's ``{:X}``

Quill fills named placeholders such as ``{id}`` by position: drop ``fmt::arg`` and pass the values in order.

A search and replace of the names leaves three cases to fix by hand: a first argument that is not a string literal
(the ``std::string`` and ``fmt::runtime`` rows above), a log call used as an expression, and a call that runs before
your setup, where spdlog's default logger already existed.

Levels
------

.. list-table::
   :header-rows: 1
   :widths: 45 55

   * - spdlog
     - Quill
   * - ``trace``, ``debug``, ``info``, ``warn``, ``err``, ``critical``, ``off``
     - ``LogLevel::TraceL1``, ``Debug``, ``Info``, ``Warning``, ``Error``, ``Critical``, ``None``; Quill adds ``TraceL2``, ``TraceL3`` and ``Notice``
   * - ``logger->set_level(level)``, ``logger->level()``
     - ``logger->set_log_level(level)``, ``logger->get_log_level()``
   * - ``spdlog::set_level(level)``
     - ``quill::Frontend::set_log_level(level)``, also for the loggers created later
   * - ``sink->set_level(level)``
     - ``sink->set_log_level_filter(level)``
   * - ``SPDLOG_LEVEL=debug`` with ``spdlog::cfg::load_env_levels()``
     - ``QUILL_LOG_LEVEL=debug``, built in, also with levels of single loggers as in ``info,net=debug``
   * - ``#define SPDLOG_ACTIVE_LEVEL SPDLOG_LEVEL_DEBUG``
     - ``QUILL_COMPILE_ACTIVE_LOG_LEVEL=QUILL_COMPILE_ACTIVE_LOG_LEVEL_DEBUG``

spdlog compiles ``SPDLOG_TRACE`` and ``SPDLOG_DEBUG`` out unless ``SPDLOG_ACTIVE_LEVEL`` is lowered. Quill compiles
every level in, so those statements can be enabled at run time; set ``QUILL_COMPILE_ACTIVE_LOG_LEVEL`` to compile them
out. See :doc:`log_levels`.

Loggers
-------

.. list-table::
   :header-rows: 1
   :widths: 45 55

   * - spdlog
     - Quill
   * - ``spdlog::stdout_color_mt("console")`` and the other factories
     - ``Frontend::create_or_get_sink<Sink>(...)``, then ``Frontend::create_or_get_logger("console", sink)``
   * - ``std::make_shared<spdlog::logger>("name", sinks.begin(), sinks.end())``
     - ``Frontend::create_or_get_logger("name", {sink_a, sink_b})``
   * - ``spdlog::register_logger(l)``
     - automatic
   * - ``spdlog::get("name")``
     - ``quill::Frontend::get_logger("name")``, null when missing
   * - ``logger->clone("other")``
     - ``Frontend::create_or_get_logger("other", logger)``: the same sinks, pattern and clock
   * - ``spdlog::drop("name")``
     - ``quill::Frontend::remove_logger(logger)``; the pointer must not be used afterwards
   * - ``logger->sinks().push_back(sink)``
     - create the logger with all its sinks, or :ref:`change the output at run time
       <sinks:changing the output at run time>`

See :doc:`loggers`.

Sinks
-----

.. list-table::
   :header-rows: 1
   :widths: 45 55

   * - spdlog
     - Quill
   * - ``stdout_color_sink_mt``
     - ``quill::ConsoleSink``, with ``ConsoleSinkConfig::set_colour_log_level_only(true)`` for spdlog's colours
   * - ``stderr_color_sink_mt``
     - ``ConsoleSink`` with ``ConsoleSinkConfig::set_stream("stderr")``
   * - ``basic_file_sink_mt(path, truncate)``
     - ``quill::FileSink``, with ``FileSinkConfig::set_open_mode('w')`` to truncate
   * - ``rotating_file_sink_mt(path, max_size, max_files)``
     - ``quill::RotatingFileSink`` with ``set_rotation_max_file_size(max_size)`` and ``set_max_backup_files(max_files)``
   * - ``daily_file_sink_mt(path, hour, minute)``
     - ``RotatingFileSink`` with ``set_rotation_time_daily("HH:MM")``; it writes ``app.log`` and renames it at rotation
   * - ``null_sink_mt``, ``syslog_sink_mt``, ``systemd_sink_mt``, ``android_sink_mt``
     - ``quill::NullSink``, ``SyslogSink``, ``SystemdSink``, ``AndroidSink``
   * - ``qt_color_sink_mt(text_edit, max_lines)``
     - ``quill::QtSink`` with the widget, and ``setMaximumBlockCount(max_lines)`` on its ``document()``
   * - ``msvc_sink_mt``, ``windebug_sink_mt``
     - ``quill::WindowsDebuggerSink``
   * - ``win_eventlog_sink_mt(source)``
     - ``quill::WindowsEventLogSink`` with the source, and ``set_format_message(true)`` to write more than the message
   * - ``dist_sink_mt``
     - a logger with several sinks, or :ref:`a sink whose output changes at run time
       <sinks:changing the output at run time>`
   * - ``dup_filter_sink_mt``
     - :ref:`a filter that drops repeated messages <filters:creating a custom log filter>`
   * - ``callback_sink_mt``, ``ostream_sink_mt``, ``tcp_sink`` and other sinks
     - a class derived from ``quill::Sink``
   * - ``async_logger``, ``spdlog::thread_pool``
     - nothing: every logger is asynchronous by default

In a custom sink, spdlog's ``sink_it_(msg)`` becomes ``write_log(quill::LogRecord const& record)`` and ``flush_()``
becomes ``flush_sink(quill::SinkFlushReason)``, without a mutex. See :doc:`sinks` and :doc:`sink_types`.

Patterns
--------

spdlog sets one pattern string on its sinks. Quill sets a format pattern and a timestamp pattern on the logger,
``quill::PatternFormatterOptions{format_pattern, timestamp_pattern, timezone}``, and ``%(time)`` prints the
timestamp pattern.

.. list-table::
   :header-rows: 1
   :widths: 45 55

   * - spdlog
     - Quill
   * - ``%v``, ``%n``, ``%l``, ``%L``
     - ``%(message)``, ``%(logger)``, ``%(log_level)``, ``%(log_level_short_code)``
   * - ``%t``, ``%P``
     - ``%(thread_id)``, ``%(process_id)``
   * - ``%s``, ``%#``, ``%!``, ``%g``
     - ``%(file_name)``, ``%(line_number)``, ``%(caller_function)``, ``%(full_path)``
   * - ``%&``
     - ``%(mdc)``
   * - ``%Y %m %d %H %M %S``
     - the same letters, in the timestamp pattern
   * - ``%e``, ``%f``, ``%F``
     - ``%Qms``, ``%Qus``, ``%Qns``, in the timestamp pattern
   * - ``%-8l``, ``%8l``
     - ``%(log_level:<8)``, ``%(log_level:>8)``
   * - ``%^``, ``%$``
     - nothing: ``ConsoleSink`` colours the whole line, or only the log level
   * - ``%+``, spdlog's default pattern
     - the program in `Setup`_
   * - ``sink->set_pattern(pattern)``
     - ``set_override_pattern_formatter_options(options)`` on the config of the sink

See :doc:`formatters`.

Flushing and Shutdown
---------------------

.. list-table::
   :header-rows: 1
   :widths: 45 55

   * - spdlog
     - Quill
   * - ``logger->flush()``
     - ``logger->flush_log()``, which waits for the records the calling thread logged
   * - ``logger->flush_on(level)``
     - ``sink->set_flush_level(level)`` on each of its sinks: the backend flushes the sink right after such a record
   * - ``spdlog::flush_every(interval)``
     - ``BackendOptions::sink_min_flush_interval``: the backend flushes when it is idle, at most this often
   * - ``spdlog::shutdown()``
     - nothing: the backend stops at exit; ``quill::Backend::stop()`` stops it earlier
   * - ``spdlog::set_error_handler(fn)``
     - ``BackendOptions::error_notifier``
   * - ``spdlog::enable_backtrace(32)``, ``dump_backtrace()``
     - ``logger->init_backtrace(32)``, ``flush_backtrace()``, for ``LOG_BACKTRACE`` statements
   * - a synchronous logger
     - the asynchronous default is recommended; with ``BackendOptions::synchronous`` each call of every logger writes
       its message before it returns, see :ref:`overview:logging modes`

Asynchronous Settings
---------------------

.. list-table::
   :header-rows: 1
   :widths: 45 55

   * - spdlog
     - Quill
   * - ``spdlog::init_thread_pool(8192, 1)``: one queue for all threads
     - one queue per thread, sized in bytes by ``FrontendOptions``
   * - ``async_overflow_policy::block``
     - the default queue, which grows first and then blocks
   * - ``async_overflow_policy::discard_new``
     - ``QueueType::BoundedDropping``
   * - a thread pool with several threads
     - one backend thread, which orders the output by timestamp

See :doc:`frontend_options` and :doc:`backend_options`.

User Types
----------

A type you log needs a formatter and a ``quill::Codec``, which tells Quill how to pass it to the backend thread:

- A type with an ``operator<<``, which spdlog logs through ``spdlog/fmt/ostr.h``: add
  ``QUILL_LOGGABLE_DIRECT_FORMAT(Type)`` from ``quill/HelperMacros.h``.
- A type with an ``fmt::formatter`` or a ``std::formatter``: share its body with a ``fmtquill::formatter`` and add a
  codec, as :ref:`recipes:sharing formatting with external fmt` and :ref:`recipes:types with a std::formatter` show.
  With :ref:`your own fmt library <installing:using your own fmt library>` an ``fmt::formatter`` needs only the codec.
- Standard library types, which spdlog logs through ``spdlog/fmt/ranges.h`` and ``fmt/std.h``: include
  ``quill/std/Vector.h``, ``quill/std/Map.h`` and the other headers, one per type.

spdlog formats before the call returns, so a type that holds pointers, references or a ``std::string_view`` was safe
to log. Use ``QUILL_LOGGABLE_DIRECT_FORMAT`` or a ``DirectFormatCodec`` for it, which formats it on the calling
thread too.

Build
-----

.. list-table::
   :header-rows: 1
   :widths: 45 55

   * - spdlog
     - Quill
   * - ``find_package(spdlog REQUIRED)``, ``spdlog::spdlog``
     - ``find_package(quill REQUIRED)``, ``quill::quill``
   * - ``SPDLOG_HEADER_ONLY``, ``SPDLOG_COMPILED_LIB``
     - nothing: Quill is header-only, with {fmt} bundled as ``fmtquill``
   * - ``SPDLOG_FMT_EXTERNAL``, ``SPDLOG_FMT_EXTERNAL_HO``
     - ``QUILL_FMT_EXTERNAL``, ``QUILL_FMT_EXTERNAL_HO``, for :ref:`your own fmt 12 <installing:using your own fmt library>`
   * - ``SPDLOG_NO_EXCEPTIONS``
     - ``QUILL_NO_EXCEPTIONS``

Keep ``fmt`` as a dependency if your code calls ``fmt::format`` outside logging. See :doc:`installing`.
