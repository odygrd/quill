.. title:: JSON Logging

.. meta::
   :description: Structured JSON logging in C++ with Quill: write JSON to files or the console, name fields with placeholders or the LOGJ_ macros, and keep text logs too.

JSON Logging
============

Send structured JSON to a file or the console. Attach both a JSON sink and a text sink to the same logger
to see each event in both formats. The :ref:`logfmt sinks <sink_types:logfmtfilesink/logfmtconsolesink>` write the
same named arguments as ``key=value`` lines. See :doc:`logging_tools` to send the records to Grafana Loki, Elasticsearch
and other tools, which read the default layout as it is.

Name fields with ``{name}`` in ``LOG_*``, or let ``LOGJ_*`` name up to 26 variables or members automatically, see
:ref:`logging_macros:json logging macros (logj)`. See :ref:`logging_macros:named placeholders` for positional
matching and the difference from ``fmt::arg()``.

``LOG_INFO(logger, "{method} returned {status}", "POST", 200)`` writes one line:

.. code-block:: text

   {"timestamp":"2026-12-02T09:30:15.123456789Z","file_name":"main.cpp","line":"25","thread_id":"4127","logger":"app","level":"INFO","message":"POST returned 200","method":"POST","status":200}

``message`` is the formatted message, or the error for
:ref:`an invalid format <faq:what happens if my format string is invalid?>`.

The keys of the fields of a record, by default ``timestamp``, ``file_name``, ``line``, ``thread_id``, ``logger``,
``level``, ``message``, ``mdc`` and ``tags``, are reserved. A colliding argument name gets the first of ``_1``, ``_2``
and so on that no other key of the record has.

Named arguments that are numbers or bools, among the first 64 of a statement, are written without quotes, and
everything else as JSON strings. Quotes, backslashes, control characters, U+2028 and U+2029 are escaped, and valid
UTF-8 is written as it is. Each byte that is not part of valid UTF-8, e.g. of Latin-1 text, is replaced with U+FFFD so
that each record stays valid JSON. Key collisions are resolved after this replacement.

Logging Json to Console
-----------------------

.. literalinclude:: ../examples/json_console_logging.cpp
   :language: cpp
   :linenos:

``create_or_get_sink<JsonConsoleSink>("json", "stderr")`` writes to ``stderr`` instead of ``stdout``.

Logging Json to File
--------------------

.. literalinclude:: snippets/quill_docs_example_json_logging.cpp
   :language: cpp
   :linenos:

Keys, Level Names and Timestamps
--------------------------------

Pass a :cpp:class:`JsonSinkConfig` after the file configuration of :cpp:class:`JsonFileSink` or
:cpp:type:`RotatingJsonFileSink`, or alone to :cpp:class:`JsonConsoleSink`, to change the field names, value types,
level names or timestamp:

- ``set_timestamp_key()``, ``set_file_name_key()``, ``set_line_key()``, ``set_thread_id_key()``,
  ``set_logger_key()``, ``set_log_level_key()`` and ``set_message_key()`` rename a field. An empty key leaves the
  field out, except for the message. The message key cannot be empty and the keys that the sink writes must differ,
  or creating the sink throws ``QuillError``.
- ``set_template_key("template")`` adds the format string of a log statement with named arguments, e.g.
  ``"template":"{method} returned {status}"``, to group its records by. An empty key (the default) leaves it out.
- ``set_mdc_key("context")`` renames the nested object of the thread's :doc:`MDC fields <mdc>`, by default
  ``"mdc":{"request_id":"42","user":"alice"}``. Its values are strings. An empty key leaves the object out, as does a
  record without MDC fields.
- ``set_tags_key("labels")`` renames the array of the :doc:`tags <log_tagging>` of a log statement, by default
  ``"tags":["net","tls"]``. An empty key leaves the array out, as does a statement without tags.
- ``set_typed_values(false)`` writes every value as a string, e.g. ``"status":"200","cached":"true"`` rather than the
  default ``"status":200,"cached":true``. By default only a precision and the types ``d``, ``e``, ``f`` and ``g``, or
  ``E``, ``F`` and ``G``, keep a value a number, e.g. ``{ratio:.2f}``. With any other format, e.g. ``{status:x}`` or
  ``{status:04}``, it is a string, and so are ``nan`` and ``inf``. ``1.0`` is written as ``1``: use a format such as
  ``{ratio:.2f}`` if your log store takes the type of a field from its first value. ``{id:<}`` keeps an integer a string,
  for readers such as JavaScript that round integers above 2^53.
- ``set_log_level_description()`` names a log level for the sink, e.g. ``WARN`` for ``LogLevel::Warning``. The other
  levels keep the names of the backend, ``BackendOptions::log_level_descriptions``.
- ``set_timestamp_format(JsonSinkConfig::TimestampFormat::EpochNanoseconds)`` writes the time in nanoseconds since epoch,
  ``1796203815123456789``, rather than in RFC 3339 in UTC, ``2026-12-02T09:30:15.123456789Z``. RFC 3339 reads the
  timestamp as nanoseconds since the Unix epoch, so a :ref:`custom clock <timestamp_types:providing a custom timestamp>`
  with another epoch shows another date.
- A sink with a ``JsonSinkConfig`` writes this layout in place of ``generate_json_message()``, see below.

.. literalinclude:: snippets/quill_docs_json_sink_config.cpp
   :language: cpp
   :linenos:

Output:

.. code-block:: text

   {"ts":"2026-12-02T09:30:15.123456789Z","file_name":"main.cpp","line":"26","logger":"app","severity":"WARN","message":"Request 7 took 1250 ms","request_id":7,"duration_ms":1250}

Customising Json Format
-----------------------

Derive a custom sink from :cpp:class:`JsonFileSink`, :cpp:class:`JsonConsoleSink` or
:cpp:type:`RotatingJsonFileSink` to change its output.

To mask a named argument, override ``generate_json_message()`` and call the function of the base class with a copy of the
record that has other ``named_args``. Set ``log_message`` of the copy to ``message_format`` and ``unquoted_named_args`` to
``0`` too: the formatted message has the original value, and a masked number needs quotes.

.. literalinclude:: ../examples/json_console_logging_custom_json.cpp
   :language: cpp
   :linenos:

Combining JSON and Standard Log Patterns
----------------------------------------

.. literalinclude:: ../examples/json_file_logging.cpp
   :language: cpp
   :linenos:
