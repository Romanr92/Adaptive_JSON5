# SPDX-License-Identifier: Apache-2.0
# Copyright 2026 Razvan-Stefan Roman
cmake_minimum_required(VERSION 3.25)
project(AdaptiveJSON5 VERSION 0.2.2 LANGUAGES CXX)

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

option(ADAPTIVE_JSON5_BUILD_TESTS "Build host GoogleTest unit tests"
    ${PROJECT_IS_TOP_LEVEL})
option(ADAPTIVE_JSON5_BUILD_VALIDATION_TESTS
    "Build the Official JSON & JSON5 Validation Tests" OFF)
option(ADAPTIVE_JSON5_BUILD_LIBRARY "Build/export the library component" ON)
option(ADAPTIVE_JSON5_BUILD_EXECUTABLE
    "Build the host example executable when implemented" OFF)
option(ADAPTIVE_JSON5_ENABLE_EXCEPTIONS "Enable exceptions in project targets"
    OFF)
option(ADAPTIVE_JSON5_ENABLE_RTTI "Enable RTTI in project unit targets" OFF)
option(ADAPTIVE_JSON5_ENABLE_SANITIZERS "Instrument host checks with ASan and UBSan" OFF)
option(ADAPTIVE_JSON5_BUILD_FUZZER "Build the host-only Clang libFuzzer harness" OFF)
option(ADAPTIVE_JSON5_BUILD_GTEST_SELF_CHECK
    "Add the deliberately failing GoogleTest self-check (#142); only for tools/gtest_self_check.py" OFF)
if(ADAPTIVE_JSON5_BUILD_GTEST_SELF_CHECK AND NOT ADAPTIVE_JSON5_BUILD_TESTS)
    message(FATAL_ERROR "ADAPTIVE_JSON5_BUILD_GTEST_SELF_CHECK requires ADAPTIVE_JSON5_BUILD_TESTS=ON")
endif()
if(ADAPTIVE_JSON5_ENABLE_SANITIZERS OR ADAPTIVE_JSON5_BUILD_FUZZER)
    if(CMAKE_CROSSCOMPILING OR NOT CMAKE_SYSTEM_NAME STREQUAL "Linux"
            OR NOT CMAKE_CXX_COMPILER_ID MATCHES "^(GNU|Clang)$")
        message(FATAL_ERROR "Sanitizer/fuzz checks require a native Linux GCC/Clang host")
    endif()
endif()
if(ADAPTIVE_JSON5_BUILD_FUZZER AND
        (NOT CMAKE_CXX_COMPILER_ID STREQUAL "Clang" OR NOT ADAPTIVE_JSON5_ENABLE_SANITIZERS))
    message(FATAL_ERROR "libFuzzer requires Clang and ADAPTIVE_JSON5_ENABLE_SANITIZERS=ON")
endif()
# The schema component is checked by every test, validation and fuzz build; library-only
# and release package builds leave it OFF unless it is requested (ADR 0006 decision 1).
if(ADAPTIVE_JSON5_BUILD_TESTS OR ADAPTIVE_JSON5_BUILD_VALIDATION_TESTS OR ADAPTIVE_JSON5_BUILD_FUZZER)
    set(adaptive_json5_schema_default ON)
else()
    set(adaptive_json5_schema_default OFF)
endif()
option(ADAPTIVE_JSON5_BUILD_SCHEMA "Build the optional Draft-07 schema component (ADR 0006)"
    ${adaptive_json5_schema_default})
option(ADAPTIVE_JSON5_BUILD_HOSTED
    "Build the optional hosted one-call parse API (uses the global heap)" OFF)
option(ADAPTIVE_JSON5_EISEL_LEMIRE
    "Convert up to 19-digit decimals to floating point without scratch (about 10 KB read-only table)"
    ON)
set(ADAPTIVE_JSON5_INSTALL_ARCHIVEDIR "${CMAKE_INSTALL_LIBDIR}" CACHE STRING
    "Static archive install directory; release bundles use . beside include/")
include(cmake/PackageMetadata.cmake)

# J5-093: the public version header, generated from project(VERSION) and the build options
# that affect consumers, so the version is written in one place only.
foreach(adaptive_json5_cfg IN ITEMS EXCEPTIONS RTTI)
    if(ADAPTIVE_JSON5_ENABLE_${adaptive_json5_cfg})
        set(ADAPTIVE_JSON5_CFG_${adaptive_json5_cfg} true)
    else()
        set(ADAPTIVE_JSON5_CFG_${adaptive_json5_cfg} false)
    endif()
endforeach()
if(ADAPTIVE_JSON5_EISEL_LEMIRE)
    set(ADAPTIVE_JSON5_CFG_EISEL_LEMIRE true)
else()
    set(ADAPTIVE_JSON5_CFG_EISEL_LEMIRE false)
endif()
set(ADAPTIVE_JSON5_GENERATED_INCLUDE_DIR "${PROJECT_BINARY_DIR}/generated/includes")
configure_file(includes/adaptive_json5/version.hpp.in
    "${ADAPTIVE_JSON5_GENERATED_INCLUDE_DIR}/adaptive_json5/version.hpp" @ONLY)
set(ADAPTIVE_JSON5_GOOGLETEST_SOURCE_DIR "" CACHE PATH
    "Existing GoogleTest 1.17.0 source checkout")
if(ADAPTIVE_JSON5_GOOGLETEST_SOURCE_DIR)
    get_filename_component(ADAPTIVE_JSON5_GOOGLETEST_SOURCE_DIR
        "${ADAPTIVE_JSON5_GOOGLETEST_SOURCE_DIR}" ABSOLUTE
        BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
endif()

# Shared C++17 consumption metadata; compiled core is defined below.
add_library(adaptive_json5_build_options INTERFACE)
add_library(AdaptiveJSON5::build_options ALIAS adaptive_json5_build_options)
set_target_properties(adaptive_json5_build_options PROPERTIES EXPORT_NAME
    build_options)
target_compile_features(adaptive_json5_build_options INTERFACE cxx_std_17)

# Apply flags only to explicitly selected project targets, never parent flags.
# THIRD_PARTY keeps the language, exception, RTTI and sanitizer settings but skips
# the project warning set, which third-party sources such as GoogleTest do not meet.
function(adaptive_json5_configure_target target)
    cmake_parse_arguments(PARSE_ARGV 1 ARG "THIRD_PARTY" "" "")
    set_target_properties(${target} PROPERTIES
        CXX_EXTENSIONS OFF CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON)
    target_compile_features(${target} PRIVATE cxx_std_17)
    if(ADAPTIVE_JSON5_ENABLE_SANITIZERS)
        # local-bounds (Clang only): out-of-bounds indexing of local arrays, beyond "undefined".
        set(sanitizers "address,undefined$<$<CXX_COMPILER_ID:Clang>:,local-bounds>")
        target_compile_options(${target} PRIVATE -fsanitize=${sanitizers}
            -fno-sanitize-recover=all -fno-omit-frame-pointer -g)
        target_link_options(${target} PRIVATE -fsanitize=${sanitizers}
            -fno-sanitize-recover=all)
        # libstdc++ checks on every target, GoogleTest included, so the annotations match:
        # bounds-checked std::array/string_view/vector indexing (catches overruns inside one
        # object, which ASan cannot see) and ASan annotations of unused std::vector capacity.
        target_compile_definitions(${target} PRIVATE _GLIBCXX_ASSERTIONS _GLIBCXX_SANITIZE_VECTOR=1)
    endif()
    if(ADAPTIVE_JSON5_BUILD_FUZZER)
        target_compile_options(${target} PRIVATE -fsanitize=fuzzer-no-link)
        target_link_options(${target} PRIVATE -fsanitize=fuzzer-no-link)
    endif()
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /WX /w14706)
        if(ADAPTIVE_JSON5_ENABLE_EXCEPTIONS)
            target_compile_options(${target} PRIVATE /EHsc)
        else()
            target_compile_options(${target} PRIVATE /EHs-c-)
            target_compile_definitions(${target} PRIVATE _HAS_EXCEPTIONS=0)
        endif()
        if(ADAPTIVE_JSON5_ENABLE_RTTI)
            target_compile_options(${target} PRIVATE /GR)
        else()
            target_compile_options(${target} PRIVATE /GR-)
        endif()
    elseif(CMAKE_CXX_COMPILER_ID MATCHES "^(GNU|Clang|AppleClang)$")
        # Extended warning set from #126; -Wswitch-enum requires every enumerator
        # to be listed even when a default label exists.
        if(NOT ARG_THIRD_PARTY)
            target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic
                -Wconversion -Wsign-conversion -Wshadow -Wold-style-cast
                -Wswitch-enum -Wparentheses -Werror)
        endif()
        if(ADAPTIVE_JSON5_ENABLE_EXCEPTIONS)
            target_compile_options(${target} PRIVATE -fexceptions)
        else()
            target_compile_options(${target} PRIVATE -fno-exceptions)
        endif()
        if(ADAPTIVE_JSON5_ENABLE_RTTI)
            target_compile_options(${target} PRIVATE -frtti)
        else()
            target_compile_options(${target} PRIVATE -fno-rtti)
        endif()
    elseif(NOT ADAPTIVE_JSON5_ENABLE_EXCEPTIONS OR NOT
        ADAPTIVE_JSON5_ENABLE_RTTI)
        message(FATAL_ERROR
            "Configure exception/RTTI flags for ${CMAKE_CXX_COMPILER_ID} "
            "before using this mode")
    endif()
