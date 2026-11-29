# SPDX-License-Identifier: Apache-2.0
# Copyright 2026 Razvan-Stefan Roman
"""Units for tools/coverage_self_check.py (issue #143).

The comparison must accept only the hand-derived coverage of the reference file and
reject any report that differs, for example when both branches of a decision ran.
"""

import copy
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import coverage_self_check as check  # noqa: E402

SOURCE = check.REFERENCE.read_text(encoding="utf-8")
DECISIONS, UNCOVERED = check.read_markers(SOURCE)
LINE_OF = {name: number for number, (name, _, _) in DECISIONS.items()}


def expected_report():
    """Build the gcovr summary and JSON report that the reference program should produce."""
    lines = [{"line_number": n, "count": 0 if n in UNCOVERED else 1, "branches": []}
             for n in sorted(UNCOVERED | set(DECISIONS) | {1000 + i for i in range(15 - len(UNCOVERED) - len(DECISIONS))})]
    by_number = {line["line_number"]: line for line in lines}
    by_number[LINE_OF["sign"]].update(
        branches=[{"count": 1}, {"count": 0}], conditions=[{"count": 2, "covered": 1}])
    by_number[LINE_OF["both"]].update(
        branches=[{"count": 2}, {"count": 0}, {"count": 1}, {"count": 1}], conditions=[{"count": 4, "covered": 3}])
    functions = [{"name": "_ZL7sign_ofi", "demangled_name": "sign_of(int)", "execution_count": 1},
                 {"name": "_ZL8both_setbb", "demangled_name": "both_set(bool, bool)", "execution_count": 2},
                 {"name": "_ZL12never_calledv", "demangled_name": "never_called()", "execution_count": 0},
                 {"name": "main", "demangled_name": "main", "execution_count": 1}]
    summary = {"files": [{"line_covered": 12, "line_total": 15, "function_covered": 3, "function_total": 4,
                          "branch_covered": 4, "branch_total": 6, "condition_covered": 4, "condition_total": 6}]}
    return summary, {"files": [{"functions": functions, "lines": lines}]}


class MarkerTests(unittest.TestCase):
    def test_reference_markers(self):
        self.assertEqual(sorted(name for name, _, _ in DECISIONS.values()), ["both", "sign"])
        self.assertEqual(len(UNCOVERED), 3)

    def test_legend_in_comments_is_not_a_marker(self):
        decisions, uncovered = check.read_markers("//   [uncovered]   legend\nint x; // [uncovered]\n")
        self.assertEqual((decisions, uncovered), ({}, {2}))


class CompareTests(unittest.TestCase):
    def test_expected_report_is_accepted(self):
        summary, report = expected_report()
        self.assertEqual(check.compare(summary, report, SOURCE), [])

    def test_both_branches_taken_is_rejected(self):
        # The one-time check of #143: the reference takes both branches, expectations unchanged.
        summary, report = expected_report()
        summary["files"][0].update(line_covered=13, branch_covered=5, condition_covered=5)
        for line in report["files"][0]["lines"]:
            if line["line_number"] == LINE_OF["sign"]:
                line["branches"] = [{"count": 1}, {"count": 1}]
                line["conditions"] = [{"count": 2, "covered": 2}]
        problems = check.compare(summary, report, SOURCE)
        self.assertIn("branch coverage reported as 5/6, expected 4/6", problems)
        self.assertIn("decision sign: branches 2/2, expected 1/2", problems)
        self.assertIn("decision sign: conditions 2/2, expected 1/2", problems)

    def test_called_function_and_wrong_lines_are_rejected(self):
        summary, report = expected_report()
        entry = report["files"][0]
        entry["functions"][2]["execution_count"] = 1
        for line in entry["lines"]:
            line["count"] = 1
        problems = check.compare(summary, report, SOURCE)
        self.assertIn("function never_called() reported 1 calls, expected 0", problems)
        self.assertTrue(any(p.startswith("lines reported as not run []") for p in problems))

    def test_missing_condition_data_is_rejected(self):
        # A gcovr or GCC without MC/DC data must not pass silently.
        summary, report = expected_report()
        report = copy.deepcopy(report)
        for line in report["files"][0]["lines"]:
            line.pop("conditions", None)
        summary["files"][0].update(condition_covered=0, condition_total=0)
        problems = check.compare(summary, report, SOURCE)
        self.assertIn("condition coverage reported as 0/0, expected 4/6", problems)
        self.assertIn("decision both: conditions 0/0, expected 3/4", problems)

    def test_extra_or_missing_files_are_rejected(self):
        self.assertTrue(check.compare({"files": []}, {"files": []}, SOURCE))


if __name__ == "__main__":
    unittest.main()
