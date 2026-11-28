# SPDX-License-Identifier: Apache-2.0
# Copyright 2026 Razvan-Stefan Roman
# GoogleTest self-check (#142): a test-only executable with cases that are MEANT TO FAIL.
# Built only with ADAPTIVE_JSON5_BUILD_GTEST_SELF_CHECK=ON and run by
# tools/gtest_self_check.py, never by the normal unit-test jobs.
add_executable(adaptive_json5_gtest_self_check gtest_self_check.cpp)
target_link_libraries(adaptive_json5_gtest_self_check PRIVATE GTest::gtest_main)
adaptive_json5_configure_target(adaptive_json5_gtest_self_check)
# Registered under its own label so the checker can also prove that CTest reports the
# failure; select it with ctest -L gtest_self_check.
gtest_discover_tests(adaptive_json5_gtest_self_check
    PROPERTIES LABELS gtest_self_check TIMEOUT 60)
