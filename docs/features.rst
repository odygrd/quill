.. title:: All Features

.. meta::
   :description: Everything Quill can do and how to turn it on: C++ text, JSON, logfmt and compact binary logs, metrics, CSV and pcap files, synchronous logging, filters, rotation, crash handling and tuning.

All Features
============

Everything Quill can do, with the class, option or macro that turns it on. The defaults suit most applications: start
with the :doc:`quick start <quick_start>`, where ``simple_logger()`` sets up a logger in one call, then add what you
need. The outputs can be combined, and one backend thread writes them all.

A long list does not make a heavy library. Each output is a header of its own, and one that you do not include adds no
code to your program. The files that log include only ``Logger.h`` and ``LogMacros.h``, and the backend is compiled once, see
:ref:`faq:how can i reduce compile time?`.

Outputs
-------

.. list-table::
   :header-rows: 1
   :widths: 38 62

   * - Write
     - With
   * - :ref:`Text to the console <sink_types:consolesink>`, with colors
     - ``ConsoleSink``
   * - :ref:`Text files <sink_types:filesink>`
     - ``FileSink``
   * - :ref:`Files rotated by size or time <sink_types:rotatingfilesink>`
     - ``RotatingFileSink``, with ``RotatingFileSinkConfig`` for the limits, the backups and their names
   * - :doc:`JSON logs <json_logging>`, for a log pipeline
     - ``JsonFileSink``, ``RotatingJsonFileSink`` or ``JsonConsoleSink``. They work with
       :doc:`logging tools <logging_tools>` such as Grafana Loki, Elasticsearch and Vector
   * - :ref:`logfmt logs <sink_types:logfmtfilesink/logfmtconsolesink>`, as ``key=value``
     - ``LogfmtFileSink`` or ``LogfmtConsoleSink``
   * - :doc:`Compact binary logs <compact_logging>`, several times smaller than text
     - ``CompactFileSink`` or ``RotatingCompactFileSink``, e.g. for :ref:`devices that upload their logs
       <compact_logging:when to use it>`. ``quill-cat`` prints them as text or JSON, with the pattern and time zone that
       you choose when you read them
   * - :doc:`The log of the system <sink_types>`
     - ``SyslogSink``, ``SystemdSink``, ``WindowsEventLogSink``, ``WindowsDebuggerSink`` or ``AndroidSink``
   * - :ref:`A window of a Qt application <sink_types:qtsink>`
     - ``QtSink``
   * - :doc:`Metrics <metrics>`, such as counters and histograms
     - ``METRIC(logger, metric, value)``, with ``PrometheusSink`` or a sink of your own
   * - :doc:`CSV files <csv_writing>`
     - ``CsvWriter``
   * - :ref:`Raw binary data <binary_protocols:raw binary file writing>`
     - ``LOG_BINARY(logger, data, size)`` or ``BinaryWriter``
   * - :ref:`Packet captures <binary_protocols:writing pcap files>` for Wireshark and tcpdump
     - ``PcapWriter``
   * - :ref:`Any other destination <sinks:customizing the library with user-defined sinks>`
     - A class of your own that derives from ``Sink``
   * - :ref:`Several outputs at once <sinks:routing log messages to multiple sinks>`
     - Create the logger with a list of sinks. Each one can have its own level, filters and pattern

Log Statements
--------------

.. list-table::
   :header-rows: 1
   :widths: 38 62

   * - To log
     - Write
   * - :doc:`A message <logging_macros>`, with a {fmt} format string
     - ``LOG_INFO(logger, "Loaded {} files", count);``
   * - :ref:`Variables with their names <logging_macros:value-based macros (logv)>`
     - ``LOGV_INFO(logger, "Loaded", count, path);``
   * - :ref:`Named fields <logging_macros:named placeholders>` for JSON, logfmt and compact logs
     - ``LOG_INFO(logger, "Loaded {count} files", count);`` or ``LOGJ_INFO(logger, "Loaded", count);``
   * - :doc:`With functions <macro_free_mode>` in place of macros
     - ``quill::info(logger, "Loaded {} files", count);``
   * - :doc:`From C <c_api>`, :doc:`Python <python>` or another language
     - ``QUILL_LOG_INFO(logger, "Loaded {} files", count);`` from ``quill/c/c_api.h``
   * - :ref:`Standard library types <recipes:logging stl library types>`
     - Include the header of the type, e.g. ``quill/std/Vector.h``
   * - :ref:`Your own types <recipes:logging user defined types>`
     - ``QUILL_LOGGABLE_DIRECT_FORMAT(Type)`` for a type with an ``operator<<``, or a formatter and a ``Codec``
   * - :ref:`Binary protocols <binary_protocols:logging binary protocols with deferred formatting>` as readable text
     - ``BinaryDataDeferredFormatCodec``, which decodes on the backend thread, or
       ``quill::utility::to_hex()`` from ``quill/Utility.h``
   * - :ref:`A string that never changes <recipes:logging strings without additional copy>`, without a copy of it
     - ``quill::utility::StringRef{text}``
   * - At most once per interval, or every N times
     - ``LOG_INFO_LIMIT(std::chrono::seconds{1}, logger, "Queue is full");`` or ``LOG_INFO_LIMIT_EVERY_N``
   * - :ref:`At a level chosen at run time <logging_macros:dynamic logging macros>`
     - ``LOG_DYNAMIC(logger, level, "Loaded {} files", count);``
   * - :ref:`Messages of another library <logging_macros:runtime metadata logging macro>`, with their own file and line
     - ``QUILL_LOG_RUNTIME_METADATA_DEEP``
   * - :doc:`With tags <log_tagging>`
     - ``LOG_INFO_TAGS(logger, TAGS("network"), "Connected");``
   * - :doc:`With the context of the thread <mdc>`, e.g. a request ID
     - ``logger->set_mdc("request_id", id);`` or ``logger->scoped_mdc(...)``
   * - :doc:`Recent messages only when an error happens <backtrace_logging>`
     - ``logger->init_backtrace(32, quill::LogLevel::Error);`` and ``LOG_BACKTRACE``
   * - Elapsed time
     - ``quill::StopWatchTsc watch;`` from ``quill/StopWatch.h``, then ``LOG_INFO(logger, "Took {}s", watch);``
   * - :doc:`Wide strings <wide_strings>` on Windows
     - ``quill/std/WideString.h``

What Is Logged and How It Looks
-------------------------------

.. list-table::
   :header-rows: 1
   :widths: 38 62

   * - Set
     - With
   * - :doc:`The level of a logger <log_levels>`
     - ``logger->set_log_level()``, or ``QUILL_LOG_LEVEL=debug`` in the environment
   * - The level of one output
     - ``sink->set_log_level_filter()``
   * - :ref:`Levels to leave out of the program <log_levels:compile-time log level control>`
     - ``QUILL_COMPILE_ACTIVE_LOG_LEVEL``
   * - :doc:`Filters <filters>` of your own
     - ``sink->add_filter()``
   * - :doc:`The pattern, the time format and the time zone <formatters>`
     - ``PatternFormatterOptions``
   * - :ref:`The keys, level names and times of JSON <json_logging:keys, level names and timestamps>`
     - ``JsonSinkConfig``
   * - :doc:`Your own clock <timestamp_types>`, e.g. of a simulation
     - ``ClockSource::custom(clock)`` when you create the logger
   * - :ref:`What happens when a file is opened, written or closed <sink_types:file callbacks>`
     - ``FileEventNotifier``
   * - :ref:`Another output at run time <sinks:changing the output at run time>`
     - A sink that changes where it writes
   * - :ref:`How control characters are written <backend_options:character sanitization>`
     - ``BackendOptions::check_printable_char``

Logging Modes
-------------

.. list-table::
   :header-rows: 1
   :widths: 38 62

   * - Mode
     - With
   * - :ref:`Asynchronous <overview:logging modes>`, the default and the fastest for the thread that logs
     - ``Backend::start()``
   * - Asynchronous, but each call waits for its message, to debug
     - ``logger->set_immediate_flush()``
   * - :ref:`Synchronous <backend_options:synchronous logging>`, without a backend thread
     - ``BackendOptions::synchronous``
   * - :doc:`The backend on a thread of your own <manual_backend_worker>`
     - ``Backend::acquire_manual_backend_worker()``

Speed and Resources
-------------------

.. list-table::
   :header-rows: 1
   :widths: 38 62

   * - Set
     - With
   * - :doc:`What a full queue does <frontend_options>`: grow, wait or drop
     - ``FrontendOptions::queue_type``
   * - :ref:`The memory of the queues <frontend_options:queue memory management>`, and huge pages on Linux
     - ``initial_queue_capacity``, ``unbounded_queue_max_capacity`` and ``huge_pages_policy`` of ``FrontendOptions``
   * - :ref:`A faster first message <overview:latency of the first log message>` of a thread
     - ``Frontend::preallocate()``
   * - :ref:`Logging from a real-time thread <recipes:logging from a real-time thread>`, without allocating, locking or
       waiting
     - ``Frontend::preallocate()`` and a queue that is large enough
   * - :ref:`The CPUs of the backend <backend_options:cpu affinity>`
     - ``BackendOptions::cpu_affinity``
   * - :doc:`Faster log calls on AMD CPUs <benchmarks_backend_placement>` with the backend on another socket, CCX or die
     - ``BackendOptions::evict_queue_from_cpu_cache``
   * - :ref:`What an idle backend does <backend_options:idle waits>`: sleep, yield or spin
     - ``BackendOptions::sleep_duration`` and ``enable_yield_when_idle``
   * - :doc:`The clock <timestamp_types>` of a logger: the TSC of the CPU or the system clock
     - ``ClockSource::tsc()``, the default, or ``ClockSource::system()``
   * - :ref:`The order of messages across threads <overview:log messages timestamp order>`
     - ``BackendOptions::log_timestamp_ordering_grace_period``
   * - :ref:`Shorter compile times <faq:how can i reduce compile time?>`
     - Include only ``Logger.h`` and ``LogMacros.h`` where you log, or :ref:`import the C++20 module
       <installing:using the c++20 module>`

Reliability
-----------

.. list-table::
   :header-rows: 1
   :widths: 38 62

   * - To
     - Use
   * - :ref:`Wait until messages are written <overview:manual log flushing>`
     - ``logger->flush_log()``, or ``sink->set_flush_level()`` for errors only
   * - :ref:`Keep the last messages of a crash <overview:handling application crashes>`
     - ``SignalHandlerOptions``, off by default, or ``Backend::flush_from_signal_handler()`` in your own handler
   * - :doc:`Debug a program that logs <debugging>`, in GDB, LLDB or with sanitizers
     - ``BackendOptions::synchronous``, or a callback of the sanitizer
   * - Write files to the disk, not only to the system
     - ``FileSinkConfig::set_fsync_enabled()``
   * - Hear about dropped messages, full queues and failed writes
     - ``BackendOptions::error_notifier``
   * - :ref:`Log after fork() <faq:can i use quill with fork()?>`
     - Call ``Backend::start()`` in the child
   * - Build without exceptions
     - ``QUILL_NO_EXCEPTIONS``

Tools and Builds
----------------

- :ref:`quill-cat <compact_logging:printing a file with quill-cat>` prints compact log files, filters them by level and
  time, and follows them, also through a pipe.
- :doc:`Package managers <installing>`, CMake, Meson and Bazel. You can :ref:`use your own {fmt}
  <installing:using your own fmt library>` in place of the bundled one.
- :ref:`CUDA code <faq:can i use quill in cuda code compiled with nvcc?>` compiled with nvcc can log from the host.
- :doc:`Migrate from spdlog <migrating_from_spdlog>` with a table of its API and Quill's.
- :doc:`A skill for AI coding agents <ai_agents>`, so that they write current Quill code.
