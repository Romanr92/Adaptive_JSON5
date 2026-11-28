#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
# Copyright 2026 Razvan-Stefan Roman
"""gcov/gcovr self-check (#143, tool confidence TD1): known coverage must be reported exactly.

Compiles tests/coverage_self_check/reference.cpp with the coverage flags of
tools/coverage.py plus -fcondition-coverage (GCC 14 or newer), runs it, lets the pinned
gcovr report it as JSON and compares the report with the values derived by hand: the
totals below and the per-decision and per-line markers in the source. Any difference
fails the check.
"""

import argparse
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parent))
import coverage  # noqa: E402  (the pinned gcovr version check)


REPOSITORY = Path(__file__).resolve().parents[1]
REFERENCE = REPOSITORY / "tests" / "coverage_self_check" / "reference.cpp"
# Same instrumentation as tools/coverage.py, plus MC/DC condition coverage.
FLAGS = ["-std=c++17", "-fno-exceptions", "-fno-rtti", "--coverage", "-fprofile-update=atomic",
         "-fcondition-coverage", "-O0", "-g"]
# Hand-derived totals for reference.cpp (see the comments there).
EXPECTED_TOTALS = {
    "line": (12, 15),       # 3 lines never run: `return 0;` in sign_of and both lines of never_called.
    "function": (3, 4),     # never_called is never called.
    "branch": (4, 6),       # sign 1/2 + both 3/4.
    "condition": (4, 6),    # sign 1/2 + both 3/4 (MC/DC condition outcomes).
}
EXPECTED_CALLS = {"sign_of(int)": 1, "both_set(bool, bool)": 2, "never_called()": 0, "main": 1}
DECISION = re.compile(r"\[decision (\w+) branches=(\d+)/(\d+) conditions=(\d+)/(\d+)\]")


def read_markers(source):
    """Return ({line: (name, branches, conditions)}, {uncovered lines}) from the markers."""
    decisions, uncovered = {}, set()
    for number, line in enumerate(source.splitlines(), 1):
        code, _, comment = line.partition("//")
        if not code.strip():
            continue  # Markers describe code; the legend in the header comment is not one.
        line = comment
        match = DECISION.search(line)
        if match:
            name, bc, bt, cc, ct = match.groups()
            decisions[number] = (name, (int(bc), int(bt)), (int(cc), int(ct)))
        if "[uncovered]" in line:
            uncovered.add(number)
    return decisions, uncovered


def compare(summary, report, source):
    """Return the differences between the gcovr summary/JSON report and the expected values."""
    problems = []
    if len(summary.get("files", [])) != 1 or len(report.get("files", [])) != 1:
        return [f"expected exactly one reported file, got {len(summary.get('files', []))}"]
    totals = summary["files"][0]
    for kind, (covered, total) in EXPECTED_TOTALS.items():
        found = (totals.get(f"{kind}_covered"), totals.get(f"{kind}_total"))
        if found != (covered, total):
            problems.append(f"{kind} coverage reported as {found[0]}/{found[1]}, expected {covered}/{total}")

    entry = report["files"][0]
    calls = {function.get("demangled_name") or function["name"]: function.get("execution_count")
             for function in entry["functions"]}
    for name, count in EXPECTED_CALLS.items():
        if name not in calls:
            problems.append(f"function {name} is missing from the report")
        elif (count == 0) != (calls[name] == 0) or (count and calls[name] != count):
            problems.append(f"function {name} reported {calls[name]} calls, expected {count}")

    decisions, uncovered = read_markers(source)
    lines = {line["line_number"]: line for line in entry["lines"]}
    for number, (name, (bc, bt), (cc, ct)) in decisions.items():
        line = lines.get(number)
        if line is None:
            problems.append(f"decision {name} (line {number}) is missing from the report")
            continue
        branches = line.get("branches", [])
        found = (sum(1 for branch in branches if branch.get("count", 0) > 0), len(branches))
        if found != (bc, bt):
            problems.append(f"decision {name}: branches {found[0]}/{found[1]}, expected {bc}/{bt}")
        conditions = line.get("conditions") or []
        found = (sum(c.get("covered", 0) for c in conditions), sum(c.get("count", 0) for c in conditions))
        if found != (cc, ct):
            problems.append(f"decision {name}: conditions {found[0]}/{found[1]}, expected {cc}/{ct}")
    reported_uncovered = {number for number, line in lines.items() if line.get("count", 0) == 0}
    if reported_uncovered != uncovered:
        problems.append(f"lines reported as not run {sorted(reported_uncovered)}, expected {sorted(uncovered)}")
    return problems


def run(command, cwd):
    print("+ " + subprocess.list2cmdline([str(part) for part in command]), flush=True)
    return subprocess.run([str(part) for part in command], cwd=cwd, capture_output=True, text=True)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.split("\n", 1)[0])
    parser.add_argument("--compiler", default="g++", help="GCC C++ compiler, 14 or newer (default: g++)")
    parser.add_argument("--gcov", help="Matching gcov executable (default: beside the compiler)")
    args = parser.parse_args(argv)
    problem = coverage.gcovr_version_problem()
    if problem:
        parser.error(problem)
    compiler = shutil.which(args.compiler)
    if not compiler:
        parser.error("GCC compiler not found: " + args.compiler)
    gcov = args.gcov or str(Path(compiler).parent / ("gcov" + (".exe" if os.name == "nt" else "")))
    if not shutil.which(gcov):
        parser.error("matching gcov not found; supply --gcov PATH")

    with tempfile.TemporaryDirectory(prefix="aj5-coverage-self-check-") as temporary:
        work = Path(temporary)
        source = work / REFERENCE.name
        shutil.copyfile(REFERENCE, source)
        program = work / ("reference" + (".exe" if os.name == "nt" else ""))
        steps = [([compiler, *FLAGS, source.name, "-o", program.name], "compile the reference program"),
                 ([program], "run the reference program"),
                 # gcovr splits --gcov-executable like a shell command, so a Windows path
                 # must use forward slashes.
                 ([sys.executable, "-m", "gcovr", "--root", ".", "--gcov-executable", Path(gcov).as_posix(),
                   "--json-summary", "summary.json", "--json", "coverage.json", "."], "report with gcovr")]
        for command, purpose in steps:
            completed = run(command, work)
            if completed.returncode:
                print(completed.stdout + completed.stderr)
                print(f"coverage self-check could not {purpose}")
                return 1
        summary = json.loads((work / "summary.json").read_text(encoding="utf-8"))
        report = json.loads((work / "coverage.json").read_text(encoding="utf-8"))
        problems = compare(summary, report, REFERENCE.read_text(encoding="utf-8"))

    if problems:
        print("coverage self-check FAILED: gcov/gcovr did not report the known coverage of "
              "tests/coverage_self_check/reference.cpp:")
        for problem in problems:
            print("  - " + problem)
        return 1
    print("coverage self-check passed: " + ", ".join(
        f"{kind} {covered}/{total}" for kind, (covered, total) in EXPECTED_TOTALS.items())
          + ", every decision, function and uncovered line as expected.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
