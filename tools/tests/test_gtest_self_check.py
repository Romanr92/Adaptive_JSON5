# SPDX-License-Identifier: Apache-2.0
# Copyright 2026 Razvan-Stefan Roman
"""Units for the result checks of tools/gtest_self_check.py (issue #142).

The checker must accept only the expected report (one case passed, the two deliberate
cases failed) and reject every report where the deliberate cases pass, are missing or
the run exits 0.
"""

from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import gtest_self_check as check  # noqa: E402

S = check.SUITE
GOOD_DIRECT = f"""[==========] Running 3 tests from 1 test suite.
[ RUN      ] {S}.PassingCaseIsReportedAsPassed
[       OK ] {S}.PassingCaseIsReportedAsPassed (0 ms)
[ RUN      ] {S}.FailedExpectationIsReportedAsFailed
[  FAILED  ] {S}.FailedExpectationIsReportedAsFailed (0 ms)
[ RUN      ] {S}.FailedAssertionIsReportedAsFailed
[  FAILED  ] {S}.FailedAssertionIsReportedAsFailed (0 ms)
[==========] 3 tests from 1 test suite ran. (0 ms total)
[  PASSED  ] 1 test.
[  FAILED  ] 2 tests, listed below:
[  FAILED  ] {S}.FailedExpectationIsReportedAsFailed
[  FAILED  ] {S}.FailedAssertionIsReportedAsFailed

 2 FAILED TESTS
"""
ALL_PASSED_DIRECT = f"""[==========] Running 3 tests from 1 test suite.
[       OK ] {S}.PassingCaseIsReportedAsPassed (0 ms)
[       OK ] {S}.FailedExpectationIsReportedAsFailed (0 ms)
[       OK ] {S}.FailedAssertionIsReportedAsFailed (0 ms)
[==========] 3 tests from 1 test suite ran. (0 ms total)
[  PASSED  ] 3 tests.
"""
GOOD_JUNIT = f"""<?xml version="1.0" encoding="UTF-8"?>
<testsuites tests="3" failures="2" disabled="0" errors="0" name="AllTests">
  <testsuite name="{S}" tests="3" failures="2">
    <testcase name="PassingCaseIsReportedAsPassed" classname="{S}"/>
    <testcase name="FailedExpectationIsReportedAsFailed" classname="{S}"><failure message="x"/></testcase>
    <testcase name="FailedAssertionIsReportedAsFailed" classname="{S}"><failure message="x"/></testcase>
  </testsuite>
</testsuites>
"""
GOOD_CTEST = f"""1/3 Test #1: {S}.PassingCaseIsReportedAsPassed ...   Passed
2/3 Test #2: {S}.FailedExpectationIsReportedAsFailed ...***Failed
3/3 Test #3: {S}.FailedAssertionIsReportedAsFailed ...***Failed

33% tests passed, 2 tests failed out of 3

The following tests FAILED:
	  2 - {S}.FailedExpectationIsReportedAsFailed (Failed) gtest_self_check
	  3 - {S}.FailedAssertionIsReportedAsFailed (Failed) gtest_self_check
"""


class DirectRunTests(unittest.TestCase):
    def test_expected_report_is_accepted(self):
        self.assertEqual(check.check_direct_run(1, GOOD_DIRECT), [])

    def test_exit_zero_is_rejected(self):
        self.assertIn("exited 0", " ".join(check.check_direct_run(0, GOOD_DIRECT)))

    def test_deliberate_cases_passing_is_rejected(self):
        problems = check.check_direct_run(1, ALL_PASSED_DIRECT)
        self.assertTrue(any("FailedExpectationIsReportedAsFailed was not reported as failed" in p for p in problems))
        self.assertTrue(any("FailedAssertionIsReportedAsFailed was not reported as failed" in p for p in problems))

    def test_missing_cases_are_rejected(self):
        output = GOOD_DIRECT.replace("Running 3 tests", "Running 1 test").replace(
            "3 tests from 1 test suite ran", "1 test from 1 test suite ran")
        self.assertIn("does not report 3 tests", " ".join(check.check_direct_run(1, output)))

    def test_passing_case_reported_as_failed_is_rejected(self):
        output = GOOD_DIRECT.replace(f"[       OK ] {S}.PassingCaseIsReportedAsPassed",
                                     f"[  FAILED  ] {S}.PassingCaseIsReportedAsPassed")
        self.assertIn("PassingCaseIsReportedAsPassed was not reported as passed",
                      " ".join(check.check_direct_run(1, output)))


class JunitTests(unittest.TestCase):
    def test_expected_report_is_accepted(self):
        self.assertEqual(check.check_junit(GOOD_JUNIT), [])

    def test_report_without_failures_is_rejected(self):
        document = GOOD_JUNIT.replace('failures="2"', 'failures="0"').replace('<failure message="x"/>', "")
        problems = check.check_junit(document)
        self.assertIn("JUnit reports 0 failures, expected 2", problems)
        self.assertIn("JUnit does not report FailedAssertionIsReportedAsFailed as failed", problems)


class CtestRunTests(unittest.TestCase):
    def test_expected_report_is_accepted(self):
        self.assertEqual(check.check_ctest_run(8, GOOD_CTEST), [])

    def test_all_passed_is_rejected(self):
        output = "100% tests passed, 0 tests failed out of 3\n"
        problems = check.check_ctest_run(0, output)
        self.assertIn("ctest exited 0 although two cases must fail", problems)
        self.assertTrue(any("33% tests passed, 2 tests failed out of 3" in p for p in problems))

    def test_no_tests_found_is_rejected(self):
        problems = check.check_ctest_run(8, "No tests were found!!!\n")
        self.assertTrue(any("did not report" in p for p in problems))


if __name__ == "__main__":
    unittest.main()
