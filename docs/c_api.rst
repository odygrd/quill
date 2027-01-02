.. title:: C API

.. meta::
   :description: Log from C code with Quill, the C++ logging library: typed arguments and {fmt} format strings in C11, the same loggers, sinks and backend, also for plugins and other languages.

C API
=====

``quill/c/c_api.h`` logs from C11 code, through the same loggers, sinks and backend as C++:

.. literalinclude:: ../examples/c_api/simple_logger.c
   :language: c
   :linenos:

A C file only needs ``quill/c/c_api.h``. That header has its own C versions of the ``QUILL_LOG_*`` macros, including its
own ``QUILL_LOG_DYNAMIC``. They share their names with the macros in ``quill/LogMacros.h`` but are separate code.

Quill itself is C++, so the program also needs one C++ file that includes ``quill/c/c_api_impl.h``. That header defines
the functions that ``quill/c/c_api.h`` declares, so include it in only one file of the program:

.. literalinclude:: ../examples/c_api/quill_c_api.cpp
   :language: cpp
   :linenos:

C++ code should keep using the :doc:`C++ macros <logging_macros>`, which are faster and also take C++ types, such as
``std::string``.

Building
--------

Compile the C++ file together with your C files, and link ``quill::quill`` as in any program that
:doc:`uses Quill <installing>`:

.. code:: cmake

   cmake_minimum_required(VERSION 3.12)
   project(my_project C CXX)

   set(CMAKE_C_STANDARD 11) # the default of MSVC is older

   find_package(quill REQUIRED)

   # quill_c_api.cpp is the C++ file that includes quill/c/c_api_impl.h
   add_executable(my_project simple_logger.c quill_c_api.cpp)
   target_link_libraries(my_project PRIVATE quill::quill)

CMake compiles the ``.c`` files with the C compiler and the ``.cpp`` file with the C++ compiler, and links them
together. Without CMake:

.. code:: shell

   gcc -std=c11 -c simple_logger.c
   g++ -std=c++17 -c quill_c_api.cpp
   g++ simple_logger.o quill_c_api.o -pthread -o my_project

Log Statements
--------------

``QUILL_LOG_TRACE_L3`` to ``QUILL_LOG_CRITICAL`` log at a level, and ``QUILL_LOG_DYNAMIC`` at one that is known only at
run time. As in C++, the format string is a literal in the {fmt} syntax and can have
:ref:`named placeholders <logging_macros:named placeholders>`. The arguments are copied, strings included, and they are
evaluated only when the logger logs the level.

Different from C++:

- A statement has up to 16 arguments: numbers, enumerations, ``bool``, ``char``, ``char`` strings and ``void``
  pointers. Another type, such as a struct, does not compile. Cast a bit-field that is wider than ``int``.
- A missing argument is found only at run time, as :ref:`other errors in a format string
  <faq:what happens if my format string is invalid?>` are: it prints ``[Could not format log statement ...]``, or ends
  the program when the C++ file is compiled with ``QUILL_NO_EXCEPTIONS``.
- ``'x'`` and ``true`` are of type ``int`` in C11 and print ``120`` and ``1``. Write ``(char)'x'`` and ``(bool)true``.
- A ``long double`` is logged as a ``double``.
- MSVC before Visual Studio 2022 17.14 prints an ``int8_t`` as a character. Cast it to ``int``.
- Options of the C++ macros, such as ``QUILL_COMPILE_ACTIVE_LOG_LEVEL`` and ``QUILL_DISABLE_FILE_INFO``, have no effect.

Loggers
-------

``quill_simple_logger()`` starts the backend and returns a logger that writes to the console or to a file. Get a logger
once and keep the pointer: every thread can use it until the program ends or C++ code removes the logger. A ``NULL``
logger logs nothing.

A macro of your own can leave out the logger:

.. code:: c

   #define APP_LOG_INFO(...) QUILL_LOG_INFO(app_logger, __VA_ARGS__)

Custom Loggers
--------------

For other :doc:`sinks <sink_types>`, more than one sink or another :doc:`pattern <formatters>`, create the logger in
C++, where all of Quill is available. Do it in a function with ``extern "C"``, so that C code can call it:

.. literalinclude:: ../examples/c_api/init_logging.cpp
   :language: cpp
   :linenos:

This file includes ``quill/c/c_api_impl.h``, so it takes the place of ``quill_c_api.cpp`` in your program. An exception
must not leave the function, as C code cannot catch it. Catch it there if the program should run on without the logger,
e.g. when a file cannot be opened.

Create the logger with ``quill::Frontend``, as here. The C API uses the default :doc:`frontend options
<frontend_options>`: it cannot log with a logger that has others, or in a thread whose C++ code logs with such a logger.

The C code declares the function, calls it once, and gets the logger by its name:

.. literalinclude:: ../examples/c_api/custom_logger.c
   :language: c
   :linenos:

The same way works for what the C API does not have, such as the :doc:`MDC <mdc>` or :doc:`backtrace logging
<backtrace_logging>`: write an ``extern "C"`` function that uses it, and call the function from C. A ``quill_logger*``
points to a ``quill::Logger``, and ``reinterpret_cast`` converts one pointer to the other.

Shared Libraries and Other Languages
------------------------------------

To log from a plugin, or from another language that can call C functions, compile the C++ file to a shared library:

.. code:: cmake

   add_library(quill_c_api SHARED quill_c_api.cpp)
   target_link_libraries(quill_c_api PUBLIC quill::quill)
   target_compile_definitions(quill_c_api PRIVATE QUILL_DLL_EXPORT) # exports the functions on Windows

To export a function of your own too, such as ``init_logging()``, declare it with ``extern "C" QUILL_EXPORT``.

Other languages do not have the macros. They call :cpp:func:`quill_log` with an array of :cpp:struct:`quill_arg`, as the
example for :doc:`Python <python>` does. Only the arguments are copied, so a text that the other language formats itself
is best passed as the argument of ``"{}"``.

Call :cpp:func:`quill_stop` before you unload the library, and on Windows also before the program exits. Otherwise
messages can be lost, and the program can crash or hang.

A plugin that logs with a logger of the program must not stop the backend. Instead, each of its threads calls
:cpp:func:`quill_flush_log` after its last message, as the messages refer to the format strings of the plugin. See
:ref:`unloading a shared library <faq:can i unload a shared library or plugin that logs with quill?>`.

Libraries With a C Interface
----------------------------

This is a special case: your shared library logs with Quill and exposes only C functions, and its callers should log
through it rather than set up a Quill of their own, so that the process has one backend and one log.

Other programs do not need it. A C program logs as shown above, and C++ code that is built together with the library
uses the C++ macros, see `examples/shared_library
<https://github.com/odygrd/quill/tree/master/examples/shared_library>`_.

One C++ file of such a library includes ``quill/c/c_api_impl.h``, and the library then exports the C API next to its own
functions. Compile it as in the section above:

.. literalinclude:: ../examples/c_api/mylib.cpp
   :language: cpp
   :linenos:

The callers get the logger of the library by its name:

.. literalinclude:: ../examples/c_api/use_mylib.c
   :language: c
   :linenos:

.. code:: text

   2027-01-01 22:07:20.323511239 [2701846] use_mylib.c:17               LOG_INFO      mylib        Starting 2 jobs
   2027-01-01 22:07:20.323511468 [2701846] mylib.cpp:24                 LOG_INFO      mylib        Running job 1
   2027-01-01 22:07:20.323511485 [2701846] mylib.cpp:24                 LOG_INFO      mylib        Running job 2

They need no C++ compiler, only the library and two headers of Quill: ``quill/c/c_api.h`` and
``quill/core/Attributes.h``.

Reference
---------

.. doxygentypedef:: quill_logger

.. doxygenfunction:: quill_simple_logger

.. doxygenfunction:: quill_get_logger

.. doxygenfunction:: quill_set_log_level

.. doxygenfunction:: quill_flush_log

.. doxygenfunction:: quill_stop

.. doxygenfunction:: quill_should_log

.. doxygenfunction:: quill_log

.. doxygenstruct:: quill_arg
   :members:
   :undoc-members:

.. doxygenenum:: quill_arg_type

.. doxygenenum:: quill_log_level
