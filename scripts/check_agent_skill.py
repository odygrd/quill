#!/usr/bin/env python3
"""Check skills/quill: compile every C++ block against include/ and check its front matter and links.

Every ```cpp block of SKILL.md and references/*.md is compiled with -Wall -Wextra -Werror:

- a block with ``int main(`` is a program: compiled, linked and run in an empty directory. It must
  exit with status 0 and write nothing to stderr, where Quill reports format errors and invalid
  patterns, and neither its stdout nor a file it writes may hold a record that could not be formatted
- consecutive blocks whose first line is ``// file: <name>``, with no heading between them, form
  one project: its .cpp files are compiled together, and linked and run when one has ``main``
- any other block is a fragment: it must compile either at namespace scope or as the body of
  ``void f(quill::Logger* logger)``, after the four core Quill headers and common standard
  headers, so a fragment that uses another Quill header must include it. Templates are checked
  only where the fragment uses them

Usage: python3 scripts/check_agent_skill.py [--cxx g++] [--std c++17 c++20] [--work DIR]
"""

import argparse
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SKILL = ROOT / "skills" / "quill"
UNFORMATTED = b"Could not format log statement"
PRELUDE = "".join(f'#include "quill/{name}.h"\n' for name in ("Backend", "Frontend", "LogMacros", "Logger"))
STD_HEADERS = "".join(
    f"#include <{name}>\n"
    for name in ("atomic", "cerrno", "chrono", "cstdarg", "cstdint", "cstdio", "cstdlib", "cstring", "map",
                 "memory", "optional", "ostream", "string", "string_view", "utility", "vector"))


def blocks(markdown):
    """Yields (line number, code, whether a heading separates it from the previous block) per ```cpp block."""
    end = 0
    for match in re.finditer(r"^```cpp\n(.*?)^```$", markdown, re.M | re.S):
        between = re.sub(r"^```.*?^```$", "", markdown[end:match.start()], flags=re.M | re.S)
        heading = re.search(r"^#{1,6} ", between, re.M) is not None
        end = match.end()
        yield markdown.count("\n", 0, match.start()) + 1, match.group(1), heading


def run(command, cwd):
    """Returns (status, stdout, stderr), with status 1 when the command times out."""
    try:
        result = subprocess.run(command, cwd=cwd, capture_output=True, text=True, timeout=600, check=False)
    except subprocess.TimeoutExpired:
        return 1, "", f"timed out after 600 s: {' '.join(command)}"
    return result.returncode, result.stdout, result.stderr


def check_program(compile_command, sources, work, has_main):
    if not has_main:
        code, stdout, stderr = run(compile_command + ["-fsyntax-only"] + sources, work)
        return code, (stdout + stderr)[-3000:]
    code, stdout, stderr = run(compile_command + sources + ["-pthread", "-o", "program"], work)
    if code == 0:
        code, stdout, stderr = run([str(work / "program")], work)
        # A log statement that does not format, or an invalid pattern, still exits with 0. Its
        # record goes to the sinks, so also to the files that the program wrote
        written = [path for path in work.rglob("*") if path.is_file() and path.stem != "program"
                   and path.suffix not in (".cpp", ".h")]
        unformatted = [str(path.relative_to(work)) for path in written if UNFORMATTED in path.read_bytes()]
        if code == 0 and (stderr.strip() or UNFORMATTED.decode() in stdout or unformatted):
            code = 1
            stderr = f"the program reported errors{' in ' + ', '.join(unformatted) if unformatted else ''}:\n" + stderr
    return code, (stdout + stderr)[-3000:]


def front_matter_errors(front):
    """The keys whose value a YAML parser rejects: a quoted value without its closing quote, or a
    plain value, neither quoted nor a block, that starts with an indicator, as a list or a mapping
    does, or holds a ': ' or ' #'."""
    errors, key, plain, quote = [], None, False, None
    for line in front.splitlines():
        match = None if quote else re.match(r"([A-Za-z][\w-]*):(?:\s+(.*))?$", line)
        if match:
            key, value = match.group(1), match.group(2) or ""
            plain = bool(value) and value[0] not in ">|\"'"
            quote, value = (value[0], value[1:]) if value[:1] in ("\"", "'") else (None, value)
            if plain and re.match(r"[][{},&*!%@`#]|[-?:](\s|$)", value):
                errors.append(key)
        else:
            value = line.strip()
        # The closing quote, not an escaped one: \" in double quotes, '' in single quotes
        if quote and quote in (re.sub(r"\\.", "", value) if quote == '"' else value.replace("''", "")):
            quote = None
        if plain and re.search(r": | #|:$", value) and key not in errors:
            errors.append(key)
    return errors + ([key] if quote and key not in errors else [])


