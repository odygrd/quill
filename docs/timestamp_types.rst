.. title:: Timestamp Types

.. meta::
   :description: Choose the clock of a Quill logger: the TSC for the cheapest C++ log call, the system clock for wall time, or a custom clock for simulation and replay.

Timestamp Types
===============

Choose a clock when creating a logger. TSC minimizes caller overhead, the system clock records wall time
directly, and a custom clock can supply hardware, simulation or replay time.

Timestamp Recording
-------------------

The caller timestamps each record just before publishing, after waiting for space, frontend formatting and
copying the payload. Preemption between reading the clock and publishing can still delay a record.

- :cpp:member:`BackendOptions::log_timestamp_ordering_grace_period` (default 5 µs) lets earlier timestamps
  arrive from other threads. If a queue head stays ahead of the wall-clock cutoff, one grace period of
  steady time from its first observation makes it eligible even after a backward clock adjustment.
  In a single-event poll, it still waits if the earliest deferred queue head precedes it by at most
  one grace period. A larger backward clock step can reorder closely timed records.
- The backend writes older eligible records from other queues while waiting. When the grace period stops a batch,
  it first tries a single event. If none are eligible and no MDC read needs to continue, it waits the shorter
  of the grace period and :cpp:member:`BackendOptions::sleep_duration`. A zero sleep polls immediately.
- Shutdown and signal-handler flushes drain without the grace period. User clocks returning
  ``TimestampType::EpochNanoseconds`` also bypass it.

Timestamps in one queue should normally be non-decreasing. :cpp:member:`BackendOptions::ensure_monotonic_output_timestamps`
corrects sink-visible times for regular log, metric and binary records if a clock moves backward.
Flushed backtraces keep their original capture times. A thread that logs through both a TSC and a system
clock logger reads two clocks, so its records can step back by tens to a few hundred nanoseconds; the same
option corrects those steps.

If a regular log, metric or binary timestamp predates one already selected for output, the backend can
suggest a larger grace period through :cpp:member:`BackendOptions::error_notifier`.

.. code-block:: text

   20:07:26 Quill WARNING: A record is 571 us out of timestamp order. For delayed publishers, consider increasing BackendOptions::log_timestamp_ordering_grace_period to at least 600 us.

The suggested period adds the observed difference in whole microseconds to the current period, rounded up
to one significant digit. The worker reports only increases over its last suggestion. More time helps a
delayed producer, but cannot repair a clock that was set back, so differences of a second or more are not reported.

Zero grace or enabled monotonic correction disables the notification. The comparison excludes custom
``EpochNanoseconds`` timelines. Monotonic correction orders those records among themselves, separately
from real-time loggers.

Timestamp Methods
-----------------

The default frontend uses the same ``Logger*`` type for all three choices. One binary can select live or
simulation time at runtime.

- **TSC** (``ClockSource::tsc()``, the default). The caller reads raw ``__rdtsc`` ticks. The backend's
  ``RdtscClock`` takes about 10 ms to calibrate on first use on x86 (AArch64 reads the counter frequency),
  then converts ticks to wall time with a lock-free algorithm. It resynchronizes every 500 ms by default.
  Use an invariant TSC synchronized across cores. Drift is usually small, but captures from different cores
  can use different calibration points across a resync. Timestamps may then appear a few microseconds out
  of order. With :ref:`synchronous logging <backend_options:synchronous logging>` the backend reads the system
  clock instead, without the calibration.
- **System** (``ClockSource::system()``). ``std::chrono::system_clock::now()`` costs more on the caller but
  gives wall time immediately, without TSC calibration or resync drift. Use it when wall-time accuracy or strict
  chronological order matters.
- **User** (``ClockSource::custom(clock)``). The caller reads ``UserClockSource::now()`` virtually by default.
  The backend interprets the result using the optional virtual ``timestamp_type() const noexcept``.

Providing a Custom Timestamp
----------------------------

.. literalinclude:: ../examples/user_clock_source.cpp
   :language: cpp
   :linenos:

Frontend Clock Selection
------------------------

``FrontendOptions::clock_type`` defaults to ``quill::ClockSource``, which holds any of the three runtime choices.
Options without ``clock_type`` also use runtime selection.

To make the read eligible for inlining, set ``clock_type`` to the ``UserClockSource`` subclass that implements
``now() const noexcept``. Pass ``ClockSource::custom(clock)`` directly to the factory so it can check the type.
The option selects dispatch, and the argument supplies the instance and state.

- The selected class may be abstract if it implements ``now()`` and the instance is derived. Virtual inheritance
  from ``UserClockSource`` prevents the frontend's ``static_cast`` and the first log call fails to compile.
- Direct dispatch bypasses further overrides of ``now()``, but not of ``timestamp_type()``. Return a
  ``TimestampType`` matching the selected implementation.

**Custom timestamp representations**

- ``TimestampType::TscTicks`` returns the raw counter ticks of ``quill::rdtsc()``, from ``quill/core/Rdtsc.h``. The
  backend converts them to epoch nanoseconds and applies the grace period as for the built-in TSC.
- ``TimestampType::WallClockNanoseconds`` returns real Unix-epoch nanoseconds, for example from PTP, a NIC,
  ``CLOCK_REALTIME`` or a custom TSC conversion. Ordering and grace match the system clock.
  Keep the clock aligned with system time. With a nonzero grace period, a clock that runs ahead can
  make each new queue head wait a full grace period from its first observation, allowing a backlog to
  build. A PTP hardware clock on TAI is 37 s ahead of UTC. Subtract the offset in ``now()`` or return
  ``TimestampType::EpochNanoseconds``.
- ``TimestampType::EpochNanoseconds`` is the default for compatibility with existing clocks. Use it for
  :ref:`simulations <recipes:logging with simulation time>` or a replay of recorded data. Marking replay
  data as wall time can trigger reordering diagnostics or advance its timestamps to other loggers' wall times
  under monotonic correction. To keep records from two passes through a replay separate, pause the producers
  and let the backend drain their queues before seeking backwards.

.. literalinclude:: snippets/quill_docs_custom_wall_clock.cpp
   :language: cpp
   :start-at: // A clock that follows real time

``ClockSource::custom(clock)`` borrows the clock by reference. Keep it alive until the last use of the logger,
``flush_log()`` and ``Frontend::remove_logger_blocking()`` included. ``now()`` must be thread-safe. Quill calls
``timestamp_type()`` once, when it creates the logger, so it must not use Quill itself. Loggers may use different
instances. Quill reads the clock once per enqueued record and skips it for dropped records. Zero is a valid nanosecond
timestamp.

Declare ``uint64_t now() const noexcept override``. It must return normally and must never log through Quill,
even via another logger. Nested logging can overwrite the caller's encoded but uncommitted record.
An exception can strand a deferred argument in it.

With a concrete clock type, the instance must have that type or derive from it. A different type, a built-in
source or a missing clock argument fails at compile time. Create, look up and use each logger with the same
:doc:`frontend_options` type, also across shared libraries.

The same factory expression works with virtual or direct dispatch.

.. literalinclude:: snippets/quill_docs_custom_clock.cpp
   :language: cpp
   :linenos:

TSC for latency-sensitive logging
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

When every logger uses TSC and minimizing log-call latency takes priority over delivering every
message, use these three frontend options together.

- Set ``clock_type`` to the concrete ``TscClock`` below to remove the runtime clock-selection branch.
  Its ``now()`` reads the same counter as ``ClockSource::tsc()``. Returning ``TimestampType::TscTicks``
  preserves the default backend conversion and timestamp ordering.
- Set ``enable_immediate_flush`` to ``false`` to compile out ``set_immediate_flush()`` and synchronous
  logging, with their check in each log call. Explicit ``flush_log()`` calls still work.
- Set ``queue_type`` to ``QueueType::BoundedDropping``. Each producer thread uses a fixed-capacity
  queue. If a log record cannot fit, the caller drops it immediately without waiting for the backend
  or growing the queue.

If the build decides which named severity macros run, also set ``check_runtime_log_level = false``
to remove the logger's log level check from those calls. See :doc:`log_levels`.

.. literalinclude:: snippets/quill_docs_custom_tsc_clock.cpp
   :language: cpp
   :start-at: struct TscClock

Updating Existing Logger Creation Calls
---------------------------------------

Replace the old enum/pointer pair with one clock selection. Omitting the argument still selects TSC.

.. code-block:: cpp

   // Previous: ..., pattern_options, ClockSourceType::User, &clock
   // Current:
   Frontend::create_or_get_logger("app", sink, pattern_options, ClockSource::custom(clock));

For an explicit built-in selection use ``ClockSource::tsc()`` or ``ClockSource::system()``.

Getting a Synchronized Timestamp with the Backend Thread TSC Clock
------------------------------------------------------------------

Use :cpp:class:`BackendTscClock` to obtain a timestamp synchronized with the backend's TSC log timestamps.

.. literalinclude:: snippets/quill_docs_timestamp_types.cpp
   :language: cpp
   :linenos:
