.. title:: C API

.. meta::
   :description: Log from C code with Quill, the C++ logging library: typed arguments and {fmt} format strings in C11, the same loggers, sinks and backend, also for plugins and other languages.

C API
=====

``quill/c_api.h`` logs from C11 code, through the same loggers, sinks and backend as C++:

.. literalinclude:: ../examples/c_api/simple_logger.c
   :language: c
   :linenos:

A C file only needs ``quill/c_api.h``. That header has its own C versions of the ``QUILL_LOG_*`` macros, including its
own ``QUILL_LOG_DYNAMIC``. They share their names with the macros in ``quill/LogMacros.h`` but are separate code.

Quill itself is C++, so the program also needs one C++ file that includes ``quill/c_api_impl.h``. That header defines the
functions that ``quill/c_api.h`` declares, so include it in only one file of the program:

.. literalinclude:: ../examples/c_api/quill_c_api.cpp
   :language: cpp
   :linenos:

C++ code should keep using the :doc:`C++ macros <logging_macros>`, which are faster and check the format string at
compile time.

Building
--------

Compile the C++ file together with your C files, and link ``quill::quill`` as in any program that uses Quill:

.. code:: cmake

   project(my_project C CXX)

   set(CMAKE_C_STANDARD 11) # the default of MSVC is older

   find_package(quill REQUIRED)

   # quill_c_api.cpp is the C++ file that includes quill/c_api_impl.h
   add_executable(my_project simple_logger.c quill_c_api.cpp)
   target_link_libraries(my_project PRIVATE quill::quill)

Log Statements
--------------

``QUILL_LOG_TRACE_L3`` to ``QUILL_LOG_CRITICAL`` log at a level, and ``QUILL_LOG_DYNAMIC`` at one that is known only at
run time. As in C++, the format string is a literal in the {fmt} syntax and can have
:ref:`named placeholders <logging_macros:named placeholders>`. The arguments are copied, strings included, and they are
evaluated only when the logger logs the level.

Different from C++:

- A statement has up to 16 arguments: numbers, ``bool``, ``char``, strings and ``void`` pointers. Another type, such as a
  struct, does not compile. Cast a bit-field to its type, as in C++.
- The format string is checked at run time: a wrong one prints ``[Could not format log statement ...]``.
- ``'x'`` and ``true`` are of type ``int`` in C11 and print ``120`` and ``1``. Write ``(char)'x'`` and ``(bool)true``.
- A ``long double`` is logged as a ``double``.
- MSVC before Visual Studio 2022 17.14 prints an ``int8_t`` as a character. Cast it to ``int``.

Loggers
-------

``quill_simple_logger()`` starts the backend and returns a logger that writes to the console or to a file, with the
default pattern.

Custom Loggers
--------------

For other :doc:`sinks <sink_types>`, more than one sink or another :doc:`pattern <formatters>`, create the logger in
C++, where all of Quill is available. Do it in a function with ``extern "C"``, so that C code can call it:

.. literalinclude:: ../examples/c_api/init_logging.cpp
   :language: cpp
   :linenos:

This file includes ``quill/c_api_impl.h``, so it takes the place of ``quill_c_api.cpp`` in your program.

The C code declares the function, calls it once, and gets the logger by its name:

.. literalinclude:: ../examples/c_api/custom_logger.c
   :language: c
   :linenos:

The same way works for what the C API does not have, such as the :doc:`MDC <mdc>` or :doc:`backtrace logging
<backtrace_logging>`: write an ``extern "C"`` function that uses it, and call the function from C.

Shared Libraries and Other Languages
------------------------------------

To log from a plugin, or from another language that can call C functions, compile the C++ file to a shared library:

.. code:: cmake

   add_library(quill_c_api SHARED quill_c_api.cpp)
   target_link_libraries(quill_c_api PUBLIC quill::quill)
   target_compile_definitions(quill_c_api PRIVATE QUILL_DLL_EXPORT) # exports the functions on Windows

Other languages do not have the macros. They call :cpp:func:`quill_log` with an array of :cpp:struct:`quill_arg`, as
`log_from_python.py <https://github.com/odygrd/quill/blob/master/examples/c_api/log_from_python.py>`_ does. Only the
arguments are copied, so a text that the other language formats itself is best passed as the argument of ``"{}"``.

Call :cpp:func:`quill_stop` before you unload the library, and on Windows also before the program exits. Otherwise
messages can be lost, and the exit can hang.

Reference
---------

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
