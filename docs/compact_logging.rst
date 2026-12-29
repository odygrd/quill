.. title:: Compact Logging

.. meta::
   :description: Write compact binary log files with Quill's CompactFileSink: much smaller than text and faster to write, read back as text or JSON with quill-cat or from C++, without the application or its types.

Compact Logging
===============

:cpp:class:`CompactFileSink` writes the arguments of a log statement in binary instead of the formatted message. In the
:doc:`throughput benchmark <benchmarks_throughput>`, 256 log statements with random arguments, the file is 5 times
smaller than Quill's text log with the same fields, and the backend writes 1.9 times as many messages per second.
Against the default pattern, which has longer lines, these are 8 and 2.3 times. The log statements do not change, and
neither does their cost on the thread that logs, unless the backend is :ref:`synchronous <backend_options:synchronous
logging>`.

The file has the data and not its layout, so **you choose the format when you read it**. Print the same file with
another pattern, time zone or time precision, as text today and as JSON tomorrow, without logging anything again.

.. literalinclude:: snippets/quill_docs_compact_logging.cpp
   :language: cpp
   :linenos:

When to Use It
--------------

The application only stores the values. The text is made later, on another computer, and only for the records that
somebody reads. That helps where CPU time, disk or bandwidth is short, and where most logs are never read:

- **Cars, robots and drones.** The computer in a car needs its CPU for the cameras and the planning, its flash storage
  wears out with each write, and it uploads its logs over a mobile network. Compact files leave room to log in detail on
  the road, and the engineers read them at the office.
- **Devices at customers**, such as gateways, cameras, medical instruments and machines in a factory. Each file has the
  format strings of the version that wrote it, so one ``quill-cat`` reads the files of every firmware version, and
  nobody has to keep a dictionary or the binary of each release.
- **A flight recorder.** Log everything to compact files that rotate, and only the warnings as text, with the same
  logger. After an incident, ``--since`` and ``--until`` print the minutes around it.
- **Servers with large logs.** Archive the compact files, and turn only the hours that you investigate into JSON for a
  :doc:`logging tool <logging_tools>`.
- **Desktop applications and games.** Users attach a small file to a bug report. It can come from Windows, and you read
  it on Linux in your own time zone.

Prefer text for logs that people open every day or that a collector reads as they are written.

Logs of a Device
~~~~~~~~~~~~~~~~

This is a test with the log statements of a computer in a car: camera frames, wheel speeds, GPS positions, CAN messages
and the state of the planner, with two to four values each. The text has the default pattern, and the times are of a
desktop CPU:

.. list-table::
   :header-rows: 1
   :widths: 40 20 20 20

   * - One million messages
     - Text
     - JSON
     - Compact
   * - Size of the file
     - 136 MB
     - 193 MB
     - 16 MB
   * - The same with gzip
     - 13.7 MB
     - 14.3 MB
     - 12.9 MB
   * - CPU time of the backend for each message
     - 292 ns
     - 346 ns
     - 140 ns

So the files are about as small as compressed text, and the device does not have to compress them.

This device keeps the last 510 MB of its logs, in files that are uploaded one by one:

.. code-block:: cpp

   quill::RotatingFileSinkConfig config;
   config.set_rotation_max_file_size(10'000'000); // 10 MB for each file
   config.set_max_backup_files(50);               // the oldest one is deleted after that
   config.set_fsync_enabled(true);                // a power cut loses only the last seconds
   config.set_minimum_fsync_interval(std::chrono::seconds{5});

   auto sink = quill::Frontend::create_or_get_sink<quill::RotatingCompactFileSink>("/data/log/drive.qlog", config);

Each file can be read without the others. After a restart the device continues the last file, also when a power cut left
half a record at its end. On the computer that receives the files:

.. code-block:: console

   $ quill-cat --level warning car-17/drive.3.qlog                                # what went wrong
   $ quill-cat --json car-17/drive.3.qlog | jq 'select(.duration_ms > 50)'        # the slow frames
   $ TZ=Asia/Tokyo quill-cat car-17/drive.3.qlog                                  # in the time zone of the car

Log numbers as numbers, and the fields of your own types instead of the object: a :ref:`custom type
<compact_logging:custom types>` is formatted on the device. Quill needs an operating system with threads and files, such
as Linux or Android, so it is not for microcontrollers without one. The files are not encrypted.

Printing a File with quill-cat
------------------------------

``quill-cat`` prints compact files as text or JSON on the standard output: a whole file, a time range, a log level, the
last records, or new ones as they are written. It works without the application that wrote them.

Get quill-cat
~~~~~~~~~~~~~

It is one source file, ``tools/quill_cat.cpp``, installed with Quill as ``share/quill/quill_cat.cpp``. Compile it, or
build it with CMake, which puts it in ``build/build/tools`` (``build\build\tools\Release`` with Visual Studio), or with
Bazel. It needs exceptions:

.. code-block:: console

   $ g++ -std=c++17 -O2 -I quill/include quill/tools/quill_cat.cpp -o quill-cat -pthread
   $ cl /std:c++17 /O2 /EHsc /I quill\include quill\tools\quill_cat.cpp /Fe:quill-cat.exe
   $ cmake -S quill -B build -DQUILL_BUILD_TOOLS=ON
   $ cmake --build build --config Release --target quill-cat
   $ bazel run @quill//:quill-cat -- /full/path/app.qlog

Print a File
~~~~~~~~~~~~

.. code-block:: console

   $ quill-cat app.qlog | less                                       # the whole file
   $ quill-cat --lines 20 app.qlog                                   # the last 20 records
   $ quill-cat --level warning app.qlog                              # warnings and higher levels
   $ quill-cat --since 10m app.qlog                                  # the last 10 minutes
   $ quill-cat --since "2026-12-28 09:30" --until "2026-12-28 09:45" app.qlog
   $ quill-cat --since 2026-12-28T09:30:15.123456789Z app.qlog       # from a time in the --json output on
   $ quill-cat app.qlog | grep "Cache miss"                          # search the text
   $ quill-cat --json app.qlog | jq 'select(.duration_ms > 100)'     # search the named arguments
   $ quill-cat app.2.qlog app.1.qlog app.qlog                        # rotated files, the oldest first
   $ quill-cat $(ls -tr app*.qlog)                                   # all rotated files, the oldest first
   $ quill-cat --raw app.qlog                                        # colors and other control characters as logged

Choose the Format
~~~~~~~~~~~~~~~~~

Every record has its time in nanoseconds, thread, logger, source location, level, tags and MDC, also when you do not
print them. So the pattern is not a decision for the application, and a detail that you need later is already there:

.. code-block:: console

   $ quill-cat --pattern "%(time) %(message)" --time-pattern "%H:%M:%S" app.qlog
   09:30:15 GET /users returned 200 in 12.5 ms

   $ quill-cat --pattern "%(time) [%(thread_id)] %(short_source_location) %(log_level) %(message)" \
       --time-pattern "%Y-%m-%d %H:%M:%S.%Qns" --gmt app.qlog
   2026-12-28 09:30:15.123456789 [185535] main.cpp:9 INFO GET /users returned 200 in 12.5 ms

   $ quill-cat --json app.qlog
   {"timestamp":"2026-12-28T09:30:15.123456789Z","file_name":"main.cpp","line":"9","thread_id":"185535","logger":"app","level":"INFO","message":"GET /users returned 200 in 12.5 ms","path":"/users","status":200,"duration_ms":12.5}

Options
~~~~~~~

.. list-table::
   :header-rows: 1
   :widths: 30 70

   * - Option
     - Effect
   * - ``-p``, ``--pattern PATTERN``
     - The :doc:`pattern <formatters>` of a line, with the same attributes as in the application
   * - ``-t``, ``--time-pattern PATTERN``
     - The pattern of ``%(time)``, e.g. ``"%H:%M:%S.%Qus"``
   * - ``--gmt``
     - Print the time in GMT. The default is the time zone of the computer that reads the file
   * - ``-j``, ``--json``
     - Print each record as a JSON object, with its named arguments as fields and the time in GMT. For other fields, see
       :ref:`compact_logging:your own json fields`
   * - ``-l``, ``--level LEVEL``
     - Print only the records of this log level and higher ones, e.g. ``warning``
   * - ``--since TIME``, ``--until TIME``
     - Print only the records from this time on, or up to it. ``TIME`` is e.g. ``"2026-12-28 09:30:15.25"``,
       ``"2026-12-28 09:30"``, ``2026-12-28`` for its midnight, ``09:30`` for today, or ``10m`` for 10 minutes ago, with
       ``s``, ``m``, ``h`` or ``d``. It is in local time, or in GMT with ``--gmt`` or with a ``Z`` at the end, as the times
       of ``--json`` have. ``--until`` cannot be used with ``--follow``. Only the part of a large file around these times
       is read, so they must go up from record to record. When they do not, e.g. on a device that starts with a wrong
       clock, ``quill-cat --since TIME - < app.qlog`` reads the whole file
   * - ``-n``, ``--lines COUNT``
     - Print only the last ``COUNT`` records. It reads only the end of a large file
   * - ``-f``, ``--follow``
     - Wait for new records at the end of the file, see below
   * - ``-r``, ``--raw``
     - Print control characters as they were logged, e.g. for colors, or for text that is not UTF-8. By default ESC is
       printed as ``\x1B``, as the default ``BackendOptions::check_printable_char`` does. UTF-8 text, e.g. Chinese,
       needs no option
   * - ``-h``, ``--help``
     - Print the options
   * - ``--version``
     - Print the version of Quill

Follow a File
~~~~~~~~~~~~~

``--follow`` prints new records as the application writes them, as ``tail -F`` does for text, until you press Ctrl+C:

.. code-block:: console

   $ quill-cat --follow app.qlog                                     # the whole file, then new records
   $ quill-cat --follow --lines 20 app.qlog                          # the last 20 records, then new ones
   $ quill-cat --follow --since 10m app.qlog                         # the last 10 minutes, then new records
   $ quill-cat --follow app.qlog | grep --line-buffered "Cache miss"

- A record is printed about 0.3 seconds after it is logged: the backend flushes the file every
  ``BackendOptions::sink_min_flush_interval``, 200 ms by default, and ``quill-cat`` looks for new records every 100 ms.
- After a rotation it prints the rest of the old file and continues with the new one. A file that is itself rotated
  within these 0.3 seconds can be missed.
- It follows one file, whose name is the one that the application writes to, e.g. ``app.qlog`` and not ``app.1.qlog``.
  It waits for a file that does not exist yet, so it can be started before the application.

Read from a Pipe
~~~~~~~~~~~~~~~~

The file ``-`` is the standard input, e.g. for compressed files, or for files on another computer that does not have
``quill-cat``:

.. code-block:: console

   $ zcat app.2.qlog.gz app.1.qlog.gz | quill-cat -                  # compressed files, the oldest first
   $ ssh host cat app.qlog | quill-cat --level warning -             # a file on another computer
   $ ssh host tail -c +1 -F app.qlog | quill-cat -                   # the whole file, then new records
   $ ssh host tail -c 20000000 -F app.qlog | quill-cat -             # the end of a large file, then new records

- Records are printed as they arrive, until the other program ends, so ``--follow`` is not needed. ``--lines`` needs a
  file: use ``| tail -n 20`` after ``quill-cat``.
- ``tail`` needs ``-c``, as it otherwise starts at the last 10 lines, and these files have no lines. Bytes that start in
  the middle of a file are read from the next header on. There is one every 8 MiB, so take more than that. The bytes
  before it are reported as skipped.
- PowerShell before version 7.4 changes the bytes in a pipe between two programs. Use ``cmd.exe`` there.

Errors
~~~~~~

Messages go to the standard error, so they never mix with the records. ``quill-cat`` skips damaged bytes, e.g. of a
record that a crash cut short, and reports how many there were. It returns 1 when it cannot read a file, or when the
file is not a compact one.

On Windows, run ``chcp 65001`` before it to see text such as Chinese in the console. It only opens files whose names are
in the code page of the system (only ASCII names when built with MinGW), and ``CompactLogReader`` opens all. ``TZ`` has
the form ``JST-9`` there (``set TZ=JST-9``): a name such as ``Asia/Tokyo`` gives a wrong time without an error. In a
batch file, write each ``%`` of a pattern twice.

Reading a File from C++
-----------------------

:cpp:class:`CompactLogReader` gives the records that a sink receives, with the message formatted:

.. literalinclude:: snippets/quill_docs_compact_log_reader.cpp
   :language: cpp
   :linenos:

For bytes that do not come from a file on disk, such as a socket or a compressed file, create the reader without a file,
pass it the bytes with ``append()`` as they arrive, and call ``next()`` until it returns ``nullptr``.

Your Own JSON Fields
~~~~~~~~~~~~~~~~~~~~

``quill-cat --json`` prints the default fields of the :doc:`JSON sinks <json_logging>`. For other ones, write your own
small ``quill-cat``: pass each record to a sink with the settings that you want. The application that wrote the file
does not change, and files that you already have can be printed in a new layout.

.. literalinclude:: snippets/quill_docs_compact_log_json.cpp
   :language: cpp
   :linenos:

.. code-block:: console

   $ qlog-to-json app.qlog
   {"ts":"2026-12-28T09:30:15.123456789Z","thread_id":"185535","logger":"app","severity":"INFO","message":"GET /users returned 200 in 12.5 ms","path":"/users","status":200,"duration_ms":12.5}
   {"ts":"2026-12-28T09:30:15.123871204Z","thread_id":"185535","logger":"app","severity":"WARN","message":"Cache miss for /users"}

The other sinks work the same way:

- ``JsonFileSink`` writes the JSON to a file, and ``LogfmtConsoleSink`` prints logfmt.
- A sink of your own that overrides ``generate_json_message()`` writes any layout, see
  :ref:`json_logging:customising json format`.
- For a line of text, pass the record to ``format()`` of a :cpp:class:`PatternFormatter`.

Custom Types
------------

A reader needs neither the application nor its types. Numbers, bools, characters, strings and pointers are stored as
their values, and the reader formats them. All others, such as user-defined types, containers and times, are formatted
by the backend with the format spec of their field, and stored as text, as is a ``long double``. A log statement with
more than 15 arguments, or with braces in the format spec of a user-defined type, is stored as its message.

Good to Know
------------

- **Text and compact.** A logger can have compact sinks and text or JSON sinks. The backend builds the message only for
  the records with a log level that a text or JSON sink takes, so set the level of that sink as in the first example. A
  :doc:`filter <filters>` on a compact sink reads the message too, so the backend builds it for every record. An error
  in a format string shows in the text of the record when the file is read, and reaches
  ``BackendOptions::error_notifier`` only when the backend builds the message.
- **Rotation.** ``RotatingCompactFileSink``, from ``quill/sinks/RotatingCompactFileSink.h``, takes a
  ``RotatingFileSinkConfig``. Each file can be read without the others.
- **After a crash.** Every record that reached the file is read. A record that was cut short is skipped, and a file
  opened again with mode ``a`` continues after it. When a power cut left zeros at the end of the file, the last record
  before them can be skipped too, as it may have lost its end.
- **Not written.** The sink ignores the pattern of the logger, :ref:`LOG_BINARY <binary_protocols:binary protocols>`
  records and metrics. A file header, a write buffer size of 0 and ``FileEventNotifier::before_write`` throw a
  ``QuillError``.
- **Characters that are not printable** are stored as they were logged, except in the MDC and in a record stored as its
  message, which the backend checks. ``quill-cat`` and ``CompactLogReader`` replace them as they read the file, e.g. ESC
  with ``\x1B``. ``quill-cat --raw`` prints them as they are, and ``CompactLogReader`` takes a check of your own.
- **One process for each file.** Several processes cannot append to one compact file, so a child process that logs after
  ``fork()`` needs a sink for another file. An external tool can rename the file, but not truncate it as the
  ``copytruncate`` option of logrotate does.
- **MDC.** A value that is different for each request is stored once per request, so the file is larger and the backend
  slower than with values that repeat.

File Format
-----------

You do not need this to use the files. What records have in common is stored once, before the first record that needs
it, and a record has only what changes from one call to the next:

.. list-table::
   :header-rows: 1
   :widths: 14 36 50

   * - Entry
     - Written
     - Has
   * - Header
     - When the sink opens a file, and after every 8 MiB
     - The version of the format, the time of its creation and the time of the first record
   * - Site
     - Before the first record of a log statement
     - The log level, source location, function, format string and tags, and the type of each argument
   * - Context
     - When the thread, the logger or the MDC changes
     - The thread, the process, the logger and the MDC. To go back to an earlier context takes only its number
   * - Record
     - For each log call
     - The number of its site, the nanoseconds since the last record and the values of the arguments

A header and what follows it up to the next one do not depend on the rest of the file. So each rotated file can be read
alone, a reader continues at the next header after damaged bytes, and files joined with ``cat`` are read as one. The
first 8 bytes of a header are nowhere else in a file: when an application logs the same bytes, the sink adds one between
them, which a reader removes.

These two calls of ``LOG_INFO(logger, "Connected to {} in {} ms, try {}", host, ms, count)`` take 138 bytes, of which
the second record is 11:

.. code-block:: text

   00 0f 0e 0d "QLOG"  01           header: its 8 first bytes, version 1
   38 92 db be d5 68 f5 18            time of its creation
   dc 45 97 bd 90 62 f5 18            time of the first record

   01  40                           site, 64 bytes
   04  00                             level Info, no flags
   03  06 05 00                       3 arguments: string, double, signed integer
   "main.cpp:12" "main" "Connected to {} in {} ms, try {}" "" "INFO" "I"

   02  18                           context, 24 bytes
   "185535" "app" "185535" "net" ""   thread ID and name, process ID, logger, MDC
   00                                 no MDC fields

   10  00                           record of site 0, 0 ns after the time of the header
   33 0a                              4 bits for each argument: 3 bytes, 3 bytes, the value 1
   "db1"  80 29 40                    db1 and 12.75

   10  dc 0b                        record of site 0, 1500 ns later
   33 0c                              3 bytes, 3 bytes, the value 2
   "db1"  80 29 40                    db1 and 12.75

- **Integers** take the bytes they need, and small ones, such as -4 to 3, only the 4 bits.
- **Doubles** leave out the zero bytes at their end. A value such as 101.37 is stored as 10137 divided by 100 when that
  is shorter and gives the same double.
- **Strings** are their length and their bytes. The repeated ones make a file smaller still when it is compressed.
- **Times** are the difference to the last record: 1 byte below 128 ns, 2 below 16 µs, 3 below 2 ms.

Every later version of Quill reads the files of this one. An older ``quill-cat`` also reads newer files and skips what
it does not know, until the version in the header changes: then it stops with an error that names the version. The
comment in `CompactLogFormat.h <https://github.com/odygrd/quill/blob/master/include/quill/backend/CompactLogFormat.h>`__
has every detail, for a reader in another language.
