.. title:: Overview of Quill: Design and Logging Modes

.. meta::
   :description: How Quill logs: the calling thread copies the arguments into a lock-free queue, and one C++ backend thread formats, orders and writes them. Synchronous modes exist for debugging and small tools.

.. _overview:

Overview
========

Quill is a C++17 asynchronous logging and metrics library for any application. Its low call-site latency suits
latency-sensitive code such as real-time engines, game servers and network stacks.

- **Frontend:** the calling thread writes log arguments and metadata or a compact metric sample to its own
  lock-free queue.
- **Backend:** one worker thread formats logs, forwards metric samples and does the I/O.
- **Ordering:** the worker merges the events of all queues by timestamp, with a configurable grace period
  instead of per-call locking.
- **Sinks** handle logs, metrics or both. Files, consoles, rotation, JSON, syslog, systemd, Android, Qt, the Windows
  debugger and Event Log, and Prometheus are built in, and custom sinks implement a narrow virtual interface.

The diagram shows how a record travels from an application thread to its output.

.. image:: design.drawio.svg
   :alt: Quill design overview
   :width: 95%

Logging Modes
-------------

Quill is made for asynchronous logging, the default and the recommended mode. To debug a program, or in a small tool,
the same log statements can also write their message before they return:

.. list-table::
   :header-rows: 1
   :widths: 24 28 48

   * - Mode
     - Turn it on with
     - Use it
   * - **Asynchronous**
     - nothing, it is the default
     - In applications. A log call only queues its arguments, in nanoseconds, and the backend thread formats and
       writes them.
   * - **Asynchronous with immediate flush**
     - ``logger->set_immediate_flush()``
     - To debug. It simulates synchronous logging: the calls of this logger wait until the backend thread has written
       their message.
   * - **Synchronous**
     - :cpp:member:`BackendOptions::synchronous`
     - In small tools, in tests, or where a second thread is not wanted. There is no backend thread: each call of
       every logger writes its message before it returns, in microseconds.

``set_immediate_flush()`` works at any time while the program runs. ``set_immediate_flush(N)`` waits only after every N
messages, and ``set_immediate_flush(0)`` turns it off again. Each wait can last until an idle backend wakes up, after
``BackendOptions::sleep_duration``. In synchronous mode, described in :ref:`backend_options:synchronous logging`, N has
no effect: every message is written at once.

A program that needs neither can set ``FrontendOptions::enable_immediate_flush`` to ``false``, which removes both with
their check in each log call. ``flush_log()`` still works. See :doc:`recipes` for an example.

Thread Safety
-------------

Threads can log through the same :cpp:type:`Logger` and change its active log level concurrently.

Logging types
-------------

Quill copies primitives and strings, also a ``char const*``, for backend formatting. Include the matching
``quill/std`` header for a standard library type. For a user type, specialize ``Codec`` or, on a less
latency-sensitive path, convert it to a string before logging. See :doc:`recipes` for both examples.

Metrics
-------

Quill transports :doc:`metrics` to a collector through :cpp:func:`Sink::write_metric`. The bundled
``PrometheusSink`` handles Prometheus. Custom sinks can send to StatsD, OpenTelemetry or an in-process
collector. Collection and exposition belong to the chosen metrics backend.

Reliable Logging Mechanism
--------------------------

Each producer owns a lock-free single-producer, single-consumer (SPSC) queue. Producers do not contend for
the same queue. The default starts small and grows on the calling thread, which can add latency during a
burst. At ``FrontendOptions::unbounded_queue_max_capacity`` it blocks for space.
See :doc:`frontend_options` for queue modes, allocation limits and oversized records.

Manual Log Flushing
-------------------

:cpp:func:`LoggerImpl::flush_log` blocks the caller until the backend has written and flushed the records
that the calling thread logged before it. Without a running backend it returns at once, and the records
stay queued until a backend runs.

The backend also flushes the sinks itself when it is idle, at most every ``BackendOptions::sink_min_flush_interval``,
200 ms by default. With a flush level, it also flushes a sink right after each record at or above that level. The log
call does not wait for it, and an idle backend :ref:`wakes up <backend_options:idle waits>` first, on Windows after up
to 16 ms:

.. code-block:: cpp

   file_sink->set_flush_level(quill::LogLevel::Error);

Handling Application Crashes
----------------------------

On a normal exit, the backend writes the pending messages. A crash can lose queued records.
For best-effort crash reporting, pass :cpp:struct:`SignalHandlerOptions` to :cpp:func:`Backend::start`.

.. code-block:: cpp

   quill::Backend::start(quill::BackendOptions{}, quill::SignalHandlerOptions{});

The built-in handler waits for the backend thread to write the queued records, then the crash message,
and flush the sinks. In synchronous mode it does this itself. The receiving thread needs no preparation, except for a
stack overflow, which needs an alternate stack set with ``sigaltstack()`` on that thread. The
message carries its thread name and MDC fields only if it still has a live logging context.

The backend timestamps the message when it sees the request, using system time even for a logger with a
custom clock. If the latest tracked wall-clock timestamp is later, the backend uses that timestamp.
It tracks wall-clock timestamps when ``log_timestamp_ordering_grace_period`` is nonzero or
``ensure_monotonic_output_timestamps`` is enabled.

In your own signal handler, call :cpp:func:`Backend::flush_from_signal_handler` to request the same flush,
with or without ``SignalHandlerOptions``. Pass it the signal number to also write the crash message of the
built-in handler. On Windows, your own unhandled exception filter can call
``Backend::flush_from_exception_filter()`` with the exception code, and your own console control handler
``Backend::flush_from_console_handler()``, for the messages of Quill's handlers. They return ``false`` without a
running backend, on the backend thread, in synchronous mode on a thread that was writing a record, or if the backend
stops before it serves the call. A manual worker must poll on another thread with migration disabled. A sleeping
backend serves the call when its ``sleep_duration`` ends. The call has **no timeout**, except on Windows with
``SignalHandlerOptions``, where it returns ``false`` after ``timeout_seconds``. It can wait indefinitely if the
interrupted thread holds a lock the backend needs, such as the lock of ``stdout``. Avoid general logging and
``flush_log()`` in signal handlers. The kernel ignores the signal that the Linux example raises again in the first
process of a container: start the container with an init process, e.g. ``docker run --init``.

.. md-tab-set::
   :class: quill-tabs

   .. md-tab-item:: Linux

      .. literalinclude:: snippets/quill_docs_custom_signal_handler_linux.cpp
         :language: cpp
         :linenos:

   .. md-tab-item:: Windows

      .. literalinclude:: snippets/quill_docs_custom_signal_handler_windows.cpp
         :language: cpp
         :linenos:

``BackendOptions::signal_handler_logger_name`` selects the logger of these messages, for the built-in handler
and for your own. An empty name selects the first valid logger by name, never the logger of a CSV, binary or
pcap writer, and skips names that contain any of ``signal_handler_excluded_logger_substrings``. A named logger
that does not exist is reported through ``error_notifier``, and the first valid logger is used instead. If no
logger qualifies, the handler still flushes the sinks without writing a message.

On POSIX the backend thread blocks the signals of ``BackendOptions::blocked_signals``. The default is every signal
except ``SIGSEGV``, ``SIGBUS``, ``SIGFPE``, ``SIGILL``, ``SIGTRAP`` and ``SIGSYS``, whose handlers run on the thread
that causes them, ``SIGPIPE`` and ``SIGXFSZ``, which a sink writing to a closed pipe or past the file size limit
raises, and ``SIGPROF``, with which profilers sample it. A signal sent to the process, such as ``SIGTERM``, then runs
its handler on another thread, which can wait for the backend. A fault on the backend thread, such as a crash in a
custom sink, runs its handler there, where nothing more can be written: the built-in handler only runs the handler
that was installed before it and takes the default action of the signal. Processes started from the backend thread,
such as by a ``FileEventNotifier`` callback, inherit the blocked signals. An empty list leaves the backend thread
with the signals blocked on the thread that starts it.

Configure the handler with these :cpp:struct:`SignalHandlerOptions` fields.

- On POSIX, ``catchable_signals`` defaults to ``SIGTERM``, ``SIGINT``, ``SIGABRT``, ``SIGFPE``, ``SIGILL``,
  ``SIGSEGV`` and, where available, ``SIGBUS``. After flushing, the handler re-raises the signal with its
  default disposition.
  ``Backend::stop()`` restores the previous signal handlers.
- After a crash, such as ``SIGSEGV`` or ``SIGABRT``, the handler that was installed before ``Backend::start()`` runs
  too, once the records are written, so AddressSanitizer and crash reporters still write their report. Install them
  before ``Backend::start()``.