endfunction()

if(ADAPTIVE_JSON5_BUILD_TESTS OR ADAPTIVE_JSON5_BUILD_VALIDATION_TESTS)
    if(CMAKE_CROSSCOMPILING)
        message(FATAL_ERROR
            "GoogleTest is host-only here; disable "
            "ADAPTIVE_JSON5_BUILD_TESTS and "
            "ADAPTIVE_JSON5_BUILD_VALIDATION_TESTS for embedded builds")
    endif()
    enable_testing()
    include("${PROJECT_SOURCE_DIR}/cmake/Dependencies.cmake")
    include(GoogleTest)
    include("${PROJECT_SOURCE_DIR}/cmake/UnitTests.cmake")
endif()
if(ADAPTIVE_JSON5_BUILD_LIBRARY OR ADAPTIVE_JSON5_BUILD_TESTS
        OR ADAPTIVE_JSON5_BUILD_VALIDATION_TESTS OR ADAPTIVE_JSON5_BUILD_FUZZER)
    add_subdirectory(core)
endif()
# Host-only CLI (P056-P059, ADR 0007): its logic library is built for the units and the
# executable; the executable itself only with ADAPTIVE_JSON5_BUILD_EXECUTABLE.
if((ADAPTIVE_JSON5_BUILD_EXECUTABLE OR ADAPTIVE_JSON5_BUILD_TESTS) AND NOT CMAKE_CROSSCOMPILING)
    add_subdirectory(cli)
endif()
if(ADAPTIVE_JSON5_BUILD_TESTS OR ADAPTIVE_JSON5_BUILD_VALIDATION_TESTS
        OR ADAPTIVE_JSON5_BUILD_FUZZER)
    add_subdirectory(tests)
endif()


set(adaptive_json5_package_dir ${CMAKE_INSTALL_LIBDIR}/cmake/AdaptiveJSON5)
if(ADAPTIVE_JSON5_BUILD_EXECUTABLE)
    if(CMAKE_CROSSCOMPILING)
        message(FATAL_ERROR
            "The example executable is host-only; disable "
            "ADAPTIVE_JSON5_BUILD_EXECUTABLE for embedded builds")
    endif()
    enable_testing()
    add_subdirectory(examples)
endif()

if(ADAPTIVE_JSON5_BUILD_LIBRARY)

    configure_package_config_file(cmake/AdaptiveJSON5Config.cmake.in
        ${CMAKE_CURRENT_BINARY_DIR}/AdaptiveJSON5Config.cmake
        INSTALL_DESTINATION ${adaptive_json5_package_dir})
    write_basic_package_version_file(
        ${CMAKE_CURRENT_BINARY_DIR}/AdaptiveJSON5ConfigVersion.cmake
        # Before 1.0 every release may break the API (#159): consumers name the exact version.
        VERSION ${PROJECT_VERSION} COMPATIBILITY ExactVersion)
    install(TARGETS adaptive_json5_build_options adaptive_json5_parser EXPORT
        AdaptiveJSON5Targets
        ARCHIVE DESTINATION ${ADAPTIVE_JSON5_INSTALL_ARCHIVEDIR})
    if(ADAPTIVE_JSON5_BUILD_HOSTED)
        install(TARGETS adaptive_json5_hosted EXPORT AdaptiveJSON5Targets
            ARCHIVE DESTINATION ${ADAPTIVE_JSON5_INSTALL_ARCHIVEDIR})
        set(adaptive_json5_header_excludes)
    else()
        # Without the hosted library its header would only produce link errors.
        set(adaptive_json5_header_excludes PATTERN "hosted" EXCLUDE)
    endif()
    if(ADAPTIVE_JSON5_BUILD_SCHEMA)
        install(TARGETS adaptive_json5_schema EXPORT AdaptiveJSON5Targets
            ARCHIVE DESTINATION ${ADAPTIVE_JSON5_INSTALL_ARCHIVEDIR})
        # The schema library embeds the Draft-07 meta-schema (BSD-3-Clause, NOTICE).
        install(FILES LICENSES/json-schema-spec-BSD-3-Clause.txt
            DESTINATION ${CMAKE_INSTALL_DATADIR}/AdaptiveJSON5/LICENSES)
    else()
        # Without the schema library its headers would only produce link errors.
        list(APPEND adaptive_json5_header_excludes
            PATTERN "schema" EXCLUDE PATTERN "schema.hpp" EXCLUDE)
    endif()
    install(DIRECTORY includes/adaptive_json5 DESTINATION
        ${CMAKE_INSTALL_INCLUDEDIR}
        FILES_MATCHING PATTERN "*.hpp" ${adaptive_json5_header_excludes})
    install(FILES "${ADAPTIVE_JSON5_GENERATED_INCLUDE_DIR}/adaptive_json5/version.hpp"
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/adaptive_json5)
    install(EXPORT AdaptiveJSON5Targets FILE AdaptiveJSON5Targets.cmake
        NAMESPACE AdaptiveJSON5:: DESTINATION ${adaptive_json5_package_dir})
    install(FILES ${CMAKE_CURRENT_BINARY_DIR}/AdaptiveJSON5Config.cmake
        ${CMAKE_CURRENT_BINARY_DIR}/AdaptiveJSON5ConfigVersion.cmake
        DESTINATION ${adaptive_json5_package_dir})
    install(FILES ${CMAKE_CURRENT_BINARY_DIR}/AdaptiveJSON5BuildInfo.cmake
        DESTINATION ${adaptive_json5_package_dir})
    install(FILES ${CMAKE_CURRENT_BINARY_DIR}/build-info.json
        DESTINATION ${CMAKE_INSTALL_DATADIR}/AdaptiveJSON5)
    # README.md is the repository README, shipped as the package README (#131).
    install(FILES LICENSE NOTICE README.md DESTINATION
        ${CMAKE_INSTALL_DATADIR}/AdaptiveJSON5)
    install(FILES docs/licensing.md docs/dependencies.md
        DESTINATION ${CMAKE_INSTALL_DATADIR}/AdaptiveJSON5/docs)
    install(FILES cmake/ImportAdaptiveJSON5.cmake
        DESTINATION ${CMAKE_INSTALL_DATADIR}/AdaptiveJSON5/cmake)
    # Only material the installed library incorporates; GoogleTest is test-only (#131).
    install(FILES LICENSES/Unicode-License-V3.txt
        DESTINATION ${CMAKE_INSTALL_DATADIR}/AdaptiveJSON5/LICENSES)
endif()
