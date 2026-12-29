.. title:: Filters

.. meta::
   :description: Route C++ log records per sink with Quill filters: keep or drop records by level, content or custom criteria before the backend thread writes them.

Filters
=======

Attach one or more :cpp:class:`Filter` objects to a :cpp:class:`Sink` to route messages by level, content or
custom criteria. By default, each sink receives all messages its logger accepts.

The backend evaluates the filters before writing. The first one that returns ``false`` discards the record for that
sink, so all of them must return ``true`` for the sink to receive it. A filter that throws has the exception reported
through ``BackendOptions::error_notifier``, and that sink skips the record. An override declared ``noexcept`` still
ends the program when it throws.

Filtering Logs with the Built-In Filter
---------------------------------------

.. literalinclude:: snippets/quill_docs_example_filter.cpp
   :language: cpp
   :linenos:

Creating a Custom Log Filter
----------------------------

This filter drops a message with the same text and level as the one before it.

.. literalinclude:: ../examples/user_defined_filter.cpp
   :language: cpp
   :linenos:
