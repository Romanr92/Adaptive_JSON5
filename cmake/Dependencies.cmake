# Adapted from Romanr92/adaptive-pi; changed for Adaptive_JSON5 native development and scope.
# See NOTICE. SPDX-License-Identifier: Apache-2.0.
include(FetchContent)

# Host-only dependency. This module is included only when unit tests are enabled.
# Normal variables, not forced cache entries: GoogleTest's option() calls honor them
# (CMP0077), and they stay in this project's directory scope, so a parent project's
# cache and FetchContent settings are left unchanged (#133, ARC-08).
set(FETCHCONTENT_UPDATES_DISCONNECTED_GOOGLETEST ON)
set(BUILD_GMOCK OFF)
set(INSTALL_GTEST OFF)
set(gtest_force_shared_crt ON)

if(ADAPTIVE_JSON5_GOOGLETEST_SOURCE_DIR)
    if(NOT EXISTS "${ADAPTIVE_JSON5_GOOGLETEST_SOURCE_DIR}/CMakeLists.txt")
        message(FATAL_ERROR "ADAPTIVE_JSON5_GOOGLETEST_SOURCE_DIR must point to an existing GoogleTest checkout")
    endif()
    set(FETCHCONTENT_SOURCE_DIR_GOOGLETEST "${ADAPTIVE_JSON5_GOOGLETEST_SOURCE_DIR}")
endif()

FetchContent_Declare(googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG 52eb8108c5bdec04579160ae17225d66034bd723)
FetchContent_MakeAvailable(googletest)
adaptive_json5_configure_target(gtest THIRD_PARTY)
adaptive_json5_configure_target(gtest_main THIRD_PARTY)
