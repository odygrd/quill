#!/usr/bin/env python3
"""Write an LCOV report of Quill's headers from builds with QUILL_CODE_COVERAGE and Clang."""

# With Clang, QUILL_CODE_COVERAGE makes every program and shared library write the counts of each
# of its runs to <build dir>/profiles/<target>-*.profraw. Each binary that wrote counts is read
# with its own counts only, and the line counts of all of them are added up. A binary that never
# ran is left out, rather than counting all of its code as missed. Branches are left out: llvm-cov
# numbers them by their position in each binary, so the branches of two binaries cannot be
# matched. Codecov reads no function counts, so they are left out too. The report keeps the files under include/quill, except the bundled
# libraries, with paths relative to the repository root on every platform.
#
# Usage: llvm_coverage.py <output.lcov> <build dir>... [--llvm-profdata <command>] [--llvm-cov <command>]

import argparse
import collections
import concurrent.futures
import glob
import os
import shlex
import subprocess
import sys

REPOSITORY_ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))


def binary_of_target(build_files, target):
  """Return the program or shared library that the target builds, from the files of its build."""
  for name in (target, target + ".exe", target + ".dll", "lib" + target + ".so", "lib" + target + ".dylib"):
    if name in build_files:
      return build_files[name]
  sys.exit(f"No binary of target {target}")


def repository_path(path):
  """Return the path relative to the repository with forward slashes, or None outside the report."""
  relative = os.path.relpath(os.path.normpath(path), REPOSITORY_ROOT).replace("\\", "/")
  if relative.startswith("include/quill/") and not relative.startswith("include/quill/bundled/"):
    return relative
  return None


def add_lcov(lcov_text, lines):
  """Add the line counts of Quill's headers in an LCOV report."""
  path = None
  for entry in lcov_text.splitlines():
    kind, _, value = entry.partition(":")
    if kind == "SF":
      path = repository_path(value)
    elif not path:
      continue
    elif kind == "DA":
      line, count = value.split(",")[:2]
      lines[path][int(line)] += int(count)


def write_lcov(output_path, lines):
  """Write the LCOV report of the added up counts."""
  report = []
  for path in sorted(lines):
    report.append("SF:" + path)
    report.extend(f"DA:{line},{count}" for line, count in sorted(lines[path].items()))
    report.append(f"LF:{len(lines[path])}")
    report.append(f"LH:{sum(1 for count in lines[path].values() if count > 0)}")
    report.append("end_of_record")

  with open(output_path, "w", newline="\n") as output:
    output.write("\n".join(report) + "\n")


def main():
  """Read the profiles of the build directories and write the report."""
  parser = argparse.ArgumentParser(description=__doc__)
  parser.add_argument("output")
  parser.add_argument("build_dirs", nargs="+")
  parser.add_argument("--llvm-profdata", default="llvm-profdata")
  parser.add_argument("--llvm-cov", default="llvm-cov")
  args = parser.parse_args()

  # The profiles of each target: <target>-<binary signature>_<pool index>.profraw
  targets = collections.defaultdict(list)
  for build_dir in args.build_dirs:
    profiles = glob.glob(os.path.join(build_dir, "profiles", "*.profraw"))
    if not profiles:
      sys.exit(f"No profiles in {build_dir}: build with -DQUILL_CODE_COVERAGE=ON and Clang, then run the tests")
    for profile in profiles:
      target = os.path.basename(profile).rsplit("-", 1)[0]
      targets[(build_dir, target)].append(profile)

  build_files = {}
  for build_dir in args.build_dirs:
    files = build_files.setdefault(build_dir, {})
    for root, _, names in os.walk(build_dir):
      for name in names:
        files.setdefault(name, os.path.join(root, name))

  def export(build_dir_and_target):
    build_dir, target = build_dir_and_target
    profile = os.path.join(build_dir, "profiles", target + ".profdata")
    subprocess.run(shlex.split(args.llvm_profdata) +
                   ["merge", "-sparse", "-o", profile] + targets[build_dir_and_target], check=True)
    return subprocess.run(shlex.split(args.llvm_cov) +
                          ["export", "-format=lcov", "-skip-branches", "-instr-profile", profile,
                           binary_of_target(build_files[build_dir], target)],
                          check=True, stdout=subprocess.PIPE, text=True).stdout

  lines = collections.defaultdict(collections.Counter)
  with concurrent.futures.ThreadPoolExecutor(max_workers=os.cpu_count()) as executor:
    for lcov in executor.map(export, sorted(targets)):
      add_lcov(lcov, lines)

  write_lcov(args.output, lines)
  print(f"{args.output}: {len(lines)} files from {len(targets)} binaries")
  if not lines:
    sys.exit("The report has no file of include/quill")


if __name__ == "__main__":
  main()
