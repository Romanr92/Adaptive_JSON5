// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 Razvan-Stefan Roman
//
// gcov/gcovr self-check (#143, tool confidence TD1). Reference program whose coverage is
// known exactly. tools/coverage_self_check.py compiles it with the coverage flags of
// tools/coverage.py plus -fcondition-coverage, runs it and compares the gcovr 8.6 report
// with the values derived by hand below. It is never part of the library, its CMake
// build or the library's coverage numbers.
//
// Markers read by the checker (keep them on the line they describe):
//   [decision NAME branches=C/T conditions=C/T]  expected coverage of the decision
//   [uncovered]                                  a line that must be reported as not run
// Do not change the calls in main() without updating the markers: the self-check must
// fail when the report and the hand-derived values differ.

// Called once with a positive value: the true branch runs, the false branch never does.
static int sign_of(int value)
{
  if (value > 0) // [decision sign branches=1/2 conditions=1/2]
  {
    return 1;
  }
  return 0; // [uncovered]
}

// Called with (true, true) and (true, false): `first` is never false, so with
// short-circuit evaluation 3 of the 4 branch outcomes run, and for MC/DC `first` is
// shown true only while `second` is shown both true and false (3 of 4 outcomes).
static int both_set(bool first, bool second)
{
  if (first && second) // [decision both branches=3/4 conditions=3/4]
  {
    return 1;
  }
  return 0;
}

// Never called: its function and both of its lines must be reported as not run.
static int never_called() // [uncovered]
{
  return 2; // [uncovered]
}

int main()
{
  int sum = sign_of(5) + sign_of(-5);
  sum += both_set(true, true);
  sum += both_set(true, false);
  return (sum == 2) ? 0 : 1;
}
