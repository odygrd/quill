.. title:: Sink Types

.. meta::
   :description: The built-in Quill sinks for C++ logging: console, file, rotating file, compact binary file, JSON, logfmt, syslog, systemd, Android, Qt, Windows debugger, Windows Event Log and null sinks, and their configuration options.

Sink Types
==========

Choose a built-in sink for your output destination. See :doc:`sinks` for creating, sharing and extending sinks.

.. list-table::
   :header-rows: 1
   :widths: 46 54

   * - Sink
     - Writes
   * - :cpp:class:`ConsoleSink`
     - Text to ``stdout`` or ``stderr``, with colors
   * - :cpp:class:`FileSink`, :cpp:type:`RotatingFileSink`
     - Text files
   * - :cpp:class:`CompactFileSink`, :cpp:type:`RotatingCompactFileSink`
     - :doc:`Compact binary files <compact_logging>`, several times smaller than text, which ``quill-cat`` prints
   * - :cpp:class:`JsonFileSink`, :cpp:type:`RotatingJsonFileSink`, :cpp:class:`JsonConsoleSink`
     - :doc:`JSON <json_logging>`, one object per line
   * - :cpp:class:`LogfmtFileSink`, :cpp:class:`LogfmtConsoleSink`
     - logfmt, ``key=value`` pairs
   * - :cpp:class:`SyslogSink`, :cpp:class:`SystemdSink`
     - syslog and the systemd journal
   * - :cpp:class:`WindowsEventLogSink`, :cpp:class:`WindowsDebuggerSink`
     - The Windows Event Log and the Output window of Visual Studio
   * - :cpp:class:`AndroidSink`
     - The Android log
   * - :cpp:class:`QtSink`
     - A text widget of a Qt application
   * - :cpp:class:`PrometheusSink`
     - :doc:`Metrics <metrics>` for Prometheus
   * - :cpp:class:`StreamSink`
     - A ``FILE*`` of your own
   * - :cpp:class:`NullSink`
     - Nothing

ConsoleSink
~~~~~~~~~~~

``ConsoleSink`` writes to ``stdout``, or to ``stderr`` with ``ConsoleSinkConfig::set_stream("stderr")``. It uses
colours on supported terminals, including Windows consoles, unless ``NO_COLOR`` has a value, and none with
``set_colour_mode(ConsoleSinkConfig::ColourMode::Never)``. It colours the whole line, or only the log level with
``set_colour_log_level_only(true)``.

For UTF-8 on a Windows console, call ``SetConsoleOutputCP(CP_UTF8)``. Redirection to a pipe or file
writes the bytes without console code-page conversion.

If your program also prints its own text, e.g. with ``std::printf``, call ``std::fflush(stdout)`` after it on Windows.
Otherwise that text can end up below later log lines when the output goes to a file or a pipe (``app > out.txt``): the
C library keeps it in memory for a while, but the sink writes each line at once.

FileSink
~~~~~~~~

A :cpp:class:`FileSink` creates the missing directories of its path and appends to an existing file.
``FileSinkConfig::set_open_mode('w')`` empties the file first.
Retrieve the sink by its configured path with :cpp:func:`FrontendImpl::get_sink`.
See :doc:`sinks` for sharing files with a generated suffix.
``FileSinkConfig::set_file_header()`` supplies bytes, such as a CSV header, for every empty file opened,
including rotations. Appending to a non-empty file preserves its header. ``FileEventNotifier::after_open``
sees the file before the header is written.

If an external tool such as logrotate renames the file and creates a regular file at its path, a flush following a
write detects the replacement. It writes buffered records to the renamed file, then reopens the
configured path with the original open mode and callbacks. So use logrotate's ``compress`` only with ``delaycompress``
and ``notifempty``: records written to a file that is already compressed are lost. ``copytruncate`` loses the records
between its copy and its truncation, and needs open mode ``'a'``, the default. With
:ref:`synchronous logging <backend_options:synchronous logging>` or a
:ref:`flush level <overview:manual log flushing>` it looks for one every 200 ms at most.
With ``fsync`` enabled, it syncs the renamed file before closing it even if the minimum interval has not elapsed.
Retargeting a symbolic link leaves the original sink attached to the file it opened. If that file is then removed, the
sink reports through ``BackendOptions::error_notifier`` that it cannot open it again. If reopening the original target
fails, later writes retry it periodically without waiting for the backend to become idle.

**Buffered writes.** The sink writes when its own buffer fills or the worker flushes it.
``FileSinkConfig::set_write_buffer_size()`` sets capacity (default 256 KiB).
Writes through the callback handle stay in order with records. ``setvbuf`` on that handle does not resize
the sink buffer. On failure such as a full disk, the sink retains buffered bytes and the remainder of a
record larger than its buffer for a later successful write. Bytes it cannot retain are lost, possibly
leaving a partial record.

**Direct writes.** ``set_write_buffer_size(0)`` bypasses the sink buffer. Each record uses the handle
available to ``after_open`` and ``before_close``. Callbacks can retain and configure it. Direct writes are
slower. Windows writes each record immediately. Elsewhere the ``FILE*`` uses C library buffering unless
binary framing other than ``BinaryRecordFraming::None`` or ``PcapWriter`` selects unbuffered mode.
``after_open`` can change it with ``setvbuf``. On failure an unbuffered handle lets the sink retain the
record remainder. A buffered stream can discard bytes.

**Windows paths.** A ``std::string`` filename uses the active code page. For other characters pass a
``std::filesystem::path`` built from a wide string.

.. code-block:: cpp

    auto file_sink = quill::Frontend::create_or_get_sink<quill::FileSink>(
      std::filesystem::path{L"C:\\logs\\\u65e5\u8a8c.log"}, quill::FileSinkConfig{});

A path longer than 260 characters needs the ``\\?\`` prefix, e.g. ``\\?\C:\logs\...\app.log``, unless the
process has long paths enabled (the ``LongPathsEnabled`` policy and a ``longPathAware`` manifest). A service starts in
``C:\Windows\System32``, where a relative filename then creates its file.

File Callbacks
^^^^^^^^^^^^^^

:cpp:class:`FileEventNotifier` exposes ``quill::FileEventNotifierHandle`` (Windows
``HANDLE``, otherwise ``FILE*``). ``before_write`` runs during normal writes. ``before_open``, ``after_open``,
``before_close`` and ``after_close`` run on the thread opening or closing the file. Even successive invocations
of the same callback can use different threads, so callbacks must be thread-safe.

If ``before_write`` changes the record's length, size-based rotation still tests its original size. Rotation
can occur up to one transformed message earlier or later than the exact threshold.

.. literalinclude:: snippets/quill_docs_example_file.cpp
   :language: cpp
   :linenos:

RotatingFileSink
~~~~~~~~~~~~~~~~

:cpp:type:`RotatingFileSink` adds size, interval or daily rotation to ``FileSink``.

- The backups of ``app.log`` are ``app.1.log``, the newest, ``app.2.log`` and so on, or ``app.20270112.log`` with
  ``RotationNamingScheme::Date`` and ``app.20270112_183000.log`` with ``DateAndTime``. The sink takes every file with
  such a name for a backup of its own and can rename or delete it, so do not call another log ``app.1.log``.
- All backups are kept unless ``set_max_backup_files()`` sets a limit. Open mode ``'w'`` also removes backups of
  earlier runs, see ``set_remove_old_files()`` for which. A rotation can overwrite one that it leaves, unless
  ``set_overwrite_rolled_files(false)`` is set.
- In append mode, startup detects previous rotations for every ``RotationNamingScheme``, including base names
  without extensions. Keep the same filename spelling across runs, including case and Unicode normalization.
  A different spelling can leave a backup unrecognized and the next rotation can overwrite it, even below
  ``max_backup_files``. The sink removes excess backups at startup and
  retries failed deletions on later rotations, e.g. after a Windows reader closes the file.
  ``set_overwrite_rolled_files(false)`` preserves existing files. ``FilenameAppendOption::StartDateTime`` uses
  whole seconds, so runs started within the same second can share a filename.
- In append mode, an interval or daily rotation that was missed because the application was not running is done
  before the first record of the next run. The file's last write time decides whether a rotation was missed, and
  dates the backup. An interval of several minutes or hours counts from the minute or hour of that time, so an
  application that runs briefly but more often than the interval may never rotate the file.
- A rotation renames files, so the application needs write access to the directory for as long as it logs, and on
  systems other than Windows a free file descriptor. In a directory like ``/tmp`` it must also own the file, which it
  does not if it created it as root and then gave up its rights. If a rotation fails, the file grows past its limit
  until a later attempt succeeds, and ``BackendOptions::error_notifier`` reports it if none has succeeded by the next
  flush. Quill tries to restore the backup names. A reader that prevents a rename back can leave a gap in the
  numbering. The next rotation still accounts for those backups.
- When a write fails while a rotation is due, e.g. on a full disk, the buffered records can be lost.
- If cleanup or recovery requires a scan and the directory cannot be listed (even if writable), the sink
  throws ``QuillError`` and leaves the files intact to avoid overwriting an undiscovered backup. Open mode
  ``w`` with ``set_remove_old_files(false)`` skips the scan.
- With rotation configured, creating the sink with a path whose file name is a symbolic link throws
  ``QuillError``: a rotation would rename the link and not its file. Use the path of the file. A symbolic link to
  a directory of the path is fine. This applies to every rotating sink, e.g. ``RotatingJsonFileSink`` and
  ``RotatingSink<LogfmtFileSink>``.

.. literalinclude:: ../examples/rotating_file_logging.cpp
   :language: cpp
   :linenos:

CompactFileSink/RotatingCompactFileSink
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

:cpp:class:`CompactFileSink` writes the arguments of each record in binary, to a file that is several times smaller
than text. ``quill-cat`` prints it with the pattern and time zone that you choose then, or as JSON, and
:cpp:class:`CompactLogReader` reads it from C++, see :doc:`compact_logging`.
:cpp:type:`RotatingCompactFileSink` adds size, interval or daily rotation.

.. literalinclude:: snippets/quill_docs_compact_logging.cpp
   :language: cpp
   :linenos:

JsonFileSink/JsonConsoleSink
~~~~~~~~~~~~~~~~~~~~~~~~~~~~

.. literalinclude:: snippets/quill_docs_example_json_logging.cpp
   :language: cpp
   :linenos:

``JsonConsoleSink`` writes to ``stdout``. Pass ``"stderr"`` to its constructor, after the ``JsonSinkConfig`` if there is
one, for a program that writes its results to ``stdout``.

RotatingJsonFileSink
~~~~~~~~~~~~~~~~~~~~

:cpp:type:`RotatingJsonFileSink` adds size, interval or daily rotation to ``JsonFileSink``.

.. literalinclude:: ../examples/rotating_json_file_logging.cpp
   :language: cpp
   :linenos:

LogfmtFileSink/LogfmtConsoleSink
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

:cpp:class:`LogfmtFileSink` and :cpp:class:`LogfmtConsoleSink`, which writes to ``stdout`` or, when it is constructed
with ``"stderr"``, to ``stderr``, write each record as one logfmt line, space-separated ``key=value`` pairs:

.. code-block:: text

   time=2026-12-02T09:30:15.123456789Z level=INFO logger=app caller=main.cpp:25 thread=4127 msg="Request 7 from alice done" request_id=7 user=alice

- ``time`` is the time of the record in UTC, in RFC 3339 with nanoseconds, ``level`` its name in
  ``BackendOptions::log_level_descriptions``, ``caller`` the file and line of the log statement and ``thread`` the
  id of the thread that logged it. ``time`` reads the timestamp as nanoseconds since the Unix epoch, so a
  :ref:`custom clock <timestamp_types:providing a custom timestamp>` with another epoch shows another date.
- ``msg`` is always the formatted message, for the people who read the line, also when the arguments have names.
  ``tags=net,tls`` follows when the log statement has :doc:`tags <log_tagging>`. Each
  :ref:`named argument <logging_macros:named placeholders>` follows as a key of its own, then each
  :doc:`MDC field <mdc>` of the thread. A name that is empty, is a key above or has a space, ``=``, ``"`` or control
  character is renamed, and so is an MDC field with the name of an argument: each such byte becomes ``_``, an empty
  name ``_``, and ``_1``, ``_2`` and so on are added until no other key of the line is the same. Other names stay as
  they are.
- A value is written in double quotes when it is empty or has a space, ``=``, ``"`` or a control character.
  Within the quotes, ``"``, ``\``, new lines, tabs and carriage returns are escaped with a backslash and other
  control characters as ``\u00XX``. Other bytes of keys and values, e.g. UTF-8, are written as they are.
- The pattern formatter does not apply and binary records are ignored. ``quill::RotatingSink<quill::LogfmtFileSink>``,
  from ``quill/sinks/RotatingSink.h``, with a ``RotatingFileSinkConfig`` rotates the file.

.. literalinclude:: snippets/quill_docs_logfmt_logging.cpp
   :language: cpp
   :linenos:

SyslogSink
~~~~~~~~~~

:cpp:class:`SyslogSink` writes through the process-global syslog API. Use one identifier, option set and
facility per process. Separate instances cannot configure these independently. Without a syslog daemon, e.g. in a
container, records are lost without an error.

**Macro names.** ``<syslog.h>``, which ``SyslogSink.h`` and ``SystemdSink.h`` include, defines names such as
``LOG_INFO`` and ``LOG_WARNING``. Keep ``SyslogSink.h`` or ``SystemdSink.h`` in the setup ``.cpp`` to confine the
conflict. Other files can then use short ``LOG_*`` names. For logging in the same translation unit, define
``QUILL_DISABLE_NON_PREFIXED_MACROS`` and use ``QUILL_LOG_*``. The two approaches can be combined.

.. literalinclude:: snippets/quill_docs_syslog_sink.cpp
   :language: cpp
   :linenos:

StreamSink
~~~~~~~~~~

:cpp:class:`StreamSink` writes to C ``FILE*`` streams, including ``stdout``, ``stderr`` and application files.
It also underlies :cpp:class:`ConsoleSink`. Open your stream with ``fopen()`` or POSIX ``fdopen()`` and pass
the handle to the constructor. The first argument is then a label, which ``get_filename()`` returns as it is: it
selects no stream and no directory is created for it. The application owns the stream and must keep it open until
the backend finishes. When flushing pending output, the sink checks and clears the stream's
error indicator. A write error from another writer on that stream can therefore trigger a warning about incomplete
output. On Windows, ``stdout`` and ``stderr`` are written with ``WriteFile`` and not checked.

For an unbuffered stream, such as a pipe writer, enable retries on signal interruption in two steps.

1. Immediately after opening and before any I/O, call ``setvbuf(stream, nullptr, _IONBF, 0)`` and check success.
2. Pass the handle with ``stream_is_unbuffered=true``. The flag enables retries only. Keep buffering disabled
   throughout the sink's lifetime and leave the flag false for buffered streams.

This portable example uses a file. The same sequence works for a POSIX pipe opened with ``fdopen()``.

.. literalinclude:: snippets/quill_docs_example_unbuffered_stream.cpp
   :language: cpp
   :linenos:

The flag is available only on direct ``StreamSink`` construction. ``ConsoleSink`` and ``FileSink`` do not expose
it. On POSIX, changing the ``FILE*`` in ``FileEventNotifier::after_open`` or disabling the :ref:`sink buffer
<sink_types:filesink>` does not enable retries.

Use ``StreamSink::safe_fwrite_unbuffered()`` directly only after the same checked ``_IONBF`` setup.
``StreamSink::safe_fwrite()`` reports short writes normally. A C library can discard buffered data on
error, so retrying ``fwrite()`` cannot recover those bytes reliably.

AndroidSink
~~~~~~~~~~~

:cpp:class:`AndroidSink` writes to the Android log through the NDK logging API. Android cuts a message at about 4 KB.

NullSink
~~~~~~~~

:cpp:class:`NullSink` discards messages. Use it for performance tests or to silence a logger while keeping
its log calls in place.

SystemdSink
~~~~~~~~~~~

:cpp:class:`SystemdSink` writes to the systemd journal on Linux. It sends each record to the socket of journald in the
journal's native protocol, as ``sd_journal_send()`` does, so it needs no ``libsystemd``: the fields ``MESSAGE``,
``PRIORITY``, ``TID``, ``SYSLOG_IDENTIFIER``, ``CODE_FILE``, ``CODE_LINE`` and ``CODE_FUNC``. As with
``sd_journal_send()``, a value ends at its first NUL byte and the white space at its end is left out.

- A record too large for a datagram goes to journald in a sealed memfd, which needs Linux 3.17.
- Without journald, e.g. in a container, the records are discarded without an error, as ``sd_journal_send()``
  discards them. Other failures, e.g. a journald that stopped, go to ``BackendOptions::error_notifier``.
- A send waits while the queue of journald is full, as a file sink waits for a slow disk.
- Each sink holds its own socket, one file descriptor, and keeps the buffer of its largest record: loggers can share
  one sink whose identifier is empty, which sets ``SYSLOG_IDENTIFIER`` to the name of each logger.
- A service that allows only listed system calls must allow ``sendto`` for records and ``sendmsg`` for a memfd.

``SystemdSink.h`` shares the :ref:`syslog macro names <sink_types:syslogsink>`. This example uses prefixed macros.

.. literalinclude:: snippets/quill_docs_systemd_sink.cpp
   :language: cpp
   :linenos:

QtSink
~~~~~~

:cpp:class:`QtSink` shows the log in a ``QPlainTextEdit`` or a ``QTextEdit`` of a Qt application, each log level in its
colour. It can also hand the lines to a function of your own on the thread that a ``QObject`` has when the sink is
created, e.g. to fill the model of a list view. The backend hands the lines over in batches, and the event loop of that
thread shows them. The widget can be destroyed before the logger.

``QtSink.h`` needs Qt 5.10 or later, and the application links Qt Widgets. Limit the number of lines with
``QPlainTextEdit::setMaximumBlockCount()``, and call ``set_log_level_filter()`` on the sink if the application logs more
than a window can show. Log a ``QString`` with ``qUtf8Printable(text)``. This example also sends the messages of Qt
itself to the logger.

.. literalinclude:: snippets/quill_docs_qt_sink.cpp
   :language: cpp
   :linenos:

WindowsDebuggerSink
~~~~~~~~~~~~~~~~~~~

:cpp:class:`WindowsDebuggerSink` writes to the Output window of Visual Studio, or to another debugger, with
``OutputDebugString()``. Without a debugger it writes nothing, unless
``WindowsDebuggerSinkConfig::set_check_debugger_present(false)`` is called for a tool such as DebugView.

WindowsEventLogSink
~~~~~~~~~~~~~~~~~~~

:cpp:class:`WindowsEventLogSink` writes events to the Windows Event Log: errors, warnings, and information for the
levels below them. The Event Log is for the few messages that an administrator has to see, so set a log level filter.

The name of the event source is typically that of the program. Register it once with administrator rights, e.g. in the
installer. Without this the Event Viewer shows a note that the description of the event cannot be found, followed by the
message, and ``Get-WinEvent`` shows an empty message. In Windows PowerShell:

.. code-block:: powershell

   New-EventLog -LogName Application -Source MyService

This example uses both sinks.

.. literalinclude:: snippets/quill_docs_windows_sinks.cpp
   :language: cpp
   :linenos:
