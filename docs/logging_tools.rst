.. title:: Integrating with Logging Tools

.. meta::
   :description: Send C++ logs from Quill to Grafana Loki, Elasticsearch, Vector, Fluent Bit, OpenTelemetry, Splunk, Datadog and other logging tools: tested collector configurations for its JSON files, and SQL queries with DuckDB.

Integrating with Logging Tools
==============================

Quill writes JSON that logging tools read without a custom layout. Write it to a file, or to ``stdout`` in a container,
and let the collector of your tool send it on. Quill has no sink for a particular tool and needs none: the collector
handles batching, retries and credentials, and the log stays on disk while the tool is down.

Text for People and JSON for Tools
----------------------------------

A logger can have both. Each log statement then writes a line to read and a record to search, and either sink can be
left out:

.. literalinclude:: snippets/quill_docs_logging_tools.cpp
   :language: cpp
   :linenos:

``app.log``:

.. code-block:: text

   2026-12-27 14:58:25.137922624 [4088878] main.cpp:30                  LOG_INFO      app          GET /users returned 200 in 12.5 ms
   2026-12-27 14:58:25.137923278 [4088878] main.cpp:31                  LOG_WARNING   app          Cache miss for session:42

``app.json``:

.. code-block:: text

   {"timestamp":"2026-12-27T14:58:25.137922624Z","file_name":"main.cpp","line":"30","thread_id":"4088878","logger":"app","level":"INFO","message":"GET /users returned 200 in 12.5 ms","method":"GET","path":"/users","status":200,"duration_ms":12.5}
   {"timestamp":"2026-12-27T14:58:25.137923278Z","file_name":"main.cpp","line":"31","thread_id":"4088878","logger":"app","level":"WARNING","message":"Cache miss for session:42","key":"session:42"}

- Name the arguments, ``{status}`` instead of ``{}``, or use :ref:`LOGJ_ <logging_macros:json logging macros (logj)>`:
  only named arguments become fields that a tool can filter.
- For files that rotate use ``RotatingFileSink`` and ``RotatingJsonFileSink``, see :doc:`sink_types`.
- In a container give ``JsonConsoleSink`` to the logger, whose lines the log collector of the platform reads. It writes to
  ``stdout``, or to ``stderr`` with ``create_or_get_sink<JsonConsoleSink>("json", "stderr")``.

Collectors
----------

.. list-table::
   :header-rows: 1
   :widths: 40 60

   * - Tool
     - What reads the JSON file
   * - Grafana Loki
     - Grafana Alloy
   * - Elasticsearch
     - Filebeat
   * - Vector
     - Vector, which sends it to any of its sinks
   * - OpenSearch, Splunk, Graylog, Kafka, S3
     - Fluent Bit, Fluentd or Vector, or the collector of the tool
   * - A tool that takes OpenTelemetry logs
     - OpenTelemetry Collector
   * - Datadog, AWS CloudWatch, Google Cloud Logging, Azure Monitor
     - The agent of the service

These configurations read ``/var/log/app/app.json`` with the time, level and fields of each record. To try one, start the
collector first and then log more than 1 KB: Filebeat waits until a file has 1024 bytes, and Fluent Bit and the
OpenTelemetry Collector skip what a file has when they start.

.. md-tab-set::

   .. md-tab-item:: Grafana Alloy

      .. code-block:: text

         local.file_match "app" {
           path_targets = [{"__path__" = "/var/log/app/app.json", "job" = "app"}]
         }

         loki.source.file "app" {
           targets    = local.file_match.app.targets
           forward_to = [loki.process.app.receiver]
         }

         loki.process "app" {
           forward_to = [loki.write.loki.receiver]

           stage.json {
             expressions = {timestamp = ""}
           }

           stage.timestamp {
             source = "timestamp"
             format = "RFC3339Nano"
           }
         }

         loki.write "loki" {
           endpoint {
             url = "http://localhost:3100/loki/api/v1/push"
           }
         }

      Loki finds the level by itself. In Grafana, filter by a field and show only the message:

      .. code-block:: text

         {job="app"} | json | status >= 500 | line_format "{{.message}}"

   .. md-tab-item:: Filebeat

      .. code-block:: yaml

         filebeat.inputs:
           - type: filestream
             id: app
             paths: [/var/log/app/app.json]
             parsers:
               - ndjson:
                   target: ""
                   overwrite_keys: true

         processors:
           - timestamp:
               field: timestamp
               layouts: ["2006-01-02T15:04:05.999999999Z"]
           - drop_fields:
               fields: [timestamp]

         output.elasticsearch:
           hosts: ["http://localhost:9200"]

      Elasticsearch stores ``@timestamp`` in milliseconds, and numbers such as ``status`` as numbers.

   .. md-tab-item:: Vector

      .. code-block:: yaml

         sources:
           app:
             type: file
             include: [/var/log/app/app.json]

         transforms:
           app_fields:
             type: remap
             inputs: [app]
             source: |
               . = merge!(., parse_json!(.message))
               .timestamp = parse_timestamp!(.timestamp, "%+")

         sinks:
           out:
             type: console
             inputs: [app_fields]
             encoding:
               codec: json

      Replace the ``console`` sink with the one of your tool.

   .. md-tab-item:: Fluent Bit

      .. code-block:: yaml

         parsers:
           - name: quill
             format: json
             time_key: timestamp
             time_format: "%Y-%m-%dT%H:%M:%S.%LZ"

         pipeline:
           inputs:
             - name: tail
               path: /var/log/app/app.json
               parser: quill
           outputs:
             - name: stdout
               match: "*"
               format: json_lines

      Replace the ``stdout`` output with the one of your tool.

   .. md-tab-item:: OpenTelemetry Collector

      .. code-block:: yaml

         receivers:
           file_log:
             include: [/var/log/app/app.json]
             operators:
               - type: json_parser
                 timestamp:
                   parse_from: attributes.timestamp
                   layout_type: gotime
                   layout: "2006-01-02T15:04:05.999999999Z"
                 severity:
                   parse_from: attributes.level
               - type: move
                 from: attributes.message
                 to: body

         exporters:
           debug:
             verbosity: detailed

         service:
           pipelines:
             logs:
               receivers: [file_log]
               exporters: [debug]

      Replace the ``debug`` exporter with the one of your tool. ``file_log`` is in the ``contrib`` distribution.

Querying a File With SQL
------------------------

`DuckDB <https://duckdb.org>`__ reads a JSON file as a table with a column for each field, without a collector or a
server. This counts the failed requests of the example above by path:

.. code-block:: sql

   SELECT path, count(*) AS errors, avg(duration_ms) AS average_ms
   FROM 'app.json'
   WHERE status >= 500
   GROUP BY path
   ORDER BY errors DESC;

- Read the files of a rotating sink together with ``FROM 'app*.json'``.
- DuckDB finds the columns in the first records of a file. For a field that appears only later, read all of them:
  ``FROM read_json('app.json', sample_size = -1)``.
- For dates and times, convert the text with ``timestamp::TIMESTAMP_NS``.

Linking Logs to Traces
----------------------

If a service is traced, e.g. with OpenTelemetry, add the ids of the current span to its records, to go from a slow trace
to its log. Set them as :doc:`MDC fields <mdc>` on the thread that handles the request, as the hexadecimal text that your
tracing library gives:

.. code-block:: cpp

   auto const trace_scope = logger->scoped_mdc("trace_id", trace_id, "span_id", span_id);

Until the end of the scope each JSON record of the thread has both, also for records that are written after the request
has ended:

.. code-block:: text

   "mdc":{"span_id":"00f067aa0ba902b7","trace_id":"4bf92f3577b34da6a3ce929d0e0e4736"}

The OpenTelemetry Collector makes them the trace of the log record with these lines in the ``json_parser`` above:

.. code-block:: yaml

   trace:
     trace_id:
       parse_from: attributes.mdc.trace_id
     span_id:
       parse_from: attributes.mdc.span_id

MDC fields belong to a thread: set them on each thread that works on the request. End the scope before a coroutine
suspends, as the thread then runs other requests, and start a new one after it resumes.

Advice
------

- **One type for each name.** Give an argument name, e.g. ``{id}``, a number in every log statement or text in every
  one. Elasticsearch takes the type of a field from its first value and can reject records with another. To write
  every value as text, call ``JsonSinkConfig::set_typed_values(false)``.
- **Levels.** Tools know ``DEBUG``, ``INFO``, ``WARNING``, ``ERROR`` and ``CRITICAL``. Some do not know ``NOTICE`` or
  ``TRACE_L1``: name those levels with ``JsonSinkConfig::set_log_level_description()``.
- **Other keys.** If a tool expects another key, rename it with a
  :ref:`JsonSinkConfig <json_logging:keys, level names and timestamps>`. Google Cloud Logging reads the level from
  ``severity``, for example: ``set_log_level_key("severity")``.
- **Text logs.** Collectors also send plain text such as ``app.log``. Each line is then one message, with the time it
  was read, and you can search its text but not filter by level or argument without a parsing rule. The
  :ref:`logfmt sinks <sink_types:logfmtfilesink/logfmtconsolesink>` write one file for both: lines that people read
  and Loki and Vector parse.
- **Metrics.** Send numbers to chart with the :doc:`metrics API <metrics>` instead of counting log records.
- **Sending without a collector.** A :ref:`custom sink <sinks:customizing the library with user-defined sinks>` can send
  records over the network itself. All sinks share one backend thread, so a slow server delays every log.
