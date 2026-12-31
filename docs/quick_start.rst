.. title:: C++ Logging Quick Start with CMake

.. meta::
   :description: Build a C++17 project with Quill and CMake. Log to the console and a file with simple_logger(), using macros or function calls.

Quick Start
===========

Start with a console or file logger. You can :ref:`build the example with CMake <quick_start:build with cmake>`
without installing Quill first.

Coming from spdlog? :doc:`migrating_from_spdlog` maps its API to Quill's.

Quickest Setup
--------------

For one or two default loggers, call ``simple_logger()`` and use the recommended ``LOG_*`` macros.

.. literalinclude:: snippets/quill_docs_quick_start.cpp
   :language: cpp
   :linenos:

The first call starts the backend. To configure it, pass :doc:`backend_options` as the second argument.

**Windows.** With MSVC, compile UTF-8 source files with ``/utf-8``. Without it the text of ``L"Zoë"`` can be logged as
``ZoÃ«``, and the compiler does not warn.
For :ref:`console output <sink_types:consolesink>`, call ``SetConsoleOutputCP(CP_UTF8)``.
``simple_logger()`` takes a filename in the active code page. For other characters create a
:ref:`FileSink <sink_types:filesink>` with a ``std::filesystem::path`` built from a wide string.

For function-call syntax, include ``quill/LogFunctions.h``.

.. literalinclude:: snippets/quill_docs_log_functions.cpp
   :language: cpp
   :linenos:

See :doc:`macro_free_mode` for argument evaluation and performance differences.

Build with CMake
----------------

Save the example as ``main.cpp`` and put this ``CMakeLists.txt`` beside it. CMake uses Git to fetch Quill.

.. parsed-literal::

   cmake_minimum_required(VERSION 3.14)
   project(hello LANGUAGES CXX)

   include(FetchContent)
   FetchContent_Declare(quill
     GIT_REPOSITORY https://github.com/odygrd/quill.git
     GIT_TAG |release|
     GIT_SHALLOW TRUE)
   FetchContent_MakeAvailable(quill)

   add_executable(hello main.cpp)
   target_link_libraries(hello PRIVATE quill::quill)

.. code-block:: bash

   cmake -S . -B build
   cmake --build build --config Release

Run ``./build/hello`` or, with the Visual Studio generator, ``.\build\Release\hello.exe``.
The console and file example prints ``Hello from Quill!`` and writes a warning to ``test.log``.

If you already :doc:`installed Quill <installing>`, replace the block from ``include(FetchContent)`` through
``FetchContent_MakeAvailable(quill)`` with ``find_package(quill REQUIRED)``.

Architecture Overview
---------------------

Quill is header-only. Application threads enqueue records and one worker writes them to sinks.
The :doc:`overview` shows the queue and record layout. A small tool or a test can also log without the worker, see
:ref:`overview:logging modes`.

Detailed Setup
--------------

Use the full API for custom sinks, patterns, queues, multiple logger configurations or explicit startup and shutdown.
Start the backend, create one or more sinks, then create the logger. Translation units that log need only
``quill/LogMacros.h`` and ``quill/Logger.h``. For larger projects, compile initialization once in a small
static library, as in the `recommended usage example <https://github.com/odygrd/quill/tree/master/examples/recommended_usage>`_.

Logging to Console
~~~~~~~~~~~~~~~~~~

.. literalinclude:: snippets/quill_docs_example_console.cpp
   :language: cpp
   :linenos:

**Console output**

.. code-block:: text

   2027-01-12 20:07:26.653631750 [28794] example_console.cpp:26       LOG_INFO      root         A log message with number 123
   2027-01-12 20:07:26.653631950 [28794] example_console.cpp:30       LOG_INFO      root         libfmt formatting language is supported 3.14e+00
   2027-01-12 20:07:26.653632050 [28794] example_console.cpp:34       LOG_INFO      root         Logging STD types is supported [1, 2, 3]
   2027-01-12 20:07:26.653632150 [28794] example_console.cpp:37       LOG_INFO      root         Logging STD types is supported [arr: [1, 2, 3]]
   2027-01-12 20:07:26.653632250 [28794] example_console.cpp:41       LOG_INFO      root         A message with two variables [a: 123, b: 3.17]
   2027-01-12 20:07:26.653632950 [28794] example_console.cpp:46       LOG_INFO      root         A log message with number 123 (1x)
   2027-01-12 20:07:26.653633100 [28794] example_console.cpp:47       LOG_INFO      root         A message with two variables [a: 123, b: 3.17] (1x)

Logging to File
~~~~~~~~~~~~~~~

.. literalinclude:: snippets/quill_docs_example_file.cpp
   :language: cpp
   :linenos:

To log to both, create the logger with both sinks:
``quill::Frontend::create_or_get_logger("root", {console_sink, file_sink})``. See
:ref:`sinks:routing log messages to multiple sinks`.

Next Steps
----------

.. rst-class:: quill-link-list

- :doc:`Metrics <metrics>` for samples, exporters and the built-in Prometheus sink.
- :doc:`MDC <mdc>` for request or session fields and :doc:`JSON logging <json_logging>` for structured output.
- :doc:`Backend options <backend_options>` and :doc:`frontend options <frontend_options>` for worker and queue settings.
- :doc:`Guides <guides>` for clocks, sinks, formatters, filters and backtraces.
- :doc:`Recipes <recipes>` for common tasks, including logging STL and user-defined types.

.. toctree::
   :hidden:

   installing
   basic_example
   overview
   Quill vs spdlog <migrating_from_spdlog>
   FAQ <faq>
   AI Agents <ai_agents>
