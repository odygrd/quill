.. title:: Frequently Asked Questions

.. meta::
   :description: Answers to common questions about Quill, the C++ logging library: setup, performance, shared libraries, fork(), CUDA, WebAssembly, crashes, missing output and shutdown hangs.

Frequently Asked Questions (FAQ)
================================

Find answers to setup, performance and integration questions, including missing output, shutdown hangs and
platform-specific issues.

.. contents:: Questions
   :local:
   :depth: 2
   :backlinks: none
   :class: quill-page-index quill-page-index-grouped

Getting Started
---------------

Where to look next
~~~~~~~~~~~~~~~~~~

See :ref:`recipes` for examples organized by task.

Should I use Quill or spdlog?
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Quill suits most applications written in C++17 or later. :doc:`migrating_from_spdlog` lists when to choose spdlog
instead.

What is the best way to setup Quill?
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

For a larger application, build initialization once in a small static library. Follow the
`recommended usage example <https://github.com/odygrd/quill/tree/master/examples/recommended_usage>`_.

Define ``CustomFrontendOptions`` early so you can tune it later. Derive from ``quill::FrontendOptions``,
override only the settings you need and use the same ``CustomFrontend`` and ``CustomLogger`` aliases everywhere.
See `custom_frontend_options.cpp <https://github.com/odygrd/quill/blob/master/examples/custom_frontend_options.cpp>`_.

Can I mix multiple ``FrontendOptions`` specializations in one binary?
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Yes, as long as each thread uses one of them: all loggers a thread uses share its queue. See
:ref:`frontend_options`.

Core Concepts & Behavior
-------------------------

Does Quill offer synchronous/sync mode?
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Yes. Quill is made for asynchronous logging, the recommended mode, but with :cpp:member:`BackendOptions::synchronous`
there is no backend thread, and each log call writes its message before it returns. To debug one logger,
``logger->set_immediate_flush()`` makes its calls wait for the backend thread. See :ref:`overview:logging modes`.

Does Quill drop log messages?
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

The default queue grows during bursts and blocks at its limit for records that fit. For dropping modes,
allocation failures and oversized records, see :ref:`frontend_options` and :cpp:class:`FrontendOptions`.

Does Quill support multiple backend threads?
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

No. Quill uses one worker per process to keep caller latency low; it merges the records of all threads in
timestamp order. See the :ref:`overview` for how it does so and where throughput is limited.

What's the difference between macro and macro-free mode?
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

``LOG_INFO(logger, "message {}", arg)``, the recommended default, has the lowest latency and skips the arguments
of disabled levels. ``quill::info(logger, "message {}", arg)`` uses function syntax and always evaluates them; use
it where clarity matters more than speed. See :ref:`macro_free_mode:performance trade-offs` for C++17,
C++20, runtime formats and tags.

What happens if my format string is invalid?
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

The log macros do not compile with more ``{}`` fields than arguments. To limit template instantiations and compile time,
the backend checks the rest, such as format specs and indexes, when it formats the message. For the macro-free
functions, ``LOG_DYNAMIC`` and formats supplied at run time it also checks the number of arguments.

In an exception-enabled build, a bad format produces a ``[Could not format log statement ...]`` sink entry
and notifies :cpp:member:`BackendOptions::error_notifier`. The application and backend continue. An empty
notifier (``{}``) suppresses the callback only.

In a ``QUILL_NO_EXCEPTIONS`` build, a malformed format or argument mismatch calls ``abort()``, even for string
literals. Validate formats before deploying these builds and avoid runtime-supplied formats.

Logging Different Types
------------------------

How do I log my custom types?
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Provide formatting (``fmtquill::formatter<T>`` or ``format_as(T)``) and a ``quill::Codec<T>`` specialization.
The :ref:`user-type recipes <recipes:logging user defined types>` cover deferred, direct, custom and
helper-generated codecs.

Can I log STL containers with my custom types?
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Yes. Provide the element formatter and codec and include the ``quill/std/`` header for each container type.
See :ref:`recipes:logging nested stl library types`.

Can I use my own libfmt version with Quill?
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Yes. Any version can coexist with Quill's bundled {fmt}, which uses ``fmtquill``. Share ``format_as(T)`` through
argument-dependent lookup (ADL), or share a helper between separate formatter specializations. See
:ref:`recipes:sharing formatting with external fmt` and ``examples/user_defined_types_logging_deferred_format_as.cpp``.

Quill can also use your {fmt} 12 instead of the bundled one, which we recommend to keep. See
:ref:`installing:using your own fmt library`.

Performance & Optimization
---------------------------

How can I reduce compile time?
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Keep backend and sink headers in the :ref:`setup library <faq:what is the best way to setup quill?>`.
Once initialized, files that log need only ``Logger.h`` and ``LogMacros.h``.

How can I make the binary smaller and use less memory?
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

For embedded Linux and other size-constrained deployments, apply any of these independently.

**Build settings**

- Compile backend, sink and formatting setup with ``-Os``. Other files can keep their own flags, e.g.
  ``set_source_files_properties(quill_setup.cpp PROPERTIES COMPILE_OPTIONS -Os)``. Shared inline functions
  such as queue growth are kept once and can come from either build. If other files also include
  ``quill/bundled/fmt/format.h`` (e.g. custom formatters), set ``FMTQUILL_USE_FULL_CACHE_DRAGONBOX``
  consistently across files. Its default depends on ``-Os``.
- Define ``FMTQUILL_USE_LOCALE=0`` for every Quill translation unit, e.g. with ``target_compile_definitions``.
  Numeric ``{:L}`` then ignores the application's locale. With static libstdc++, this can save hundreds of KB
  if nothing else uses ``std::locale`` or iostreams, including chrono or ``operator<<`` formatting.
- Compile with ``-fno-exceptions`` (MSVC ``/EHs-c- /D_HAS_EXCEPTIONS=0`` with ``QUILL_NO_EXCEPTIONS`` defined). An
  error that would throw ``QuillError`` then prints a message and aborts. I/O failures of the file, stream,
  systemd and Event Log sinks are still reported to ``BackendOptions::error_notifier`` (see :doc:`sinks`).
- Let ELF linkers discard unused code with ``-ffunction-sections -fdata-sections`` and ``-Wl,--gc-sections``.
  On Apple platforms use ``-Wl,-dead_strip``.
- For MSVC, compile setup with ``/O1`` and use ``/GL`` with ``/LTCG``. With ``/DEBUG`` (e.g. ``RelWithDebInfo``),
  pass ``/OPT:REF,ICF`` explicitly to enable those link optimizations.

**Call-site size**

- Set ``QUILL_COMPILE_ACTIVE_LOG_LEVEL`` to remove unused level-specific macros such as ``LOG_INFO``; it does not
  remove ``LOG_DYNAMIC`` or the macro-free functions. See :doc:`log_levels`.
- Each fixed-level statement stores a ``"path:line"`` string and function name. ``QUILL_DISABLE_FILE_INFO`` and
  ``QUILL_DISABLE_FUNCTION_NAME`` omit them. ``-fmacro-prefix-map=<source dir>/=`` shortens paths.
- With many logging sites, try GCC ``-O2`` or ``-Os``. At ``-O3`` GCC can inline hundreds of bytes at each site.
  The other settings more often leave a level check and a shared call for a given pack of argument types.

**Queue and buffer size**

Reduce ``FrontendOptions::initial_queue_capacity`` (default 128 KiB) and use a bounded queue to limit
per-thread memory. It allocates twice its configured capacity. Size it for the largest record, including
its header and arguments such as the full contents of a ``std::string``. See :ref:`frontend_options` for
oversized records, full queues and the backend-thread exception to blocking.

Reduce the backend's transit-event capacity and limits too. ``BackendOptions::transit_events_hard_limit``
counts events per producer, regardless of formatted message size. Each ``FileSink`` also holds a 256 KiB
write buffer, which ``FileSinkConfig::set_write_buffer_size()`` can make smaller.

.. literalinclude:: snippets/quill_docs_small_footprint.cpp
   :language: cpp
   :linenos:

Is logging from a shared library slower?
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

On Linux, ``-fPIC`` can add a dynamic TLS lookup to every enabled call (e.g. ``__tls_get_addr`` on x86-64).
``-ftls-model=initial-exec`` avoids it for libraries linked at startup. A library built this way can fail to
load with ``dlopen()``.

With MSVC, startup-linked and ``LoadLibrary()`` DLLs read ``thread_local`` state using the same instructions as
an executable, without a special flag or function call. ``QUILL_DLL_IMPORT`` also preserves static-build
call-site code, entering the other DLL only for slow paths such as first use and flushing.

I am using Quill in tests and each test starts and stops the backend making it very slow
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

If a test needs no output, skip ``Backend::start()`` and ``Backend::stop()``. Records can still queue, subject
to the :doc:`queue's capacity and policy <frontend_options>`. If a test needs output, use
:ref:`synchronous logging <backend_options:synchronous logging>`, or choose the system clock for all its loggers: both
avoid the :ref:`TSC calibration <timestamp_types:timestamp methods>`, which takes about 10 ms once in each process.
To check what the code logs, see :ref:`recipes:checking logs in unit tests`.

The backend thread consumes too much CPU
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Check :cpp:member:`BackendOptions::sleep_duration`. Zero with the default idle policy busy-waits on a core.
Increase the sleep duration to reduce CPU use at the cost of write latency. See :ref:`backend_options:idle waits`
for :cpp:member:`BackendOptions::spin_wait_duration` and explicit wake-ups.

Each process that logs runs its own backend, and an idle backend still wakes once per ``sleep_duration``. A hundred
or more backends that share a core, for example many processes pinned to the same CPU, can keep it busy with these
wake-ups alone and delay each other's writes. Give :cpp:member:`BackendOptions::cpu_affinity` several cores, so the
operating system can move the backends between them, or raise ``sleep_duration`` to a few milliseconds.

Logging drains the battery of a mobile device
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Frequent wake-ups keep a processor out of deep sleep even when average CPU use is low. Log calls never wake the
backend; it wakes after each ``sleep_duration`` (10 ms by default on Android). On mobile, try a sleep
of tens of milliseconds or more if logcat and other sinks can wait that long. For infrequent events, combine
a long sleep with :ref:`explicit notification <backend_options:idle waits>`.

Advanced Configuration
-----------------------

How do I ensure logs aren't lost on application crash?
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Enable the built-in handler with ``SignalHandlerOptions`` at startup, or call
``simple_logger_with_signal_handler()`` instead of ``simple_logger()``. Preservation is best effort. Follow
:ref:`overview:handling application crashes` for Windows CRT setup, supported signals and custom-handler
constraints.

How can I use different queue behaviors for production vs simulation/debug?
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

For distinct policies, select dropping or blocking :ref:`frontend options <frontend_options>` in separate
build configurations. For one build, use a dropping queue and enable ``logger->set_immediate_flush(1000)``
only in simulation. Periodic waits let the backend catch up, but a burst can still overflow between waits.
Choose blocking for records that must be retained.

Can I keep logging while ``Backend::stop()`` is running?
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Stop or join producers first. ``Backend::stop()`` normally waits for empty queues, which continued logging can
prevent. :ref:`backend_options:shutdown` covers disabling the drain and restarting. The standard
``Backend::start()`` path registers shutdown at normal process exit. Stop explicitly if you need an earlier,
deterministic shutdown.

Can I log from destructors of static/global objects?
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Yes, when the backend started before the object was constructed, as static objects are destroyed in reverse order,
and you do not call ``Backend::stop()`` yourself. For a global object, start the backend in its constructor. When all
such objects call one function that starts it, this also works across source files, whose global objects are
constructed in an unspecified order:

.. literalinclude:: snippets/quill_docs_static_objects.cpp
   :language: cpp
   :linenos:

An object constructed earlier logs after the backend has stopped: its message is lost, or the program crashes
because the logger is already destroyed. The program can also crash when a thread other than the main thread calls
``std::exit()``, calls ``fork()`` before the backend has started, or loads a plugin that has its own copy of Quill.

**Windows DLLs.** Do not log from the destructors of a DLL's static objects. When the process exits, they run after
the backend thread has ended: messages can be lost, and ``flush_log()`` can hang. Starting the backend in the
constructor of a global object of a DLL hangs as well. Start and stop it in functions that the DLL exports, see
:ref:`unloading a shared library <faq:can i unload a shared library or plugin that logs with quill?>`.

Can I log from destructors of thread-local objects?
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Only while Quill's context is alive. If a ``thread_local`` object initializes before the thread's first log,
its destructor runs after Quill's context destructor. The backend may already have reclaimed that context.
If destructor logging is unavoidable, initialize Quill on the same thread before first accessing the object.

.. code-block:: cpp

   quill::Frontend::preallocate();
   initialize_or_access_my_thread_local_object();

This orders the object's destruction before Quill's. Keep the backend running and the logger valid. Prefer
explicit cleanup before thread exit. With MSVC, the call does not help when Quill is in a DLL and the object is in the
executable: the thread-local objects of a DLL are always destroyed first.

Can I unload a shared library or plugin that logs with Quill?
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Pending records, including backtraces, refer to call-site metadata and decoder code in the library. Complete
cleanup **before** ``dlclose()`` or ``FreeLibrary()``, outside ``DllMain`` and other unload callbacks.

**Library-owned loggers.** Export a cleanup function and call it before unloading. Order matters.

1. Release the library's sink pointers. A sink still held when the logger is removed can stay registered
   even after the library releases it.
2. Call ``Frontend::remove_logger_blocking()`` on each logger the library created while the backend runs.
3. If the library started the backend, call ``Backend::stop()``. Stopping alone preserves logger and sink
   registrations for restart. See ``examples/shared_library``.

Do not unload a library that creates a ``QtSink``: Qt can still have lines of it to show. Create the sink in the
application instead.

**Application-owned logger.** Keep the logger registered. On each library thread, call ``flush_log()`` after
its final library statement. Another thread's flush can miss a record with an equal timestamp. After those
calls return, the unloading thread calls ``flush_backtrace()`` if the logger stores a backtrace, then
``flush_log()``. Unload only after this final flush returns.

On Linux, an application that loads such a library with ``dlopen()`` must be linked with ``-rdynamic``, CMake's
``ENABLE_EXPORTS``, as the library uses its Quill. With GCC, compile the library with ``-fno-gnu-unique``: otherwise
``dlclose()`` can leave it loaded without an error, and loading a newer build of it runs the old code.

**Several plugins that each contain Quill, on Linux.** The dynamic loader merges their copies of Quill when GCC
compiles them, also with ``RTLD_LOCAL`` and ``-fvisibility=hidden``: ``Backend::stop()`` in one plugin stops the logging
of the others, and unloading one without the cleanup above crashes the program. To give each plugin its own Quill, link
it with a version script, ``-Wl,--version-script=plugin.map``, that exports only its entry points, here the functions
named ``plugin_*``:

.. code-block:: text

   { global: plugin_*; local: *; };

Also set ``BackendOptions::check_backend_singleton_instance = false``, as a second backend in the process is an error
otherwise. ``dlclose()`` unloads such a plugin only after the threads that logged in it have ended.

**One Quill for the program and its DLLs, on Windows.** Each executable or DLL that compiles Quill's setup headers has
a Quill of its own, with its own queues and backend. To share one, let one of them own it: define ``QUILL_DLL_EXPORT``
to compile the owner and ``QUILL_DLL_IMPORT`` to compile the others, and link these to the owner. Build all of them with
the same DLL runtime, ``/MD`` or ``/MDd``. See `examples/shared_library
<https://github.com/odygrd/quill/tree/master/examples/shared_library>`_.

**Backend in a Windows DLL.** When the backend runs in a DLL, stop it explicitly before the process exits
and before ``FreeLibrary()``, e.g. with a function that the DLL exports and that the executable registers
with ``std::atexit`` after starting the backend. The ``std::atexit`` handlers of a DLL, such as the one
``Backend::start()`` registers, run after ``ExitProcess`` has ended the backend thread, so the exit can hang,
and ``FreeLibrary()`` does not unload a DLL whose backend thread is running (with MinGW it hangs).
If the executable cannot call such a function, set ``BackendOptions::synchronous`` in the DLL. Without a backend thread
no record is lost, and the exit can hang only if it ends another thread inside a call to Quill.

**MinGW.** ``QUILL_DLL_EXPORT`` and ``QUILL_DLL_IMPORT`` have no effect with MinGW, so only one DLL or
executable may contain Quill code. The others include no C++ header of Quill and log through functions that
it exports, such as those of the :doc:`C API <c_api>`.

Can I use Quill with fork()?
~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Yes. The child process has the loggers and sinks of its parent, but no backend thread: call ``Backend::start()``
again in a child that logs, also after ``daemon()``. A daemon that closes all file descriptors does so before it creates
its sinks. Several processes cannot write to one :doc:`compact file <compact_logging>`, so such a child needs a logger
with a ``CompactFileSink`` for a file of its own.

.. literalinclude:: snippets/quill_docs_fork.cpp
   :language: cpp
   :linenos:

Can several processes write to the same log file?
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Yes, on a local disk, with a ``FileSink`` that keeps its default open mode and write buffer. Each process appends blocks
of whole lines, so lines do not mix, except when the system cuts a write short, such as on a full disk. The lines of
one process stay in order, but the file is not sorted by time.

Give each process its own file on a network drive, with open mode ``'w'``, or with a rotating sink: processes that
rotate the same file lose lines without an error.

Can I use Quill in CUDA code compiled with nvcc?
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Yes, from host code. Include Quill in a ``.cu`` file and log on the CPU, including from a function that
``cudaLaunchHostFunc()`` runs between the kernels of a stream: the log call only queues its arguments, so the
work queued after it waits less. Kernels cannot call Quill. CI builds and runs Quill's tests with nvcc from
CUDA 12 and 13.

In a ``.cu`` file that uses the function API (``quill/LogFunctions.h``), do not put ``using namespace quill;``
at global scope. nvcc compiles CUDA's math header after your code, and its unqualified ``log()`` calls then
become ambiguous with ``quill::log``. Write ``quill::info(...)``, or put the using-directive inside a function.

Can I use Quill in WebAssembly?
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Yes, with Emscripten, in the browser and in Node.js. ``ConsoleSink`` prints to the JavaScript console, and
``FileSink`` writes to Emscripten's file system, which is in memory unless you mount another one.

Without threads, set ``BackendOptions::synchronous``: each log call then writes its record itself. To keep the backend
thread, compile and link with ``-pthread``, and add ``-sPROXY_TO_PTHREAD`` so that ``flush_log()`` does not block the
page. Browsers run threads only on a page that is served with the ``Cross-Origin-Opener-Policy: same-origin`` and
``Cross-Origin-Embedder-Policy: require-corp`` headers. A command-line program with threads ends only when it is linked
with ``-sEXIT_RUNTIME`` and calls ``Backend::stop()`` before ``main()`` returns.

Troubleshooting
----------------

I see MSVC warning C4275 when exporting a class from a wrapper DLL
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

C4275 can occur when a wrapper DLL exports a class derived from a Quill type without a DLL interface,
such as a custom filter. Create and attach concrete extension classes privately in the DLL that owns setup.
Export small functions or opaque handles. For lookup by logger or sink name, keep a private registry of
wrapper-owned pointers or callbacks.

This keeps C++ layout, STL members, vtables, constructors, destructors and allocator ownership within the DLL.

My log messages are not appearing
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Call ``quill::Backend::start()`` early in ``main()`` so the worker can process queued records. ``simple_logger()``
starts it automatically.

``LOG_DEBUG`` and the ``LOG_TRACE`` macros print nothing until :doc:`the log level <log_levels>` of the logger, ``Info``
by default, is lowered. The last records before a crash or ``abort()`` need the
:ref:`signal handler <overview:handling application crashes>`. Records logged after ``Backend::stop()`` are written only
if the backend starts again.

Linker error: undefined reference to ``backend_running_flag`` or ``get_scoped_thread_context_impl``
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

The linker reports these or other functions of ``quill::detail``, such as ``synchronous_backend`` and
``backend_thread_flag``, when no source file of the program includes ``quill/Backend.h`` and calls
``Backend::start()``. With MSVC the error is LNK2019. One file is enough: the files that log do not need that header.
With a :ref:`setup library <faq:what is the best way to setup quill?>`, link it to every executable, tests included.

A Windows DLL that logs with a logger of another module gets these errors too. Do not include that header in the DLL:
it would get a Quill of its own, and what it logs would never be written. Let it use the Quill of the other module, see
:ref:`faq:can i unload a shared library or plugin that logs with quill?`.

I see ``LOG_INFO`` macro conflicts with syslog.h, SyslogSink or SystemdSink
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

``<syslog.h>``, which ``SyslogSink.h`` and ``SystemdSink.h`` include, defines names such as ``LOG_INFO`` and
``LOG_WARNING``. Define ``QUILL_DISABLE_NON_PREFIXED_MACROS`` to have only ``QUILL_LOG_INFO`` and the other prefixed
macros, or isolate the header as :ref:`sink_types:syslogsink` shows.

I get compile errors with X11 headers
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

X11, which the native headers of SDL, GLFW and FLTK include, defines macros named ``None`` and ``Always``. Include
Quill before these headers, or ``#undef`` both names first. Code after them that uses such a name, e.g.
``quill::LogLevel::None``, needs the ``#undef`` as well.

I get compile errors with the Windows headers
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

The setup headers of Quill, such as ``quill/Backend.h`` and the sinks, include ``<windows.h>`` with
``WIN32_LEAN_AND_MEAN`` and ``NOMINMAX``. A source file or precompiled header that needs more of it, e.g.
``CoInitializeEx()`` or the ``max`` macro, must include ``<windows.h>`` before them.

Compile error when logging an STL container
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Include the matching codec header, e.g. ``quill/std/Map.h`` for ``std::map``. Nested containers need headers
for every layer. See the :ref:`vector-of-pairs example <recipes:logging nested stl library types>`.

Clang-Tidy warns about my log statements
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Each log statement adds to the count of ``readability-function-cognitive-complexity``, and
``bugprone-lambda-function-name`` reports each one inside a lambda, where ``%(caller_function)`` is ``operator()``.
With Clang-Tidy 18 or later, both checks can ignore macros:

.. code-block:: yaml

    CheckOptions:
      readability-function-cognitive-complexity.IgnoreMacros: true
      bugprone-lambda-function-name.IgnoreMacros: true

Application hangs on shutdown
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

``Logger::flush_log()`` and ``Frontend::remove_logger_blocking()`` return at once when called without a
running backend, and cannot run in a backend callback. A request queued after the final drain of
``Backend::stop()``, or a call blocked on a full blocking queue when the backend stops, still
waits, so stop producers before the worker drains. See :ref:`loggers:logger removal` and
:ref:`backend_options:shutdown`. A sink that waits, e.g. to write to a pipe that nobody reads, keeps the exit waiting
too.

On Windows the final drain of a normal exit runs inside the CRT's ``atexit`` processing, which holds a lock
that registering another exit handler needs. A sink, formatter or codec that first initializes a
function-local ``static`` with a destructor during that drain, or MinGW's first ``printf("%f")``, waits for
that lock forever. Initialize such statics before ``Backend::start()``, as one constructed later is destroyed
before the drain on every platform, or call ``Backend::stop()`` before ``main()`` returns. With the backend in
a DLL, see :ref:`unloading a shared library <faq:can i unload a shared library or plugin that logs with quill?>`.
