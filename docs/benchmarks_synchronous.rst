.. title:: C++ Synchronous Logging Benchmarks: Latency and Throughput

.. meta::
   :description: Latency and throughput of C++ loggers without a backend thread, where the log call writes the message to the file itself: Quill, spdlog, BqLog, Boost.Log, CppLogging and lwlog.

.. _benchmarks_synchronous:

Synchronous Logging
===================

The log call formats the message and writes it to the file itself, without a backend thread. This page compares the
libraries that support it.

Quill is mainly an asynchronous library, and :doc:`asynchronous logging <benchmarks_asynchronous>` is the default and
the recommended mode: the same calls take a few nanoseconds there instead of a microsecond or more. It also supports
:ref:`synchronous logging <backend_options:synchronous logging>`, for small tools, for debugging and for programs
where a second thread is not wanted.

Most of a synchronous call is the write to the file, which is the same for every library. Of the libraries that write
each message, by the 90th percentile and the throughput:

- **One thread:** BqLog is the fastest, with 1.18 million messages per second on Linux and 0.55 million on Windows.
  Quill is close behind, with 1.09 and 0.49 million. So is CppLogging, with 0.96 and 0.44 million, and on Linux also
  spdlog, with 1.04 million. On Windows spdlog writes 0.26 million.
- **Four threads:** Quill is the fastest in every test on both systems, with 1.45 million messages per second on Linux
  and 0.52 million on Windows. BqLog writes 0.94 and 0.37 million, and spdlog 0.63 and 0.21. In Quill the thread that is
  writing also writes what the others have logged meanwhile, in one go.

How to read the tables:

- **Same guarantee:** every library hands each message to the operating system before the call returns, so a crash of
  the program loses none. None waits for the disk.
- **Libraries shown:** the other libraries of these benchmarks only log asynchronously. lwlog runs with one thread
  only, as :ref:`its synchronous logger crashes with four <benchmarks_library_notes:lwlog>`.
- **Older versions of Windows:** every 200 ms at most, one call of Quill also checks that the log file has not been
  removed or renamed. Before Windows 11 24H2 and Windows Server 2025 this takes about 0.1 ms, three times as long as on
  the version used here, so the slowest calls take longer there.
- **Everything else** is as in the asynchronous benchmarks: the log statements, the pattern, the pinned threads, the
  three runs and the message check, described under :ref:`How the Benchmarks Are Run
  <benchmarks:how the benchmarks are run>`. The :doc:`library notes <benchmarks_library_notes>` list the settings of
  each library.

.. note::

   **Buffered loggers.** By default, spdlog, Boost.Log and CppLogging do not write each message: the log call copies it
   to memory inside the program, and the file is written when that memory is full. The call is faster, but a crash of
   the program loses the messages that are still in memory. The results here use the setting of these libraries that
   writes every message, as Quill, BqLog and lwlog always do.

   To compare with their default as well, choose **Include buffered** above a chart. It adds the *(buffered)* rows, for
   reference.

Log Call Latency
----------------

Single Call
^^^^^^^^^^^

One log call every 100 to 300 µs, timed on its own, as in the :ref:`asynchronous scenario
<benchmarks_latency:single call>`, with one thread and with four threads that log at the same time.

.. include:: benchmark_tables/synchronous_latency_single.inc

Burst of 20 Calls
^^^^^^^^^^^^^^^^^

20 log calls back to back, every 2 to 2.2 ms. Each sample is the average of the 20 calls.

.. include:: benchmark_tables/synchronous_latency_burst.inc

Throughput
----------

4 million messages from the 256 distinct statements of the :doc:`asynchronous benchmark <benchmarks_throughput>`, logged
as fast as one thread, or four threads that share them, can.

.. include:: benchmark_tables/synchronous_throughput.inc
