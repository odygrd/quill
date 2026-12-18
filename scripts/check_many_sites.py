#!/usr/bin/env python3
"""Check the 320 call sites and their delivery in the single and burst benchmarks.

Build BENCHMARK_quill_hot_path_rdtsc_clock_many_sites_single and the corresponding _burst
target, then run python3 scripts/check_many_sites.py <directory containing both executables>.
For a quick check, configure with -DQUILL_BENCHMARK_DIVISOR_HOT_PATH=40.
"""

import argparse
import os
import re
import subprocess
import tempfile
from collections import Counter
from pathlib import Path

PREFIX = "BENCHMARK_quill_hot_path_rdtsc_clock_many_sites_"
SITE_COUNT = 320
MESSAGE = re.compile(r"\b(Quote|Order|Route|Fill|Trade) (\d+) id=(\d+) ")


def check_delivery(path, output, burst):
    totals = re.findall(r"Thread Count (\d+) - Total messages (\d+)", output)
    if len(totals) != 2 or [threads for threads, _ in totals] != ["1", "4"]:
        raise ValueError("expected results for one and four producers")
    per_thread = int(totals[0][1])
    if per_thread < SITE_COUNT or per_thread % burst or int(totals[1][1]) != 4 * per_thread:
        raise ValueError(f"invalid message counts {totals}")

    # Producer 1 participates in both runs. Its site order restarts between them, even
    # when the first run ended partway through a shuffled cycle.
    counts = Counter()
    seen = {i: set() for i in range(1, 5)}
    first = {}
    kinds = {}
    warmups = 0
    with path.open(encoding="utf-8") as log:
        for number, line in enumerate(log, 1):
            if line.rstrip().endswith("Warm up"):
                warmups += 1
                continue
            match = MESSAGE.search(line)
            if not match:
                raise ValueError(f"unexpected message on line {number}")
            kind, site, event = match[1], int(match[2]), int(match[3])
            producer = event // 1_000_000
            previous_kind = kinds.setdefault(site, kind)
            if producer not in seen or site >= SITE_COUNT or previous_kind != kind:
                raise ValueError(f"invalid producer or statement on line {number}")
            index = counts[producer] % per_thread
            if index % SITE_COUNT == 0:
                seen[producer].clear()
            if site in seen[producer]:
                raise ValueError(f"repeated site {site} in a cycle on line {number}")
            seen[producer].add(site)

            offset = index % burst
            if offset == 0:
                first[producer] = (site, event)
            if site % burst != offset or (site - offset, event - offset) != first[producer]:
                raise ValueError(f"incorrect statement or input order on line {number}")
            counts[producer] += 1

    if warmups != 5 or counts != {i: per_thread * (2 if i == 1 else 1) for i in range(1, 5)}:
        raise ValueError(f"unexpected delivery counts {counts}, {warmups} warm-up lines")
    for start in range(0, SITE_COUNT, 20):
        if sorted(Counter(kinds[i] for i in range(start, start + 20)).values()) != [4] * 5:
            raise ValueError(f"unbalanced argument mix in block starting at site {start}")
    return sum(counts.values())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    directory = parser.parse_args().directory.resolve()
    with tempfile.TemporaryDirectory() as tmp:
        for scenario, burst in (("single", 1), ("burst", 20)):
            name = PREFIX + scenario
            executable = directory / (name + (".exe" if os.name == "nt" else ""))
            output = subprocess.check_output([str(executable)], cwd=tmp, text=True)
            count = check_delivery(Path(tmp) / (name + ".log"), output, burst)
            print(f"{scenario} passed with {count} records across {SITE_COUNT} sites")


if __name__ == "__main__":
    main()
