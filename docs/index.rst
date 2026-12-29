:hide-navigation:

.. meta::
   :google-site-verification: OdGHhtE4NLXZfqvQWdVxnV4z8MJeRUws09jAYCDjqhI
   :description: Quill is a header-only C++17 logging library with low-latency asynchronous logging, a synchronous mode, {fmt} syntax, structured JSON logs, compact binary logs and metrics.

.. _index:

**Quill**: Easy, ultra-low-latency C++ logging, metrics and data capture
========================================================================

.. rst-class:: quill-home-intro

Quill is a header-only logging library for **C++17 or later**. One call sets up a console or file logger. By default, a
worker thread formats messages with {fmt} and writes them. :ref:`Build the example with CMake
<quick_start:build with cmake>` or run it here.

.. container:: quill-example

   .. rubric:: Quick example
      :heading-level: 2
      :name: quick-example

   .. container:: quill-example-preview

      .. md-tab-set::

         .. md-tab-item:: Log call

            .. literalinclude:: snippets/quill_docs_home.cpp
               :language: cpp
               :start-at: auto* logger
               :end-at: LOG_INFO(
               :dedent:

         .. md-tab-item:: Full program

            .. literalinclude:: snippets/quill_docs_home.cpp
               :language: cpp

      .. container:: quill-example-output

         :si-icon:`octicons/terminal-16` **Log message** ``Listening on ports [8080, 8443]``

   .. raw:: html

      <div class="quill-example-actions">
        <button class="quill-example-run" type="button" hidden>Run example</button>
        <a class="quill-example-open" href="{{ compiler_explorer_url }}" target="_blank" rel="noopener noreferrer">Open in Compiler Explorer <span aria-hidden="true">↗</span></a>
      </div>

Asynchronous logging features
-----------------------------

.. container:: quill-card
   :name: low-latency-on-the-calling-thread

   .. rubric:: :si-icon:`octicons/zap-16` :doc:`Low frontend latency <benchmarks_latency>`
      :heading-level: 3

   Each thread can queue common arguments in a few nanoseconds using its own lock-free queue.

.. container:: quill-card
   :name: safe-for-real-time-threads

   .. rubric:: :si-icon:`octicons/stopwatch-16` :ref:`Safe for real-time threads <recipes:logging from a real-time thread>`
      :heading-level: 3

   Log common types from an audio callback or a control loop without allocating, locking or waiting, once its queue is
   allocated and large enough. Clang's RealtimeSanitizer checks it in CI.

.. container:: quill-card
   :name: millions-of-messages-per-second

   .. rubric:: :si-icon:`octicons/pulse-16` :doc:`Backend throughput <benchmarks_throughput>`
      :heading-level: 3

   One worker merges available records by timestamp and can format and write millions of messages per second.

.. container:: quill-card
   :name: macros-or-functions

   .. rubric:: :si-icon:`octicons/code-16` :doc:`Macros or functions <macro_free_mode>`
      :heading-level: 3

   :doc:`Logging macros <logging_macros>` skip argument evaluation at disabled
   levels. Use ``quill::info()`` for plain function-call syntax.

.. container:: quill-card
   :name: synchronous-when-you-need-it

   .. rubric:: :si-icon:`octicons/arrow-switch-16` :ref:`Synchronous when you need it <overview:Logging Modes>`
      :heading-level: 3

   Asynchronous logging is the recommended mode. To debug, or in a small tool, the same
   log statements can also write their message before they return.

.. container:: quill-card
   :name: fast-to-compile

   .. rubric:: :si-icon:`octicons/file-code-16` :doc:`Fast compilation <benchmarks_compile_time>`
      :heading-level: 3

   Files that log include two light headers, without sinks, formatting code or
   the backend, which you :ref:`compile once <faq:how can i reduce compile time?>`.

.. container:: quill-card
   :name: extend-types-and-destinations

   .. rubric:: :si-icon:`octicons/package-16` :ref:`Custom C++ types <recipes:Logging User Defined Types>`
      :heading-level: 3

   Include a ``quill/std`` header to log STL containers. A type of your own
   needs a formatter and a ``Codec`` specialization, or one line if it has an
   ``operator<<``.

.. container:: quill-card
   :name: add-context-and-control

   .. rubric:: :si-icon:`octicons/stack-16` :doc:`Context and diagnostics <mdc>`
      :heading-level: 3

   Attach thread-local fields such as a request ID to subsequent records. Keep
   recent events in a :doc:`backtrace buffer <backtrace_logging>` to flush on demand.

.. container:: quill-card
   :name: highly-customizable

   .. rubric:: :si-icon:`octicons/sliders-16` :doc:`Queue and backend options <frontend_options>`
      :heading-level: 3

   Choose blocking or dropping queues, tune :doc:`worker affinity and flushing <backend_options>`,
   and apply :doc:`per-sink filters <filters>`.

.. container:: quill-card
   :name: tested-for-production

   .. rubric:: :si-icon:`octicons/shield-check-16` :doc:`Cross-platform builds <installing>`
      :heading-level: 3

   Quill runs CI on Linux, macOS, Windows, Wine, BSD, iOS, Android and WebAssembly, with sanitizers and fuzzing.

.. _logs-metrics-and-data-through-one-backend:

One backend thread for every output
-----------------------------------

A server can log its requests, publish request latencies, write results to CSV and capture network traffic
on one worker. Each output is a header of its own, and one that you do not include adds no code to your program.
:doc:`All Features <features>` lists every output and option, and how to turn it on.

.. container:: quill-card
   :name: emit-structured-data

   .. rubric:: :si-icon:`octicons/log-16` :doc:`Text and JSON logs <sink_types>`
      :heading-level: 3

   Send the same event to a rotating text file and a :doc:`JSON sink <json_logging>`
   with named fields, which :doc:`logging tools <logging_tools>` such as Grafana Loki and
   Elasticsearch read. Add a :doc:`custom sink <sinks>` for another destination.

.. container:: quill-card

   .. rubric:: :si-icon:`octicons/package-16` :doc:`Compact binary logs <compact_logging>`
      :heading-level: 3

   Write files several times smaller than text, e.g. on a device that uploads its logs, and
   print, follow or filter them by time and level with ``quill-cat``, in any pattern.

.. container:: quill-card

   .. rubric:: :si-icon:`octicons/graph-16` :doc:`Metrics <metrics>`
      :heading-level: 3

   Register counters, gauges or histograms once, then publish samples to the
   built-in Prometheus sink or your own metrics collector.

.. container:: quill-card

   .. rubric:: :si-icon:`octicons/table-16` :doc:`CSV files <csv_writing>`
      :heading-level: 3

   Give a CSV writer a header such as ``city,temperature,humidity`` and
   append rows such as ``Athens,21.4,40`` from your application.

.. container:: quill-card

   .. rubric:: :si-icon:`octicons/file-binary-16` :doc:`Binary data and pcap <binary_protocols>`
      :heading-level: 3

   Record raw bytes, decode protocol fields on the backend, or save
   :ref:`packet captures <binary_protocols:Writing pcap Files>` for Wireshark and tcpdump.

Start Here
----------

.. rst-class:: quill-link-list

- :doc:`Install Quill <installing>` with CMake or a package manager.
- :doc:`Write your first logger <quick_start>` and log a message to the console or a file.
- :doc:`Compare Quill with spdlog <migrating_from_spdlog>`: when to use which, and how to migrate.
- `Upgrade from v14 <https://github.com/odygrd/quill/blob/master/CHANGELOG.md#v1500>`__ with the breaking changes of
  v15 and their replacements.
- :doc:`See all features <features>` and the class, option or macro that turns each one on.
- :doc:`Browse the guides <guides>` for sinks, formatting, filters and backend options.
- :doc:`Find a recipe <recipes>` for a complete solution to a common logging task.
- :doc:`Read the FAQ <faq>` for answers to common questions.
- :doc:`Set up your AI coding agent <ai_agents>` to write current Quill code.
- :doc:`Compare benchmarks <benchmarks>` for latency, throughput and compile time across C++ logging libraries.

.. toctree::
   :maxdepth: 2
   :hidden:

   Home <self>
   quick_start
   Features <features>
   guides
   Benchmarks <benchmarks>
   API Reference <users-api>
