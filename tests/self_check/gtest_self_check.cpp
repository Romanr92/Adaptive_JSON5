// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 Razvan-Stefan Roman
//
// GoogleTest self-check (#142, tool confidence TD1). Two of these cases are MEANT TO
// FAIL. tools/gtest_self_check.py builds this executable only with
// ADAPTIVE_JSON5_BUILD_GTEST_SELF_CHECK=ON and passes only when GoogleTest reports
// exactly those two cases as failed and the passing case as passed. It is never part
// of the normal unit-test suite. Do not "fix" the failing cases.
#include <gtest/gtest.h>

namespace
{
  /* Verify GoogleTest reports a passing case as passed.
   * Arrange: Nothing.
   * Act: Compare two equal values.
   * Expect: The case is reported as OK.
   */
  TEST(GoogleTestSelfCheck, PassingCaseIsReportedAsPassed)
  {
    constexpr int c_value = 1;
    EXPECT_EQ(c_value, 1);
  }

  /* Verify GoogleTest reports a failed non-fatal expectation as a failed case.
   * Arrange: Two different values.
   * Act: EXPECT_EQ on them.
   * Expect: The case is reported as FAILED (deliberately).
   */
  TEST(GoogleTestSelfCheck, FailedExpectationIsReportedAsFailed)
  {
    constexpr int c_actual = 1;
    EXPECT_EQ(c_actual, 2) << "deliberate failure for the GoogleTest self-check (#142)";
  }

  /* Verify GoogleTest reports a failed fatal assertion as a failed case and stops it.
   * Arrange: Two different values.
   * Act: ASSERT_EQ on them, then a statement that must not be reached.
   * Expect: The case is reported as FAILED (deliberately) with exactly one failure.
   */
  TEST(GoogleTestSelfCheck, FailedAssertionIsReportedAsFailed)
  {
    constexpr int c_actual = 1;
    ASSERT_EQ(c_actual, 2) << "deliberate failure for the GoogleTest self-check (#142)";
    ADD_FAILURE() << "ASSERT_EQ did not stop the case";
  }
} // namespace
