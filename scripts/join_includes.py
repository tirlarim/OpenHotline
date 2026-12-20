#!/usr/bin/env python3
"""Remove the empty lines between the includes of the C++, Objective-C++ and Metal files, and after #pragma once before them.

    scripts/join_includes.py                  # all files of the repository
    scripts/join_includes.py src/main.cpp     # only these files

The order of the includes stays the same. Prints the files that it changed.
"""

# clang-format can join the includes only if it also sorts them, and .clang-format turns the sorting off.

import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
PATTERNS = ["*.h", "*.hpp", "*.cpp", "*.mm", "*.metal"]
GAP = re.compile(
    rb"^([ \t]*#[ \t]*(?:include|import|pragma[ \t]+once)\b[^\r\n]*\r?\n)"
    rb"(?:[ \t]*\r?\n)+"
    rb"(?=[ \t]*#[ \t]*(?:include|import)\b)",
    re.MULTILINE,
)


def source_files() -> list[Path]:
    """The files that Git tracks or would add, without the submodules and the build directories."""
    command = ["git", "ls-files", "-z", "--cached", "--others", "--exclude-standard", "--", *PATTERNS]
    names = subprocess.run(command, cwd=ROOT, check=True, capture_output=True, text=True).stdout
    return [path for name in names.split("\0") if name and (path := ROOT / name).is_file()]


def main() -> None:
    for path in [Path(name) for name in sys.argv[1:]] or source_files():
        source = path.read_bytes()
        joined = GAP.sub(rb"\1", source)
        if joined != source:
            path.write_bytes(joined)
            print(path)


if __name__ == "__main__":
    main()
