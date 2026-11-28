#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
# Copyright 2026 Razvan-Stefan Roman
"""Check that every tracked source file carries an SPDX license header (#133, REPO-10).

Source files are C++ sources/headers, CMake files, Python scripts, shell scripts and
workflow YAML. A file passes when one of its first lines contains
`SPDX-License-Identifier`. Third-party fixtures, pinned data, license texts and review
records are out of scope. With --fix, missing headers are added at the top of the file
(after a shebang line), keeping the file's line endings and leaving every other byte
unchanged:

    // SPDX-License-Identifier: Apache-2.0
    // Copyright 2026 Razvan-Stefan Roman
"""

import argparse
from pathlib import Path
import subprocess
import sys


REPOSITORY = Path(__file__).resolve().parents[1]
COPYRIGHT = "Copyright 2026 Razvan-Stefan Roman"
DEFAULT_LICENSE = "Apache-2.0"
# Files whose content is partly under another license (see NOTICE).
LICENSES = {
    "core/src/schema/meta_schema.cpp": "Apache-2.0 AND BSD-3-Clause",
}
SLASH_COMMENT = (".cpp", ".hpp", ".h", ".hpp.in", ".cpp.in")
HASH_COMMENT = (".py", ".cmake", ".cmake.in", ".yml", ".yaml", ".sh", ".ps1")
HASH_NAMES = ("CMakeLists.txt",)
EXCLUDED_PREFIXES = (
    "tests/fixtures/",      # Pinned third-party and byte-exact fixtures.
    "tools/unicode-data/",  # Pinned Unicode data.
    "LICENSES/",
    "docs/reviews/",
    "cli/test/expected/",   # Byte-exact expected CLI output.
)
HEADER_SEARCH_LINES = 15


def comment_prefix(path):
    """Return the line-comment prefix for a source file, or None when out of scope."""
    if path.startswith(EXCLUDED_PREFIXES):
        return None
    name = path.rsplit("/", 1)[-1]
    if name.endswith(SLASH_COMMENT):
        return "//"
    if name in HASH_NAMES or name.endswith(HASH_COMMENT):
        return "#"
    return None


def tracked_files(root):
    listed = subprocess.run(["git", "ls-files", "-z"], cwd=root, check=True, capture_output=True).stdout
    return sorted(item.decode("utf-8") for item in listed.split(b"\0") if item)


def has_header(data):
    head = data.split(b"\n", HEADER_SEARCH_LINES)[:HEADER_SEARCH_LINES]
    return any(b"SPDX-License-Identifier" in line for line in head)


def with_header(data, prefix, license_id):
    """Return data with the two header lines inserted after an optional shebang line."""
    newline = b"\r\n" if b"\r\n" in data.split(b"\n", 1)[0] + b"\n" else b"\n"
    header = (f"{prefix} SPDX-License-Identifier: {license_id}".encode() + newline
              + f"{prefix} {COPYRIGHT}".encode() + newline)
    if data.startswith(b"#!"):
        end = data.find(b"\n") + 1
        if end == 0:
            return data + newline + header
        return data[:end] + header + data[end:]
    return header + data


def check(root, fix):
    """Return the list of in-scope files without a header (after fixing, when fix is set)."""
    missing = []
    for path in tracked_files(root):
        prefix = comment_prefix(path)
        file = root / path
        if prefix is None or not file.is_file():
            continue
        data = file.read_bytes()
        if has_header(data):
            continue
        if fix:
            file.write_bytes(with_header(data, prefix, LICENSES.get(path, DEFAULT_LICENSE)))
        else:
            missing.append(path)
    return missing


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.split("\n", 1)[0])
    parser.add_argument("--fix", action="store_true", help="add the missing headers")
    parser.add_argument("--root", type=Path, default=REPOSITORY, help=argparse.SUPPRESS)
    arguments = parser.parse_args(argv)
    missing = check(arguments.root, arguments.fix)
    for path in missing:
        print(f"{path}: missing SPDX-License-Identifier header")
    if missing:
        print(f"{len(missing)} file(s) without an SPDX header; run python tools/check_spdx.py --fix")
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
