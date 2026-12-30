#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Report local GCC coverage for the compiled core and its public/private headers."""

import argparse
from concurrent.futures import ThreadPoolExecutor
import gzip
import importlib.metadata
import json
import os
import re
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import time


ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / "build" / "coverage"
# The coverage evidence names this gcovr release (tool-confidence.md, verification
# strategy V6/V7); another version could merge or count branches differently (#158).
GCOVR_VERSION = "8.6"
SOURCE_FILTER = (
    r"^(?:includes/|core/(?:includes|src)/|cli/(?:includes|src)/)"
    r".*(?i:\.(?:c|cc|cp|cpp|cxx|c\+\+|h|hh|hp|hpp|hxx|h\+\+|inl|inc|ipp|tpp|tcc|txx|ixx|cppm|cxxm|ccm|c\+\+m))$"
)


def run(command):
    print("+ " + subprocess.list2cmdline([str(arg) for arg in command]), flush=True)
    subprocess.run([str(arg) for arg in command], cwd=ROOT, check=True)


def reset_counters():
    # Restrict removal to runtime data in this helper's dedicated build tree.
    for counter in BUILD.rglob("*.gcda"):
        if counter.resolve().is_relative_to(BUILD.resolve()):
            # Windows briefly locks freshly read files (gcov, antivirus scans).
            for attempt in range(50):
                try:
                    counter.unlink()
                    break
                except PermissionError:
                    if attempt == 49:
                        raise
                    time.sleep(0.1)


def remove_obsolete_notes():
    # A layout change leaves .gcno files for objects no longer in Ninja's graph.
    # gcovr reads those too, mixing old header locations with current profiles.
    targets = subprocess.check_output(
        ["ninja", "-C", str(BUILD), "-t", "targets", "all"],
        cwd=ROOT, text=True)
    current_notes = {
        (BUILD / line.rsplit(": ", 1)[0]).resolve().with_suffix(".gcno")
        for line in targets.splitlines()
        if Path(line.rsplit(": ", 1)[0]).suffix in (".o", ".obj")
    }
    if not current_notes:
        raise OSError("Ninja registered no object files for coverage collection")
    removed = 0
    for note in BUILD.rglob("*.gcno"):
        resolved = note.resolve()
        if resolved.is_relative_to(BUILD.resolve()) and resolved not in current_notes:
            note.unlink()
            removed += 1
    print(f"Removed {removed} obsolete coverage notes.", flush=True)


def extract_counters(gcov, inputs, destination, jobs):
    """Extract independent profiles in parallel, without launching gcovr per unit."""
    destination.mkdir()

    def extract(item):
        index, counter = item
        command = [gcov, "--json-format", "--branch-probabilities",
                   "--branch-counts", "--stdout", str(counter.resolve())]
        result = subprocess.run(command, cwd=ROOT, capture_output=True)
        if result.returncode:
            raise OSError(f"gcov failed for {counter}: "
                          + result.stderr.decode(errors="replace"))
        # Keep each executable's counts separate until gcovr merges them with
        # Python integers. Combining GCC profiles first can overflow gcov counts.
        with gzip.open(destination / f"{index:04}.gcov.json.gz", "wb") as output:
            output.write(result.stdout)

    with ThreadPoolExecutor(max_workers=jobs) as workers:
        list(workers.map(extract, enumerate(inputs)))


def check_thresholds(summary_path, minimum):
    """Return 2 when any of line, function or branch coverage is below minimum percent."""
    summary = json.loads(summary_path.read_text(encoding="utf-8"))
    failed = False
    for kind in ("line", "function", "branch"):
        percent = float(summary[kind + "_percent"])
        below = percent < minimum
        failed = failed or below
        print(f"{kind} coverage {percent:.1f}% ({summary[kind + '_covered']}/{summary[kind + '_total']}): "
              + ("BELOW " if below else "meets ") + f"{minimum:.1f}%")
    return 2 if failed else 0


JUSTIFICATIONS = ROOT / "tools" / "coverage-justifications.json"


def component_of(path):
    """Return the component a repository-relative source path belongs to (#220).

    The parser is everything in the core and its public headers that is not the optional
    schema component or the hosted add-on; the CLI is cli/.
    """
    if path.startswith("cli/"):
        return "cli"
    if (path.startswith(("includes/adaptive_json5/schema/", "core/includes/schema/", "core/src/schema/"))
            or path == "includes/adaptive_json5/schema.hpp"):
        return "schema"
    if path.startswith(("includes/adaptive_json5/hosted/", "core/src/hosted/")):
        return "hosted"
    return "parser"


def uncovered_branches(report, source_root=ROOT):
    """Yield (component, file, line number, branch index, occurrence, code) per uncovered branch.

    code is the stripped source line, and occurrence counts earlier lines of the same file with
    the same code (1 for the first), so that a justification survives unrelated line moves.
    """
    for entry in report["files"]:
        path = entry["file"].replace("\\", "/")
        source = source_root / path
        text = source.read_text(encoding="utf-8").splitlines() if source.is_file() else []
        stripped = [line.strip() for line in text]
        for line in sorted(entry["lines"], key=lambda item: item["line_number"]):
            number = line["line_number"]
            code = stripped[number - 1] if 0 < number <= len(stripped) else ""
            # Count identical source lines, not report lines, so the key depends on the code only.
            occurrence = stripped[:number].count(code) if code else 1
            for index, branch in enumerate(line.get("branches", [])):
                if branch.get("count", 0) == 0:
                    yield component_of(path), path, number, index, occurrence, code


def component_totals(report):
    """Return {component: [covered, total]} branch counts."""
    totals = {}
    for entry in report["files"]:
        component = component_of(entry["file"].replace("\\", "/"))
        counts = totals.setdefault(component, [0, 0])
        for line in entry["lines"]:
            for branch in line.get("branches", []):
                counts[1] += 1
                counts[0] += 1 if branch.get("count", 0) > 0 else 0
    return totals


def justification_key(item):
    return (item["file"], item["code"], item.get("occurrence", 1), item["branch"])


def check_parser_branches(report, justifications, source_root=ROOT):
    """Return (problems, approved, proposed) for the parser branch gate (#220).

    Every uncovered parser branch needs a justification with status Approved. A Proposed
    justification is listed but still fails, because only the owner approves one; a
    justification that matches no uncovered branch is stale and fails as well.
    """
    entries = {}
    problems = []
    for item in justifications:
        key = justification_key(item)
        if key in entries:
            problems.append(f"duplicate justification: {item['file']}: {item['code']} (branch {item['branch']})")
        entries[key] = item
    used = set()
    copies = {}
    approved = proposed = 0
    for component, path, number, index, occurrence, code in uncovered_branches(report, source_root):
        if component != "parser":
            continue
        key = (path, code, occurrence, index)
        item = entries.get(key)
        if item is None:
            problems.append(f"uncovered: {path}:{number} branch {index}: {code}")
            continue
        used.add(key)
        copies[key] = copies.get(key, 0) + 1
        if item.get("status") == "Approved":
            approved += 1
        else:
            proposed += 1
            problems.append(f"justification not approved: {path}:{number} branch {index}: {code}")
    # One key covers every copy of a line (template instantiations). copies records how many
    # copies leave the branch uncovered, so a copy that loses coverage cannot hide behind the
    # entry approved for another (function names are platform-specific, counts are not).
    for key, found in copies.items():
        item = entries[key]
        if found != item.get("copies", 1):
            problems.append(f"uncovered copies changed: {item['file']}: {item['code']} (branch {item['branch']}): "
                            f"{found} uncovered, justification covers {item.get('copies', 1)}")
    for key, item in entries.items():
        if key not in used:
            problems.append(f"stale justification (branch covered or code changed): {item['file']}: "
                            f"{item['code']} (branch {item['branch']})")
    return problems, approved, proposed


def print_components(report):
    for component, (covered, total) in sorted(component_totals(report).items()):
        percent = 100.0 * covered / total if total else 100.0
        print(f"{component} branch coverage {percent:.1f}% ({covered}/{total})")


def check_report(branches_path, gate):
    """Print branch coverage per component; with gate, return 2 on a parser gate problem."""
    report = json.loads(branches_path.read_text(encoding="utf-8"))
    print_components(report)
    justifications = json.loads(JUSTIFICATIONS.read_text(encoding="utf-8"))["branches"]
    problems, approved, proposed = check_parser_branches(report, justifications)
    print(f"parser branches justified: {approved} approved, {proposed} awaiting approval")
    for problem in problems:
        print(("ERROR " if gate else "note ") + problem)
    return 2 if (gate and problems) else 0


def gcovr_version_problem(installed_version=importlib.metadata.version):
    """Return why the installed gcovr is unusable, or None when it is the pinned release.

    installed_version maps a distribution name to its version and raises
    importlib.metadata.PackageNotFoundError when it is not installed.
    """
    install = f"install with: python -m pip install gcovr=={GCOVR_VERSION}"
    try:
        found = installed_version("gcovr")
    except importlib.metadata.PackageNotFoundError:
        return f"gcovr is missing; {install}"
    if found != GCOVR_VERSION:
        return f"gcovr {found} is installed, but the coverage evidence requires gcovr {GCOVR_VERSION}; {install}"
    return None


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", default="g++", help="GCC C++ compiler (default: g++)")
    parser.add_argument("--gcov", help="Matching gcov executable (default: beside the compiler)")
    parser.add_argument("--jobs", type=int, default=os.cpu_count() or 1,
                        help="Parallel build/test/gcov workers (default: all logical CPUs)")
    parser.add_argument("--gtest-source", type=Path, help="Existing GoogleTest 1.17.0 source checkout")
    parser.add_argument("--fail-under", type=float, metavar="PERCENT",
                        help="Exit 2 when line, function or branch coverage is below PERCENT "
                             "(the report is still written)")
    parser.add_argument("--parser-branches", action="store_true",
                        help="Exit 2 when a parser branch is uncovered without an approved justification "
                             "in tools/coverage-justifications.json")
    parser.add_argument("--from-report", type=Path, metavar="BRANCHES_JSON",
                        help="Only check an existing branches.json report; do not build or run tests")
    args = parser.parse_args()
    if args.from_report is not None:
        # branches.json holds no line or function totals, so the threshold cannot be checked.
        if args.fail_under is not None:
            parser.error("--fail-under needs line and function totals; it cannot be used with --from-report")
        return check_report(args.from_report, args.parser_branches)
    if args.jobs < 1:
        parser.error("--jobs must be positive")
    problem = gcovr_version_problem()
    if problem:
        parser.error(problem)

    compiler = shutil.which(args.compiler)
    if not compiler:
        parser.error("GCC compiler not found: " + args.compiler)
    suffix = ".exe" if os.name == "nt" else ""
    gcov = args.gcov or str(Path(compiler).parent / ("gcov" + suffix))
    if not shutil.which(gcov):
        parser.error("matching gcov not found; supply --gcov PATH")
    gcov_version = subprocess.check_output([gcov, "--version"], text=True)
    version = re.search(r"\)\s+(\d+)\.", gcov_version)
    if version is None or int(version.group(1)) < 14:
        parser.error("JSON coverage collection requires GCC/gcov 14 or newer "
                     "(gcovr requires gcov JSON format 2); select matching --compiler and --gcov")
    for tool in ("cmake", "ctest", "ninja"):
        if not shutil.which(tool):
            parser.error(tool + " is required on PATH")

    # Reuse the existing checkout rather than having a second FetchContent
    # build try to repopulate the shared tools/gtest directory.
    gtest_source = args.gtest_source
    if gtest_source is None and (ROOT / "tools/gtest/CMakeLists.txt").is_file():
        gtest_source = ROOT / "tools/gtest"

    try:
        run([
            "cmake", "--fresh", "-S", ROOT, "-B", BUILD, "-G", "Ninja",
            "-DCMAKE_CXX_COMPILER=" + compiler,
            "-DCMAKE_BUILD_TYPE=Debug",
            # The concurrency units execute the core on several threads even
            # during sequential collection. Non-atomic counters lose updates
            # and can make gcov infer negative branch counts.
            "-DCMAKE_CXX_FLAGS=--coverage -fprofile-update=atomic -O0 -g",
            "-DCMAKE_EXE_LINKER_FLAGS=--coverage",
            "-DADAPTIVE_JSON5_BUILD_TESTS=ON",
            # Validation tests are a separate gate and never contribute to coverage.
            "-DADAPTIVE_JSON5_BUILD_VALIDATION_TESTS=OFF",
            # Include the optional schema component and its units (ADR 0006).
            "-DADAPTIVE_JSON5_BUILD_SCHEMA=ON",
            "-DADAPTIVE_JSON5_BUILD_LIBRARY=OFF",
            "-DADAPTIVE_JSON5_BUILD_EXECUTABLE=OFF",
            "-DADAPTIVE_JSON5_ENABLE_EXCEPTIONS=OFF",
            "-DADAPTIVE_JSON5_ENABLE_RTTI=OFF",
            "-DADAPTIVE_JSON5_GOOGLETEST_SOURCE_DIR="
            + (str(gtest_source.resolve()) if gtest_source else ""),
        ])
        compiler_files = list((BUILD / "CMakeFiles").glob("*/CMakeCXXCompiler.cmake"))
        if not any('set(CMAKE_CXX_COMPILER_ID "GNU")' in path.read_text(encoding="utf-8")
                   for path in compiler_files):
            parser.error("this helper supports GCC only; select a GCC compiler with --compiler")

        # GoogleTest discovery runs newly linked executables during the build.
        # Clear profiles from older binaries before discovery can merge them
        # with instrumentation whose checksum changed after recompilation.
        reset_counters()
        remove_obsolete_notes()
        run(["cmake", "--build", BUILD, "--parallel", args.jobs])

        # Reset only runtime counters in this dedicated build so repeated reports
        # describe the current unit run, rather than accumulating older results.
        reset_counters()

        # Each discovered GoogleTest case is a separate CTest process. All linked
        # executables share the static core's .gcda files, whose concurrent writes
        # lose counts on the Windows GCC host. Run the tests and collect
        # deterministic counters with one process per registered
        # executable, sequentially. Do not discover stale binaries by globbing.
        discovered = json.loads(subprocess.check_output(
            ["ctest", "--test-dir", str(BUILD), "--show-only=json-v1"],
            cwd=ROOT, text=True))
        executables = sorted({test["command"][0] for test in discovered["tests"]})
        if not executables:
            raise OSError("CTest registered no unit executables for coverage collection")
        for executable in executables:
            if not Path(executable).resolve().is_relative_to(BUILD.resolve()):
                raise OSError("Unit executable is outside the coverage build: " + executable)
        report = BUILD / "report"
        report.mkdir(exist_ok=True)
        # Raw profiles are temporary; gcovr parses and merges them in one pass
        # instead of starting a separate report process for every executable.
        with tempfile.TemporaryDirectory(prefix="raw-", dir=BUILD) as temporary:
            raw = Path(temporary)
            print("Extracting uncovered baseline once.", flush=True)
            reset_counters()
            extract_counters(gcov, sorted(BUILD.rglob("*.gcno")), raw / "baseline", args.jobs)
            for index, executable in enumerate(executables):
                print(f"Collecting unit executable {index + 1}/{len(executables)}.", flush=True)
                reset_counters()
                run([executable, "--gtest_brief=1"])
                counters = sorted(BUILD.rglob("*.gcda"))
                if not counters:
                    raise OSError("Unit executable produced no coverage counters: " + executable)
                extract_counters(gcov, counters, raw / f"unit-{index:03}", args.jobs)
            # Include uninstrumented source files as well as the zero-count
            # baseline, preserving uncovered lines, functions and branches.
            run([
                sys.executable, "-m", "gcovr", raw,
                "--root", ROOT, "--filter", SOURCE_FILTER,
                "--gcov-use-existing-files", "-j", args.jobs,
                "--include", SOURCE_FILTER,
                "--json-summary", report / "summary.json",
                # Per-line branch data for the component check (#220).
                "--json", report / "branches.json",
                "--html-details", report / "index.html",
                "--html-single-page", "--html-self-contained",
                "--no-html-syntax-highlighting", "--print-summary",
            ])
        # Remove only artifacts from the older multi-file report, after the
        # replacement has been generated successfully.
        for pattern in ("coverage-*.json", "coverage.json", "index.*.html", "index.css", "index.js"):
            for stale in report.glob(pattern):
                stale.unlink()
        print("Report: " + str(report / "index.html"))
        status = check_report(report / "branches.json", args.parser_branches)
        if args.fail_under is not None:
            status = max(status, check_thresholds(report / "summary.json", args.fail_under))
        return status
    except (OSError, subprocess.CalledProcessError) as error:
        print("Coverage report failed: " + str(error), file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
