.. title:: C++ Logging Library Benchmarks: Latency, Throughput, Compile Time

.. meta::
   :description: Comprehensive C++ logging library benchmarks: call latency, throughput and compile time of Quill, spdlog, fmtlog, BqLog, XTR, NanoLog, MS BinLog, Reckless, g3log, Boost.Log, CppLogging, haclog and lwlog on Linux and Windows.

.. _benchmarks:

Comprehensive C++ Logging Library Benchmarks
============================================

Open-source C++ logging libraries compared on Linux with Intel, AMD and ARM64 CPUs (GCC) and on Windows (MSVC).

.. rst-class:: quill-meta

*Benchmarks last updated: January 2027*

.. toctree::
   :hidden:

   benchmarks_asynchronous
   benchmarks_synchronous
   benchmarks_compile_time
   benchmarks_library_notes

.. rubric:: :doc:`Asynchronous Logging <benchmarks_asynchronous>`

The log call hands the message to a backend thread, which writes it to the file. This is the mode Quill is made for, and
the one to use in an application.

.. rst-class:: quill-doc-cards quill-doc-cards-wide

- :si-icon:`octicons/zap-16` :doc:`Log Call Latency <benchmarks_latency>` *How long a log call takes on the calling
  thread for numbers, large strings, STL containers, mixed arguments and many call sites: one call at a time, in
  bursts, with a cold cache and for disabled statements.*
- :si-icon:`octicons/pulse-16` :doc:`Throughput <benchmarks_throughput>` *How many messages per second each library
  writes to a text or binary log file, with one and four producer threads, and the size of each binary file.*
- :si-icon:`octicons/cpu-16` :doc:`Backend Placement and NUMA <benchmarks_backend_placement>` *What changes when the
  backend runs on the other socket of a two-socket server, or on another CCX or die of an AMD CPU, than the threads that
  log, and the option that makes these log calls faster on AMD CPUs.*

.. rubric:: :doc:`Synchronous Logging <benchmarks_synchronous>`

Quill is mainly an asynchronous library, but it also supports synchronous logging, for small tools and debugging: the
log call writes the message to the file itself. Only some of the other libraries can do both.

.. rst-class:: quill-doc-cards quill-doc-cards-wide

- :si-icon:`octicons/zap-16` :ref:`Log Call Latency <benchmarks_synchronous:log call latency>` *How long a log call
  takes when it also writes to the file: one call at a time and in bursts.*
- :si-icon:`octicons/pulse-16` :ref:`Throughput <benchmarks_synchronous:throughput>` *How many messages per second each
  library writes without a backend thread, with one and four threads.*

.. rubric:: Compile Time and Library Notes

.. rst-class:: quill-doc-cards quill-doc-cards-wide

- :si-icon:`octicons/stopwatch-16` :doc:`Compile Time <benchmarks_compile_time>` *How long code full of log statements
  takes to build, with interactive compile-time profiles.*
- :si-icon:`octicons/checklist-16` :doc:`Library Notes and Verdict <benchmarks_library_notes>` *How each library works
  and its trade-offs, such as a backend thread that spins or a queue that grows without limit, so you can choose
  for your own workload rather than by one number.*

.. rubric:: Python

.. rst-class:: quill-doc-cards quill-doc-cards-wide

- :si-icon:`simple/python` :ref:`Logging from Python <python:benchmark>` *Quill through its C API against logging,
  structlog and loguru: messages per second and the time of a log call.*

The libraries are :ref:`Quill <benchmarks_library_notes:quill>`, :ref:`spdlog <benchmarks_library_notes:spdlog>`,
:ref:`fmtlog <benchmarks_library_notes:fmtlog>`, :ref:`BqLog <benchmarks_library_notes:bqlog>`,
:ref:`XTR <benchmarks_library_notes:xtr>`, :ref:`PlatformLab NanoLog <benchmarks_library_notes:platformlab nanolog>`,
:ref:`Iyengar NanoLog <benchmarks_library_notes:iyengar nanolog>`, :ref:`MS BinLog <benchmarks_library_notes:ms binlog>`,
:ref:`Reckless <benchmarks_library_notes:reckless>`, :ref:`g3log <benchmarks_library_notes:g3log>`,
:ref:`Boost.Log <benchmarks_library_notes:boost.log>`, :ref:`CppLogging <benchmarks_library_notes:cpplogging>`,
:ref:`haclog <benchmarks_library_notes:haclog>` and :ref:`lwlog <benchmarks_library_notes:lwlog>`. The benchmarks are
maintained by the Quill project; their code is in the
`logger_benchmarks <https://github.com/odygrd/logger_benchmarks>`__ repository, so anyone can check the setup of each
library and reproduce the results.

Reading the Results
-------------------

- Latency is in nanoseconds and lower is better; throughput is in millions of messages per second and higher is
  better.
- A percentile is the time below which that share of calls finished: the 99th percentile is the slowest 1 in 100
  calls. The tails show how often a logger stalls your thread, which the median hides.
