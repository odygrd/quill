.. title:: C++ Logging on NUMA Servers: Where to Run the Backend Thread

.. meta::
   :description: Latency and throughput of Quill and other asynchronous C++ loggers when the backend thread runs on the other CPU socket of an AMD EPYC or Intel Xeon NUMA server, or on another CCX or die of an AMD CPU, and the option of Quill that makes these log calls faster on AMD CPUs.

.. _benchmarks_backend_placement:

Backend Placement and NUMA
==========================

In the other benchmarks the backend thread shares an L3 cache with the threads that log, which is the best place for it.
This page shows the difference when it runs further away, on a server with two AMD EPYC CPUs and on one with two Intel
Xeon CPUs:

- **The other socket,** which is another NUMA node.
- **Another CCX or die, on AMD CPUs:** the same socket, but another L3 cache. An AMD CPU has an L3 cache for each group
  of cores, the CCX: on the EPYC here one for each die of 6 cores. The cores of an Intel Xeon usually share one L3
  cache, so this case does not exist there.

What to Expect
--------------

One or two small records in a row usually cost the same everywhere. In a burst of 20 log calls, or with one large
record, the median call takes this many times as long as with the backend on the same L3 cache and without the option:

.. list-table::
   :header-rows: 1
   :class: bench-table bench-center

   * - Backend on
     - Default
     - With ``evict_queue_from_cpu_cache``
     - Use the option?
   * - AMD: other socket
     - 5 to 45
     - 1.7 to 2.9
     - Yes
   * - AMD: another CCX or die
     - 2 to 9
     - 1.4 to 2.6
     - Yes
   * - Intel: other socket
     - 1.2 to 1.9
     - 1.1 to 2.2
     - No

- **On AMD CPUs, set** :cpp:member:`BackendOptions::evict_queue_from_cpu_cache` when the backend runs on another socket,
  CCX or die. Across sockets it makes bursts of log calls and large records 2 to 16 times as fast, and one or two small
  records usually cost the same with and without it.
- **On Intel CPUs, leave it off.** It changes little on the Xeon: bursts of small records get up to 10% faster, and of
  large ones up to 13% slower.
- **Throughput** is 1 to 3% lower with the backend on the other socket, and the same on another CCX or die.
- **Quill is ahead of every other library across sockets:** its log calls are 2 to 4 times as fast as those of the next
  one on the EPYC, and 1.1 to 1.3 times on the Xeon, see :ref:`Other Libraries
  <benchmarks_backend_placement:other libraries>`.

Pin the backend with :cpp:member:`BackendOptions::cpu_affinity` to a CPU that shares its L3 cache with the threads that
log. On Linux, ``lscpu -e`` lists the NUMA node of each CPU and, as the last number of ``L1d:L1i:L2:L3``, its L3 cache.
Only if the backend has to run elsewhere on an AMD CPU, set the option as well:

.. code-block:: cpp

   quill::BackendOptions backend_options;
   backend_options.cpu_affinity = {24};  // a CPU of the other socket
   backend_options.evict_queue_from_cpu_cache = true;  // on AMD CPUs only
   quill::Backend::start(backend_options);

Quill
-----

The median time of a log call in nanoseconds (lower is better), for :ref:`bursts of 20 calls
<benchmarks_latency:burst of 20 calls>` and for :ref:`single calls <benchmarks_latency:single call>` with the payloads
of the latency benchmarks, and the :doc:`throughput <benchmarks_throughput>` of a text log in million messages per
second (higher is better). The option is ``evict_queue_from_cpu_cache``. On the EPYC a single call is timed in
:ref:`steps of 10 ns <benchmarks_latency:timer resolution>`.

.. include:: benchmark_tables/placement_quill.inc

The slowest 1% of the calls follow the same pattern, and there a single small record can wait too. The 99th percentile
in nanoseconds for Mixed Arguments and four threads:

.. list-table::
   :header-rows: 1
   :class: bench-table bench-center

   * - Backend on
     - Option
     - EPYC, burst
     - EPYC, single call
     - Xeon, burst
     - Xeon, single call
   * - Same L3 cache
     - off
     - 32
     - 80
     - 58
     - 104
   * - Other socket
     - off
     - 497
     - 670
     - 95
     - 196
   * - Other socket
     - on
     - 100
     - 430
     - 96
     - 169

Why the Distance Matters
------------------------

Each thread writes its records into its own queue. That memory is on the NUMA node where the thread runs when it first
logs, or calls ``Frontend::preallocate()``: pin the thread before that. What makes the calls slower are the CPU caches:
after the backend has read a record, its core keeps a copy of those cache lines, and the next write to each of them
waits until that core has given up its copy.

How long that takes depends on the CPU. With the backend on the other socket, the first line takes 350 ns on the EPYC
and 180 ns on the Xeon, and each line after it about 28 ns more on the EPYC, but only 6 ns on the Xeon. The time in
nanoseconds to write one line, and 64 lines in a row:

.. list-table::
   :header-rows: 1
   :class: bench-table bench-center

   * - The backend has read the lines
     - EPYC, 1 line
     - EPYC, 64 lines
     - Xeon, 1 line
     - Xeon, 64 lines
   * - No
     - 30
     - 50
     - 34
     - 60
   * - On the same L3 cache
     - 60
     - 170
     - 85
     - 240
   * - On another CCX or die
     - 170
     - 450
     - \-
     - \-
   * - On the other socket
     - 350
     - 2100
     - 180
     - 540
   * - On the other socket, and evicted them
     - 310
     - 360
     - 225
     - 655

- **One or two small records usually do not wait**, because the CPU finishes a few writes after the call has returned.
  The calls wait once it cannot hold any more of them: from about the fifth call in a row on the EPYC and the tenth on
  the Xeon, or with one record of about 1 KB.
- **The option** makes the backend evict the memory it has read from the CPU caches, each time it has caught up with a
  thread. On the EPYC a burst then waits about once for the other socket, and not for every line. On the Xeon there is
  little to gain: a line that is in no cache takes longer there than one that the other socket has read.
- **It is off by default** because it makes the calls slower when the backend shares their L3 cache, as the first rows
  of Quill's table show. It applies to the queues of all threads, also when only some of them run on the other socket.
- **Threads that log very often:** with 20,000 bursts per second from each thread on the EPYC, the option still more
  than halved the median, but the slowest 1% of the calls took up to 40% longer than without it.
- **It has no effect** on CPUs other than x86-64.

Other Libraries
---------------

The same benchmarks for every library, with its backend on the same socket, where it shares an L3 cache with the threads
that log, and on the other socket. The first two tabs are the bursts of 20 calls, the others the throughput of the text
and binary logs.

- **Quill has the fastest log calls across sockets** on both servers. On the EPYC they take 27 to 47 ns with
  ``evict_queue_from_cpu_cache``, and those of the next library, fmtlog, 59 to 164 ns. On the Xeon they take 19 to 65 ns
  without the option, and those of the next libraries, BqLog and fmtlog, 25 to 76 ns.
- **Every library hands its messages to another core,** so the calls of the others usually take longer there too: up to
  15 times as long as on the same socket on the EPYC, and up to 2.4 times on the Xeon.
- **Text logs:** BqLog, Quill and XTR keep their throughput on both servers. Most of the others lose a third to 83% of
  it on the EPYC, and 12 to 57% on the Xeon.
- **Binary logs:** Quill's compact log loses at most 8% of its throughput. Across the sockets of the EPYC it is the
  fastest with one thread, and BqLog's with four. Across those of the Xeon, PlatformLab NanoLog is the fastest with one
  thread, and MS BinLog with four.

The :doc:`library notes <benchmarks_library_notes>` have the settings of each library, and what to know about its
results.

.. include:: benchmark_tables/placement_libraries.inc

System Configuration
--------------------

.. md-tab-set::
   :class: bench-tabs bench-tabs-platform

   .. md-tab-item:: AMD EPYC

      - **Quill Version:** v15.0.0
      - **OS:** AlmaLinux 10.3, kernel 6.12
      - **CPU:** 2 x AMD EPYC 7443 (Zen 3), up to 4.0 GHz, each with 24 cores on 4 dies (CCDs). The 6 cores of a die
        share an L3 cache of 32 MiB, and each socket is one NUMA node.
      - **Memory:** 256 GB DDR4 (8 x 32 GB at 3200 MT/s)
      - **Compiler:** GCC 14.4
      - **Build:** C++20, Release with ``-m64 -march=x86-64-v3``
      - **CPUs Used:** the threads that log on CPUs 1 to 4, the backend on CPU 5 (same L3 cache), 6 (another die) or 24
        (other socket)
      - **Benchmark-Tuned System:** Tuned like the :ref:`Linux AMD system <benchmarks:system configuration>` of the
        other benchmarks: SMT off, the CPUs used isolated, and the ``performance`` governor with boost on.

      - **Command Line Parameters:**

        .. code-block:: shell

           $ cat /proc/cmdline
           BOOT_IMAGE=(hd1,gpt2)/boot/vmlinuz-6.12.0-264.24.1.el10_3.x86_64 root=UUID=1213bcf7-d8d8-4183-af48-d206554f5b36 ro console=tty0 console=ttyS0,115200n8 no_timer_check biosdevname=0 net.ifnames=0 nosmt isolcpus=domain,managed_irq,1-11,24-35 nohz_full=1-11,24-35 rcu_nocbs=1-11,24-35 rcu_nocb_poll irqaffinity=0,12-23,36-47 mitigations=off transparent_hugepage=never numa_balancing=disable nosoftlockup skew_tick=1 audit=0 nmi_watchdog=0 nowatchdog tsc=nowatchdog

   .. md-tab-item:: Intel Xeon

      - **Quill Version:** v15.0.0
      - **OS:** AlmaLinux 10.3, kernel 6.12
      - **CPU:** 2 x Intel Xeon Gold 6330 (Ice Lake), at 2.6 GHz in these benchmarks, each with 28 cores that share an
        L3 cache of 42 MiB. Each socket is one NUMA node.
      - **Memory:** 512 GB DDR4 (16 x 32 GB at 2933 MT/s)
      - **Compiler:** GCC 14.4
      - **Build:** C++20, Release with ``-m64 -march=x86-64-v3``
      - **CPUs Used:** the threads that log on CPUs 1 to 4, the backend on CPU 5 (same L3 cache) or 28 (other socket)
      - **Benchmark-Tuned System:** Tuned like the EPYC: SMT off, the CPUs used isolated, and the ``performance``
        governor with turbo on.

      - **Command Line Parameters:**

        .. code-block:: shell

           $ cat /proc/cmdline
           BOOT_IMAGE=(md/0)/boot/vmlinuz-6.12.0-264.24.1.el10_3.x86_64 root=UUID=c39e9702-6d8e-4b8a-b912-3c8bc6ec84e5 ro console=tty0 console=ttyS0,115200n8 no_timer_check biosdevname=0 net.ifnames=0 rd.auto=1 rd.md=1 nosmt isolcpus=domain,managed_irq,1-11,28-39 nohz_full=1-11,28-39 rcu_nocbs=1-11,28-39 rcu_nocb_poll irqaffinity=0,12-27,40-55 mitigations=off transparent_hugepage=never numa_balancing=disable nosoftlockup skew_tick=1 audit=0 nmi_watchdog=0 nowatchdog tsc=nowatchdog intel_idle.max_cstate=0 processor.max_cstate=1
