#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
# Copyright 2026 Razvan-Stefan Roman
"""Worst-case stack usage of the parser library's public entry points (#136, FS-06).

Builds the parser library like a release package (Release, exceptions and RTTI OFF) with
GCC's -fstack-usage -fcallgraph-info=su, merges the per-source call graphs and reports, for
each public entry point, the deepest call chain and the sum of the frames along it.

Limits of the figure, stated in every report:
- calls through function pointers (the caller's storage callbacks) end at the
  "__indirect_call" placeholder; the caller adds the stack of its own callbacks;
- external functions (for example memcpy) have no frame information and count as 0 bytes;
- the figure is for this compiler, target and optimization level only. Measure again with
  the target's compiler and flags (the command is in docs/embedded.md).
Recursion would make the worst case unbounded; the project forbids it, and the script fails
if the call graph has a cycle.
"""

import argparse
import json
from pathlib import Path
import re
import shutil
import subprocess
import sys


REPOSITORY = Path(__file__).resolve().parents[1]
NODE = re.compile(r'node:\s*\{\s*title:\s*"([^"]+)"\s+label:\s*"([^"]*)"')
EDGE = re.compile(r'edge:\s*\{\s*sourcename:\s*"([^"]+)"\s+targetname:\s*"([^"]+)"')
FRAME = re.compile(r"\\n(\d+) bytes \((static|dynamic|dynamic,bounded)\)")
INDIRECT = "__indirect_call"
# Public entry points of AdaptiveJSON5::parser, matched on the demangled name.
ENTRY_POINTS = (
    "adaptive_json5::parse_document(",
    "adaptive_json5::json5_document::parse(",
    "adaptive_json5::describe(",
    "adaptive_json5::json5_value::",
    "adaptive_json5::json5_iterator::",
    "adaptive_json5::value_view::",
    "adaptive_json5::value_iterator::",
    "adaptive_json5::to_",
    "adaptive_json5::compare_numbers(",
    "adaptive_json5::owned_number::",
)


def parse_graphs(files):
    """Merge .ci call graphs: {symbol: {"name", "bytes", "kind"}} and {symbol: set(callees)}."""
    nodes, edges = {}, {}
    for path in files:
        text = path.read_text(encoding="utf-8", errors="replace")
        for symbol, label in NODE.findall(text):
            name = label.split("\\n", 1)[0]
            frame = FRAME.search(label)
            known = nodes.setdefault(symbol, {"name": name, "bytes": None, "kind": None})
            if frame and (known["bytes"] is None or int(frame[1]) > known["bytes"]):
                known.update(bytes=int(frame[1]), kind=frame[2])
        for source, target in EDGE.findall(text):
            edges.setdefault(source, set()).add(target)
    return nodes, edges


def worst_case(symbol, nodes, edges, memo, active=()):
    """Return (bytes, path, notes) for the deepest chain starting at symbol."""
    if symbol in active:
        raise ValueError("recursion: " + " -> ".join(nodes.get(s, {}).get("name", s) for s in (*active, symbol)))
    if symbol in memo:
        return memo[symbol]
    node = nodes.get(symbol, {"name": symbol, "bytes": None, "kind": None})
    own = node["bytes"] or 0
    notes = set()
    if node["bytes"] is None:
        notes.add("callback" if symbol == INDIRECT else "external")
    if node["kind"] not in (None, "static"):
        notes.add("dynamic frame")
    best = (0, [], set())
    for callee in sorted(edges.get(symbol, ())):
        candidate = worst_case(callee, nodes, edges, memo, (*active, symbol))
        notes |= candidate[2]
        if candidate[0] > best[0] or (candidate[0] == best[0] and not best[1]):
            best = candidate
    result = (own + best[0], [symbol, *best[1]], notes)
    memo[symbol] = result
    return result


def build(build_dir, compiler, toolchain=None):
    configure = ["cmake", "-S", str(REPOSITORY), "-B", str(build_dir), "-DCMAKE_BUILD_TYPE=Release",
                 "-DCMAKE_CXX_FLAGS=-fstack-usage -fcallgraph-info=su",
                 "-DADAPTIVE_JSON5_BUILD_LIBRARY=ON", "-DADAPTIVE_JSON5_BUILD_TESTS=OFF",
                 "-DADAPTIVE_JSON5_BUILD_SCHEMA=OFF", "-DADAPTIVE_JSON5_BUILD_HOSTED=OFF",
                 "-DADAPTIVE_JSON5_BUILD_EXECUTABLE=OFF", "-DADAPTIVE_JSON5_ENABLE_EXCEPTIONS=OFF",
                 "-DADAPTIVE_JSON5_ENABLE_RTTI=OFF"]
    # A cross toolchain file selects its own compiler (for example the AdaptivePi SDK).
    configure.append(f"-DCMAKE_TOOLCHAIN_FILE={toolchain.resolve()}" if toolchain else f"-DCMAKE_CXX_COMPILER={compiler}")
    if shutil.which("ninja"):
        configure += ["-G", "Ninja"]
    subprocess.run(configure, check=True, stdout=subprocess.DEVNULL)
    subprocess.run(["cmake", "--build", str(build_dir), "--target", "adaptive_json5_parser"], check=True,
                   stdout=subprocess.DEVNULL)


def report(build_dir):
    files = [p for p in build_dir.rglob("*.ci") if "CMakeFiles/3." not in p.as_posix() and "CompilerId" not in p.name]
    nodes, edges = parse_graphs(files)
    entries = sorted(s for s, n in nodes.items()
                     if n["bytes"] is not None and any(entry in n["name"] for entry in ENTRY_POINTS))
    memo, rows = {}, []
    for symbol in entries:
        total, path, notes = worst_case(symbol, nodes, edges, memo)
        rows.append({"entry": nodes[symbol]["name"], "worst_case_bytes": total, "depth": len(path),
                     "notes": sorted(notes)})
    return sorted(rows, key=lambda r: (-r["worst_case_bytes"], r["entry"]))


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.split("\n", 1)[0])
    parser.add_argument("--build-dir", type=Path, default=REPOSITORY / "build" / "stack-usage")
    parser.add_argument("--compiler", default="g++", help="GCC C++ compiler (default: g++)")
    parser.add_argument("--toolchain", type=Path, help="CMake toolchain file for a cross target")
    parser.add_argument("--no-build", action="store_true", help="analyse an existing build")
    parser.add_argument("--json", type=Path, help="also write the rows as JSON")
    args = parser.parse_args(argv)
    if not args.no_build:
        build(args.build_dir, args.compiler, args.toolchain)
    try:
        rows = report(args.build_dir)
    except ValueError as error:
        print(f"stack analysis failed: {error}")
        return 1
    version = subprocess.run([args.compiler, "--version"], capture_output=True, text=True).stdout.splitlines()[0]
    print(f"Worst-case stack per entry point, {version}, CMake Release (-O3), exceptions and RTTI OFF")
    print("Not included: 'callback' = the caller's storage callbacks (add their stack); "
          "'external' = functions without frame data such as memcpy.")
    print("| Bytes | Depth | Entry point | Not included |")
    print("| ---: | ---: | --- | --- |")
    for row in rows:
        print(f"| {row['worst_case_bytes']} | {row['depth']} | `{row['entry']}` | {', '.join(row['notes']) or '-'} |")
    if args.json:
        args.json.write_text(json.dumps({"compiler": version, "rows": rows}, indent=2) + "\n", encoding="utf-8")
    return 0


if __name__ == "__main__":
    sys.exit(main())
