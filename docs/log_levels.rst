.. title:: Log Levels

.. meta::
   :description: Control C++ log levels in Quill at run time per logger, from the QUILL_LOG_LEVEL environment variable, or compile the low levels out of the binary.

Log Levels
==========

Set a runtime threshold for each logger, or compile low-severity macros out of the application when their
level will never be needed.

Runtime Log Level Control
-------------------------

``Logger::set_log_level()`` sets the lowest severity the logger processes. The default, ``LogLevel::Info``,
admits Info, Notice, Warning, Error and Critical.

.. code-block:: cpp

   // Set the log level to display all log messages
   logger->set_log_level(quill::LogLevel::TraceL3);

Change the threshold at any time, for example from a command-line argument or a configuration file with
``quill::log_level_from_string("debug")``, or from application code. ``quill::Frontend::set_log_level()`` sets it for
every logger, and for the loggers created later, but not for those of the binary and CSV writers:

.. code-block:: cpp

   quill::Frontend::set_log_level(quill::LogLevel::Debug);

With ``FrontendOptions::check_runtime_log_level`` enabled, the default, ``LogLevel::None`` suppresses text and
binary writes on that logger. Every other level admits binary records.

Setting the Log Level from the Environment
-------------------------------------------

``QUILL_LOG_LEVEL`` overrides the default at logger creation, until ``Frontend::set_log_level()`` is called.
Existing loggers keep their levels. You can still change them with ``set_log_level()``.

.. code-block:: shell

   # Every logger
   QUILL_LOG_LEVEL=debug ./my_application

   # The logger named "net" at debug, the others at warning
   QUILL_LOG_LEVEL=warning,net=debug ./my_application

The accepted, case-insensitive values are ``tracel3``/``trace_l3``/``trace``, ``tracel2``/``trace_l2``,
``tracel1``/``trace_l1``, ``debug``, ``info``, ``notice``, ``warning``/``warn``, ``error``/``err``, ``critical`` and
``none``/``off``. The internal ``backtrace`` level is rejected. Logger names must match exactly.

An invalid value throws ``QuillError`` naming the variable when a logger is created. Creation registers
nothing and can be retried after correcting the environment. ``QUILL_NO_EXCEPTIONS`` builds take the fatal
error path.

Compile-Time Log Level Control
------------------------------

``QUILL_COMPILE_ACTIVE_LOG_LEVEL`` removes level-specific macros below the selected severity, including their
argument evaluation and runtime level checks.

.. code-block:: cpp

   // Define before including LogMacros.h
   #define QUILL_COMPILE_ACTIVE_LOG_LEVEL QUILL_COMPILE_ACTIVE_LOG_LEVEL_INFO
   #include <quill/LogMacros.h>

   // Or set via CMake
   add_compile_definitions(QUILL_COMPILE_ACTIVE_LOG_LEVEL=QUILL_COMPILE_ACTIVE_LOG_LEVEL_INFO)

The default value, ``-1``, includes all levels. Rebuild to change the cutoff. Compilers can warn that a variable used
only in a removed statement is unused: declare it ``[[maybe_unused]]``.
See :ref:`logging_macros:compile-time log level filtering` for compiler flags.

Interaction Between Runtime and Compile-Time Controls
-----------------------------------------------------

A runtime threshold can narrow the levels compiled in. Lowering it cannot restore an omitted macro.

To let the build control which named log macros run, set
``static constexpr bool check_runtime_log_level = false;`` in your :doc:`frontend_options`.
For text logging, this flag applies only to the severity macros that ``QUILL_COMPILE_ACTIVE_LOG_LEVEL``
can compile out. With an ``INFO`` cutoff, ``LOG_DEBUG`` disappears and ``LOG_INFO`` can enqueue even
when the logger is set to ``None``. On the same logger, ``quill::info()`` skips its record because all
:doc:`macro-free functions <macro_free_mode>` check the logger's log level. Binary writes also skip
the check when the option is ``false``. ``get_log_level()`` still returns the level set with
``set_log_level()``, and ``should_log_statement()`` still compares against it.

Two kinds of text macros always check the logger's log level.

- ``LOG_DYNAMIC`` and the runtime-metadata macros compare the supplied severity with the
  logger's level. They skip ``LogLevel::None`` and out-of-range severities.
- ``LOG_BACKTRACE`` buffers records after ``init_backtrace()`` at every logger level except ``None``.

Sink-level filters still apply on the backend.

Available Log Levels
--------------------

The levels, from most to least verbose, are ``TRACE_L3``, ``TRACE_L2``, ``TRACE_L1``, ``DEBUG``, ``INFO``,
``NOTICE``, ``WARNING``, ``ERROR`` and ``CRITICAL``. Quill's trace numbering makes L3 the most detailed.

Level-specific macros encode severity in their name, e.g. ``LOG_DEBUG`` or ``LOG_INFO``. Use ``LOG_DYNAMIC``
when the level comes from a function argument or a runtime calculation.

.. code-block:: cpp

   LOG_DYNAMIC(logger, quill::LogLevel::Info, "This log level is determined at runtime");

Selecting severity at runtime adds a small cost compared with a fixed-level macro.
