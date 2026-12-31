.. title:: Frontend Options

.. meta::
   :description: Choose Quill's per-thread logging queue at compile time with FrontendOptions: unbounded or bounded, blocking or dropping, its capacity and huge pages.

.. _frontend_options:

Frontend Options
================

Derive from :cpp:struct:`FrontendOptions` to choose the queue type, capacity and memory policy at compile
time, including huge pages on Linux. Each logging thread has a queue.

- **UnboundedBlocking** (default) grows when full. At ``unbounded_queue_max_capacity`` or on allocation
  failure, the caller waits for space.
- **UnboundedDropping** grows the same way. When full and unable to grow, it drops new records.
- **BoundedBlocking** has fixed capacity and waits for space. A record larger than the queue throws
  ``QuillError`` immediately. A backend callback cannot wait for itself and drops a record if the queue fills.
- **BoundedDropping** has fixed capacity and drops records that do not fit, even an oversized record
  submitted to an empty queue.

``initial_queue_capacity`` defaults to 128 KiB. The unbounded maximum defaults to 2 GiB and must be at
least the initial capacity. Both round up to powers of two. A record larger than the configured unbounded
maximum throws ``QuillError``. The smaller queues that a queue grew from stay until the backend has read them, so
while a sink blocks the queued records of a thread can take about twice the maximum: set a lower one where memory is
limited.

If an unbounded queue cannot grow and an individual record exceeds its current capacity, both modes drop
the record. A dropped MDC update leaves the previous context active. The backend reports these drops separately.
``Logger::flush_log()`` and ``Frontend::remove_logger_blocking()`` throw ``QuillError`` if this prevents enqueueing
their requests. A removal request has a fixed size regardless of the logger name or writer filename.

Override only the values you need. Types without a ``FrontendOptions`` base fail to compile. Pass the derived
type to :cpp:class:`FrontendImpl`, :cpp:class:`LoggerImpl` and the writers: :cpp:class:`CsvWriter`,
:cpp:class:`BinaryWriter` and :cpp:class:`PcapWriter`.

Set ``check_runtime_log_level = false`` to remove the logger's log level check (``set_log_level()``) from
binary writes and from the text macros that ``QUILL_COMPILE_ACTIVE_LOG_LEVEL`` can compile out. Macro-free
functions always check it. See :doc:`log_levels`.

Set ``enable_immediate_flush = false`` to remove both ``Logger::set_immediate_flush()`` and
:ref:`synchronous logging <backend_options:synchronous logging>`, with the check that they need in each log call.
The records are then only queued. ``flush_log()`` still works.

Multiple ``FrontendOptions`` specializations can coexist within the same application, e.g. a bounded queue
on latency-critical threads and the default one elsewhere. Each thread must consistently use one specialization
throughout its lifetime, as all loggers used by that thread share the same queue. This restriction also applies
to queue operations such as ``preallocate()``, ``flush_log()`` and ``remove_logger_blocking()``: a call that uses
the thread's queue with other option values throws ``QuillError``. ``Frontend::remove_logger()`` and ``Backend::stop()`` do not
use the calling thread's queue, so they can remove or drain the loggers of any options from any thread, e.g. the
main thread at shutdown.

``FrontendImpl<T>::get_all_loggers()`` and ``get_valid_logger()`` return only the loggers of ``T``, and
``get_logger()`` and ``create_or_get_logger()`` throw ``QuillError`` for the name of a logger of other options.
Without RTTI Quill cannot check a logger's options: these functions then return the loggers of other options
too, cast to the wrong type. An application built without RTTI that uses several options types must look up
each logger by name, only through the ``FrontendImpl`` it was created with, and must not call
``get_all_loggers()`` or ``get_valid_logger()``.

Error Notifications
-------------------

The worker calls :cpp:member:`BackendOptions::error_notifier` when an unbounded queue grows. For all
queue types it reports how many events were dropped or how often a producer had to wait for space.
The worker reports these counts between polls, at most once per second, and the remaining ones when it
retires a thread's queue and at shutdown. A slow sink can delay the next poll and the notification.

Queue Memory Management
-----------------------

**Queue shrinking.** After a burst, call :cpp:func:`Frontend::shrink_thread_local_queue` on the thread whose
unbounded queue should release storage. This is useful between tasks in a thread pool. The old queue stays until the
backend has read it, so shrinking after every task while a sink blocks can keep more than twice the maximum.

.. code-block:: cpp

    // After a logging-intensive task completes, shrink the queue
    quill::Frontend::shrink_thread_local_queue(512 * 1024);  // Shrink to 512KB

**Allocation notices.** By default the notifier writes informational queue growth messages to stderr.

.. code-block:: shell

    20:07:26 Quill INFO: Allocated a new SPSC queue with a capacity of 256 KiB (previously 128 KiB) from thread 3764

Install a custom notifier to handle these messages differently.

.. code-block:: cpp

    quill::BackendOptions backend_options;
    backend_options.error_notifier = [](const std::string& error_message) {
        // Custom handling - log to your preferred destination
        my_logger.info("Quill: {}", error_message);
    };

An empty function disables callback notifications.

.. code-block:: cpp

    quill::BackendOptions backend_options;
    backend_options.error_notifier = {};  // Disable notifications

With exceptions enabled, a malformed format string still writes ``[Could not format log statement ...]`` to
the sink. Exception-free builds abort. See :ref:`faq:what happens if my format string is invalid?`.

**Hot and cold threads.** Choose a large initial capacity for latency-critical threads and keep the default
on threads that log less often: give each group its own logger, with the same sinks.

.. literalinclude:: snippets/quill_docs_hot_cold_threads.cpp
   :language: cpp
   :linenos:

This reserves space for expected bursts while limiting memory use on quieter threads.

Example Usage
-------------

This example selects ``BoundedDropping`` and inherits the remaining defaults.

.. literalinclude:: ../examples/custom_frontend_options.cpp
   :language: cpp
   :linenos:
