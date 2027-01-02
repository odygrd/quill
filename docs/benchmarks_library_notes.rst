.. title:: C++ Logging Libraries Compared: Notes and Verdict

.. meta::
   :description: How Quill, spdlog, fmtlog, BqLog, XTR, g3log, Boost.Log, CppLogging, haclog, lwlog, PlatformLab NanoLog, Iyengar NanoLog, MS BinLog and Reckless work, their strengths and drawbacks, and how each was set up for the benchmarks.

.. _benchmarks_library_notes:

Library Notes and Verdict
=========================

These notes describe how each library works and how it was set up here, so a result can be read in the context
of the work your application does, such as copying STL containers, waking a worker or waiting for a file write. They
are checked against the library versions in `logger_benchmarks <https://github.com/odygrd/logger_benchmarks>`__
whenever the benchmarks are updated.

At a Glance
-----------

The state of each library in January 2027.

- **Status:** *active* means a real code change in the last 12 months, *low activity* in the last three years,
  and *unmaintained* none for three years or more, or an archived repository.
- **Platforms:** Reckless no longer builds with the current Windows SDK and Iyengar NanoLog does not compile with
  MSVC. XTR, PlatformLab NanoLog and Reckless contain x86 assembly and do not build on ARM64; every other library
  here does, but :ref:`fmtlog <benchmarks_library_notes:fmtlog>` can write wrong messages there.
- **Mode:** *sync* writes on the calling thread, *async* hands the message to another thread. Every benchmark uses
  the async mode, except those of :doc:`synchronous logging <benchmarks_synchronous>`, and the other columns
  describe it.
- **Output:** compact binary logs take less space than text, but need the library's own decoder to read.
- **STL containers:** whether an STL container such as ``std::vector`` can be logged as one argument; *per element*
  means writing its elements one by one.
- **Full queue** and **Idle backend** show each library's default; the benchmarks change some of them, as each
  library's notes list.

.. list-table::
   :header-rows: 1
   :class: bench-glance

   * - Library
     - Status
     - Platforms
     - Mode
     - Output
     - Formats on
     - STL containers
     - Full queue
     - Idle backend
     - Waiting flush
   * - `Quill <https://github.com/odygrd/quill>`__
     - Active
     - Linux · Windows · macOS · Android · iOS · BSD · WebAssembly
     - Sync or async
     - Text, JSON, logfmt, compact binary
     - Backend
     - Yes
     - Grows, then blocks; bounded or dropping options
     - Sleeps 500 µs
     - Yes
   * - `spdlog <https://github.com/gabime/spdlog>`__
     - Active
     - Linux · Windows · macOS · Android · BSD
     - Sync or async
     - Text
     - Calling thread
     - Yes
     - Block, overwrite or drop
     - Waits for work
     - No
   * - `fmtlog <https://github.com/MengRao/fmtlog>`__
     - Low activity
     - Linux · Windows
     - Async, polled by you
     - Text
     - Your poll thread
     - Yes
     - Drops; blocks if built with ``FMTLOG_BLOCK=1``
     - Yours; built-in poller sleeps 1 s
     - Yes
   * - `BqLog <https://github.com/Tencent/BqLog>`__
     - Active
     - Linux · Windows · macOS · Android · iOS · BSD
     - Sync or async
     - Text, compact binary
     - Backend
     - No
     - Block, drop or expand
     - Sleeps up to 66 ms
     - Yes
   * - `XTR <https://github.com/choll/xtr>`__
     - Active
     - Linux · FreeBSD
     - Async
     - Text
     - Backend
     - Yes
     - Blocks, or drops
     - Spins
     - Yes, with ``fsync``
   * - `g3log <https://github.com/KjellKod/g3log>`__
     - Active
     - Linux · Windows · macOS
     - Async
     - Text
     - Calling thread
     - No
     - Grows
     - Waits for work
     - No
   * - `Boost.Log <https://www.boost.org/doc/libs/release/libs/log/>`__
     - Active
     - Linux · Windows · macOS
     - Sync or async
     - Text
     - Calling thread
     - Per element
     - Grows; bounded options
     - Waits for work
     - Yes
   * - `CppLogging <https://github.com/chronoxor/CppLogging>`__
     - Active
     - Linux · Windows · macOS
     - Sync or async
     - Text, binary, hashed binary
     - Backend
     - No
     - Blocks, or drops
     - Sleeps 100 ns
     - No
   * - `haclog <https://github.com/MuggleWei/haclog>`__
     - Active
     - Linux · Windows · macOS · Android
     - Async
     - Text
     - Backend
     - No
     - Blocks
     - Sleeps 100 ns
     - Calling thread's messages
   * - `lwlog <https://github.com/ChristianPanov/lwlog>`__
     - Low activity
     - Linux · Windows · macOS
     - Sync or async
     - Text; async lines can hold :ref:`wrong values <benchmarks_library_notes:lwlog>`
     - Arguments on the calling thread, line on the backend
     - No
     - Block, overwrite or drop
     - Spins
     - No
   * - `PlatformLab NanoLog <https://github.com/PlatformLab/NanoLog>`__
     - Unmaintained (last code Dec 2020)
     - Linux
     - Async
     - Compact binary
     - Offline decoder
     - No
     - Blocks
     - Polls every 1 µs
     - Yes
   * - `Iyengar NanoLog <https://github.com/Iyengar111/NanoLog>`__
     - Unmaintained (last code Mar 2017)
     - Linux
     - Async
     - Text
     - Backend
     - No
     - Grows or overwrites
     - Sleeps 50 µs
     - No
   * - `MS BinLog <https://github.com/Morgan-Stanley/binlog>`__
     - Archived (last code Jul 2024)
     - Linux · Windows · macOS
     - Async, consumed by you
     - Compact binary
     - Offline reader
     - Yes
     - Grows
     - Yours
     - Yes
   * - `Reckless <https://github.com/mattiasflodin/reckless>`__
     - Unmaintained (last code Apr 2021)
     - Linux
     - Async
     - Text
     - Backend
     - No
     - Blocks
     - Sleeps up to 1 s
     - Yes

Every library here is open source under a permissive license: MIT (Quill, spdlog, fmtlog, XTR, CppLogging,
haclog, lwlog, Iyengar NanoLog, Reckless); Apache-2.0 (BqLog, MS BinLog); ISC (PlatformLab NanoLog); BSL-1.0 (Boost.Log); Unlicense (g3log).

Quill
-----

`Quill <https://github.com/odygrd/quill>`__ is an asynchronous logging library whose backend thread does more than
logging, as listed below. A log call encodes its arguments into the calling thread's own lock-free queue, and the
backend formats them and writes them in timestamp order across threads.

**Threading:** One backend thread per process, by design, with no option for more. A log call never wakes the
backend; an application can wake it at once by calling ``Backend::notify()`` after logging. The backend can also run
on a thread of your own (:doc:`ManualBackendWorker <manual_backend_worker>`) or, without a thread, inside each log
call (:ref:`synchronous logging <backend_options:synchronous logging>`).

**The good**

- Little work on the calling thread for every payload, including STL containers and user-defined types, which it
  encodes into the queue instead of formatting them.
- It logs almost anything. The ``quill/std/`` headers cover STL containers, including nested ones. For your own
  types, a ``fmtquill::formatter`` sets the text and a ``quill::Codec`` sets what goes into the queue: a copy of the
  object for deferred formatting, or just the fields the formatter needs. Formatting never runs on your thread,
  except for ``std::stacktrace``, {fmt} views such as ``fmtquill::join()`` and types you give a
  :ref:`DirectFormatCodec <recipes:directformatcodec>`.
- One backend for more than logs. :doc:`Metrics <metrics>` go to Prometheus through ``PrometheusSink`` or to a sink
  of your own, with each call passing only a pointer to the registered metric and a value. The same backend writes
  :doc:`CSV files <csv_writing>`, raw binary files and pcap captures that Wireshark and tcpdump open, and can
  :doc:`decode binary protocols <binary_protocols>` such as SBE into readable fields with the decoder generated for
  your schema.
- Macros or functions: with C++20, ``quill::info()`` and the other logging functions with a literal format string
  and no tags come close to the ``LOG_*`` macros in speed. A function evaluates its arguments even when its level
  is disabled, which the macros skip.
- C code too: the :doc:`C API <c_api>` has typed arguments and the same format strings, and other languages can call
  it, such as :doc:`Python <python>`.
- Compact binary logs from the same log statements, next to text or in its place: :doc:`CompactFileSink
  <compact_logging>` writes files that ``quill-cat`` prints as text or JSON, with a pattern and time zone chosen
  when you read them, without the program or a schema. MDC, tags and rotation work as in a text log. Containers and your
  own types are stored as text.
- Configurable throughout: :doc:`FrontendOptions <frontend_options>` chooses the queue (bounded or growing,
  blocking or dropping, its capacity, huge pages on Linux), :doc:`BackendOptions <backend_options>` the idle wait,
  CPU affinity, buffer limits, timestamp ordering, flushing, callbacks and character sanitization, and each logger
  its pattern and clock (the CPU timestamp counter, the system clock or your own).
- :doc:`Built-in sinks <sink_types>` for consoles, files, rotating files, JSON, logfmt, syslog, the systemd journal,
  Android, Qt and the Windows debugger and Event Log, plus your own, each with its own filters; tags, mapped
  diagnostic context, rate-limited macros, and backtrace logging that keeps recent messages in a ring buffer until
  an error.
- ``flush_log()`` waits until the messages that the calling thread logged are written, and an optional signal
  handler writes pending messages on a crash.

**The bad**

- After a burst, each thread keeps the largest queue it grew to, until it calls
  ``Frontend::shrink_thread_local_queue()``. A bounded queue keeps memory fixed from the start.
- One backend thread, so its formatting and I/O rate is the ceiling: it keeps up with high throughput from many
  producer threads, but cannot scale past it. An application that needs more splits its logging across processes.

**As benchmarked**

