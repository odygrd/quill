#!/usr/bin/env python3
"""Check that Quill's headers use no name that a popular library defines as a macro."""

# An application that includes such a library before Quill does not compile, e.g. when a variable is
# named ``signals`` and the application uses Qt.
#
# macro_names.txt has the macros of each library, function-like ones with (). To add a library, take
# them from ``g++ -dM -E`` on its headers, without those Quill would not use: names in capitals, long
# names and names with the prefix of the library.

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

# Public enumerators, see "I get compile errors with X11 headers" in docs/faq.rst
ACCEPTED = {"None", "Always"}

# Comments, strings, characters and directives other than #define
IGNORED = re.compile(
    r"""//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\\n])*"|'(?:\\.[^'\n]*|[^'\\\n])'|^[ \t]*\#[ \t]*(?!define)\w+[^\n]*""",
    re.M | re.S)


def main():
    libraries = {}
    for line in (ROOT / "scripts" / "macro_names.txt").read_text().splitlines():
        library, names = line.split(": ")
        libraries.update((name, library) for name in names.split())

    clashes = {}
    for header in sorted((ROOT / "include").rglob("*.h")):
        text = header.read_text(encoding="utf-8")
        undefined = set(re.findall(r"#[ \t]*undef[ \t]+(\w+)", text))
        code = IGNORED.sub(lambda match: "\n" * match[0].count("\n"), text)

        for match in re.finditer(r"\b([A-Za-z_]\w*)[ \t]*(\(?)", code):
            name, call = match.groups()
            library = libraries.get(name) or (call and libraries.get(name + "()"))
            if library and name not in undefined | ACCEPTED:
                line_number = code.count("\n", 0, match.start()) + 1
                clashes.setdefault((header, name), f"{header.relative_to(ROOT)}:{line_number}: "
                                                   f"{name} is a macro of {library}, use another name")

    for clash in clashes.values():
        print(clash)

    return 1 if clashes else 0


if __name__ == "__main__":
    sys.exit(main())
