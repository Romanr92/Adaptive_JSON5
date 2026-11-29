#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
# Copyright 2026 Razvan-Stefan Roman
"""Block new static-analysis findings (#146); existing findings form a non-blocking baseline.

codeql:     fail when the open-only SARIF written by tools/misra_check.py --upload-sarif
            contains any result. Every existing CodeQL finding is justified in the source
            (see docs/ISO26262-safety/deviation-register.md), so the CodeQL baseline is empty.
clang-tidy: run clang-tidy on the production sources of a compilation database and fail
            on findings that are not in tools/clang-tidy-baseline.json. Findings are
            compared by file, check, message and the text of the reported source line, so
            code that only moves does not count as new.
"""

import argparse
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys


REPOSITORY = Path(__file__).resolve().parents[1]
BASELINE = REPOSITORY / "tools" / "clang-tidy-baseline.json"
# Production sources analysed, the same scope as the MISRA scan (parser, schema and CLI).
SOURCE_ROOTS = ("core/src/", "cli/src/")
DIAGNOSTIC = re.compile(r"^(?P<file>.+?):(?P<line>\d+):(?P<column>\d+): (?P<severity>warning|error): "
                        r"(?P<message>.*) \[(?P<check>[^\]\s]+)\]$")


# ---------------------------------------------------------------- CodeQL

def open_codeql_results(documents):
    """Return (rule, location, message) for every result in open-only SARIF documents."""
    found = []
    for document in documents:
        for run in document.get("runs", []):
            for result in run.get("results", []):
                location = "unknown location"
                locations = result.get("locations") or []
                if locations:
                    physical = locations[0].get("physicalLocation", {})
                    uri = physical.get("artifactLocation", {}).get("uri", "?")
                    location = f"{uri}:{physical.get('region', {}).get('startLine', '?')}"
                found.append((result.get("ruleId", "?"), location, result.get("message", {}).get("text", "")))
    return found


def check_codeql(paths):
    files = []
    for path in paths:
        files += sorted(path.glob("*.sarif")) if path.is_dir() else [path]
    if not files:
        print("No open-only SARIF file was found; the CodeQL analysis did not produce a report.")
        return 1
    found = open_codeql_results(json.loads(f.read_text(encoding="utf-8-sig")) for f in files)
    if found:
        print(f"{len(found)} new CodeQL finding(s): fix them, or justify each one in the source and "
              "the deviation register (#137) for the owner's approval:")
        for rule, location, message in found:
            print(f"  - {location}: {rule}: {message}")
        return 1
    print("CodeQL: no new findings (every result is justified in the source).")
    return 0


# ---------------------------------------------------------------- clang-tidy

def relative_path(file, root=REPOSITORY):
    """Return the repository-relative POSIX path of file, or None when it lies outside."""
    try:
        return Path(os.path.normpath(file)).resolve().relative_to(root.resolve()).as_posix()
    except ValueError:
        return None


def parse_diagnostics(output, read_line, root=REPOSITORY):
    """Parse clang-tidy output into finding records.

    read_line(path, number) returns the stripped text of a source line. Repeated reports
    of the same location and check (a header analysed from several sources) count once.
    """
    seen, findings = set(), []
    for line in output.splitlines():
        match = DIAGNOSTIC.match(line.strip())
        if not match:
            continue
        path = relative_path(match["file"], root)
        if path is None:
            continue
        location = (path, int(match["line"]), int(match["column"]), match["check"])
        if location in seen:
            continue
        seen.add(location)
        findings.append({"path": path, "check": match["check"], "message": match["message"],
                         "code": read_line(path, int(match["line"])), "line": int(match["line"])})
    return findings


def fingerprint(finding):
    return (finding["path"], finding["check"], finding["message"], finding["code"])


def compare(findings, baseline_entries):
    """Return (new findings, baseline keys no longer reported) by fingerprint multiplicity."""
    allowed = Counter({(e["path"], e["check"], e["message"], e["code"]): e.get("count", 1)
                       for e in baseline_entries})
    current = Counter(fingerprint(f) for f in findings)
    new, used = [], Counter()
    for finding in sorted(findings, key=lambda f: (f["path"], f["line"], f["check"])):
        key = fingerprint(finding)
        used[key] += 1
        if used[key] > allowed[key]:
            new.append(finding)
    fixed = sorted(key for key, count in allowed.items() if current[key] < count)
    return new, fixed


def baseline_document(findings, version):
    counts = Counter(fingerprint(f) for f in findings)
    entries = [{"path": p, "check": c, "message": m, "code": code, "count": n}
               for (p, c, m, code), n in sorted(counts.items())]
    return {"tool": "clang-tidy", "version": version, "config": ".clang-tidy",
            "note": "Existing findings that do not block (#146). Regenerate with "
                    "python tools/static_analysis_gate.py clang-tidy --write-current tools/clang-tidy-baseline.json",
            "findings": entries}


def production_sources(build):
    database = json.loads((build / "compile_commands.json").read_text(encoding="utf-8"))
    files = set()
    for entry in database:
        file = Path(entry["file"])
        if not file.is_absolute():
            file = Path(entry["directory"]) / file
        path = relative_path(file)
        if path and path.startswith(SOURCE_ROOTS):
            files.add(path)
    return sorted(files)


def read_source_line(path, number, cache={}):
    if path not in cache:
        cache[path] = (REPOSITORY / path).read_text(encoding="utf-8", errors="replace").splitlines()
    lines = cache[path]
    return lines[number - 1].strip() if 0 < number <= len(lines) else ""


def check_clang_tidy(args):
    exe = shutil.which(args.clang_tidy)
    if not exe:
        print(f"{args.clang_tidy} not found")
        return 1
    version = subprocess.run([exe, "--version"], capture_output=True, text=True).stdout
    version = re.search(r"version (\S+)", version)
    version = version[1] if version else "unknown"
    sources = production_sources(args.build_dir)
    if not sources:
        print(f"No production sources ({', '.join(SOURCE_ROOTS)}) in {args.build_dir}/compile_commands.json")
        return 1

    def analyse(source):
        return subprocess.run([exe, "-p", str(args.build_dir), "--quiet", str(REPOSITORY / source)],
                              cwd=REPOSITORY, capture_output=True, text=True)

    with ThreadPoolExecutor(max_workers=args.jobs) as workers:
        runs = list(workers.map(analyse, sources))
    output = "\n".join(run.stdout for run in runs)
    findings = parse_diagnostics(output, read_source_line)
    broken = [f for f in findings if f["check"].startswith("clang-diagnostic-error")]
    if broken or any(run.returncode not in (0, 1) for run in runs):
        print("clang-tidy could not analyse every source (compiler errors); the result is not trusted:")
        for finding in broken[:20]:
            print(f"  - {finding['path']}:{finding['line']}: {finding['message']}")
        return 1
    print(f"clang-tidy {version}: {len(sources)} sources, {len(findings)} findings.")

    if args.write_current:
        args.write_current.write_text(json.dumps(baseline_document(findings, version), indent=2) + "\n",
                                      encoding="utf-8")
        print(f"Current findings written to {args.write_current}.")
    baseline = json.loads(args.baseline.read_text(encoding="utf-8")) if args.baseline.is_file() else {"findings": []}
    if baseline.get("version") not in (None, version):
        print(f"Note: the baseline was recorded with clang-tidy {baseline['version']}, this run uses {version}.")
    new, fixed = compare(findings, baseline["findings"])
    if fixed:
        print(f"{len(fixed)} baseline finding(s) are no longer reported; shrink the baseline with --write-current.")
    if new:
        print(f"{len(new)} new clang-tidy finding(s), not in {args.baseline.relative_to(REPOSITORY).as_posix()}:")
        for finding in new:
            print(f"  - {finding['path']}:{finding['line']}: {finding['message']} [{finding['check']}]")
        return 1
    print("clang-tidy: no new findings.")
    return 0


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.split("\n", 1)[0])
    commands = parser.add_subparsers(dest="tool", required=True)
    codeql = commands.add_parser("codeql", help="fail on any result in open-only SARIF files")
    codeql.add_argument("sarif", type=Path, nargs="+", help="open-only SARIF files or directories")
    tidy = commands.add_parser("clang-tidy", help="fail on clang-tidy findings not in the baseline")
    tidy.add_argument("--build-dir", type=Path, required=True, help="build directory with compile_commands.json")
    tidy.add_argument("--clang-tidy", default="clang-tidy", help="clang-tidy executable")
    tidy.add_argument("--baseline", type=Path, default=BASELINE)
    tidy.add_argument("--write-current", type=Path, help="also write the current findings as a baseline file")
    tidy.add_argument("--jobs", type=int, default=os.cpu_count() or 1)
    args = parser.parse_args(argv)
    if args.tool == "codeql":
        return check_codeql(args.sarif)
    args.build_dir = args.build_dir.resolve()
    return check_clang_tidy(args)


if __name__ == "__main__":
    sys.exit(main())
