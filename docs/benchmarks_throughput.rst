.. title:: C++ Logging Throughput and Log File Size Benchmarks

.. meta::
   :description: How many log messages per second C++ logging libraries write and how large their files are: text logs of Quill, spdlog, fmtlog, BqLog, XTR, Reckless, Boost.Log, CppLogging, haclog and lwlog, and binary logs of Quill, NanoLog, MS BinLog, BqLog and CppLogging.

.. _benchmarks_throughput:

Throughput
==========

How many messages per second a library writes to a log file, in millions (higher is better), and how large the binary
files are. Each benchmark logs 4 million messages as fast as the producer threads can, and the clock runs from the first
message until the last one has been written to the file. The shared settings, log pattern and message check are under
:ref:`How the Benchmarks Are Run <benchmarks:how the benchmarks are run>`.

- **Workload:** 256 distinct log statements with one to five arguments each, logged in a fixed pseudo-random order. An
  application has hundreds of log statements, so the backend formats many different format strings, argument types and
  call sites rather than the same few.
- **Random values**, the same for every library: integers of any size, doubles with two decimals or with all their
  digits, strings of 1 to 32 letters and characters. No library gains from a pattern in them, neither in speed nor in
  the size of its file.
- **1 Producer** logs all 4 million messages from one thread. **4 Producers** split them between four threads,
  which shows how a library scales when several threads log at once.
- **Elapsed time** runs until the last message is written. **Producers done** is when the producer threads had
  logged their share: the gap is the time the backend needed to catch up. A producer can finish early when its
  queue grows while the backend writes.
- **The clock stops** once the data has been handed to the operating system: the benchmark does not wait for the
  disk, but :ref:`PlatformLab NanoLog <benchmarks_library_notes:platformlab nanolog>` opens its log for
  synchronous writes.
- **Queues:** each library's default type and size, as in the latency benchmarks, so fixed-size queues differ:
  spdlog has 8,192 messages shared by all threads, CppLogging 8,192 and lwlog 1,024, XTR has 256 KiB and fmtlog
  and haclog 1 MiB per thread, BqLog and Reckless their default buffers. Quill's queue per thread, and the queues
  of MS BinLog and Boost.Log, grow instead. The :doc:`library notes <benchmarks_library_notes>` give each
  library's settings.
- **Libraries shown:** only those that can wait until every message is written, so the elapsed time covers all
  of them. g3log and Iyengar NanoLog have no such call.

Text Logs
---------

Each message is a line that any tool can read. The library turns every argument into text and writes the time, the
thread and the other fields of the pattern again on each line.

:ref:`lwlog <benchmarks_library_notes:lwlog>` writes most messages with the arguments of other messages.

.. include:: benchmark_tables/throughput_text.inc

Binary Logs
-----------

The file has the values of the arguments instead of the text, so the library formats nothing while the application runs.
A tool of the library turns the file into text later, such as :ref:`quill-cat <compact_logging:printing a file with
quill-cat>` for Quill's :doc:`compact log <compact_logging>`. Compare these libraries with each other rather than with
the text logs, as part of the work is still to be done when the clock stops.

With 4 producers the results of MS BinLog and CppLogging vary a lot between runs, so the tables show the median of the
runs, for every library. MS BinLog's speed depends on how many messages its backend copies at a time: it wrote 59, 63
and 132 million messages per second on AMD, and on Windows 24 to 27 million in five runs and 50 in one.

.. include:: benchmark_tables/throughput_binary.inc

Log File Size
-------------

The size of the binary files of these runs (lower is better), next to Quill's text log of the same messages.

- **What a file keeps:** Quill, PlatformLab NanoLog and MS BinLog store the time in nanoseconds, the thread, the level,
  the source file and the line. BqLog stores the time in milliseconds, and BqLog and CppLogging no source file and line,
  as in their text logs.
- **With 4 producers** Quill's file is a little larger: it is sorted by time and has an entry of two bytes or more each
  time the thread changes. MS BinLog adds an entry to each batch of messages that it writes, so its size depends on
  how many messages are waiting.
- **CppLogging** repeats the format string in every message. Its hash layout, which is not in the table, stores a hash
  of it instead and takes 244.7 MB, but its reader then needs the strings of the application.

.. include:: benchmark_tables/throughput_file_size.inc
