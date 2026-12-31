#!/usr/bin/env python3
"""
Writes the result tables of the benchmark pages, docs/benchmark_tables/*.inc, from the results of
logger_benchmarks.

Each platform's results are one JSON file, written in logger_benchmarks with
`python3 tools/generate_tables.py --stat best --throughput-stat median --format json`, and kept in
docs/benchmark_results/ under the names in PLATFORMS. The results of synchronous logging, written with
`--sync`, are in a second file, such as linux_sync.json. Those of the backend on another CPU socket are in the
files of PLACEMENT_PLATFORMS. Every table is written inside tabs, platforms, then
thread counts, after the chart that docs/_static/benchmark_charts.js draws from it. The benchmark pages
include these files, so updating the results is:

    python3 scripts/generate_benchmark_tables.py
"""

from __future__ import annotations

import json
from pathlib import Path

DOCS = Path(__file__).resolve().parents[1] / "docs"
RESULTS = DOCS / "benchmark_results"
OUTPUT = DOCS / "benchmark_tables"

# (tab label, results file, required). An optional platform gets its tabs only once its results file exists.
PLATFORMS = [
    ("Linux Intel (GCC)", "linux.json", True),
    ("Linux AMD (GCC)", "linux_amd.json", False),
    ("Linux ARM64 (GCC)", "linux_arm64.json", False),
    ("Windows Intel (MSVC)", "windows.json", True),
]

# Platforms whose timestamp counter advances in steps too coarse to resolve a single call: AMD Zen's TSC reads in
# steps of about 10 ns. Scenarios that time one call per sample get a note above their tables there; burst and
# disabled hot average 20 and 1,000 calls per sample and need none.
COARSE_TIMER_PLATFORMS = {"Linux AMD (GCC)"}
SINGLE_CALL_SCENARIOS = {"single", "cold", "disabled_cold"}


def coarse_timer_note(scenario: str) -> list[str]:
    text = ("   This platform's timestamp counter advances in steps of about 10 ns, so each call here is timed to the "
            "nearest 10 ns and the fastest libraries tie.")
    if scenario in ("cold", "disabled_cold"):
        # The harness's own check: a line read before the sweep reloaded in about 2 ns on the Ryzen 9 9950X, an L2
        # hit, against about 8 ns, an L3 hit, on the Intel machines
        text += (" The cache sweep also leaves more of the L2 cache in place on this CPU than on the Intel ones, so "
                 "these calls start less cold.")
    return [".. note::", "", text + " See :ref:`benchmarks_latency:timer resolution`.", ""]


def with_note(platform: str, scenario: str, lines: list[str]) -> list[str]:
    if platform in COARSE_TIMER_PLATFORMS and scenario in SINGLE_CALL_SCENARIOS:
        return coarse_timer_note(scenario) + lines
    return lines

SCENARIOS = {
    "single": "Single Call",
    "burst": "Burst of 20 Calls",
    "cold": "Cold Cache",
}

# (tab label, description, the log statement, a note after it)
PAYLOADS = {
    "int_int_double": (
        "Numbers",
        "Two integers and a double:",
        'LOG_INFO(logger, "Logging int: {}, int: {}, double: {}", i, j, d);',
        "",
    ),
    "int_int_largestr": (
        "Large Strings",
        "Two integers and a ``std::string`` of more than 35 characters, too long for the short string optimization:",
        'LOG_INFO(logger, "Logging int: {}, int: {}, string: {}", i, j, large_string);',
        "",
    ),
    "vector_largestr": (
        "Complex Types",
        "Two integers and a ``std::vector<std::string>`` of 16 strings of 50 to 60 characters:",
        'LOG_INFO(logger, "Logging int: {}, int: {}, vector: {}", i, j, v);',
        "PlatformLab NanoLog, Reckless, BqLog, g3log, CppLogging, haclog, lwlog and Iyengar NanoLog cannot log a "
        "``std::vector`` and are not shown. Boost.Log cannot either; its benchmark writes each element into the record on the calling thread.",
    ),
    "multi_str": (
        "Mixed Arguments",
        "Six arguments: a ``uint64_t``, a ``double``, two ``std::string`` too long for the short string "
        "optimization, a ``std::string_view`` and a ``char const*``:",
        'LOG_INFO(logger, "req={} latency={:.3f}ms endpoint={} trace={} region={} status={}", id, ms, endpoint, trace, '
        "region, status);",
        "PlatformLab NanoLog, haclog, Iyengar NanoLog and Reckless cannot log a ``std::string_view``; they log the string "
        "it views, PlatformLab NanoLog and haclog as a C string and the others as a ``std::string``.",
    ),
    "many_sites": (
        "Multiple Call Sites",
        "320 distinct log statements mix integers, doubles, strings and string views. Strings vary from 4 to 64 bytes. "
        "One of the statements logs a venue and quantity.",
        'LOG_INFO(logger, "Route 2 id={} venue={} qty={}", event.id, std::string_view{event.text}, event.quantity);',
        "Each thread shuffles the order in advance. The timer starts inside the selected function. A single call "
        "selects one statement. A burst selects one of 16 blocks, each with 20 different statements in a fixed "
        "order and separate inputs. As in Mixed Arguments, libraries without string views log the string they view.",
    ),
}

DISABLED = {"disabled_hot": "Hot", "disabled_cold": "Cold", "disabled_argument": "Expensive Argument"}

OUTPUTS = {"text": "Text Logs", "binary": "Binary Logs"}

# The messages of each throughput run, and the text log that the sizes of the binary ones are compared with
MESSAGES = 4_000_000
TEXT_REFERENCE = "Quill (text log)"

# The servers with two sockets of the backend placement page. Each gets its tabs once its results file exists.
PLACEMENT_PLATFORMS = [("AMD EPYC", "placement_amd.json"), ("Intel Xeon", "placement_intel.json")]

# Where the backend runs. The cores of an Intel Xeon share one L3 cache, so it has no results for another CCX.
BACKEND_PLACES = {"same_l3": "Same L3 cache", "other_ccx": "Another CCX or die (AMD)", "other_socket": "Other socket"}

# (tab label, unit) of what the page compares for every library
PLACEMENT_MEASURES = {
    "int_int_double": (PAYLOADS["int_int_double"][0], "ns"),
    "multi_str": (PAYLOADS["multi_str"][0], "ns"),
    "text": (OUTPUTS["text"], "million msg/s"),
    "binary": (OUTPUTS["binary"], "million msg/s"),
}

# Decimals shown per scenario. A sample of one call is timed with two reads of the CPU's timestamp counter, so it
# moves in steps of a few tenths of a nanosecond and varies by about a nanosecond between runs: whole nanoseconds.
# Burst and the disabled hot and expensive argument samples average 20 or 1,000 calls, which resolves tenths.
DECIMALS = {"single": 0, "cold": 0, "disabled_cold": 0, "burst": 1, "disabled_hot": 1, "disabled_argument": 1}


def indent(lines: list[str], level: int) -> list[str]:
    return [("   " * level + line) if line else "" for line in lines]


def link(row: dict) -> str:
    return f"`{row['name']} <{row['url']}>`__"


def chart(title: str) -> list[str]:
    return [".. raw:: html", "", f'   <div class="bench-chart" data-title="{title}"></div>', ""]


def latency_table(rows: list[dict], title: str, decimals: int) -> list[str]:
    # The rows of the disabled argument scenario also say whether the library computed the argument. The column
    # comes last: benchmark_charts.js reads the six percentiles from the columns after the library.
    argument = any("argument_evaluated" in row for row in rows)
    columns = ["50th", "75th", "90th", "95th", "99th", "99.9th"] + (["Argument"] if argument else [])

    lines = chart(title) + [".. list-table::", "   :header-rows: 1", "   :class: bench-table bench-center", ""]
    lines += ["   * - Library"] + [f"     - {column}" for column in columns]
    for row in rows:
        lines.append(f"   * - {link(row)}")
        lines += [f"     - {value:.{decimals}f}" for value in row["values"]]
        if argument:
            lines.append(f"     - {'evaluated' if row.get('argument_evaluated') else 'skipped'}")
    return lines + [""]


def throughput_table(rows: list[dict], title: str, synchronous: bool = False) -> list[str]:
    lines = chart(title) + [".. list-table::", "   :header-rows: 1", "   :class: bench-table bench-center", ""]
    # A synchronous logger has written everything when the producers are done
    columns = ["million msg/second", "elapsed time"] + ([] if synchronous else ["producers done"])
    lines += ["   * - Library"] + [f"     - {column}" for column in columns]
    for row in rows:
        lines.append(f"   * - {link(row)}")
        lines += [f"     - {row['throughput']:.2f}", f"     - {row['elapsed_ms']:.0f} ms"]
        if not synchronous:
            lines.append(f"     - {row['producers_ms']:.0f} ms" if row.get("producers_ms") is not None else "     - -")
    return lines + [""]


def file_size_table(tables: dict[tuple[str, int], list[dict]], title: str) -> list[str]:
    """The size of each binary log, with the text log of Quill for reference."""
    def sizes(output: str, threads: int) -> dict[str, dict]:
        return {row["name"]: row for row in tables[output, threads]}

    one, four = ({**sizes("binary", threads), TEXT_REFERENCE: sizes("text", threads)["Quill"]} for threads in (1, 4))
    text_size = one[TEXT_REFERENCE]["file_bytes"]

    lines = chart(title) + [".. list-table::", "   :header-rows: 1", "   :class: bench-table bench-center", ""]
    columns = ("file size", "bytes per message", "of the text log", "with 4 producers")
    lines += ["   * - Library"] + [f"     - {column}" for column in columns]
    for name in sorted(one, key=lambda name: one[name]["file_bytes"]):
        size = one[name]["file_bytes"]
        lines.append(f"   * - {link({**one[name], 'name': name})}")
        lines += [f"     - {size / 1e6:.1f} MB", f"     - {size / MESSAGES:.1f}", f"     - {100 * size / text_size:.0f}%",
                  f"     - {four[name]['file_bytes'] / 1e6:.1f} MB"]
    return lines + [""]


def tab_set(items: list[tuple[str, list[str]]], choice: str | None = None) -> list[str]:
    """
    Tabs with the given labels and contents. Tabs with the same label on a page switch together.
    The first choice of a section, payload, benchmark or platform, names its choice and is drawn as large cards.
    """
    lines = [".. md-tab-set::"]
    if choice:
        lines.append(f"   :class: bench-tabs bench-tabs-{choice}")
    lines.append("")
    for label, content in items:
        lines += [f"   .. md-tab-item:: {label}", ""] + indent(content, 2) + [""]
    return lines


def latency_tables(results: dict, scenario: str, payload: str) -> dict[int, list[dict]]:
    return {
        table["threads"]: table["rows"]
        for table in results["latency"]
        if table["scenario"] == scenario and table["payload"] == payload
    }


def not_run(platform: str, results: dict) -> list[str]:
    if results.get("missing"):
        return [f"*The {platform} results are being updated.*", ""]
    return [f"*Not run on {platform}.*", ""]


def latency_fragment(platform_results: list[tuple[str, dict]], scenario: str, synchronous: bool = False) -> list[str]:
    # A synchronous call takes about a microsecond, so tenths of a nanosecond and a coarse timer do not matter
    decimals = 0 if synchronous else DECIMALS[scenario]
    scenario_title = f"Synchronous {SCENARIOS[scenario]}" if synchronous else SCENARIOS[scenario]

    payload_items = []
    for payload, (payload_title, description, statement, note) in PAYLOADS.items():
        # A payload gets its tab once a platform has its results
        if not any(latency_tables(results, scenario, payload) for _, results in platform_results):
            continue

        platform_items = []
        for platform, results in platform_results:
            tables = latency_tables(results, scenario, payload)
            if not tables:
                platform_items.append((platform, not_run(platform, results)))
                continue

            chart = f"{scenario_title} · {payload_title}"
            if len(tables) == 1:
                threads, rows = next(iter(tables.items()))
                platform_items.append(
                    (platform, with_note(platform, scenario, latency_table(rows, f"{chart} · {platform}", decimals))))
                continue

            thread_items = []
            for threads, rows in sorted(tables.items()):
                label = "1 Thread" if threads == 1 else f"{threads} Threads"
                thread_items.append((label, latency_table(rows, f"{chart} · {label} · {platform}", decimals)))
            tabs = tab_set(thread_items)
            platform_items.append((platform, tabs if synchronous else with_note(platform, scenario, tabs)))

        intro = [description, "", ".. code-block:: cpp", "", f"   {statement}", ""]
        if note and not synchronous:
            # The notes are about libraries that only log asynchronously
            intro += [note, ""]
        payload_items.append((payload_title, intro + tab_set(platform_items)))

    if not payload_items:
        # No platform has results for the scenario, e.g. while they are being updated
        return tab_set([(platform, not_run(platform, results)) for platform, results in platform_results], "platform")
    return tab_set(payload_items, "payload")


def disabled_fragment(platform_results: list[tuple[str, dict]]) -> list[str]:
    platform_items = []
    for platform, results in platform_results:
        items = []
        for scenario, label in DISABLED.items():
            tables = latency_tables(results, scenario, "int_int_double")
            if 1 in tables:
                items.append((label, with_note(platform, scenario, latency_table(
                    tables[1], f"Disabled Statement · {label} · {platform}", DECIMALS[scenario]))))
        platform_items.append((platform, tab_set(items) if items else not_run(platform, results)))
    return tab_set(platform_items, "platform")


def throughput_tables(results: dict) -> dict[tuple[str, int], list[dict]]:
    return {(table["output"], table["threads"]): table["rows"] for table in results["throughput"]}


def throughput_fragment(platform_results: list[tuple[str, dict]], output: str) -> list[str]:
    platform_items = []
    for platform, results in platform_results:
        items = []
        for (table_output, threads), rows in sorted(throughput_tables(results).items()):
            if table_output == output:
                label = "1 Producer" if threads == 1 else f"{threads} Producers"
                items.append((label, throughput_table(rows, f"{OUTPUTS[output]} · {label} · {platform}")))
        platform_items.append((platform, tab_set(items) if items else not_run(platform, results)))
    return tab_set(platform_items, "platform")


def synchronous_throughput_fragment(platform_results: list[tuple[str, dict]]) -> list[str]:
    platform_items = []
    for platform, results in platform_results:
        items = []
        for (_, threads), rows in sorted(throughput_tables(results).items()):
            label = "1 Thread" if threads == 1 else f"{threads} Threads"
            items.append((label, throughput_table(rows, f"Synchronous Throughput · {label} · {platform}", synchronous=True)))
        platform_items.append((platform, tab_set(items)))
    return tab_set(platform_items, "platform")


def file_size_fragment(platform_results: list[tuple[str, dict]]) -> list[str]:
    # The same messages give nearly the same size on every platform, so the first one stands for all
    platform, results = platform_results[0]
    return file_size_table(throughput_tables(results), f"Log File Size · 4 Million Messages · 1 Producer · {platform}")


def placement_quill_table(rows: list[dict], scenario: str) -> list[str]:
    payloads = list(rows[0][scenario])
    with_throughput = scenario == "burst"

    lines = [".. list-table::", "   :header-rows: 1", "   :class: bench-table bench-center", ""]
    columns = ["Option"] + [PAYLOADS[payload][0] for payload in payloads]
    if with_throughput:
        columns.append("Throughput")
    lines += ["   * - Backend on"] + [f"     - {column}" for column in columns]
    for row in rows:
        option = "on" if row["evict_queue_from_cpu_cache"] else "off"
        lines += [f"   * - {BACKEND_PLACES[row['backend']]}", f"     - {option}"]
        lines += [f"     - {row[scenario][payload]:.{DECIMALS[scenario]}f}" for payload in payloads]
        if with_throughput:
            lines.append(f"     - {row['throughput']:.2f}")
    return lines + [""]


