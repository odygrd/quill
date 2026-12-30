.. title:: CSV Writing

.. meta::
   :description: Write CSV files asynchronously from C++ with Quill's CsvWriter: the calling thread submits the fields of a row, the backend thread formats and writes them.

CSV Writing
===========

Use :cpp:class:`CsvWriter` to write rows alongside ordinary logs. The caller submits fields and the backend
formats and writes them.

**Queue acceptance.** ``append_row()`` and ``write_header()`` return ``true`` when the queue accepts the record. A
dropped record returns ``false``, as does a row skipped after ``disable()``. The file is written later, unless the
backend is :ref:`synchronous <backend_options:synchronous logging>`.

**Files and headers.** The default mode appends, preserving existing rows. A writer created by filename
uses ``FileSinkConfig::set_file_header()`` so each new or rotated file gets one header and a non-empty file
gets no duplicate. Pass ``'w'`` or a ``FileSinkConfig`` with ``set_open_mode('w')`` to truncate.

**Sharing.** Writers for the same filename share the sink. With the same schema they can be created in any
order using default header settings. The first writer sets the sink's header. Requesting a different or
previously disabled header throws ``QuillError``. Writers given a sink emit their own header row, so pass
``should_write_header=false`` to all but one, or share a single writer.

**Frontend options.** The second template argument is the :doc:`FrontendOptions <frontend_options>` type of the
threads that use the writer: ``quill::FrontendOptions``, or your own type.

**Closing.** Finish submitting rows before calling :cpp:func:`CsvWriter::close`. Call it while the backend
runs for deterministic logger removal. The destructor only requests the cleanup and does not wait for it, but
with synchronous logging it can run the sinks on the calling thread. A shared file closes when its last sink
owner releases it.

CSV Writing To File
-------------------

.. literalinclude:: ../examples/csv_writing.cpp
   :language: cpp
   :linenos:

``orders.csv`` after the first run. Later runs append rows.

.. code-block:: shell

    order_id,symbol,quantity,price,side
    13212123,AAPL,100,210.32,BUY
    132121123,META,300,478.32,SELL
    13212123,AAPL,120,210.42,BUY

Field Escaping
--------------

CSV fields are written verbatim. For strings that can contain commas, double quotes or line breaks, use
``quill::utility::csv_escape_field()`` from ``quill/Utility.h``. It applies RFC 4180 quoting and leaves the
contents of ordinary fields unchanged.

.. code-block:: cpp

    csv_writer.append_row(13212123, quill::utility::csv_escape_field("A,B \"C\""), 100, 210.32, "BUY");

.. note:: The helper returns a new ``std::string``. On a hot path call it only for fields that can need quoting.

CSV Writing To Existing Sink
----------------------------
A writer given a sink queues the automatic header like a row, so a full dropping queue can discard it.
To check the result, pass ``should_write_header=false`` and call ``write_header()`` before submitting rows.
When sharing the sink, do this on one writer and disable automatic headers on all of them.

.. literalinclude:: snippets/quill_docs_example_csv_writer.cpp
   :language: cpp
   :linenos:
