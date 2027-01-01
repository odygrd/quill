<div align="center">
  <h1>
    <img src="docs/quill_logo.png" alt="Quill C++ Logging Library" width="120" /><br>
    Quill
  </h1>

  <p><b>Easy-to-Use C++17 Logging and Metrics for Any Application, with Ultra-Low Latency</b></p>

  <p>Text, JSON, logfmt and compact binary logs, metrics, CSV and pcap files.<br>
  Header-only, with {fmt} bundled, and your program compiles only the outputs that it uses.</p>

  <p>
    <a href="https://quillcpp.readthedocs.io" title="Explore the full documentation"><b>Documentation</b></a>
    <span>&nbsp;·&nbsp;</span>
    <a href="https://quillcpp.readthedocs.io/en/latest/features.html" title="Everything Quill can do and how to turn it on"><b>Features</b></a>
    <span>&nbsp;·&nbsp;</span>
    <a href="https://quillcpp.readthedocs.io/en/latest/benchmarks.html" title="Benchmark methodology and results"><b>Benchmarks</b></a>
    <span>&nbsp;·&nbsp;</span>
    <a href="https://quillcpp.readthedocs.io/en/latest/recipes.html" title="Quick reference for common tasks"><b>Recipes</b></a>
    <span>&nbsp;·&nbsp;</span>
    <a href="https://quillcpp.readthedocs.io/en/latest/faq.html" title="Frequently asked questions"><b>FAQ</b></a>
    <span>&nbsp;·&nbsp;</span>
    <a href="https://godbolt.org/z/6d8YofMoc" title="Try Quill live on Compiler Explorer"><b>Try It Online</b></a>
  </p>

  <p>
    <a href="https://github.com/odygrd/quill/actions/workflows/fedora.yml">
      <img src="https://img.shields.io/github/actions/workflow/status/odygrd/quill/fedora.yml?branch=master&label=Fedora&style=flat-square&logo=fedora" alt="fedora-ci" />
    </a>
    <a href="https://github.com/odygrd/quill/actions/workflows/ubuntu.yml">
      <img src="https://img.shields.io/github/actions/workflow/status/odygrd/quill/ubuntu.yml?branch=master&label=Ubuntu&style=flat-square&logo=ubuntu" alt="ubuntu-ci" />
    </a>
    <a href="https://github.com/odygrd/quill/actions/workflows/debian.yml">
      <img src="https://img.shields.io/github/actions/workflow/status/odygrd/quill/debian.yml?branch=master&label=Debian&style=flat-square&logo=debian" alt="debian-ci" />
    </a>
    <a href="https://github.com/odygrd/quill/actions/workflows/almalinux.yml">
      <img src="https://img.shields.io/github/actions/workflow/status/odygrd/quill/almalinux.yml?branch=master&label=AlmaLinux&style=flat-square&logo=almalinux" alt="almalinux-ci" />
    </a>
    <a href="https://github.com/odygrd/quill/actions/workflows/rockylinux.yml">
      <img src="https://img.shields.io/github/actions/workflow/status/odygrd/quill/rockylinux.yml?branch=master&label=Rocky%20Linux&style=flat-square&logo=rockylinux" alt="rockylinux-ci" />
    </a>
    <a href="https://github.com/odygrd/quill/actions/workflows/alpine.yml">
      <img src="https://img.shields.io/github/actions/workflow/status/odygrd/quill/alpine.yml?branch=master&label=Alpine&style=flat-square&logo=alpinelinux" alt="alpine-ci" />
    </a>
    <a href="https://github.com/odygrd/quill/actions/workflows/bsd.yml">
      <img src="https://img.shields.io/github/actions/workflow/status/odygrd/quill/bsd.yml?branch=master&label=BSD&style=flat-square&logo=openbsd" alt="bsd-ci" />
    </a>
    <a href="https://github.com/odygrd/quill/actions/workflows/macos.yml">
      <img src="https://img.shields.io/github/actions/workflow/status/odygrd/quill/macos.yml?branch=master&label=macOS&logoColor=white&style=flat-square&logo=apple" alt="macos-ci" />
    </a>
    <a href="https://github.com/odygrd/quill/actions/workflows/ios.yml">
      <img src="https://img.shields.io/github/actions/workflow/status/odygrd/quill/ios.yml?branch=master&label=iOS&logoColor=white&style=flat-square&logo=apple" alt="ios-ci" />
    </a>
    <a href="https://github.com/odygrd/quill/actions/workflows/android.yml">
      <img src="https://img.shields.io/github/actions/workflow/status/odygrd/quill/android.yml?branch=master&label=Android&style=flat-square&logo=android" alt="android-ci" />
    </a>
    <a href="https://github.com/odygrd/quill/actions/workflows/windows.yml">
      <img src="https://img.shields.io/github/actions/workflow/status/odygrd/quill/windows.yml?branch=master&label=Windows&logoColor=blue&style=flat-square&logo=data:image/svg%2bxml;base64,PHN2ZyB4bWxucz0iaHR0cDovL3d3dy53My5vcmcvMjAwMC9zdmciIGhlaWdodD0iODgiIHdpZHRoPSI4OCIgeG1sbnM6dj0iaHR0cHM6Ly92ZWN0YS5pby9uYW5vIj48cGF0aCBkPSJNMCAxMi40MDJsMzUuNjg3LTQuODYuMDE2IDM0LjQyMy0zNS42Ny4yMDN6bTM1LjY3IDMzLjUyOWwuMDI4IDM0LjQ1M0wuMDI4IDc1LjQ4LjAyNiA0NS43em00LjMyNi0zOS4wMjVMODcuMzE0IDB2NDEuNTI3bC00Ny4zMTguMzc2em00Ny4zMjkgMzkuMzQ5bC0uMDExIDQxLjM0LTQ3LjMxOC02LjY3OC0uMDY2LTM0LjczOXoiIGZpbGw9IiMwMGFkZWYiLz48L3N2Zz4=" alt="windows-ci" />
    </a>
    <a href="https://github.com/odygrd/quill/actions/workflows/wine.yml">
      <img src="https://img.shields.io/github/actions/workflow/status/odygrd/quill/wine.yml?branch=master&label=Wine&style=flat-square&logo=wine" alt="wine-ci" />
    </a>
    <a href="https://github.com/odygrd/quill/actions/workflows/intelllvm.yml">
      <img src="https://img.shields.io/github/actions/workflow/status/odygrd/quill/intelllvm.yml?branch=master&label=Intel%20LLVM&style=flat-square&logo=intel" alt="intel-llvm-ci" />
    </a>
    <a href="https://github.com/odygrd/quill/actions/workflows/cuda.yml">
      <img src="https://img.shields.io/github/actions/workflow/status/odygrd/quill/cuda.yml?branch=master&label=CUDA&style=flat-square&logo=nvidia" alt="cuda-ci" />
    </a>
    <a href="https://github.com/odygrd/quill/actions/workflows/webassembly.yml">
      <img src="https://img.shields.io/github/actions/workflow/status/odygrd/quill/webassembly.yml?branch=master&label=WebAssembly&style=flat-square&logo=webassembly" alt="webassembly-ci" />
    </a>
  </p>

  <p>
    <a href="https://codecov.io/gh/odygrd/quill">
      <img src="https://img.shields.io/codecov/c/gh/odygrd/quill/master.svg?logo=codecov&style=flat-square" alt="Codecov" />
    </a>
    <a href="https://github.com/odygrd/quill/actions/workflows/fuzz.yml">
      <img src="https://img.shields.io/github/actions/workflow/status/odygrd/quill/fuzz.yml?branch=master&label=Fuzz&style=flat-square" alt="fuzz-ci" />
    </a>
    <a href="https://app.codacy.com/gh/odygrd/quill/dashboard?utm_source=gh&utm_medium=referral&utm_content=&utm_campaign=Badge_grade">
      <img src="https://img.shields.io/codacy/grade/cd387bc34658475d98bff84db3ad5287?logo=codacy&style=flat-square" alt="Codacy" />
    </a>
    <a href="https://www.codefactor.io/repository/github/odygrd/quill">
      <img src="https://img.shields.io/codefactor/grade/github/odygrd/quill?logo=codefactor&style=flat-square" alt="CodeFactor" />
    </a>
    <a href="https://opensource.org/licenses/MIT">
      <img src="https://img.shields.io/badge/license-MIT-blue.svg?style=flat-square" alt="license" />
    </a>
    <a href="https://en.wikipedia.org/wiki/C%2B%2B17">
      <img src="https://img.shields.io/badge/language-C%2B%2B17-red.svg?style=flat-square" alt="language" />
    </a>
  </p>

  <p>
    <img src="docs/quill_demo.gif" alt="Logging Demo" width="100%" />
  </p>

  <p>
    <sub>
      <a href="https://github.com/odygrd/quill/issues/new?assignees=&labels=&projects=&template=bug-report.md&title=" title="Report a bug or issue">Report Bug</a>
      <span>&nbsp;·&nbsp;</span>
      <a href="https://github.com/odygrd/quill/issues/new?assignees=&labels=&projects=&template=feature_request.md&title=">Request Feature</a>
    </sub>
  </p>
</div>

---

<p align="center">
  <a href="#-introduction">Introduction</a>
  <span>&nbsp;·&nbsp;</span>
  <a href="#-use-cases">Use Cases</a>
  <span>&nbsp;·&nbsp;</span>
  <a href="#-quick-start">Quick Start</a>
  <span>&nbsp;·&nbsp;</span>
  <a href="#-ai-coding-agents">AI Coding Agents</a>
  <span>&nbsp;·&nbsp;</span>
  <a href="#-features">Features</a>
  <span>&nbsp;·&nbsp;</span>
  <a href="#-performance">Performance</a>
  <span>&nbsp;·&nbsp;</span>
  <a href="#-usage">Usage</a>
  <span>&nbsp;·&nbsp;</span>
  <a href="#-design">Design</a>
  <span>&nbsp;·&nbsp;</span>
  <a href="#-license">License</a>
</p>

---

## ✨ Introduction

**Quill** is a header-only logging library for any application written in **C++17 or later**, from a command-line tool to
a server. One call sets up a logger, and the format strings use the [{fmt}](https://github.com/fmtlib/fmt) syntax:

```c++
#include "quill/LogMacros.h"
#include "quill/SimpleSetup.h"

int main()
{
  // log to the console
  auto* logger = quill::simple_logger();
  LOG_INFO(logger, "Hello from {}!", "Quill");

  // log to a file
  auto* logger2 = quill::simple_logger("test.log");
  LOG_WARNING(logger2, "This message goes to a file");
}
```

**Console output:**

```
2027-01-12 20:07:18.423476231 [48917] main.cpp:8                   LOG_INFO      Hello from Quill!
```

[Build this example with CMake](https://quillcpp.readthedocs.io/en/latest/quick_start.html#build-with-cmake)
or [install Quill with a package manager](#installation).

Logging is asynchronous by default: a backend thread formats the messages and writes them, so a simple log call can
take the calling thread only a few nanoseconds and detailed logging can stay in your fastest code paths.

**Many features, and still light.** Quill can do a lot, but you do not carry what you do not use. Each output is a header of
its own, and one that you do not include adds no code to your program. The files that log include two light headers,
without sinks, formatting code or the backend. You compile the backend once, in one `.cpp` file or in a small static
library as in the [recommended usage example](examples/recommended_usage).

<table>
<tr>
<td width="50%" valign="top">

**Simple Setup**<br>
`simple_logger()` starts the backend thread and returns a console logger, or a file logger when given a file name.
Log a standard library type such as `std::vector` by including its `quill/std/` header, and a type of your own that
has an `operator<<` by adding one line, `QUILL_LOGGABLE_DIRECT_FORMAT(Type)`.

</td>
<td width="50%" valign="top">

**Easy to Adopt**<br>
Most format strings written for spdlog carry over.
[Quill vs spdlog](https://quillcpp.readthedocs.io/en/latest/migrating_from_spdlog.html) shows which library fits which
application and maps spdlog's API to Quill's.

</td>
</tr>
<tr>
<td width="50%" valign="top">

**Low Frontend Latency**<br>
The calling thread only encodes the log arguments into a lock-free queue of its own. See the
[latency benchmarks](https://quillcpp.readthedocs.io/en/latest/benchmarks_latency.html) for measured results and
methodology.

</td>
<td width="50%" valign="top">

**High Backend Throughput**<br>
A single backend thread formats and writes millions of messages per second to files,
the console and custom sinks. See the [throughput benchmarks](https://quillcpp.readthedocs.io/en/latest/benchmarks_throughput.html).

</td>
</tr>
<tr>
<td colspan="2" valign="top">

**Safe for Real-Time Threads**<br>
Log from an audio callback or a control loop: once its queue is allocated and large enough, a thread logs common types
without allocating, locking or waiting. CI checks this with Clang's RealtimeSanitizer. See
[how to log from a real-time thread](https://quillcpp.readthedocs.io/en/latest/recipes.html#logging-from-a-real-time-thread).

</td>
</tr>
<tr>
<td width="50%" valign="top">

**Fast to Compile**<br>
The two headers of the files that log, `Logger.h` and `LogMacros.h`, have minimal dependencies, and log statements with
the same argument types share their code. See the
[compilation time benchmark](https://quillcpp.readthedocs.io/en/latest/benchmarks_compile_time.html).

</td>
<td width="50%" valign="top">

**Production-Focused Testing**<br>
Continuously tested across Linux, macOS, Windows, Wine, BSD, iOS, Android, and WebAssembly, with sanitizers and
fuzzing.

</td>
</tr>
<tr>
<td colspan="2" valign="top">

**Asynchronous, and Synchronous When You Need It**<br>
Quill is made for asynchronous logging, the default and the recommended mode. The same log statements can also write
their message before they return:

- To debug, `logger->set_immediate_flush()` simulates synchronous logging: the calls of a logger wait until the
  backend thread has written their message.
- In small tools, in tests, or where a second thread is not wanted, `BackendOptions::synchronous` logs without a
  backend thread: the threads that log also format and write.

See [Logging Modes](https://quillcpp.readthedocs.io/en/latest/overview.html#logging-modes) to choose one.

</td>
</tr>
<tr>
<td colspan="2" valign="top">

**Logs, Metrics and Data Files**<br>
One backend thread writes them all, and one logger can write to several of them at once:

- **Text** to the console, to [rotated files](https://quillcpp.readthedocs.io/en/latest/sink_types.html#rotatingfilesink)
  or to the log of the system.
- **[JSON](https://quillcpp.readthedocs.io/en/latest/json_logging.html)** and
  **[logfmt](https://quillcpp.readthedocs.io/en/latest/sink_types.html#logfmtfilesink-logfmtconsolesink)** for
  [logging tools](https://quillcpp.readthedocs.io/en/latest/logging_tools.html) such as Grafana Loki and Elasticsearch.
- **[Compact binary logs](https://quillcpp.readthedocs.io/en/latest/compact_logging.html)**, several times smaller than
  text, for cars, robots and other devices with little CPU time, disk or bandwidth for logs, and for large logs that are
  read later. `quill-cat` prints, follows and filters them on any computer, as text in any pattern or as JSON.
- **[Metrics](https://quillcpp.readthedocs.io/en/latest/metrics.html)**, through the bundled Prometheus sink or a sink of
  your own.
- **[CSV files](https://quillcpp.readthedocs.io/en/latest/csv_writing.html)**,
  **[raw binary data](https://quillcpp.readthedocs.io/en/latest/binary_protocols.html#raw-binary-file-writing)** such as a
  sensor stream, and **[packet captures](https://quillcpp.readthedocs.io/en/latest/binary_protocols.html#writing-pcap-files)**
  that Wireshark and tcpdump can open.

See the [Use Cases](#-use-cases) for an example of each, and
[All Features](https://quillcpp.readthedocs.io/en/latest/features.html) for everything you can turn on.

</td>
</tr>
<tr>
<td colspan="2" valign="top">

**Highly Customizable**<br>
Choose frontend queues and memory policy at compile time; set backend idle behaviour, CPU affinity, buffering,
timestamp handling, flushing, and callbacks at runtime; and compose loggers from built-in or custom sinks with
per-sink filters. See
[Frontend Options](https://quillcpp.readthedocs.io/en/latest/frontend_options.html),
[Backend Options](https://quillcpp.readthedocs.io/en/latest/backend_options.html), and
[Sinks](https://quillcpp.readthedocs.io/en/latest/sinks.html).

</td>
</tr>
</table>

[eOn](https://github.com/TheochemUI/eOn/releases/tag/v2.12.0) switched its C++ simulation client from spdlog to Quill.
[cactus-rt](https://github.com/cactusdynamics/cactus-rt#asynchronous-logging-integration-via-quill) uses Quill to log
from real-time threads.

> Using Quill? Click **Star** at the top of the [GitHub repository](https://github.com/odygrd/quill) to help other C++
> developers discover it.

---

## 🧰 Use Cases

**One backend thread for your logs, metrics, data files and packet captures.**

By default, each thread copies the arguments into its own lock-free queue. The backend merges records by timestamp,
formats them and writes the output. If a slow destination fills a queue, the
[queue policy](https://quillcpp.readthedocs.io/en/latest/frontend_options.html) determines whether it grows, the
caller waits or the record is dropped.

| Use Quill to                                                                                                                                                                                                                                                                                                                | Your thread calls                                               | The backend thread writes                                                                           |
|:----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|:----------------------------------------------------------------|:----------------------------------------------------------------------------------------------------|
| Log [text](https://quillcpp.readthedocs.io/en/latest/sink_types.html) to the console, to files rotated by size or time, or to syslog, the systemd journal, the Windows Event Log, the Visual Studio Output window, Android logcat and Qt windows                                                                            | `LOG_INFO(logger, "User {} logged in from {}", user, address);` | `User alice logged in from 10.0.0.5`, with the time, thread and source location of your pattern     |
| Write structured [JSON](https://quillcpp.readthedocs.io/en/latest/json_logging.html) or [logfmt](https://quillcpp.readthedocs.io/en/latest/sink_types.html#logfmtfilesink-logfmtconsolesink) logs, for [logging tools](https://quillcpp.readthedocs.io/en/latest/logging_tools.html) such as Grafana Loki and Elasticsearch | `LOGJ_INFO(logger, "User logged in", user, address);`           | `{…,"user":"alice","address":"10.0.0.5"}`                                                           |
| Write [compact binary logs](https://quillcpp.readthedocs.io/en/latest/compact_logging.html), 5 to 8 times smaller than text in our benchmarks, e.g. on a device that uploads its logs                                                                                                                                       | `LOG_INFO(logger, "User {} logged in from {}", user, address);` | Arguments in binary. `quill-cat` prints them in any pattern or as JSON, and follows the file        |
| Log [your own types](https://quillcpp.readthedocs.io/en/latest/recipes.html#logging-user-defined-types) with the formatter they already have                                                                                                                                                                                | `LOG_INFO(logger, "Connected to {}", endpoint);`                | `Connected to example.org:443`                                                                      |
| Publish [metrics](https://quillcpp.readthedocs.io/en/latest/metrics.html) to any metrics system, with a built-in sink for Prometheus                                                                                                                                                                                        | `METRIC(metrics_logger, requests_total, 1.0);`                  | Each sample to your metrics sink, e.g. `requests_total 1024` for Prometheus                         |
| Write [CSV files](https://quillcpp.readthedocs.io/en/latest/csv_writing.html)                                                                                                                                                                                                                                               | `weather_csv.append_row("Athens", 21.4, 40);`                   | `Athens,21.4,40`, below the header `city,temperature,humidity` of every file                        |
| Record [binary data](https://quillcpp.readthedocs.io/en/latest/binary_protocols.html#raw-binary-file-writing) as it arrives, such as a sensor stream or a market data feed                                                                                                                                                  | `LOG_BINARY(logger, &reading, sizeof(reading));`                | The bytes as they are, or after their size and timestamp                                            |
| Capture [network traffic](https://quillcpp.readthedocs.io/en/latest/binary_protocols.html#writing-pcap-files)                                                                                                                                                                                                               | `pcap_writer.write_packet(frame, frame_size, timestamp_ns);`    | A capture that Wireshark and tcpdump open, in a new file every hour if you like                     |
| Decode [binary protocols](https://quillcpp.readthedocs.io/en/latest/binary_protocols.html) such as SBE into readable text                                                                                                                                                                                                   | `LOG_INFO(logger, "[IN] {}", SbeMessage{buffer, size});`        | The fields of each message, decoded on the backend thread                                           |
| Send records [anywhere](https://quillcpp.readthedocs.io/en/latest/sinks.html): a database, a socket, a message bus                                                                                                                                                                                                          | A sink of your own, with `write_log(LogRecord const&)`          | Whatever your sink does with each record                                                            |

---

## ⏩ Quick Start

### Installation

Replace `x.y.z` with a Quill version available from your package manager.

|      Package Manager      |              Installation Command              |
|:-------------------------:|:----------------------------------------------:|
|           vcpkg           |             `vcpkg install quill`              |
|          Conan 2          |     `conan install --requires=quill/x.y.z`     |
|         Homebrew          |              `brew install quill`              |
|       Meson WrapDB        |           `meson wrap install quill`           |
|           Conda           |      `conda install -c conda-forge quill`      |
|           pixi            |                `pixi add quill`                |
|          Bzlmod           | `bazel_dep(name = "quill", version = "x.y.z")` |
|           xmake           |             `xrepo install quill`              |
|            nix            |            `nix-shell -p quill-log`            |
|          build2           |                   `libquill`                   |
|        Arch Linux         |               `pacman -S quill`                |
| Debian 14+, Ubuntu 26.10+ |            `apt install quill-dev`             |
|        Fedora 43+         |           `dnf install quill-devel`            |
|       Alpine 3.25+        |              `apk add quill-dev`               |
|          FreeBSD          |      `pkg install quill-logging-library`       |

The packages of Linux distributions and FreeBSD can be older than the latest release.

### Setup

`simple_logger()`, shown in the [Introduction](#-introduction), sets up a console or file logger in one call. To choose
the backend options, logger names, sinks and formatters, use the `Backend` and `Frontend` APIs directly:

```c++
#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/Logger.h"
#include "quill/sinks/ConsoleSink.h"
#include <string_view>

int main()
{
  quill::Backend::start();

  quill::Logger* logger = quill::Frontend::create_or_get_logger(
    "root", quill::Frontend::create_or_get_sink<quill::ConsoleSink>("sink_id_1"));

  LOG_INFO(logger, "Hello from {}!", std::string_view{"Quill"});
}
```

**Output:**

```
2027-01-12 20:07:18.423476231 [48917] main.cpp:15                  LOG_INFO      root         Hello from Quill!
```

<details>
<summary><b>Macro-Free Mode</b>: function calls instead of macros</summary>

The macro API (`LOG_INFO`) is the lowest-latency path. The function API (`quill::info`) reads more like ordinary
code but is slightly slower: see [Macro-Free Mode](https://quillcpp.readthedocs.io/en/latest/macro_free_mode.html)
for the trade-offs.

```c++
#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogFunctions.h"
#include "quill/Logger.h"
#include "quill/sinks/ConsoleSink.h"
#include <string_view>

int main()
{
  quill::Backend::start();

  quill::Logger* logger = quill::Frontend::create_or_get_logger(
    "root", quill::Frontend::create_or_get_sink<quill::ConsoleSink>("sink_id_1"));

  quill::info(logger, "Hello from {}!", std::string_view{"Quill"});
}
```

</details>

### Publishing Metrics

Register `MetricMetadata` once, then publish `double` samples from hot threads through the same asynchronous backend
used for logs. The bundled `PrometheusSink` handles counters, gauges, histograms, and summaries; custom sinks can route
samples to StatsD, OpenTelemetry, or any in-process collector via `Sink::write_metric()`.

```c++
// One-time registration — returns a stable pointer valid for program lifetime.
quill::MetricMetadata const* requests_total = quill::Frontend::create_metric(
  "requests_total_post_200", "requests_total", {{"method", "POST"}, {"status", "200"}});

// Hot path — no label serialization, just a pointer and a double.
logger->publish_metric(requests_total, 1.0);
```

See the [Metrics guide](https://quillcpp.readthedocs.io/en/latest/metrics.html) for sink setup, custom sinks, and
Prometheus integration.

---

## 🤖 AI Coding Agents

With the [Quill skill](https://quillcpp.readthedocs.io/en/latest/ai_agents.html), coding agents write current Quill code and migrate projects from spdlog and other logging libraries. In Claude Code (2.1.275+) run `/plugin install quill --marketplace odygrd/quill`; for other agents, copy [`skills/quill`](skills/quill) into their skills folder.

---

## 🎯 Features

**[All Features](https://quillcpp.readthedocs.io/en/latest/features.html)** lists everything Quill can do, with the class,
option or macro that turns it on. The main ones, in addition to the highlights of the [Introduction](#-introduction):

**Outputs**

- **Many Destinations**: Console (with color), files rotated by size or time, syslog, the systemd journal, the Windows
  Event Log, Android logcat, Qt windows and sinks of your own. A logger can write to several, each with its own level,
  filters and pattern. See [Sink Types](https://quillcpp.readthedocs.io/en/latest/sink_types.html).
- **JSON and logfmt**: Structured files that work with Grafana Loki, Elasticsearch, Vector, OpenTelemetry and others.
  See [Integrating with Logging Tools](https://quillcpp.readthedocs.io/en/latest/logging_tools.html).
- **Compact Log Files**: Write files several times smaller than text, and print, follow or filter them by time and
  level with `quill-cat`. Choose the pattern, the time zone, text or JSON when you read the file, not when you log. A
  device can upload its files, and one `quill-cat` reads those of every firmware version. See
  [Compact Logging](https://quillcpp.readthedocs.io/en/latest/compact_logging.html).
- **Custom Formatters**: Define your own log output patterns.
  See [Formatters](https://quillcpp.readthedocs.io/en/latest/formatters.html).

**Log Statements**

- **Type-Safe API**: Format strings are those of the [{fmt}](https://github.com/fmtlib/fmt) library, with macros or with
  [functions](https://quillcpp.readthedocs.io/en/latest/macro_free_mode.html).
- **C API**: Log from C code with typed arguments, or from any language that can call C functions, such as
  [Python](https://quillcpp.readthedocs.io/en/latest/python.html).
  See [C API](https://quillcpp.readthedocs.io/en/latest/c_api.html).
- **Log Levels**: Set them at run time, for each logger, sink or from the environment, or remove the low ones at compile
  time. See [Log Levels](https://quillcpp.readthedocs.io/en/latest/log_levels.html).
- **Log Filtering**: Process only relevant messages.
  See [Filters](https://quillcpp.readthedocs.io/en/latest/filters.html).
- **Mapped Diagnostic Context (MDC)**: Thread-local key/value context attached automatically to subsequent log lines.
  See [MDC](https://quillcpp.readthedocs.io/en/latest/mdc.html).
- **Backtrace Logging**: Store messages in a ring buffer for on-demand display.
  See [Backtrace Logging](https://quillcpp.readthedocs.io/en/latest/backtrace_logging.html).
- **Rate-Limited Macros**: `LOG_*_LIMIT` / `LOGV_*_LIMIT` emit at most once per configured interval per thread and
  call site.
- **Wide Character Support (Windows)**: Logs wide strings by converting them to UTF-8 on the backend, with support for
  STL containers consisting of wide strings.

**Modes and Tuning**

- **Logging Modes**: Asynchronous by default, synchronous without a backend thread, or with the backend on
  [a thread of your own](https://quillcpp.readthedocs.io/en/latest/manual_backend_worker.html).
  See [Logging Modes](https://quillcpp.readthedocs.io/en/latest/overview.html#logging-modes).
- **Configurable Queue Modes**: `bounded/unbounded` and `blocking/dropping` options with monitoring on dropped messages,
  queue reallocations, and blocked hot threads. See [Frontend Options](https://quillcpp.readthedocs.io/en/latest/frontend_options.html).
- **Flexible Timestamps**: `rdtsc`, `chrono` or a custom clock, ideal for simulations; a custom clock can be
  runtime-polymorphic or a concrete type that allows frontend inlining. The backend orders events across threads by
  timestamp, with a configurable grace window for delayed producers and optional sink-visible monotonic timestamp
  correction. See [Timestamp Types](https://quillcpp.readthedocs.io/en/latest/timestamp_types.html).
- **Huge Pages Support (Linux)**: Use huge pages on the hot path for optimized performance.

**Reliability and Builds**

- **Crash Handling**: Optional signal handler, off by default, that writes pending messages when the program crashes.
  See [Handling Application Crashes](https://quillcpp.readthedocs.io/en/latest/overview.html#handling-application-crashes).
- **Exception-Free Option**: Configurable builds with or without exception handling.
- **C++20 Module**: `import quill;` as an alternative to the headers.
  See [Using the C++20 Module](https://quillcpp.readthedocs.io/en/latest/installing.html#using-the-c-20-module).
- **Clean Codebase**: Maintained to high standards, warning-free even at strict levels.

---

## 🚀 Performance

The [C++ logging library benchmarks](https://quillcpp.readthedocs.io/en/latest/benchmarks.html) compare Quill with
other C++ logging libraries on Linux (GCC) and Windows (MSVC): frontend latency when logging numbers, large strings,
complex types and mixed arguments, backend throughput, and compile time.

The benchmark code is in the [logger_benchmarks](https://github.com/odygrd/logger_benchmarks) repository.

---

## 🧩 Usage

See the [Quick Start Guide](https://quillcpp.readthedocs.io/en/latest/quick_start.html) for a brief introduction.
To upgrade from v14, see the breaking changes of v15 and their replacements in the [changelog](CHANGELOG.md#v1500).

```c++
#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/Logger.h"
#include "quill/sinks/ConsoleSink.h"
#include "quill/std/Array.h"

#include <string>
#include <utility>

int main()
{
  // Backend  
  quill::BackendOptions backend_options;
  quill::Backend::start(backend_options);

  // Frontend
  auto console_sink = quill::Frontend::create_or_get_sink<quill::ConsoleSink>("sink_id_1");
  quill::Logger* logger = quill::Frontend::create_or_get_logger("root", std::move(console_sink));

  // Change the LogLevel to print everything
  logger->set_log_level(quill::LogLevel::TraceL3);

  // A log message with number 123
  int a = 123;
  std::string l = "log";
  LOG_INFO(logger, "A {} message with number {}", l, a);

  // libfmt formatting language is supported 3.14e+00
  double pi = 3.141592653589793;
  LOG_INFO(logger, "libfmt formatting language is supported {:.2e}", pi);

  // Logging STD types is supported [1, 2, 3]
  std::array<int, 3> arr = {1, 2, 3};
  LOG_INFO(logger, "Logging STD types is supported {}", arr);

  // Logging STD types is supported [arr: [1, 2, 3]]
  LOGV_INFO(logger, "Logging STD types is supported", arr);

  // A message with two variables [a: 123, b: 3.17]
  double b = 3.17;
  LOGV_INFO(logger, "A message with two variables", a, b);

  for (uint32_t i = 0; i < 10; ++i)
  {
    // Will only log the message once per second
    LOG_INFO_LIMIT(std::chrono::seconds{1}, logger, "A {} message with number {}", l, a);
    LOGV_INFO_LIMIT(std::chrono::seconds{1}, logger, "A message with two variables", a, b);
  }

  LOG_TRACE_L3(logger, "Support for floats {:03.2f}", 1.23456);
  LOG_TRACE_L2(logger, "Positional arguments are {1} {0} ", "too", "supported");
  LOG_TRACE_L1(logger, "{:>30}", std::string_view {"right aligned"});
  LOG_DEBUG(logger, "Debugging foo {}", 1234);
  LOG_INFO(logger, "Welcome to Quill!");
  LOG_WARNING(logger, "A warning message.");
  LOG_ERROR(logger, "An error message. error code {}", 123);
  LOG_CRITICAL(logger, "A critical error.");
}
```

### Output

![example output](docs/example_output.svg)

### Build System Integration

<details>
<summary><a name="external-cmake"></a><b>External CMake</b>: build, install and <code>find_package()</code></summary>

#### Building and Installing Quill

Clone the repository and install it with CMake:

```bash
git clone https://github.com/odygrd/quill.git
cd quill
mkdir cmake_build
cd cmake_build
cmake ..
cmake --build . --target install
```

- **Custom Installation**: Specify a custom directory with `-DCMAKE_INSTALL_PREFIX=/path/to/install/dir`.
- **Build Examples**: Include examples with `-DQUILL_BUILD_EXAMPLES=ON`.

Then add Quill to your project with `find_package()`:

```cmake
find_package(quill REQUIRED)
target_link_libraries(your_target PUBLIC quill::quill)
```

#### Sample Directory Structure

```
my_project/
├── CMakeLists.txt
├── main.cpp
```

#### Sample CMakeLists.txt

```cmake
# If Quill is in a non-standard directory, specify its path.
set(CMAKE_PREFIX_PATH /path/to/quill)

# Find and link the Quill library.
find_package(quill REQUIRED)
add_executable(example main.cpp)
target_link_libraries(example PUBLIC quill::quill)
```

</details>

<details>
<summary><a name="embedded-cmake"></a><b>Embedded CMake</b>: vendor the repository and <code>add_subdirectory()</code></summary>

To vendor Quill directly, add it as a subdirectory:

#### Sample Directory Structure

```
my_project/
├── quill/            # Quill repo folder
├── CMakeLists.txt
├── main.cpp
```

#### Sample CMakeLists.txt

```cmake
cmake_minimum_required(VERSION 3.12)
project(my_project)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_subdirectory(quill)
add_executable(my_project main.cpp)
target_link_libraries(my_project PUBLIC quill::quill)
```

</details>

<details>
<summary><a name="android-ndk"></a><b>Android NDK</b>: thread names, timestamps and <code>AndroidSink</code></summary>

Android usually works without special handling. If your toolchain does not support thread names,
configure with:

```bash
-DQUILL_NO_THREAD_NAME_SUPPORT:BOOL=ON
```

For timestamps, use `quill::ClockSource::system()`. Quill also includes an `AndroidSink` for
Android's logging system.

#### Minimal Example to Start Logging on Android

```c++
quill::Backend::start();

auto sink = quill::Frontend::create_or_get_sink<quill::AndroidSink>("app", [](){
    quill::AndroidSinkConfig asc;
    asc.set_tag("app");
    asc.set_format_message(true);
    return asc;
}());

auto logger = quill::Frontend::create_or_get_logger("root", std::move(sink),
                                                    quill::PatternFormatterOptions {}, 
                                                    quill::ClockSource::system());

LOG_INFO(logger, "Test {}", 123);
```

</details>

<details>
<summary><a name="meson"></a><b>Meson</b>: WrapDB or a subproject</summary>

#### Using WrapDB

Install Quill from Meson's `wrapdb` with:

```bash
meson wrap install quill
```

#### Manual Integration

Or copy the repository into `subprojects` and add the following to `meson.build`:

```meson
quill = subproject('quill')
quill_dep = quill.get_variable('quill_dep')
my_build_target = executable('name', 'main.cpp', dependencies : [quill_dep], install : true)
```

</details>

<details>
<summary><a name="bazel"></a><b>Bazel</b>: Bzlmod or a manual target</summary>

#### Using Bzlmod

Quill is available on `Bzlmod`.

#### Manual Integration

Add Quill to your `BUILD.bazel` file:

```bazel
cc_binary(name = "app", srcs = ["main.cpp"], deps = ["//quill_path:quill"])
```

</details>

---

## 📐 Design

Quill is split into a **hot frontend** and a **cold backend**.

### Frontend (caller-thread)

Each frontend thread owns a lock-free SPSC queue. `LOG_*` macros binary-serialize arguments directly into that
queue — no shared state, no contention between threads, no formatting work on the caller.

A `LOG_` macro:

1. Creates a static constexpr metadata object containing the format string and source location.

2. Pushes the event into the queue. For each log message, Quill enqueues:

| Variable   |                                                  Description                                                   |
|------------|:--------------------------------------------------------------------------------------------------------------:|
| timestamp  |                                               Current timestamp                                                |
| Metadata*  |                                        Pointer to metadata information                                         |
| Logger*    |                                         Pointer to the logger instance                                         |
| DecodeFunc | A pointer to a templated function containing all the log message argument types, used for decoding the message |
| Args...    |           A serialized binary copy of each log message argument that was passed to the `LOG_` macro            |

`METRIC(...)` or `logger->publish_metric()`:

1. Reuses pre-registered `MetricMetadata`, so metric names and labels are not serialized again on the hot path.

2. Pushes a compact fixed-size sample record to the same queue:

| Variable        |                              Description                              |
|-----------------|:---------------------------------------------------------------------:|
| timestamp       |                           Current timestamp                           |
| MetricMetadata* |         Pointer to the pre-registered metric name and labels          |
| Logger*         |                    Pointer to the logger instance                     |
| value           | The actual sample value as a `double` (counter delta, latency, gauge) |

### Backend

A single backend worker drains all queues, merges events in timestamp order, invokes the per-argument-pack decode
function to reconstruct arguments, and runs `{fmt}` formatting and the `PatternFormatter`. It forwards metric
samples to `Sink::write_metric()` and fans each log or metric event out to the `Sink`s attached to the logger.

### Architecture Overview

The end-to-end flow from hot frontend threads to the backend worker and sinks:

![design diagram](docs/design.drawio.svg)

---

## 📝 License

Quill is licensed under the [MIT License](https://opensource.org/licenses/MIT).

Quill depends on third party libraries with separate copyright notices and license terms.
Your use of the source code for these subcomponents is subject to the terms and conditions of the following licenses.

- ([MIT License](https://opensource.org/licenses/MIT)) [{fmt}](https://github.com/fmtlib/fmt/blob/master/LICENSE)
- ([MIT License](https://opensource.org/licenses/MIT)) [doctest](https://github.com/onqtam/doctest/blob/master/LICENSE.txt)