def placement_library_table(rows: list[dict], title: str, unit: str) -> list[str]:
    latency = unit == "ns"

    lines = chart(title) + [".. list-table::", "   :header-rows: 1", "   :class: bench-table bench-center", ""]
    columns = [f"same socket ({unit})", f"other socket ({unit})", "times as long" if latency else "difference"]
    lines += ["   * - Library"] + [f"     - {column}" for column in columns]
    for row in sorted(rows, key=lambda row: row["other_socket"], reverse=not latency):
        same, other = row["same_socket"], row["other_socket"]
        decimals = 1 if latency else 2
        difference = f"{other / same:.1f}" if latency else f"{100 * (other / same - 1):+.0f}%"
        lines += [f"   * - {link(row)}", f"     - {same:.{decimals}f}", f"     - {other:.{decimals}f}", f"     - {difference}"]
    return lines + [""]


def placement_quill_fragment(platform_results: list[tuple[str, dict]]) -> list[str]:
    scenario_items = []
    for scenario in ("burst", "single"):
        platform_items = []
        for platform, results in platform_results:
            items = []
            for threads in sorted({row["threads"] for row in results["quill"]}):
                rows = [row for row in results["quill"] if row["threads"] == threads]
                label = "1 Thread" if threads == 1 else f"{threads} Threads"
                items.append((label, placement_quill_table(rows, scenario)))
            platform_items.append((platform, tab_set(items)))
        scenario_items.append((SCENARIOS[scenario], tab_set(platform_items)))
    return tab_set(scenario_items, "benchmark")


def placement_libraries_fragment(platform_results: list[tuple[str, dict]]) -> list[str]:
    measure_items = []
    for measure, (measure_title, unit) in PLACEMENT_MEASURES.items():
        platform_items = []
        for platform, results in platform_results:
            items = []
            for table in results["libraries"]:
                if table["measure"] == measure:
                    label = "1 Thread" if table["threads"] == 1 else f"{table['threads']} Threads"
                    title = f"{measure_title} · {label} · {platform}"
                    items.append((label, placement_library_table(table["rows"], title, unit)))
            platform_items.append((platform, tab_set(items)))
        measure_items.append((measure_title, tab_set(platform_items)))
    return tab_set(measure_items, "benchmark")


def write(name: str, lines: list[str]) -> None:
    header = [".. Generated by scripts/generate_benchmark_tables.py from docs/benchmark_results, do not edit", ""]
    text = "\n".join(header + lines).rstrip() + "\n"
    (OUTPUT / name).write_text(text, encoding="utf-8")


def main() -> None:
    platform_results = []
    synchronous_results = []
    for platform, file_name, required in PLATFORMS:
        synchronous_path = RESULTS / file_name.replace(".json", "_sync.json")
        if synchronous_path.exists():
            synchronous_results.append((platform, json.loads(synchronous_path.read_text(encoding="utf-8"))))

        path = RESULTS / file_name
        if not required and not path.exists():
            continue
        results = (json.loads(path.read_text(encoding="utf-8")) if path.exists()
                   else {"latency": [], "throughput": [], "missing": True})
        platform_results.append((platform, results))

    OUTPUT.mkdir(exist_ok=True)
    for scenario in SCENARIOS:
        write(f"latency_{scenario}.inc", latency_fragment(platform_results, scenario))
    write("latency_disabled.inc", disabled_fragment(platform_results))
    for output in OUTPUTS:
        write(f"throughput_{output}.inc", throughput_fragment(platform_results, output))
    write("throughput_file_size.inc", file_size_fragment(platform_results))

    for scenario in ("single", "burst"):
        write(f"synchronous_latency_{scenario}.inc", latency_fragment(synchronous_results, scenario, synchronous=True))
    write("synchronous_throughput.inc", synchronous_throughput_fragment(synchronous_results))

    placement_results = [(platform, json.loads((RESULTS / file_name).read_text(encoding="utf-8")))
                         for platform, file_name in PLACEMENT_PLATFORMS if (RESULTS / file_name).exists()]
    write("placement_quill.inc", placement_quill_fragment(placement_results))
    write("placement_libraries.inc", placement_libraries_fragment(placement_results))


if __name__ == "__main__":
    main()
