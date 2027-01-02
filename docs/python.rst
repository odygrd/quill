.. title:: Fast Asynchronous Logging in Python

.. meta::
   :description: Fast asynchronous logging for Python: the C++ thread of Quill writes the log file without the GIL. How to use it with ctypes, and a benchmark against logging, structlog and loguru.

Python
======

A Python program can log with Quill too, through its :doc:`C API <c_api>`:

.. code:: python

   logger = Logger("app.log")
   logger.info(f"Request {42} took {12.5:.2f} ms")

The log call only hands over the message. The backend thread of Quill formats the line and writes it to the file. It is
a C++ thread, so it never needs Python's interpreter lock (GIL), and your Python code keeps running meanwhile.

Benchmark
---------

Quill writes more than three times as many messages per second as the popular Python loggers, and a log call takes less
than a third of the time:

.. raw:: html

   <div class="bench-chart" data-title="Logging from Python"></div>

.. list-table::
   :header-rows: 1
   :class: bench-table bench-center

   * - Logger
     - messages per second
     - log call (µs)
     - log call, another thread busy (µs)
   * - Quill
     - 660,000
     - 1.6
     - 1.6
   * - structlog
     - 186,000
     - 5.3
     - 5,100
   * - logging
     - 153,000
     - 6.6
     - 5,100
   * - logging with a queue
     - 110,000
     - 5.4
     - 5.4
   * - loguru
     - 105,000
     - 9.5
     - 5,100
   * - loguru with enqueue
     - 29,000
     - 24
     - 28

- **Several processes:** each process has its own backend thread, which does not need a CPU of its own. With one CPU for
  the whole process, Quill still writes 574,000 messages per second, three times as many as ``structlog``.
- **Several threads:** ``logging``, ``structlog`` and ``loguru`` give up the GIL to write the file. If another thread is
  busy with Python code, it takes the GIL and can keep it for 5 ms, while the log call waits. A log call of Quill does
  not give up the GIL. In a free-threaded Python, with the GIL disabled, there is no such wait.
- **Queues:** with a ``QueueHandler`` for ``logging`` and ``enqueue=True`` for ``loguru``, most log calls avoid this
  wait, as a second Python thread writes the file. But that thread needs the GIL too, so it takes the time from your own
  code, and the program writes fewer messages than without the queue.

Every logger writes the time, the thread, the file and line, the level and the message, ``structlog`` as JSON and the
others as text. Quill writes many lines to the file at once, and the others write each line on its own. The messages per
second count until the last message is in the file, and the log call is the median.

Measured with `compare_python_loggers.py
<https://github.com/odygrd/quill/blob/master/examples/c_api/compare_python_loggers.py>`_ and Python 3.14, structlog 26.1
and loguru 0.8, on the Linux Intel machine of the :doc:`benchmarks <benchmarks>`, with each thread on its own CPU.

Run the Example
---------------

Python does not link with Quill. It loads a shared library with Quill in it while the program runs, with ``ctypes``,
which comes with Python. So there is no package to install, only the library to build. Quill is header-only, and one
command does it:

.. md-tab-set::

   .. md-tab-item:: Linux and macOS

      .. code:: shell

         git clone https://github.com/odygrd/quill.git

         # Build the shared library
         g++ -std=c++17 -O3 -shared -fPIC -pthread -I quill/include -o libquill_c_api.so \
           quill/examples/c_api/quill_c_api.cpp

         # Run the example with the path of the library
         python3 quill/examples/c_api/log_from_python.py ./libquill_c_api.so

   .. md-tab-item:: Windows

      In the ``x64 Native Tools Command Prompt`` of Visual Studio:

      .. code:: bat

         git clone https://github.com/odygrd/quill.git

         rem Build the shared library
         cl /std:c++17 /O2 /EHsc /MD /LD /DQUILL_DLL_EXPORT /I quill\include ^
           quill\examples\c_api\quill_c_api.cpp

         rem Run the example with the path of the library
         python quill\examples\c_api\log_from_python.py .\quill_c_api.dll

.. code:: text

   2027-01-01 22:57:57.970555644 [2874044] log_from_python.py:69        LOG_INFO      Hello from Python!
   2027-01-01 22:57:57.970564956 [2874044] log_from_python.py:70        LOG_INFO      Request 42 took 12.50 ms

To build the library with CMake, see :ref:`c_api:shared libraries and other languages`.

The Example
-----------

.. literalinclude:: ../examples/c_api/log_from_python.py
   :language: python
   :linenos:

To use it in your program:

- **Messages:** pass the message as the argument of ``"{}"``, as the example does. Quill copies the arguments but not
  the format string, and braces in the message then need no escaping. A NUL character ends the message.
- **Several processes:** each process creates its own ``Logger``, also after a fork, and writes its own file, e.g.
  ``Logger(f"app_{os.getpid()}.log")``. In a worker of ``multiprocessing`` or ``concurrent.futures``, end each task with
  ``logger.flush()``: such a process can end without calling the functions of ``atexit``, and then loses the messages
  that are not written yet.
- **Other levels:** they have the numbers of :cpp:enum:`quill_log_level`.
- **JSON, other sinks or another pattern:** create the logger in a C++ function of the library, such as
  ``init_logging()`` in :ref:`c_api:custom loggers`, and call it once, with ``bytes`` for a string:
  ``quill.init_logging(b"app.json")``. Then use ``quill_get_logger`` in the example instead of ``quill_simple_logger``,
  and ``Logger("app")`` is the logger with that name.
- **Windows:** a library built with Visual Studio reads the path of the log file in the code page of Windows. If it has
  characters outside ASCII, pass ``output.encode("mbcs")`` instead of ``os.fsencode(output)``. To see such characters
  in a console window, call ``ctypes.windll.kernel32.SetConsoleOutputCP(65001)`` first.
