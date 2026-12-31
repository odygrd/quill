.. title:: Sinks

.. meta::
   :description: Quill sinks send C++ logs and metrics to files, the console and other destinations: configure and share sinks, route records to several, change the output at run time, or write your own.

Sinks
=====

A :cpp:class:`Sink` sends logs, metrics or both to one destination, such as a file, console, database or
metrics service. Attach one or more sinks when creating a :doc:`logger <loggers>`; sinks cannot be added to it later,
but :ref:`a sink can change where it writes <sinks:changing the output at run time>`. The central ``SinkManager``
registers sinks so loggers can share them.

- :cpp:func:`FrontendImpl::create_sink` creates a sink and throws ``QuillError`` on a duplicate name.
- :cpp:func:`FrontendImpl::create_or_get_sink` returns a compatible existing sink and ignores new constructor
  arguments, or creates it if absent. With RTTI, an incompatible type throws ``QuillError``. Without RTTI,
  request each name only with its original type or a compatible base.
- :cpp:func:`FrontendImpl::get_sink` retrieves a sink by name and throws ``QuillError`` if absent.

File sinks are shared by normalized configured path. When appending a date or time to the filename,
use the same base path everywhere or share the returned sink. Opening the generated filename first
and then using the base path with a suffix can open the file twice and truncate it in write mode.

On POSIX a symbolic link and its target share the same sink,
even when concurrent callers are creating the target. File I/O uses the configured path. A rotating sink with
rotation configured cannot be created through a link to its file, see
:ref:`RotatingFileSink <sink_types:rotatingfilesink>`, but once created it is also found through the link.

.. warning::

   A sink name is reserved during construction. A ``FileEventNotifier`` construction callback that calls
   ``create_sink`` or ``create_or_get_sink`` for that name or an alias of the same file waits for itself.
   It may create a sink for a different file.

In ``QUILL_NO_EXCEPTIONS`` builds, conditions that throw ``QuillError`` usually invoke Quill's fatal error path.
I/O failures of a file, stream, systemd or Event Log sink (such as a full disk or a failed reopen) still go to
``BackendOptions::error_notifier``, and the worker continues. A file sink destroyed on another thread, including
at process exit, gives up records it cannot write.

Configuring Sinks
-----------------

Pass options such as ``FileSinkConfig`` or ``SyslogSinkConfig`` as extra arguments to ``create_sink`` or
``create_or_get_sink``. A lambda can build the configuration inline.

.. code:: cpp

     auto sink = quill::Frontend::create_or_get_sink<quill::SyslogSink>(
       "my_syslog",
       []()
       {
         quill::SyslogSinkConfig cfg;
         cfg.set_identifier("my_app");
         return cfg;
       }());

Sharing Sinks Between Loggers
-----------------------------
Loggers writing to the same file can share one sink. This setup is thread-safe.

.. code:: cpp

     auto file_sink = Frontend::create_or_get_sink<FileSink>(
       filename,
       []()
       {
         FileSinkConfig cfg;
         cfg.set_open_mode('w');
         return cfg;
       }(),
       FileEventNotifier{});

     quill::Logger* logger_a = Frontend::create_or_get_logger("logger_a", file_sink);
     quill::Logger* logger_b = Frontend::create_or_get_logger("logger_b", file_sink);

Customizing the Library with User-Defined Sinks
-----------------------------------------------
Implement ``write_log(LogRecord const&)`` and ``flush_sink(SinkFlushReason)`` to write to a network service,
database, Parquet file or another target. The worker calls these methods. ``LogRecord`` provides the formatted
message and statement, metadata, thread, logger, level, named arguments and MDC. Its views expire on return.
Copy fields the sink will retain.

The flush reason distinguishes idle flushes, explicit flushes (``logger->flush_log()``), backend shutdown and flushes
after a record, with ``Sink::set_flush_level()`` or :ref:`synchronous logging <backend_options:synchronous logging>`.
Two optional callbacks let the sink handle other record types. Both default to doing nothing.

- ``write_metric(MetricRecord const&)`` receives samples when a logger uses the sink. See :doc:`metrics`
  for Prometheus and custom exporters.
- ``write_binary(BinaryRecord const&)`` receives ``LOG_BINARY`` payloads. Stream and file sinks write the bytes
  verbatim. See :doc:`binary_protocols`.

.. literalinclude:: ../examples/user_defined_sink.cpp
   :language: cpp
   :linenos:

Routing Log Messages to Multiple Sinks
--------------------------------------

These ``FileSink`` examples also work with custom sinks and filters.

1. Use one logger with several sinks, each with its own level. To keep the errors out of the other sink, add a
   :doc:`filter <filters>` to it.

.. code-block:: cpp

   error_sink->set_log_level_filter(quill::LogLevel::Error);
   quill::Logger* logger = quill::Frontend::create_or_get_logger("root", {console_sink, error_sink});

2. Give each log stream its own logger and sink.

.. literalinclude:: snippets/quill_docs_example_multiple_sinks.cpp
   :language: cpp
   :linenos:

3. Use one logger with several sinks, and route messages by tag.

.. literalinclude:: snippets/quill_docs_example_multiple_sinks_tags.cpp
   :language: cpp
   :linenos:

Changing the Output at Run Time
-------------------------------

A sink can pass its records on to another sink and switch to a different one later, for example to write each session
to its own file. All loggers that share it switch together.

.. literalinclude:: snippets/quill_docs_switchable_sink.cpp
   :language: cpp
   :linenos:

- To add an output later, start with a ``quill::NullSink``.
- Set the filters, the level filter and the flush level on the ``SwitchableSink``. Those of the sink behind it are not
  used, and neither is its override pattern.

When all outputs are known at the start, attach each of them and turn off the messages of one with
``sink->set_log_level_filter(quill::LogLevel::None)``.