- The backend never sleeps (``sleep_duration = 0``; the default is 500 µs). When every queue is empty it
  busy-waits with the CPU pause instruction for ``spin_wait_duration``, 10 µs by default, before reading them
  again, so it does not keep taking the queues' cache lines from the logging threads.
- Latency: the default unbounded queue, and the bounded dropping queue at 512 KiB per thread.
- Throughput: the default unbounded queue, which grows during the run. The compact log has the default settings of
  its sink.
- Times in UTC; the default is local time.
- Synchronous: ``BackendOptions::synchronous``, which flushes the file after each message.

spdlog
------

`spdlog <https://github.com/gabime/spdlog>`__ is the most widely used library here. Its asynchronous logger formats
the message on the calling thread, copies it into a queue shared by every thread, and a thread pool applies the
pattern and writes it.

**Threading:** Synchronous or asynchronous loggers. All producers of an asynchronous logger share one queue guarded
by one ``std::mutex``, and every log call notifies the worker's condition variable. The thread pool can run several
workers (``init_thread_pool(queue_size, n)``), which drain the same queue.

**The good**

- By far the most used, with many sinks and a simple API.
- Synchronous and asynchronous loggers share one API and the same sinks, so switching between them only changes
  how the logger is created.
- Three documented full-queue policies: block, overwrite the oldest message, or discard the new one.

**The bad**

- It does not scale with more producer threads: they wait for each other on the one ``std::mutex`` that every
  producer and the worker share.
- Waking the worker is on the hot path: when the worker is asleep, the next log call wakes it with a system call,
  and that message waits until the worker is scheduled.
- Formatting happens on the calling thread, so every call pays for it, and STL containers most of all. A message
  over 250 bytes allocates.
- More than one pool thread loses message order.
- The asynchronous ``flush()`` only queues a flush and returns; only the end of the thread pool, e.g. in
  ``spdlog::shutdown()``, waits for the queued messages.

**As benchmarked**

- The default queue of 8,192 messages and one worker thread, blocking when the queue is full.
- Throughput: a file sink that works like ``basic_file_sink`` and records each completed flush, so the clock stops
  when the worker has written the last message, without timing the thread pool's shutdown.
- Synchronous: a ``basic_file_sink_mt`` with ``flush_on(spdlog::level::trace)``, as it is buffered by default.

fmtlog
------

`fmtlog <https://github.com/MengRao/fmtlog>`__ is a {fmt}-based logger with a 1 MiB queue per thread. It has no
backend thread of its own: nothing is written until the application calls ``fmtlog::poll()``.

.. warning::

   Do not use fmtlog on ARM64: it can write wrong or repeated messages, or crash. Its queue has no memory barriers,
   so the poller can read a message before the CPU has made all of it visible. In the single call benchmark three of
   505,000 messages were wrong, and one of the three burst runs with a vector of strings crashed and was repeated. In
   a stress test that keeps the poller waiting for the next message every run failed; with barriers added, none did.

**Threading:** One poller for all queues: your own thread calling ``poll()``, or the thread
``startPollingThread()`` starts. Each thread logs into a queue of its own and never wakes the poller. Calling
``poll()`` yourself also lets it run synchronously in a single thread.

**The good**

- Little work on the calling thread for numbers and strings, formatted later by the poller; STL containers and
  user-defined types work through {fmt}.
- Timestamps from the CPU's timestamp counter on x86; on other CPUs it reads the system clock.
- A small code base, about 1,500 lines in two headers, usable header-only or as a compiled library.

**The bad**

- You write the backend yourself: run a thread that calls ``fmtlog::poll()`` in a loop and decide how it waits, or
  call ``startPollingThread()``, which polls once a second by default. Only one thread may poll.
- A full queue drops messages unless the program is compiled with ``FMTLOG_BLOCK=1``, and blocking then retries in
  a loop with no pause. The queue size is also fixed at compile time (``FMTLOG_QUEUE_SIZE``).
- One global logger and one output file.
- Its queue publishes each message with ``volatile`` and plain stores rather than atomics, so the compiler may
  reorder them: in the GCC 14 build here the message size, which tells the backend a message is ready, is stored
  before the last argument, so the backend can read that argument before it is written. No message was wrong in the
  x86 benchmarks; on ARM64 the CPU reorders them too, see the warning above.
- STL containers and user-defined types are costly: the whole object, such as a vector and every string in it, is
  copied into the queue on the calling thread, with heap allocations, instead of being serialized into it.

**As benchmarked**

- A dedicated thread calls ``poll()`` in a loop that never sleeps.
- The default 1 MiB queue per thread, compiled with ``FMTLOG_BLOCK=1`` so a full queue blocks instead of dropping.

BqLog
-----

`BqLog <https://github.com/Tencent/BqLog>`__ is a logger from Tencent for C++ and several other languages. Threads
write into a shared lock-free buffer, or a buffer of their own once they log often enough, and a worker thread
formats them into text or compressed binary files.