- ``timeout_seconds`` limits the time in the handler, on POSIX including the one it runs. The default is 20 seconds.
  Zero disables the limit. After it, the process ends without the records that the backend could not write.

**Windows.** With ``SignalHandlerOptions``, ``Backend::start()`` installs structured exception handling, a
process-wide console control handler and, unless ``catchable_signals`` lacks it, a handler for ``SIGABRT``, which
``abort()`` raises, e.g. when an exception leaves a thread. It ignores the other signals of the list. After the
flush the program ends as it does without Quill: the exception filter or ``SIGABRT`` handler that the application
installed before ``Backend::start()`` runs, and Windows reports the crash.

While the backend is running, Ctrl+C and Ctrl+Break flush and exit with status 0 when the backend has a logger for
the messages, as selected above. Otherwise Quill passes the event to the next console handler once the backend has
flushed, as it does when the console window is closed. A console handler that the application installs after
``Backend::start()`` runs first. A program without a console gets no such event: call ``flush_log()`` when its window
procedure receives ``WM_ENDSESSION``.

During ``Backend::stop()``, new console events can pass straight to the next handler. If it terminates the
process before the final flush finishes, buffered records can be lost.

For other CRT signals, and without ``SignalHandlerOptions`` also for ``SIGABRT``, call
``quill::init_signal_handler()``. In the MSVC CRT, ``SIGABRT``, ``SIGINT`` and ``SIGTERM`` are process-wide.
Register ``SIGSEGV``, ``SIGFPE`` and ``SIGILL`` on each application thread that needs them. Keep the backend
worker free of CRT handlers. Quill exits with status 0 on ``SIGINT`` and ``SIGTERM``. A CRT ``SIGINT`` handler
can run before Quill's console handler, and exits even without a logger for the messages: leave ``SIGINT`` out
of ``init_signal_handler()`` to let the console handler decide. For thread-specific signals, ``Backend::stop()``
restores the first saved handlers on the thread calling it only.

Serialize application exception-filter installation with ``Backend::start()`` and ``Backend::stop()``. If the
application replaces Quill's filter while the backend runs, stopping and restarting preserves the replacement.
Quill's filter runs if the replacement forwards to it, then forwards to the filter that preceded Quill's.

Log Messages Timestamp Order
----------------------------

The worker compares available queue heads by timestamp. A configurable grace period lets delayed producers
publish earlier events. See :ref:`timestamp_types:timestamp recording` for ordering limits and corrections.

Number of Backend Threads
-------------------------

One worker handles all loggers in the process: Quill puts low caller latency before throughput, and multiple
backend threads are not supported. The worker's formatting and I/O rate bounds throughput. Coordinate
``Backend::start()`` and ``Backend::stop()`` across threads. Concurrent start and stop are unsupported.

Latency of the First Log Message
--------------------------------

The first log on each thread allocates its queue. Call :cpp:func:`FrontendImpl::preallocate` beforehand to move
this cost out of the first call. The worker polls every thread's queue. If an application starts thousands of
short-lived logging threads per second (one per request, for example), a thread pool avoids exceeding the
host's queue-processing rate.

Configuration
-------------

Select queue and memory policies at compile time with :cpp:class:`FrontendOptions`. Pass
:cpp:class:`BackendOptions` at startup for runtime worker settings.

Frontend (caller-thread)
------------------------

A :doc:`logger <loggers>` specifies a pattern and one or more :doc:`sinks`. A ``LOG_*`` macro takes the
logger, format string and arguments. Its static ``constexpr`` metadata holds the format string and source
location. Each call writes three kinds of data to the producer's queue.

- Timestamp, metadata pointer and logger pointer.
- ``DecodeFunc``, a pointer to the decoder for this pack of argument types.
- ``Args...``, a binary copy of the arguments.

``METRIC(...)`` and :cpp:func:`LoggerImpl::publish_metric` write a fixed-size record to the same queue.
It contains a timestamp, registered ``MetricMetadata*``, ``Logger*`` and a ``double`` value. Metric names and labels are
registered once.

Backend
-------

The worker decodes log arguments, formats the message with {fmt}, applies the logger's pattern and sends
it to each attached sink. It forwards metric samples to ``Sink::write_metric``.

See Also
--------

.. rst-class:: quill-link-list

- :doc:`Quick Start <quick_start>` for the shortest path to working logs.
- :doc:`Guides <guides>` for sinks, metrics, formatters, JSON, filters, and more.
- :doc:`Recipes <recipes>` for common tasks and code examples.
