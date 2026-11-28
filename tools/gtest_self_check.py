#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
# Copyright 2026 Razvan-Stefan Roman
"""GoogleTest self-check (#142, tool confidence TD1): a deliberately failing test must fail.

Builds tests/self_check with ADAPTIVE_JSON5_BUILD_GTEST_SELF_CHECK=ON and runs it twice,
directly and through CTest. The check passes only when GoogleTest and CTest report
exactly the expected result: the passing case passed, the two deliberate cases failed,
a non-zero exit status, and a JUnit XML report that agrees. Anything else, including a
run where the deliberate cases pass or are not run, fails the check.
"""

import argparse
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ElementTree


REPOSITORY = Path(__file__).resolve().parents[1]
TARGET = "adaptive_json5_gtest_self_check"
LABEL = "gtest_self_check"
SUITE = "GoogleTestSelfCheck"
PASSING = ("PassingCaseIsReportedAsPassed",)
FAILING = ("FailedExpectationIsReportedAsFailed", "FailedAssertionIsReportedAsFailed")


def check_direct_run(returncode, output):
    """Return the problems in a direct run of the self-check executable."""
    problems = []
    if returncode == 0:
        problems.append("the self-check executable exited 0 although two cases must fail")
    for case in PASSING:
        if f"[       OK ] {SUITE}.{case}" not in output:
            problems.append(f"{SUITE}.{case} was not reported as passed")
    for case in FAILING:
        if not re.search(rf"^\[  FAILED  \] {SUITE}\.{case}\b", output, re.M):
            problems.append(f"{SUITE}.{case} was not reported as failed")
    if f"{len(FAILING)} FAILED TEST" not in output:
        problems.append(f"the summary does not report {len(FAILING)} failed tests")
    total = len(PASSING) + len(FAILING)
    if not re.search(rf"\[==========\] {total} tests? from 1 test suites? ran\.", output):
        problems.append(f"the summary does not report {total} tests from one suite")
    return problems


def check_junit(document):
    """Return the problems in the JUnit XML report of the direct run."""
    root = ElementTree.fromstring(document)
    problems = []
    total = len(PASSING) + len(FAILING)
    if root.get("tests") != str(total):
        problems.append(f"JUnit reports {root.get('tests')} tests, expected {total}")
    if root.get("failures") != str(len(FAILING)):
        problems.append(f"JUnit reports {root.get('failures')} failures, expected {len(FAILING)}")
    cases = {case.get("name"): case for case in root.iter("testcase")}
    for name in PASSING:
        if name not in cases or cases[name].find("failure") is not None:
            problems.append(f"JUnit does not report {name} as passed")
    for name in FAILING:
        if name not in cases or cases[name].find("failure") is None:
            problems.append(f"JUnit does not report {name} as failed")
    return problems


def check_ctest_run(returncode, output):
    """Return the problems in a CTest run of the self-check label."""
    problems = []
    if returncode == 0:
        problems.append("ctest exited 0 although two cases must fail")
    total = len(PASSING) + len(FAILING)
    summary = rf"{100 * len(PASSING) // total}% tests passed, {len(FAILING)} tests failed out of {total}"
    if not re.search(summary, output):
        problems.append(f"ctest did not report '{summary}'")
    for case in FAILING:
        if f"{SUITE}.{case} (Failed)" not in output:
            problems.append(f"ctest did not list {SUITE}.{case} as failed")
    return problems


def run(command, **kwargs):
    print("+ " + subprocess.list2cmdline([str(part) for part in command]), flush=True)
    return subprocess.run([str(part) for part in command], cwd=REPOSITORY, text=True,
                          capture_output=True, **kwargs)


def executable(build):
    suffix = ".exe" if os.name == "nt" else ""
    for candidate in build.rglob(TARGET + suffix):
        if candidate.is_file():
            return candidate
    raise FileNotFoundError(f"{TARGET} was not built under {build}")


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.split("\n", 1)[0])
    parser.add_argument("--build-dir", type=Path, default=REPOSITORY / "build" / "gtest-self-check")
    parser.add_argument("--exceptions", choices=("OFF", "ON"), default="OFF")
    parser.add_argument("--compiler", help="C++ compiler (default: CMake's choice)")
    parser.add_argument("--generator", help="CMake generator, e.g. Ninja")
    parser.add_argument("--gtest-source", type=Path, help="Existing GoogleTest 1.17.0 source checkout")
    args = parser.parse_args(argv)
    if not shutil.which("cmake") or not shutil.which("ctest"):
        parser.error("cmake and ctest are required on PATH")

    configure = ["cmake", "-S", REPOSITORY, "-B", args.build_dir, "-DCMAKE_BUILD_TYPE=Debug",
                 "-DADAPTIVE_JSON5_BUILD_LIBRARY=OFF", "-DADAPTIVE_JSON5_BUILD_TESTS=ON",
                 "-DADAPTIVE_JSON5_BUILD_VALIDATION_TESTS=OFF", "-DADAPTIVE_JSON5_BUILD_SCHEMA=OFF",
                 "-DADAPTIVE_JSON5_BUILD_GTEST_SELF_CHECK=ON",
                 f"-DADAPTIVE_JSON5_ENABLE_EXCEPTIONS={args.exceptions}", "-DADAPTIVE_JSON5_ENABLE_RTTI=OFF"]
    if args.generator:
        configure += ["-G", args.generator]
    if args.compiler:
        configure.append(f"-DCMAKE_CXX_COMPILER={args.compiler}")
    if args.gtest_source:
        configure.append(f"-DADAPTIVE_JSON5_GOOGLETEST_SOURCE_DIR={args.gtest_source.resolve()}")
    for command in (configure, ["cmake", "--build", args.build_dir, "--config", "Debug", "--target", TARGET]):
        completed = run(command)
        if completed.returncode:
            print(completed.stdout + completed.stderr)
            print("GoogleTest self-check could not be built")
            return 1

    problems = []
    with tempfile.TemporaryDirectory(prefix="aj5-gtest-self-check-") as temporary:
        report = Path(temporary) / "self_check.xml"
        direct = run([executable(args.build_dir), f"--gtest_output=xml:{report}"])
        print(direct.stdout + direct.stderr)
        problems += check_direct_run(direct.returncode, direct.stdout)
        if report.is_file():
            problems += check_junit(report.read_text(encoding="utf-8"))
        else:
            problems.append("no JUnit XML report was written")

    ctest = run(["ctest", "--test-dir", args.build_dir, "--build-config", "Debug",
                 "-L", LABEL, "--no-tests=error"])
    print(ctest.stdout + ctest.stderr)
    problems += check_ctest_run(ctest.returncode, ctest.stdout)

    if problems:
        print("GoogleTest self-check FAILED: the framework or the CI wiring did not report the "
              "deliberately failing cases correctly:")
        for problem in problems:
            print("  - " + problem)
        return 1
    print(f"GoogleTest self-check passed: {len(PASSING)} case passed and {len(FAILING)} deliberate "
          "cases failed, as expected, both directly and through CTest.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
