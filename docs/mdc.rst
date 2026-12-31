.. title:: Mapped Diagnostic Context

.. meta::
   :description: Attach request, user or session IDs to every later log line of a C++ thread with Quill's mapped diagnostic context (MDC), and print them with %(mdc).

Mapped Diagnostic Context (MDC)
===============================

Use mapped diagnostic context (MDC) to attach request, user, tenant, shard or session IDs to a thread's
subsequent log lines. Capture fields while the variables are in scope. They persist until replaced,
erased or cleared.

Displaying MDC
--------------

The default pattern and the patterns used by ``simple_logger()`` and ``simple_logger_with_signal_handler()``
end with ``%(message)%(mdc)``. With fields set, ``%(mdc)`` supplies its own leading space and brackets,
for example ``" [request_id: 42, user: alice]"``. With no fields it expands to an empty string.
Omit extra brackets around it in custom patterns. A line break in a value is written as ``\n`` or ``\r``.

:doc:`JSON logs <json_logging>` have the fields as a nested object, ``"mdc":{"request_id":"42","user":"alice"}``, whose
key ``JsonSinkConfig::set_mdc_key()`` renames. The :ref:`logfmt sinks <sink_types:logfmtfilesink/logfmtconsolesink>`
write each field as a key of its own, after the named arguments. Custom sinks can read ``record.mdc_fields`` during the
callback.

Basic Example
-------------

.. literalinclude:: snippets/quill_docs_example_mdc.cpp
   :language: cpp
   :linenos:

`examples/mdc_logging.cpp <https://github.com/odygrd/quill/blob/master/examples/mdc_logging.cpp>`_ shows a
custom pattern and several loggers sharing context. The basic example produces output like this.

.. code-block:: shell

   2027-01-12 12:34:56.123456789 app request started [request_id: 42, user: alice]
   2027-01-12 12:34:56.123456790 db querying database [request_id: 42, user: alice]
   2027-01-12 12:34:56.123456791 app user removed from context [request_id: 42]
   2027-01-12 12:34:56.123456792 db request finished

Updating the Context
--------------------

- ``logger->set_mdc("request_id", 42, "user", "alice");`` sets or replaces one or more fields.
- ``logger->erase_mdc("user", "tenant");`` removes one or more fields.
- ``logger->clear_mdc();`` clears the whole MDC for the current thread.

Scoped Context
--------------

Use ``scoped_mdc()`` on a worker that handles successive requests. Keep the guard in a local variable.
Leaving the scope restores all the thread's previous fields, including values replaced by nested scopes.

.. code-block:: cpp

   {
     auto request = logger->scoped_mdc("request_id", id, "user", user);
     LOG_INFO(logger, "Processing request");
   }

Destroy guards in reverse order on the same thread, before removing the logger. Entry and exit each
queue one control event, with the same full-queue rules as ``set_mdc()``. Keep the backend running
until the guard is destroyed: without it, a full dropping queue cannot restore the fields.

In a sink or another backend callback, add the values to the message instead. A full bounded queue cannot restore
the fields there, and with :ref:`synchronous logging <backend_options:synchronous logging>` they are the fields of the
thread that logs, so they would stay on its next messages.

Hot-Path Cost
-------------

Each ``set_mdc()``, ``erase_mdc()`` or ``clear_mdc()`` queues one control event. The backend keeps the current
fields per producer thread, so later log calls do not re-encode them.

Updating Values
---------------

MDC copies its values. After changing a source variable, call ``set_mdc()`` again to update the stored value.

.. code-block:: cpp

   int request_id = 42;
   logger->set_mdc("request_id", request_id);

   ++request_id;
   LOG_INFO(logger, "still prints request_id: 42");

   logger->set_mdc("request_id", request_id);
   LOG_INFO(logger, "now prints request_id: 43");

MDC Is Per Thread
-----------------

All loggers on a thread see its MDC. Other threads start with empty context and retain their own fields
when one thread clears its map.

A task that a thread pool runs therefore logs without the fields of the thread that created it. Pass it the values
and set them in the task:

.. code-block:: cpp

   thread_pool.submit(
     [logger, request_id]
     {
       auto request = logger->scoped_mdc("request_id", request_id);
       LOG_INFO(logger, "Resizing the image");
     });

When the backend fails to apply a ``set_mdc()`` or ``erase_mdc()`` call, for example because a value's
formatter throws or memory runs out, it reports the error through ``BackendOptions::error_notifier`` and does
not apply the call again.

Customizing the Rendered Block
------------------------------

``BackendOptions::mdc_format`` sets the global rendering of ``%(mdc)``: a ``quill::MdcFormat`` with the
``prefix``, the ``key_value_separator`` between a key and its value, the ``field_separator`` between fields and the
``suffix``. Each string is written as it is and can be empty. The default renders
``" [request_id: 42, user: alice]"``.

.. code-block:: cpp

   #include "quill/Backend.h"

   quill::BackendOptions backend_options;
   backend_options.mdc_format.prefix = " <";
   backend_options.mdc_format.key_value_separator = " = ";
   backend_options.mdc_format.field_separator = " | ";
   backend_options.mdc_format.suffix = ">";
   quill::Backend::start(backend_options);

This format produces the following block.

.. code-block:: text

   <request_id = 42 | user = alice>
