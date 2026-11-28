# SPDX-License-Identifier: Apache-2.0
# Copyright 2026 Razvan-Stefan Roman
# Public units never receive the private include root.
if(ADAPTIVE_JSON5_BUILD_TESTS)
    add_subdirectory(api)
    add_subdirectory(memory)
    add_subdirectory(value)
    if(ADAPTIVE_JSON5_BUILD_SCHEMA)
        add_subdirectory(schema)
    endif()
    # Deliberately failing cases for the GoogleTest self-check (#142); OFF in every
    # normal build, so the unit-test jobs neither build nor count them.
    if(ADAPTIVE_JSON5_BUILD_GTEST_SELF_CHECK)
        add_subdirectory(self_check)
    endif()
endif()
if(ADAPTIVE_JSON5_BUILD_FUZZER)
    add_subdirectory(fuzz)
endif()
if(ADAPTIVE_JSON5_BUILD_VALIDATION_TESTS)
    include("${PROJECT_SOURCE_DIR}/cmake/TestFixtures.cmake")
    add_subdirectory(validation)
endif()