def anchors(path):
    """The anchors that GitHub gives the headings of a Markdown file, outside its code blocks"""
    text = re.sub(r"^```.*?^```$", "", path.read_text(), flags=re.M | re.S)
    return {re.sub(r"[^\w\- ]", "", heading.strip().lower()).replace(" ", "-")
            for heading in re.findall(r"^#{1,6} (.*)$", text, re.M)}


def check_fragment(compile_command, code, work):
    lines = code.splitlines(keepends=True)
    includes = "".join(line for line in lines if line.startswith("#include"))
    body = "".join(line for line in lines if not line.startswith("#include"))
    variants = {
        "namespace.cpp": PRELUDE + STD_HEADERS + code,
        "function.cpp": PRELUDE + STD_HEADERS + includes + "void f(quill::Logger* logger)\n{\n(void)logger;\n{\n" + body + "}\n}\n",
    }
    outputs = []
    for name, source in variants.items():
        (work / name).write_text(source)
        status, stdout, stderr = run(compile_command + ["-fsyntax-only", name], work)
        output = (stdout + stderr)[-3000:]
        if status == 0:
            return 0, ""
        outputs.append(f"--- as {name}:\n{output}")
    return status, "\n".join(outputs)


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("--cxx", default="g++")
    parser.add_argument("--std", nargs="+", default=["c++17", "c++20"])
    parser.add_argument("--work", type=Path, help="keep the generated sources in this directory")
    args = parser.parse_args()
    root = args.work.resolve() if args.work else Path(tempfile.mkdtemp(prefix="quill_skill_"))
    failures = 0

    def report(ok, what, output=""):
        nonlocal failures
        failures += not ok
        print(("ok    " if ok else "FAIL  ") + what, flush=True)
        if not ok and output:
            print(output)

    front = re.match(r"---\n(.*?)\n---\n", (SKILL / "SKILL.md").read_text(), re.S).group(1)
    description = " ".join(re.search(r"^description:(.*?)(?=^\S|\Z)", front, re.M | re.S).group(1).split()).lstrip(">|- ")
    if len(description) >= 2 and description[0] == description[-1] and description[0] in "\"'":
        description = description[1:-1]  # the value of a quoted scalar
    errors = front_matter_errors(front)
    report(not errors, "SKILL.md front matter is valid YAML" + (": invalid " + ", ".join(errors) if errors else ""))
    report(re.search(r"^name: quill$", front, re.M) is not None, "SKILL.md name is the folder name")
    report(0 < len(description) <= 1024 and "<" not in description, f"SKILL.md description, {len(description)} of 1024 characters")

    for path in sorted(SKILL.rglob("*.md")):
        text = path.read_text()
        name = str(path.relative_to(SKILL))
        prose = re.sub(r"^```.*?^```$|`[^`\n]*`", "", text, flags=re.M | re.S)
        for target, anchor in sorted(set(re.findall(r"\]\((?!https?:)([^)#]*)(?:#([^)]*))?\)", prose))):
            linked = path.parent / target if target else path
            if not linked.exists():
                report(False, f"{name}: link to missing file {target}")
            elif anchor and anchor not in anchors(linked):
                report(False, f"{name}: link to missing anchor {target}#{anchor}")

        units = []
        for line, code, after_heading in blocks(text):
            file_name = re.match(r"// file: (\S+)\n", code)
            if not file_name:
                units.append((line, code))
            elif (units and not after_heading and isinstance(units[-1][1], dict)
                  and file_name.group(1) not in units[-1][1]):
                units[-1][1][file_name.group(1)] = code
            else:
                units.append((line, {file_name.group(1): code}))

        for line, unit in units:
            for std in args.std:
                work = root / f"{path.stem}_{line}_{std.replace('+', 'x')}"
                shutil.rmtree(work, ignore_errors=True)
                work.mkdir(parents=True)
                compile_command = [args.cxx, f"-std={std}", "-Wall", "-Wextra", "-Werror", f"-I{ROOT / 'include'}"]
                if isinstance(unit, dict):
                    for file_name, code in unit.items():
                        (work / file_name).write_text(code)
                    sources = [file_name for file_name in unit if file_name.endswith(".cpp")]
                    kind = "project " + " ".join(unit)
                    status, output = check_program(compile_command, sources, work, any("int main(" in c for c in unit.values()))
                elif "int main(" in unit:
                    (work / "main.cpp").write_text(unit)
                    kind = "program"
                    status, output = check_program(compile_command, ["main.cpp"], work, True)
                else:
                    kind = "fragment"
                    status, output = check_fragment(compile_command, unit, work)
                report(status == 0, f"{name}:{line} {kind} [{std}]", output)

    print(f"\n{'FAILED: ' + str(failures) if failures else 'All checks passed'} ({root})")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
