.. title:: API Reference

.. meta::
   :description: Reference of Quill's public C++ API: Backend, Frontend, Logger, BackendOptions, FrontendOptions, sinks, filters, codecs and the other classes and functions.

User's API
==========

Look up public options, aliases, classes and sinks here. For usage examples, see the :doc:`guides` and
:doc:`recipes`. To link ``quill::`` types from downstream Doxygen documentation, use the published tag file.

.. code-block:: ini

   TAGFILES = https://quillcpp.readthedocs.io/en/latest/quill.tag=https://quillcpp.readthedocs.io/en/latest/

.. contents:: On this page
   :local:
   :depth: 1
   :backlinks: none
   :class: quill-page-index

Backend Options
---------------

.. doxygenstruct:: BackendOptions
   :members:

.. doxygenstruct:: MdcFormat
   :members:
   :undoc-members:

Backend Class
-------------

.. doxygenclass:: Backend
   :members:

BackendTscClock Class
---------------------

.. doxygenclass:: BackendTscClock
   :members:

ClockSource Class
-----------------

.. doxygenclass:: ClockSource
   :members:

UserClockSource Class
---------------------

.. doxygenclass:: UserClockSource
   :members:

Timestamp Types
---------------

.. doxygenenum:: TimestampType

SignalHandler Options
---------------------

.. doxygenstruct:: SignalHandlerOptions
   :members:

Frontend Options
----------------

.. doxygenstruct:: FrontendOptions
   :members:

Frontend Class
--------------

.. doxygenclass:: FrontendImpl
   :members:

Frontend Alias
--------------

.. doxygentypedef:: Frontend

MetricLabel Struct
------------------

.. doxygenstruct:: MetricLabel
   :members:
   :undoc-members:

MetricLabelView Struct
----------------------

.. doxygenstruct:: MetricLabelView
   :members:
   :undoc-members:

MetricMetadata Class
--------------------

.. doxygenclass:: MetricMetadata
   :members:

Log Levels
----------

.. doxygenenum:: LogLevel

.. doxygenfunction:: log_level_from_string

Tags Struct
-----------

.. doxygenstruct:: Tags
   :members:

LoggerImpl Class
----------------

.. doxygenclass:: LoggerImpl
   :members:

Logger Alias
------------

.. doxygentypedef:: Logger

PatternFormatter Class
----------------------

.. doxygenclass:: PatternFormatter
   :members:

Pattern Formatter Options
-------------------------

.. doxygenstruct:: PatternFormatterOptions
   :members:

Sink Class
----------

.. doxygenclass:: Sink
   :members:

Sink Flush Reasons
------------------

.. doxygenenum:: SinkFlushReason

LogRecord Struct
----------------

.. doxygenstruct:: LogRecord
   :members:
   :undoc-members:

MetricRecord Struct
-------------------

.. doxygenstruct:: MetricRecord
   :members:
   :undoc-members:

BinaryRecord Struct
-------------------

.. doxygenstruct:: BinaryRecord
   :members:
   :undoc-members:

Filter Class
------------

.. doxygenclass:: Filter
   :members:

FileSinkConfig Class
--------------------

.. doxygenclass:: FileSinkConfig
   :members:

BinaryRecordFraming Enum
------------------------

.. doxygenenum:: BinaryRecordFraming

FileSink Class
--------------------

.. doxygenclass:: FileSink
   :members:

File Event Types
----------------

.. doxygentypedef:: FileEventNotifierHandle

.. doxygenstruct:: FileEventNotifier
   :members:
   :undoc-members:

RotatingSink Class
----------------------------

.. doxygenclass:: RotatingSink
   :members:

RotatingFileSinkConfig Class
----------------------------

.. doxygenclass:: RotatingFileSinkConfig
   :members:

RotatingFileSink Alias
----------------------

.. doxygentypedef:: RotatingFileSink

CompactFileSink Class
---------------------

.. doxygenclass:: CompactFileSink
   :members:

RotatingCompactFileSink Alias
-----------------------------

.. doxygentypedef:: RotatingCompactFileSink

CompactLogReader Class
----------------------

.. doxygenclass:: CompactLogReader
   :members:

JsonSinkConfig Class
--------------------

.. doxygenclass:: JsonSinkConfig
   :members:

JsonFileSink Class
------------------

.. doxygenclass:: JsonFileSink
   :members:

RotatingJsonFileSink Alias
--------------------------

.. doxygentypedef:: RotatingJsonFileSink

JsonConsoleSink Class
---------------------

.. doxygenclass:: JsonConsoleSink
   :members:

LogfmtFileSink Class
--------------------

.. doxygenclass:: LogfmtFileSink
   :members:

LogfmtConsoleSink Class
-----------------------

.. doxygenclass:: LogfmtConsoleSink
   :members:

StreamSink Class
----------------

.. doxygenclass:: StreamSink
   :members:

ConsoleSinkConfig Class
-----------------------

.. doxygenclass:: ConsoleSinkConfig
   :members:

ConsoleSink Class
-----------------

.. doxygenclass:: ConsoleSink
   :members:

AndroidSinkConfig Class
-----------------------

.. doxygenclass:: AndroidSinkConfig
   :members:

AndroidSink Class
-----------------

.. doxygenclass:: AndroidSink
   :members:

NullSink Class
--------------

.. doxygenclass:: NullSink
   :members:

SyslogSink Class
----------------

.. doxygenclass:: SyslogSink
   :members:

SyslogSinkConfig Class
----------------------

.. doxygenclass:: SyslogSinkConfig
   :members:

SystemdSink Class
-----------------

.. doxygenclass:: SystemdSink
   :members:

SystemdSinkConfig Class
-----------------------

.. doxygenclass:: SystemdSinkConfig
   :members:

QtSink Class
------------

.. doxygenclass:: QtSink
   :members:

QtSinkConfig Class
------------------

.. doxygenclass:: QtSinkConfig
   :members:

QtLogLine Struct
----------------

.. doxygenstruct:: QtLogLine
   :members:
   :undoc-members:

WindowsDebuggerSink Class
-------------------------

.. doxygenclass:: WindowsDebuggerSink
   :members:

WindowsDebuggerSinkConfig Class
-------------------------------

.. doxygenclass:: WindowsDebuggerSinkConfig
   :members:

WindowsEventLogSink Class
-------------------------

.. doxygenclass:: WindowsEventLogSink
   :members:

WindowsEventLogSinkConfig Class
-------------------------------

.. doxygenclass:: WindowsEventLogSinkConfig
   :members:

PrometheusSink Class
--------------------

Optional sink for exporting Quill metric samples through ``prometheus-cpp``.

.. doxygenclass:: PrometheusSink
   :members: PrometheusSink, registry, exposer, exposer_scrape_endpoint, exposer_listening_ports, has_metric, register_counter, register_gauge, register_histogram, register_summary, register_counter_family, register_gauge_family, register_histogram_family, register_summary_family, linear_buckets, exponential_buckets, unregister_metric

PrometheusSink::ExposerConfiguration Struct
-------------------------------------------

.. doxygenstruct:: PrometheusSink::ExposerConfiguration
   :members:
   :undoc-members:

PrometheusSink::SummaryQuantile Struct
--------------------------------------

.. doxygenstruct:: PrometheusSink::SummaryQuantile
   :members:
   :undoc-members:

PrometheusSink::GaugeUpdateMode Enum
------------------------------------

.. doxygenenum:: PrometheusSink::GaugeUpdateMode

ManualBackendWorker Class
-------------------------

.. doxygenclass:: ManualBackendWorker
   :members:

CsvWriter Class
---------------

.. doxygenclass:: CsvWriter
   :members:

BinaryWriter Class
------------------

.. doxygenclass:: BinaryWriter
   :members:

PcapWriter Class
----------------

.. doxygenclass:: PcapWriter
   :members:
