.. title:: Debugging with Quill

.. meta::
   :description: Debug C++ programs that log with Quill: see each log line while stepping in GDB or LLDB, step over the log macros, fail a test on a bad format string, and keep the last lines when AddressSanitizer ends the program.

Debugging with Quill
====================

The backend thread writes a log line shortly after the call. A debugger that stops the program, or a sanitizer that
ends it, can come before that.

See Each Line While Stepping
----------------------------

Start the backend in synchronous mode, so that each log call writes its line before it returns:

.. code-block:: cpp

    quill::BackendOptions options;
    options.synchronous = true;
    quill::Backend::start(options);

See :ref:`backend_options:synchronous logging`.

Step Over Quill
---------------

To step into ``compute()`` in ``LOG_INFO(logger, "Result {}", compute(value))``, but not into Quill or the standard
library, add to ``~/.gdbinit`` for GDB:

.. code-block:: text

    skip -rfu ^quill::
    skip -rfu ^std::

or to ``~/.lldbinit`` for LLDB:

.. code-block:: text

    settings set target.process.thread.step-avoid-regexp ^(std|quill)::

Fail a Test on a Bad Format String
----------------------------------

The compiler finds only some mistakes in a format string, see
:ref:`the FAQ <faq:what happens if my format string is invalid?>`. The backend finds the rest when the log statement
runs, and by default prints them to ``stderr``, also when the program logs only to a file. This CTest rule makes a test
that would pass fail when it prints one:

.. code-block:: cmake

    set_property(TEST my_test APPEND PROPERTY FAIL_REGULAR_EXPRESSION "Could not format log statement")

Keep the Last Lines With Sanitizers
-----------------------------------

AddressSanitizer ends the program after its report, and so does UndefinedBehaviorSanitizer with
``-fno-sanitize-recover``. The lines still in the queue, which lead up to the error, are then lost. With GCC and Clang,
let the sanitizer write them first:

.. code-block:: cpp

    #include <sanitizer/common_interface_defs.h>

    // After Backend::start(), in builds with a sanitizer
    __sanitizer_set_death_callback([]() { quill::Backend::flush_from_signal_handler(); });

Set the callback also when you use Quill's :ref:`signal handler <overview:handling application crashes>`. The handler
runs for a crash such as a null pointer access, but may not run for an error that the sanitizer finds itself, such as a
use after free.

**Do not set the callback with ThreadSanitizer.** The program continues after a report, so it does not need it. With
``halt_on_error=1`` it ends after the first report, but blocks the other threads during the callback, also the backend
thread, so the program would hang. To see the last lines there, log in synchronous mode, although its lock can hide a
race between two threads that log.
