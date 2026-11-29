# SPDX-License-Identifier: Apache-2.0
# Copyright 2026 Razvan-Stefan Roman
"""Units for tools/static_analysis_gate.py (issue #146)."""

from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import static_analysis_gate as gate  # noqa: E402

ROOT = gate.REPOSITORY
LINES = {("core/src/a.cpp", 10): "int x = y;", ("core/src/a.cpp", 20): "return f(x);",
         ("core/includes/b.hpp", 5): "auto z = 0;"}


def read_line(path, number):
    return LINES.get((path, number), "")


def output(*items):
    return "\n".join(f"{(ROOT / path).as_posix()}:{line}:{column}: warning: {message} [{check}]"
                     for path, line, column, message, check in items)


A10 = ("core/src/a.cpp", 10, 3, "narrowing conversion", "bugprone-narrowing-conversions")
A20 = ("core/src/a.cpp", 20, 5, "result unused", "bugprone-unused-return-value")
B5 = ("core/includes/b.hpp", 5, 1, "variable not initialized", "cppcoreguidelines-init-variables")


class ParseTests(unittest.TestCase):
    def test_diagnostics_are_parsed_with_their_source_line(self):
        findings = gate.parse_diagnostics(output(A10, B5), read_line)
        self.assertEqual([(f["path"], f["check"], f["code"]) for f in findings],
                         [("core/src/a.cpp", "bugprone-narrowing-conversions", "int x = y;"),
                          ("core/includes/b.hpp", "cppcoreguidelines-init-variables", "auto z = 0;")])

    def test_a_header_reported_from_several_sources_counts_once(self):
        self.assertEqual(len(gate.parse_diagnostics(output(B5, B5, B5), read_line)), 1)

    def test_notes_and_files_outside_the_repository_are_ignored(self):
        text = (f"{(ROOT / 'core/src/a.cpp').as_posix()}:10:3: note: expanded from here\n"
                "/usr/include/c++/13/vector:1:1: warning: outside [bugprone-x]")
        self.assertEqual(gate.parse_diagnostics(text, read_line), [])


class CompareTests(unittest.TestCase):
    def baseline(self, *items):
        return gate.baseline_document(gate.parse_diagnostics(output(*items), read_line), "18.1.3")["findings"]

    def test_findings_in_the_baseline_do_not_block(self):
        findings = gate.parse_diagnostics(output(A10, B5), read_line)
        self.assertEqual(gate.compare(findings, self.baseline(A10, B5)), ([], []))

    def test_a_new_finding_blocks(self):
        findings = gate.parse_diagnostics(output(A10, A20), read_line)
        new, fixed = gate.compare(findings, self.baseline(A10))
        self.assertEqual([f["check"] for f in new], ["bugprone-unused-return-value"])
        self.assertEqual(fixed, [])

    def test_moved_code_is_not_new(self):
        moved = ("core/src/a.cpp", 12, 3, A10[3], A10[4])
        lines = dict(LINES)
        lines[("core/src/a.cpp", 12)] = "int x = y;"
        findings = gate.parse_diagnostics(output(moved), lambda p, n: lines.get((p, n), ""))
        self.assertEqual(gate.compare(findings, self.baseline(A10))[0], [])

    def test_a_second_identical_finding_blocks(self):
        twice = ("core/src/a.cpp", 11, 3, A10[3], A10[4])
        lines = dict(LINES)
        lines[("core/src/a.cpp", 11)] = "int x = y;"
        findings = gate.parse_diagnostics(output(A10, twice), lambda p, n: lines.get((p, n), ""))
        self.assertEqual(len(gate.compare(findings, self.baseline(A10))[0]), 1)

    def test_fixed_findings_are_reported(self):
        findings = gate.parse_diagnostics(output(A10), read_line)
        new, fixed = gate.compare(findings, self.baseline(A10, B5))
        self.assertEqual(new, [])
        self.assertEqual([key[1] for key in fixed], ["cppcoreguidelines-init-variables"])


class CodeqlTests(unittest.TestCase):
    def test_open_results_are_listed(self):
        document = {"runs": [{"results": [{"ruleId": "cpp/misra/x", "message": {"text": "m"},
                                           "locations": [{"physicalLocation": {
                                               "artifactLocation": {"uri": "core/src/a.cpp"},
                                               "region": {"startLine": 7}}}]}]}]}
        self.assertEqual(gate.open_codeql_results([document]), [("cpp/misra/x", "core/src/a.cpp:7", "m")])

    def test_no_results_pass_and_no_report_fails(self):
        with tempfile.TemporaryDirectory() as temporary:
            directory = Path(temporary)
            self.assertEqual(gate.check_codeql([directory]), 1)
            (directory / "cpp.sarif").write_text('{"runs": [{"results": []}]}', encoding="utf-8")
            self.assertEqual(gate.check_codeql([directory]), 0)


if __name__ == "__main__":
    unittest.main()