**Threading:** Synchronous, asynchronous (one worker for every log in the process) or independent (one worker per
log). Threads that log rarely share one lock-free buffer and threads that log often get one of their own, as do the
fast mode macros used here. An idle worker sleeps up to ``log.worker_interval_ms``, 66 ms by default, and a writer
only wakes it early when a buffer passes half full.

**The good**

- Little work on the calling thread with its C++ fast mode.
- Text and binary from the same log: a log object writes to any number of appenders, such as a readable
  ``text_file`` and a compact ``compressed_file`` (read with its decoder) at once, which suits devices with little
  storage or upload bandwidth; BqLog lists embedded Linux and mobile platforms among its targets.
- ``force_flush()`` waits until everything is written.

**The bad**

- Many modes to choose between, each with its own costs and limits: three thread modes, and in C++ a normal mode
  and a separate fast mode, written as macros or, from C++20, as member templates. Fast mode quietly falls back to
  the normal mode for a sync log or for a level set to print a stack trace.
- Each ``BQ_LOG_FAST_*`` macro call site keeps the log object and format string of its first call: a helper
  function that passes different ones to the same macro still writes to the first log object, with the first
  format string. The C++20 ``log_obj.fast_info<"...">()`` form has no such limit.
- In ``async`` mode the worker interval is global: the last log object created with ``log.worker_interval_ms`` sets it
  for all of them.
- In normal mode, a thread only gets a buffer of its own once it logs more than 1,000 messages per second.
- It formats with its own implementation, not {fmt}: ``{}`` placeholders follow C++20 ``std::format`` rules
  without positional indexes or time formatting, so {fmt} formatters written for your own types do not apply.
- No built-in support for STL containers or user-defined types: for each type you write two functions
  (``bq_log_format_str_size()`` and ``bq_log_format_str_chars()``) that turn the value into a string, which BqLog
  copies into the log when you make the call.
- Timestamps only have millisecond precision, and the text line has no file and line.
- ``{}`` prints a double with 15 fixed decimals, so ``0.5`` is written as ``0.500000000000000`` and a very small
  value as zero.
- Lines from different threads are not sorted by time: the worker writes records in the order it reads its buffers
  and raises a timestamp older than the last one written, so a line can show a later time than its call.
- Settings are a configuration string, so a misspelt key is silently ignored.

**As benchmarked**

- Its C++ fast mode macros (``BQ_LOG_FAST_INFO``), its fastest way to log, which write the same entry as
  ``log_obj.info()`` with much less work on the calling thread. These results depend on them; the normal mode is
  slower.
- The worker never sleeps (``log.worker_interval_ms=0``; the default is 66 ms).
- The default buffer size.
- Synchronous: ``log.thread_mode=sync`` with the normal mode, ``log_obj.info()``, as fast mode needs a buffer.

XTR
---

`XTR <https://github.com/choll/xtr>`__ is a C++20 logger for Linux and FreeBSD. Each thread logs through its own
sink, a 256 KiB queue by default, and a background thread formats the messages with {fmt}.

**Threading:** One consumer thread per logger object, so more consumers means more logger objects, each with its
own output. Each sink, one per thread here, has a queue of its own, and a log call never wakes the consumer, which
spins. Asynchronous, with the option to drive the consumer from your own thread (``pump_io()``).

**The good**

- Little work on the calling thread for numbers and strings.
- A fast consumer, helped by compiled lines: its macros join each statement's whole line, from the level to the
  message, into one format string, which {fmt} compiles (``FMT_COMPILE``) into a formatting function for that
  statement alone. The consumer parses no format string at run time and calls each argument's formatter directly.
- Logs STL containers and user-defined types through {fmt}, and offers io_uring output.

**The bad**

- The price of compiled lines is a layout fixed when the program is built: level, timestamp, sink name, file and
  line, then the message. There is no pattern to set and no structured output such as JSON; only the level text
  can be restyled (``set_log_level_style()``), or the timestamp replaced by one you pass to the ``XTR_LOG_TS``
  macros.
- Lines from different threads are not sorted by time: the consumer writes each sink's queued records in turn.
- Its background thread never sleeps: ``consumer::run`` calls ``run_once`` in a loop with no idle wait, so it
  keeps a CPU core fully busy even when nothing is logged.
- STL containers and user-defined types are costly: the whole object, such as a vector and every string in it, is
  copied into the queue on the calling thread, with heap allocations, instead of being serialized into it.
- Linux and FreeBSD on x86-64 only, as it reads the CPU's timestamp counter with x86 assembly, so it is absent from
  the Windows and ARM64 results.
- A full sink blocks the caller (``XTR_TRY_LOG`` drops instead).
- The sink queue size is fixed when the library is compiled (``XTR_SINK_CAPACITY``).
- ``sync()`` calls ``fsync``, so it waits for the disk too, unless you write a storage class of your own.

**As benchmarked**

- ``XTR_LOGL_TSC``, which reads the CPU timestamp counter on the calling thread, the default 256 KiB sink, and
  io_uring turned off, so it writes with plain ``write`` calls like every other library.
- Throughput: each producer thread has its own sink, and the log file's ``sync()`` does not call ``fsync``, so the
  clock stops once the data is handed to the operating system, as for every other library.

g3log
-----

`g3log <https://github.com/KjellKod/g3log>`__ builds each message with a ``std::ostringstream`` on the calling thread
and passes it to a background worker.

**Threading:** One dispatcher thread, plus one thread per sink. All producers share one queue guarded by one
``std::mutex``, and every log call notifies the worker. Asynchronous only.

**The good**

- Catches fatal signals and ``LOG(FATAL)`` and writes every pending message before the process exits.

**The bad**

- Every call pays for formatting with a stream on the calling thread, which takes hundreds of nanoseconds to
  several microseconds at p90 in the latency tables.
- It slows down as threads are added: all producers share one locked queue and notify the worker on every call.
- Its queue is unbounded and has no full-queue policy.
- No flush call: to wait until the messages are written, destroy the worker or remove the sink.
- No built-in support for STL containers.

**As benchmarked**

- Its default worker and file sink.
- Not in the throughput tables.

Boost.Log
---------

`Boost.Log <https://www.boost.org/doc/libs/release/libs/log/>`__ is a very flexible framework of attributes, filters,
formatters and sinks, used here with an asynchronous sink.

**Threading:** Synchronous, unlocked or asynchronous sinks. Each asynchronous sink has a feeding thread of its own,
so separate sinks process records in parallel, but all threads share each sink's queue, and with the default
unbounded queue every record signals the sink's event.

**The good**

- Part of Boost, and the most configurable library here.
- Its asynchronous sink can use an unbounded queue (the default) or a bounded one that blocks or drops, and
  ``flush()`` waits.

**The bad**

- Every call pays for building and streaming the record on the calling thread, which puts it among the slowest
  libraries in every latency table that logs a message.
- STL containers are streamed element by element on the calling thread, with ``range_manip`` or a loop like
  the benchmark's.
- All threads share each asynchronous sink's queue, and the default queue signals the sink's event on every record.

**As benchmarked**

- An asynchronous sink with the default unbounded queue, fed by a thread pinned to the backend CPU, and the
  thread-safe ``severity_logger_mt`` shared by every logging thread.
- Each line has a record number, from one counter that all threads share, in place of the file and line.
- Synchronous: a ``synchronous_sink`` with ``auto_flush(true)``, as it is buffered by default.

CppLogging
----------

`CppLogging <https://github.com/chronoxor/CppLogging>`__ builds loggers from processors, filters, layouts and
appenders. A log call copies the format string and the arguments into a record of the calling thread and swaps it
into a queue; a processor thread formats it with {fmt}.

**Threading:** Synchronous or asynchronous processors, each asynchronous one with a thread of its own. All threads
share the processor's queue, 8,192 records by default, reserving a place in it with atomic operations. A log call
never wakes the processor, which sleeps 100 ns at a time when the queue is empty.

**The good**

- Deferred formatting of numbers, strings and your own types, for which you write an ``operator<<`` that stores the
  fields the formatter needs.
- A binary layout that skips formatting, and a hash layout that stores a 32-bit hash in place of each format string.
  Tools in its repository turn both into text.
- Loggers are assembled from parts you can replace, with console, file, rolling file and syslog appenders and
  filters by level, logger name or message.

**The bad**

- All threads share one queue: with four threads logging at once, a call takes about two to seven times as long as
  with one on Linux, and the binary layout's throughput falls from 8.19 to 0.69 million messages per second on Intel,
  from 13.4 to 0.61 on AMD and from 10.5 to 0.55 on ARM64. On Windows it does not fall.
- The binary layout writes each format string with every message, so its files are no smaller: 463 MB for the
  :ref:`throughput benchmark's messages <benchmarks_throughput:log file size>` against 432 MB of text. The hash layout
  takes 245 MB.
- The level is a filter that runs after the call has read the clock and started its record, so a disabled statement
  costs much more than a comparison. Only debug statements are compiled out of release builds.
- Its log calls are functions without a source location, so no line can show its file and line.
- No built-in support for STL containers.
- The asynchronous ``Flush()`` only queues a flush and returns. Stopping the processor is the only way to wait until
  the messages are written.
- The processor flushes about every two seconds, and the file appender then calls ``fsync``, with no setting to
  turn it off.

**As benchmarked**

- ``AsyncWaitFreeProcessor`` with its default queue, blocking when it is full.
- The text layout, and for the :ref:`binary logs <benchmarks_throughput:binary logs>` the binary layout.
- A file appender that does not call ``fsync``, as for every other library.
- The disabled statement is an info statement under a warning level, as debug statements are compiled out.
- Synchronous: ``SyncProcessor`` with a file appender that has no buffer. The library's own is buffered, and its flush
  also calls ``fsync``.

haclog
------

`haclog <https://github.com/MuggleWei/haclog>`__ is a C11 library with ``printf`` formats. Each thread writes its
arguments into a buffer of its own, 1 MiB by default, and one background thread formats and writes them.

**Threading:** One background thread per process, which cannot be stopped. Each thread has its own buffer and never
wakes the background thread, which sleeps 100 ns at a time when the buffers are empty. Asynchronous only.

**The good**

- Little work on the calling thread for numbers and strings, and the only plain C library here.
- Each statement parses its format string once, on its first call, and GCC and Clang check the arguments against it.
- Small, with console, file and rotating file handlers, each with its own level.

**The bad**

- Low throughput: the background thread formats every argument with ``snprintf`` and flushes the file after every
  message, so a producer that logs faster fills its buffer and then waits for it.
- ``printf`` formats that must be string literals, so there is no way to log user-defined types or STL containers.
- It does not touch a thread's 1 MiB buffer in advance, so until the thread has logged that much, each call that
  reaches a new memory page waits about a microsecond for the operating system. This is its 99th percentile in the
  cold cache tables on Linux.
- One global context for the whole process, and no named loggers. The level shares a cache line with a lock that the
  idle background thread keeps taking, so on AMD a disabled statement on a cold cache takes about 120 ns, most of it
  spent fetching that line from the other core.
- Lines from different threads are not sorted by time: the background thread reads each buffer in turn.
- Each thread should call ``haclog_thread_context_cleanup()`` before it exits. It waits until the thread's messages
  are written, and there is no flush that keeps the thread logging or covers other threads.

**As benchmarked**

- The default 1 MiB buffer per thread; a full buffer always blocks.
- A metadata callback that writes the same fields as the other libraries.
- Its built-in idle sleep of 100 ns, which has no setting.

lwlog
-----

`lwlog <https://github.com/ChristianPanov/lwlog>`__ is a C++17 logger configured through template parameters. Its
asynchronous logger converts each argument to text on the calling thread, and a background thread puts the line
together.

.. warning::

   The asynchronous logger of the benchmarked version, 1.3.0, writes wrong values. A buffer that holds a message's
   arguments can be handed to the next call while the background thread still has to read it
   (``argument_buffers_pool::release_args_buffer()``). In the throughput benchmark at least 90% of the lines
   had the arguments of another message, on every platform. The number of lines is right, so its results are
   shown, but do not read them as the speed of a working logger. The synchronous logger wrote every message
   correctly with one thread, but crashed with four: they share its message buffer without a lock, although it is
   the multi-threaded logger.

**Threading:** Synchronous or asynchronous loggers. Each asynchronous logger has a background thread and one queue of
1,024 messages that all threads share, guarded by a spinlock. The background thread never sleeps.

**The good**

- Levels, sinks, threading and queue behavior are chosen at compile time, and each sink can have its own pattern and
  level.
- Its logging functions record the file and line of the call without a macro.
- Three full-queue policies: block, overwrite the oldest message, or discard the new one.

**The bad**

- The asynchronous logger mixes up arguments, as described above.
- Eight argument buffers shared by all threads limit how many messages with arguments can wait at once, so a burst
  waits for the background thread long before the queue is full.
- Every call pays for converting its arguments to text. A message takes at most four arguments of 63 characters
  unless you raise the limits, and longer ones are cut.
- ``{}`` accepts no format specification, and a ``char`` is printed as a number.
- The background thread reads the time and the thread id, so a line shows when it was written and the id of the
  background thread, not when and where it was logged.
- The level is checked on the background thread, so a disabled statement is still converted and queued.
- No flush call: only destroying the logger waits until the messages are written.
- Its header defines functions that are not ``inline``, so a program that includes it in two source files does not
  link.
- No built-in support for STL containers.

**As benchmarked**

- The asynchronous multi-threaded file logger with its default queue, blocking when it is full. It flushes the file
  after each message by default.
- Limits raised to six arguments of 128 characters, messages of 256 and patterns of 512, which the benchmark's lines
  need.
- A patch that adds the missing ``inline``. The argument buffers are not patched.
- Synchronous: the multi-threaded file logger with one thread.

PlatformLab NanoLog
-------------------

`PlatformLab NanoLog <https://github.com/PlatformLab/NanoLog>`__ takes ``printf``-style calls and writes a compressed
binary log that its decompressor turns into text. It is built here from its C++17 runtime, without its
preprocessor.

**Threading:** One background thread per process compresses and writes everything. Each thread logs into a staging
buffer of its own and never wakes the backend. Asynchronous only.

**The good**

- Little work on the calling thread for numbers and strings, which it copies into the staging buffer.
- Very compact logs: it writes each format string once and packs the arguments and timestamp differences. The
  file carries its own dictionary, so its decompressor turns it into text offline without the program.

**The bad**

- A ``printf``-style API: every argument needs a conversion that matches its exact type (``%lu`` for a
  ``size_t``, ``%d`` for an ``int``, ``%s`` for a string), written out in every call, and there is no way to log
  user-defined types or STL containers.
- Binary output that needs the decompressor.
- Buffer sizes and the poll interval are constants in its source, not settings.
- Linux on x86-64 only: its timestamps and memory fences are x86 assembly.

**As benchmarked**

- It opens its log with ``O_DSYNC``, so every write waits for the disk.

Iyengar NanoLog
---------------

`Iyengar NanoLog <https://github.com/Iyengar111/NanoLog>`__ is a small stream-style logger that copies arguments into
a buffer for a background thread.

**Threading:** One background thread per process. All threads share the logger's queue, synchronized with atomic
operations and a spinlock, and never wake the worker, which sleeps 50 µs when the queue is empty. Asynchronous
only.

**The good**

- A small, simple code base: about 900 lines in one header and one source file.

**The bad**

- Producers contend for the one shared queue as threads are added, which raises latency and lengthens the tails.
- The guaranteed logger allocates a new buffer from the heap when the current one fills.
- No flush call: only ending the program or replacing the logger waits until the messages are written.
- It logs only numbers, characters and strings, with no STL containers or user-defined types, and it does not
  compile with MSVC.

**As benchmarked**

- The guaranteed logger, which never drops a message.
- Not in the throughput tables.

MS BinLog
---------

`MS BinLog <https://github.com/Morgan-Stanley/binlog>`__ writes a structured binary log. Each thread has a 1 MiB
queue, the application runs the loop that moves log data from the queues to the file, and the ``bread`` tool turns
the file into text.

**Threading:** No backend thread: the application calls ``consume()`` when and on whichever thread it likes, so it
can also write right after logging, and separate sessions can be consumed in parallel. Each thread writes into a
channel of its own and never wakes the consumer.

**The good**

- Little work on the calling thread for a structured log, STL containers included, which it serializes rather
  than formats.
- Compact logs that keep each record's timestamp, thread, severity and source location, for devices with little
  storage or upload bandwidth, such as an in-vehicle recorder. ``bread`` converts them to text later, sorted by
  time with ``-s``, without the program or a schema.

**The bad**

- The log cannot be read without ``bread``.
- The application must run and pace the consume loop itself.
- A full queue neither blocks nor drops: the writer allocates another queue, so memory grows without limit when
  the consumer falls behind.

**As benchmarked**

- The consume loop never sleeps, the setting every library's backend is given.

Reckless
--------

`Reckless <https://github.com/mattiasflodin/reckless>`__ formats on its background thread from arguments copied on
the calling thread.

**Threading:** One worker thread per log object. All threads share the log's lock-free buffer, reserving space with
a compare-and-swap on the same position, and a producer only wakes the worker when the buffer is full. Asynchronous
only.

**The good**

- Its worker sleeps when idle, and a full buffer blocks the caller on an event instead of spinning.
- A crash handler that writes pending messages.

**The bad**

- All threads share one buffer.
- A ``printf``-like API with its own, smaller set of conversions: integers take ``%d``, characters and strings
  ``%s``, so existing format strings often need changing, and a wrong conversion is only found when the line is
  written.
- No runtime log level filter, and no built-in support for STL containers.
- x86 only, as its headers contain x86 instructions, so it is absent from the ARM64 results. Not built on Windows
  here either, because it conflicts with the current Windows SDK headers.

**As benchmarked**

- The default buffer sizes.
- Its own time field, which reads the coarse clock of Linux, in milliseconds. It has no field for the thread id.
- A failed write blocks until it succeeds; by default Reckless ignores temporary write errors. No write fails here.

Verdict
-------

For a latency-sensitive application that wants readable logs, :ref:`Quill <benchmarks_library_notes:quill>` is a very
strong general-purpose choice here:

- **Latency:**

  - **Complex types:** with a vector of strings, Quill is first on every platform and in every scenario, by a wide
    margin. :ref:`fmtlog <benchmarks_library_notes:fmtlog>` and :ref:`XTR <benchmarks_library_notes:xtr>` match it
    for plain numbers but take many times longer here: they copy-construct the vector into their queue, which
    allocates memory for the vector and each of its strings, while Quill writes the strings' sizes and characters
    straight into its queue, with no constructor calls or heap allocations. It encodes every STL container this way,
    through the codecs in ``quill/std``, and a user-defined type through a ``Codec`` that can queue just the fields
    its formatter needs. Of the other libraries, only :ref:`MS BinLog <benchmarks_library_notes:ms binlog>` also
    serializes both, and :ref:`CppLogging <benchmarks_library_notes:cpplogging>` user-defined types; the rest
    copy-construct them, format them on the calling thread or cannot log them.
  - **Numbers and strings:** Quill is among the fastest, at most about a nanosecond behind the leader in the
    single-call and burst scenarios on Linux and first in all of them on ARM64 and Windows. On AMD the fastest
    libraries tie within its 10 ns timer steps.
  - **Mixed arguments:** with six arguments of different types, Quill is first in the single-call and burst
    scenarios on Linux Intel, on ARM64 and on Windows, where it is up to 46 ns ahead of
    :ref:`fmtlog <benchmarks_library_notes:fmtlog>`. In the bursts of one thread on Linux Intel only its bounded queue
    is first, and the default queue is within a nanosecond of fmtlog. On AMD the two are level.
  - **Multiple call sites:** with 320 different statements, as in an application rather than a loop, Quill is first in
    the bursts on Linux Intel and in every table on ARM64 and Windows. In the single calls on Linux Intel it is level
    with fmtlog and XTR with one thread and first with four. On AMD it is level with fmtlog, and XTR is about 5 ns
    behind in the bursts.
  - **Cold cache:** libraries such as fmtlog and XTR reach their state through a global or thread-local variable,
    while Quill's calls first load the logger object held by the application, which is cold in these scenarios. That
    extra load puts them ahead in the disabled cold scenario, by about 13 ns at p90 on Linux Intel, 20 ns on ARM64
    (fmtlog) and 40 ns on Windows. In the cold scenario, XTR is ahead of Quill's macros on Linux Intel and AMD in every
    table but complex types, by up to about 15 ns at p90 on Intel and by one or two timer steps on AMD, where fmtlog is
    one step ahead in two of them; on ARM64 and Windows Quill is first in every cold table. Quill stays among the
    fastest in every cold table.
  - **Logging functions:** at p90, Quill's C++20 logging functions are within two nanoseconds of its macros for
    numbers and strings in nearly every single-call and burst table with GCC, and cost several nanoseconds more with
    MSVC. On ARM64 they cost about 6 ns more in the bursts over many call sites. They still record each call's file
    and line, which of the other libraries only lwlog does without a macro: spdlog's logging functions, for one, leave
    the source location empty. Code that avoids macros therefore gives up little, though the macros still skip a
    disabled statement's arguments and can be compiled out with ``QUILL_COMPILE_ACTIVE_LOG_LEVEL``.

- **Throughput:** its text throughput is first on Linux Intel, second on ARM64 and Windows, behind :ref:`BqLog
  <benchmarks_library_notes:bqlog>`, and on AMD within 4% of BqLog and :ref:`XTR <benchmarks_library_notes:xtr>`.
  Both do less per message: their line layouts are fixed, and neither sorts lines from different threads by time. At
  these rates more throughput rarely matters: at 5.8 to 7.3 million messages a second on Linux, Quill writes 2.4 to 3 TB
  an hour of the benchmark's lines, about 115 bytes each, so an application that logs anywhere near that rate runs out
  of disk space long before it reaches the logger's limit.
- **Compact logs:** the same log statements can write a :doc:`compact binary log <compact_logging>`, 1.6 to 2 times
  as many messages a second as text, still sorted by time. For the 4 million messages of the throughput benchmark its
  file is :ref:`the smallest of all <benchmarks_throughput:log file size>` with one producer, 87 MB against about 460 MB
  of text, and with four it is level with PlatformLab NanoLog's, at 94 to 95 MB.
- **Control:** nearly every part is the application's to tune or replace, from the queues and the backend thread to
  sinks, filters, patterns, clocks and how each of your own types is queued and formatted.
- **Scope:** it runs on Linux, Windows and macOS, on x86 and ARM64, with nothing to set up first. C code and other
  languages, such as :doc:`Python <python>`, log through its :doc:`C API <c_api>`. The same backend also publishes
  metrics and writes CSV files, raw binary data and packet captures.

Another library fits better when:

- **You need the highest throughput of a binary log**: :ref:`MS BinLog <benchmarks_library_notes:ms binlog>`,
  :ref:`PlatformLab NanoLog <benchmarks_library_notes:platformlab nanolog>` and :ref:`BqLog
  <benchmarks_library_notes:bqlog>`'s compressed log write more messages a second than Quill's compact log on every
  platform they run on, except MS BinLog with one producer on ARM64. With several producers MS BinLog is far ahead: it
  copies what each thread logged to the file, and ``bread -s`` sorts it later. Its files are 1.9 to 3.5 times the size
  of Quill's.
- **One logging setup must span several languages and platforms**, mobile included:
  :ref:`BqLog <benchmarks_library_notes:bqlog>`.
- **Your project cannot use C++**: :ref:`haclog <benchmarks_library_notes:haclog>`, the only library here written in
  C. Otherwise, Quill's :doc:`C API <c_api>` is the better choice for C code: its single calls are faster, and its
  throughput is several times higher.

**On ARM64** the choice is smaller. :ref:`XTR <benchmarks_library_notes:xtr>`,
:ref:`PlatformLab NanoLog <benchmarks_library_notes:platformlab nanolog>` and
:ref:`Reckless <benchmarks_library_notes:reckless>` contain x86 assembly and do not build there, and
:ref:`fmtlog <benchmarks_library_notes:fmtlog>` builds but is not safe to use. Of the libraries left, BqLog is the
closest to Quill on the calling thread for numbers and strings, and ahead of it in text throughput.

:ref:`CppLogging <benchmarks_library_notes:cpplogging>` does much less work on the calling thread than :ref:`spdlog
<benchmarks_library_notes:spdlog>`, with a comparable text throughput for one producer: 2.31 against 1.89 million
messages a second on Linux Intel, 3.34 against 3.58 on AMD, 2.30 against 2.08 on ARM64 and 1.31 against 2.02 on
Windows. It is well behind the fastest libraries in both. Do not use the asynchronous logger of :ref:`lwlog
<benchmarks_library_notes:lwlog>` until it stops writing wrong values.
