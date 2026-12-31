.. title:: Backtrace Logging

.. meta::
   :description: Keep recent debug messages in a ring buffer and write them when an error is logged, or on demand, with Quill's C++ backtrace logging.

Backtrace Logging
=================

Keep recent low-level messages in a ring buffer to see what led up to an error.
:cpp:func:`LoggerImpl::init_backtrace` takes a capacity and an optional severity that triggers output.
Use ``LogLevel::Error`` to flush on errors and above, or keep the default ``LogLevel::None`` and call
:cpp:func:`LoggerImpl::flush_backtrace` for on-demand output.

Calling ``init_backtrace()`` again changes both settings in queue order. An earlier error uses the
previous threshold even if it is still queued. A change of capacity clears the ring.

The frontend enqueues backtrace records and the backend stores them in the ring with their original
timestamps. Flushing later can put those timestamps out of order, even with
:cpp:member:`BackendOptions::ensure_monotonic_output_timestamps` enabled.

Flushed records have the level ``Backtrace``, above ``Critical``, so a sink with the level filter ``Error`` writes them
too.

Store messages in the ring buffer and display them when ``LOG_ERROR`` is logged
-------------------------------------------------------------------------------

.. literalinclude:: snippets/quill_docs_example_backtrace_logging_1.cpp
   :language: cpp
   :linenos:

Store messages in the ring buffer and display them on demand
------------------------------------------------------------

.. literalinclude:: snippets/quill_docs_example_backtrace_logging_2.cpp
   :language: cpp
   :linenos:
