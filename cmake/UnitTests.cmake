# SPDX-License-Identifier: Apache-2.0
# Copyright 2026 Razvan-Stefan Roman
# Host-only registration shared by public and internal GoogleTest units.
function(adaptive_json5_add_unit_executable target)
    add_executable(${target} ${ARGN})
    target_link_libraries(${target} PRIVATE AdaptiveJSON5::parser GTest::gtest_main)
    adaptive_json5_configure_target(${target})
    # Scratch-free number expectations depend on the compiled fast paths (ADR 0005);
    # tests/shared_infrastructure/fast_path_config.hpp reads this.
    target_compile_definitions(${target} PRIVATE
        ADAPTIVE_JSON5_EXPECT_EISEL_LEMIRE=$<BOOL:${ADAPTIVE_JSON5_EISEL_LEMIRE}>)
endfunction()

# One CTest test per GoogleTest case.
function(adaptive_json5_add_unit target label)
    adaptive_json5_add_unit_executable(${target} ${ARGN})
    # Allow process startup and scheduling delays when all host CPU workers are busy.
    # This is a hang guard, not a parser execution-time requirement.
    gtest_discover_tests(${target}
        EXTRA_ARGS --gtest_fail_if_no_test_linked
        NO_PRETTY_VALUES
        PROPERTIES LABELS ${label} TIMEOUT 60)
endfunction()

# For a runner whose startup is expensive (it loads a whole third-party suite to list its
# cases): the cases matching sharded_filter run as shard_count CTest tests named
# <name>/shard_<n>, where GoogleTest sharding runs every case in exactly one shard and a
# failure names the case in the output; every other case is still one CTest test.
function(adaptive_json5_add_sharded_unit target label name sharded_filter shard_count)
    adaptive_json5_add_unit_executable(${target} ${ARGN})
    math(EXPR last_shard "${shard_count} - 1")
    foreach(index RANGE ${last_shard})
        add_test(NAME "${name}/shard_${index}"
            COMMAND ${target} --gtest_fail_if_no_test_linked "--gtest_filter=${sharded_filter}")
        # Hang guard for a whole shard, including sanitizer builds.
        set_tests_properties("${name}/shard_${index}" PROPERTIES
            LABELS ${label} TIMEOUT 600
            ENVIRONMENT "GTEST_TOTAL_SHARDS=${shard_count};GTEST_SHARD_INDEX=${index}")
    endforeach()
    gtest_discover_tests(${target}
        TEST_FILTER "-${sharded_filter}"
        EXTRA_ARGS --gtest_fail_if_no_test_linked
        NO_PRETTY_VALUES
        PROPERTIES LABELS ${label} TIMEOUT 60)
endfunction()
