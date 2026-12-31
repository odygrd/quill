.. title:: Backend Options

.. meta::
   :description: Configure Quill's C++ logging backend thread with BackendOptions: CPU affinity, idle sleep, sink flush interval, shutdown and character escaping.

Backend Options
===============

Pass :cpp:struct:`BackendOptions` to ``Backend::start()`` to tune the worker at runtime. The defaults suit
general use; the linked reference describes each option. Adjust affinity, idle waits, shutdown or character
handling for your workload.

Example Usage
-------------

Pin the worker with ``cpu_affinity``.

.. literalinclude:: snippets/quill_docs_example_backend_options.cpp
   :language: cpp
   :linenos:

CPU Affinity
------------

- Log calls are fastest when the backend shares an L3 cache with the threads that log. On AMD CPUs, set
  :cpp:member:`BackendOptions::evict_queue_from_cpu_cache` if it has to run on another socket, CCX or die:
  :doc:`Backend Placement and NUMA <benchmarks_backend_placement>` shows the difference, also on Intel CPUs.
- Intel macOS uses only the first entry because it lacks per-core affinity masks. Leave ``cpu_affinity``
  empty on Apple Silicon, which lacks this affinity policy.
- Windows CPU IDs are relative to the current processor group. For group-aware placement on machines with
  more than 64 logical processors, leave ``cpu_affinity`` empty and set affinity from a backend-thread hook.
- Affinity failures go to ``error_notifier``. In ``QUILL_NO_EXCEPTIONS`` builds they invoke the fatal error path.

Idle Waits
----------

An idle worker sleeps for :cpp:member:`BackendOptions::sleep_duration` before polling (10 ms on Android,
500 µs elsewhere). The shortest sleep depends on the OS timer: on Windows a sleep shorter than the timer
tick, about 15.6 ms by default, lasts until the next tick, unless the process raises the timer resolution
with ``timeBeginPeriod``, which with MinGW still leaves about 11 ms.
A ``sleep_duration`` of 0 avoids the sleep. Logging leaves the worker asleep. Any thread may call ``quill::Backend::notify()`` after logging,
even after every statement, at the cost of a condition-variable notification. Pair explicit notifications
with a long sleep for infrequent logs.

With zero sleep the default idle policy busy-waits on a core, using the CPU pause instruction between
empty polls for :cpp:member:`BackendOptions::spin_wait_duration` (default 10 µs). This reduces contention
for producers' queue cache lines. ``enable_yield_when_idle`` can yield instead.

Shutdown
--------

Stop producers before calling ``Backend::stop()`` with ``wait_for_queues_to_empty_before_exit`` enabled (the default).
A few trailing records can drain, but continuous logging can keep shutdown waiting indefinitely. Disabling
the option leaves queued and cached records for a later ``Backend::start()``. Process exit discards them.

With draining enabled, shutdown also drains diagnostics from final-flush and logger-removal close callbacks,
then flushes the sinks again. Failures on this extra pass go directly to stderr to prevent a callback loop.

Backend Callbacks
-----------------

``error_notifier``, poll hooks, sink periodic tasks and ``write_log()`` run on the worker. Keep them short.
If a sink throws, the worker reports it to ``error_notifier`` and delivers the event to later sinks.

Calling ``logger->flush_log()``, ``Backend::stop()`` or ``Frontend::remove_logger_blocking()`` from the
worker throws ``QuillError`` because it would wait for itself. Logging is allowed. A logger with immediate
flush still enqueues the record and skips the implicit wait.

Synchronous Logging
-------------------

With :cpp:member:`BackendOptions::synchronous` there is no backend thread: each log call formats its record, writes
it to the sinks and flushes them before it returns. Use it in small tools, in tests, to debug, or where a second
thread is not wanted. Elsewhere the asynchronous default is recommended, see :ref:`overview:logging modes`. The rest of
the code stays the same:

.. literalinclude:: snippets/quill_docs_synchronous_logging.cpp
   :language: cpp
   :linenos:

A small tool can start the backend and create the logger in one call:

.. literalinclude:: snippets/quill_docs_synchronous_simple_logger.cpp
   :language: cpp
   :linenos:

- A log call takes microseconds instead of nanoseconds, more in a program with many threads, and threads that log at
  the same time wait for each other. The :doc:`benchmarks <benchmarks_synchronous>` compare it with other libraries.
- Loggers with the default clock get the time of the system clock, so the first log call does not wait 10 ms for the
  :ref:`TSC calibration <timestamp_types:timestamp methods>`.
- Sinks, filters, formatters and ``error_notifier`` run on the threads that log, flush or remove a logger, one at a
  time and not always on the thread that logged the record. They can log with the
  :doc:`FrontendOptions <frontend_options>` of these threads, but must not lock a mutex that the program holds while
  it logs or forks, nor wait for another thread that logs. A ``Backend::stop()`` that they call does nothing.
- Nothing runs between these calls: the periodic tasks of a sink and an ``fsync`` that ``minimum_fsync_interval``
  delays wait for the next one.
- Records that threads log at the same moment can be written slightly out of timestamp order.
- The options of the backend thread and of its idle waits, the poll hooks, ``evict_queue_from_cpu_cache``,
  ``rdtsc_resync_interval``, ``sink_min_flush_interval`` and ``Logger::set_immediate_flush()`` have no effect.
- ``FrontendOptions`` with ``enable_immediate_flush = false`` remove this mode: their loggers write their records only
  when another call needs the backend, such as ``flush_log()``.

To change the mode while the program runs, call ``Backend::stop()``, then ``Backend::start()`` with the other value.
The records that other threads log meanwhile are kept.

Character Sanitization
-----------------------

By default, sinks receive printable ASCII (space through ``~``), newline (``\n``), tab (``\t``), carriage
return (``\r``) and the bytes from 0x80, so UTF-8 text is written as it is. The other ASCII control
characters, DEL and the control characters U+0080 to U+009F of UTF-8 are hex-escaped, e.g. the ESC of a
terminal escape sequence becomes ``\x1B``.
The check runs when the statement has a string, character or custom-formatted argument. A statement with
only integer arguments skips the check. The values of the :doc:`MDC <mdc>` are checked when they are set. To
write every byte as it is, disable the check as follows.

.. code-block:: cpp

   quill::BackendOptions backend_options;
   backend_options.check_printable_char = {};  // Disable sanitization
   quill::Backend::start(backend_options);

**Custom character filtering.** The backend calls ``check_printable_char`` once for each of the 256 byte
values at startup and caches the answers. The predicate must depend only on its input byte. With exceptions
enabled, a thrown exception marks that byte non-printable. A predicate that accepts 0xC2 but rejects ESC also
has U+0080 to U+009F escaped, because terminals can take them for escape sequences too.

.. code-block:: cpp

   quill::BackendOptions backend_options;
   backend_options.check_printable_char = [](char c) {
       // Printable ASCII, newline, tab and carriage return only: UTF-8 is escaped too, as before v15
       return (c >= ' ' && c <= '~') || (c == '\n') || (c == '\t') || (c == '\r');
   };
   quill::Backend::start(backend_options);
