.. title:: C++ Asynchronous Logging Benchmarks: Latency and Throughput

.. meta::
   :description: Benchmarks of asynchronous C++ loggers, where the log call hands the message to a backend thread: the latency of a log call and the throughput of text and binary logs.

.. _benchmarks_asynchronous:

Asynchronous Logging
====================

The log call hands the message to a backend thread, which formats it and writes it to the file. The calling thread does
not wait for either. This is the mode Quill is made for, and the one to use in an application.

.. toctree::
   :hidden:

   benchmarks_latency
   benchmarks_throughput
   benchmarks_backend_placement

.. rst-class:: quill-doc-cards quill-doc-cards-wide

- :si-icon:`octicons/zap-16` :doc:`Log Call Latency <benchmarks_latency>` *How long a log call takes on the calling
  thread for numbers, large strings, STL containers, mixed arguments and many call sites: one call at a time, in
  bursts, with a cold cache and for disabled statements.*
- :si-icon:`octicons/pulse-16` :doc:`Throughput <benchmarks_throughput>` *How many messages per second each library
  writes to a text or binary log file, with one and four producer threads, and the size of each binary file.*
- :si-icon:`octicons/cpu-16` :doc:`Backend Placement and NUMA <benchmarks_backend_placement>` *What changes when the
  backend runs on the other socket of a two-socket server, or on another CCX or die of an AMD CPU, than the threads that
  log, and the option that makes these log calls faster on AMD CPUs.*

Every library of the benchmarks can log this way. Some can also log without a backend thread:
:doc:`Synchronous Logging <benchmarks_synchronous>` compares them.