- Differences of a few nanoseconds at the top of the latency tables are within run-to-run noise.
- Compare libraries within one platform, not one platform with another: the Windows machine is not tuned for
  benchmarking, and the ARM64 one is a virtual machine.
- Each chart is drawn from the table below it. Latency tables are sorted by the 90th percentile and throughput
  tables by messages per second. Hover over a library for all its numbers, click it to highlight it in every
  chart, and use the buttons to change the percentile, the view or the scale of all charts at once. Tabs with
  the same name switch together across the page.

How the Benchmarks Are Run
--------------------------

- **Same settings**, where a library has them: a backend thread that never sleeps, so no library pays for waking
  up; its default queue size, blocking when the queue is full so no message is dropped; and timestamps read on the
  calling thread. The one exception is Quill's bounded dropping queue, a variant shown next to its default queue,
  which is given :ref:`512 KiB per thread <benchmarks_latency:burst of 20 calls>`. The
  :doc:`library notes <benchmarks_library_notes>` list what this changes from each library's defaults.
- **Same work**: every library logs the same messages, with the log pattern closest to time, thread, file and
  line, level and message that it offers. Some cannot print every field: BqLog, Reckless and CppLogging, for
  example, have no file and line. Where formatting is timed, Quill's pattern leaves out the padding of its default
  one.
- **Pinned threads**: the calling threads and the backend thread each run on their own CPU core, and share an L3 cache.
  :doc:`Backend Placement and NUMA <benchmarks_backend_placement>` shows the difference when they do not.
- **Warm-up**: every thread logs before timing starts, and the first samples of each run are discarded, so
  creating queues and first-time costs are not measured.
- **Three runs**: the whole suite runs three times, each time in a random order. The latency tables show each
  library's best run, the one with the lowest 90th, then 95th, 99th and 99.9th percentile. The throughput tables show
  the median of its runs, as a few :ref:`binary logs <benchmarks_throughput:binary logs>` vary a lot from run to run.
  The same rules apply to every library.
- **Every message checked**: after each run the lines of every text log file are counted, and a run that lost a
  message is not published. The count does not cover the text of a line: :ref:`lwlog <benchmarks_library_notes:lwlog>`
  writes the right number of lines with wrong values in them, and on ARM64
  :ref:`fmtlog <benchmarks_library_notes:fmtlog>` a few.
- **Pinned versions**: every library is built from the version recorded in logger_benchmarks'
  `vendor_manifest.json <https://github.com/odygrd/logger_benchmarks/blob/master/vendor_manifest.json>`__, all with
  the same compiler and flags, listed for each platform below.

System Configuration
--------------------

.. md-tab-set::
   :class: bench-tabs bench-tabs-platform

   .. md-tab-item:: Linux Intel (GCC)

      - **Quill Version:** v15.0.0
      - **OS:** Linux RHEL 9.4
      - **CPU:** Intel Core i5-12600 (12th Gen) @ 4.8 GHz
      - **Compiler:** GCC 14.2
      - **Build:** C++20, Release with ``-m64 -march=x86-64-v3``
      - **Benchmark-Tuned System:** CPUs 1 to 5 isolated and interrupts on CPU 0, as the command line shows.

      - **Command Line Parameters:**

        .. code-block:: shell

           $ cat /proc/cmdline
           BOOT_IMAGE=(hd0,gpt2)/vmlinuz-5.14.0-611.47.1.el9_7.x86_64+rt root=/dev/mapper/rhel-root ro crashkernel=1G-4G:192M,4G-64G:256M,64G-:512M resume=/dev/mapper/rhel-swap rd.lvm.lv=rhel/root rd.lvm.lv=rhel/swap rhgb quiet nohz=on nohz_full=1-5 rcu_nocbs=1-5 rcu_nocb_poll isolcpus=domain,managed_irq,1-5 mitigations=off transparent_hugepage=never intel_pstate=disable nosoftlockup irqaffinity=0 skew_tick=1 audit=0 nmi_watchdog=0 nowatchdog spec_store_bypass_disable=off spectre_v2=off iommu=pt

   .. md-tab-item:: Linux AMD (GCC)

      - **Quill Version:** v15.0.0
      - **OS:** AlmaLinux 10.3, kernel 6.12
      - **CPU:** AMD Ryzen 9 9950X (Zen 5), 16 cores on two CCDs of 8, up to 5.7 GHz
      - **Memory:** 192 GB DDR5 (4 x 48 GB at 3600 MT/s). The latency benchmarks ran on a second machine, the same
        except for its 128 GB (4 x 32 GB at 3600 MT/s).
      - **Compiler:** GCC 14.4
      - **Build:** C++20, Release with ``-m64 -march=x86-64-v3``
      - **Benchmark-Tuned System:** Tuned like the Intel system: SMT off, CPUs 1 to 7 of the first CCD isolated, the
        ``performance`` policy of ``amd-pstate-epp`` with boost on, and interrupts on CPU 0. The calling threads, the
        backend thread and the main thread share the first CCD and its L3 cache. BIOS settings such as C-states are
        at their defaults.
      - **Timer Resolution:** Its timestamp counter advances in steps of about 10 ns, too coarse to tell the fastest
        libraries apart on one call. Every latency scenario is shown for it; the tables that time one call per
        sample (single call, cold cache and disabled cold) carry a note. See
        :ref:`Timer Resolution <benchmarks_latency:timer resolution>`.

      - **Command Line Parameters:**

        .. code-block:: shell

           $ cat /proc/cmdline
           BOOT_IMAGE=(md/0)/boot/vmlinuz-6.12.0-264.24.1.el10_3.x86_64 root=UUID=6e505cc9-2cbe-4708-8dd2-609ca6679b52 ro console=tty0 console=ttyS0,115200n8 no_timer_check biosdevname=0 net.ifnames=0 rd.auto=1 rd.md=1 nosmt isolcpus=domain,managed_irq,1-7 nohz_full=1-7 rcu_nocbs=1-7 rcu_nocb_poll irqaffinity=0 mitigations=off transparent_hugepage=never nosoftlockup skew_tick=1 audit=0 nmi_watchdog=0 nowatchdog

   .. md-tab-item:: Linux ARM64 (GCC)

      - **Quill Version:** v15.0.0
      - **OS:** Linux RHEL 10.3, kernel 6.12
      - **CPU:** AWS Graviton5 (Arm Neoverse V3), 8 cores with 2 MiB of L2 each and a shared L3 cache
      - **Machine:** An AWS ``c9g.2xlarge`` virtual machine with 16 GiB of memory. Each of its virtual CPUs is a
        physical core, but other virtual machines share the host, so results vary more between runs: in
        one of the three runs some bursts took up to about 70% longer.
      - **Compiler:** GCC 14.4
      - **Build:** C++20, Release with ``-march=armv8.2-a``
      - **Benchmark-Tuned System:** Tuned like the Intel system: CPUs 1 to 5 isolated and interrupts on CPU 0.
      - **Not Built on ARM64:** XTR, PlatformLab NanoLog and Reckless, which contain x86 assembly.
      - **fmtlog** reads the system clock for its timestamps here, as it uses the CPU's counter only on x86.

      - **Command Line Parameters:**

        .. code-block:: shell

           $ cat /proc/cmdline
           BOOT_IMAGE=(hd0,gpt2)/boot/vmlinuz-6.12.0-264.20.1.el10_3.aarch64 root=UUID=380ad9d4-a199-4dc6-ab94-605337169cdb console=tty0 console=ttyS0,115200n8 nvme_core.io_timeout=4294967295 crashkernel=2G-4G:256M,4G-64G:320M,64G-:576M isolcpus=domain,managed_irq,1-5 nohz_full=1-5 rcu_nocbs=1-5 rcu_nocb_poll irqaffinity=0 mitigations=off transparent_hugepage=never nosoftlockup skew_tick=1 audit=0 nmi_watchdog=0 nowatchdog

   .. md-tab-item:: Windows Intel (MSVC)

      - **Quill Version:** v15.0.0
      - **OS:** Windows 11 Home 26H2 (build 26300)
      - **CPU:** Intel Core i5-12600K (12th Gen), 6 P-cores + 4 E-cores, up to 4.9 GHz
      - **Compiler:** MSVC 19.44 (Visual Studio 2022)
      - **Build:** C++20, Release with ``/O2 /arch:AVX2``
      - **Not Tuned for Benchmarking:** No isolated CPUs and the default Balanced power plan, so the 99th and 99.9th
        percentiles are noisier than on the tuned Linux systems. The benchmarks and the method are the same as on
        Linux; they run at high priority, with every benchmark thread pinned to its own P-core (no SMT siblings, no
        E-cores).
      - **Extra Runs:** the results that varied most between the three runs ran three more times, and their
        latency tables show the best of six: for every library except CppLogging, haclog and lwlog, Quill included, the
        hot and cold disabled statement, the mixed arguments and the cold cache tables of numbers and large
        strings; and one latency table each of g3log, spdlog and MS BinLog, and two of fmtlog. CppLogging, haclog and
        lwlog ran later under the same rule, with six runs for most of CppLogging's cold cache and single call results
        and its disabled statement, and for haclog's bursts of large strings and mixed arguments. In the throughput
        tables, the text logs of BqLog and spdlog and the binary log of CppLogging with one producer, and MS BinLog
        with four, are the median of six. In :doc:`synchronous logging <benchmarks_synchronous>`, the bursts and the
        single calls with mixed arguments show the best of six, for every library.
      - **Not Built on Windows:** XTR (Linux and FreeBSD only), PlatformLab NanoLog (Linux only), Iyengar NanoLog
        (does not compile with MSVC) and Reckless (conflicts with the current Windows SDK headers).
