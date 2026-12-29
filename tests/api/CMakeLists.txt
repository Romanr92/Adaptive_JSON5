# SPDX-License-Identifier: Apache-2.0
# Copyright 2026 Razvan-Stefan Roman
adaptive_json5_add_unit(adaptive_json5_diagnostics_unit_tests diagnostics_units
    error_range_tests.cpp
    text_position_tests.cpp
    ../value/warning_list_tests.cpp
    ../value/retained_source_tests.cpp
    document_diagnostics_tests.cpp)

adaptive_json5_add_unit(adaptive_json5_unit_tests build_configuration_units
    build_configuration_tests.cpp)
target_compile_definitions(adaptive_json5_unit_tests PRIVATE
    ADAPTIVE_JSON5_EXPECT_EXCEPTIONS=$<BOOL:${ADAPTIVE_JSON5_ENABLE_EXCEPTIONS}>
    ADAPTIVE_JSON5_EXPECT_RTTI=$<BOOL:${ADAPTIVE_JSON5_ENABLE_RTTI}>)

adaptive_json5_add_unit(adaptive_json5_result_unit_tests result_units
    result_tests.cpp)

# Data-model assumptions documented in docs/embedded.md (J5-101, #136).
adaptive_json5_add_unit(adaptive_json5_data_model_unit_tests data_model_units
    data_model_tests.cpp)

adaptive_json5_add_unit(adaptive_json5_api_unit_tests api_configuration_units
    input_view_tests.cpp
    parse_options_tests.cpp)

adaptive_json5_add_unit(adaptive_json5_public_library_unit_tests public_library_units
    public_library_tests.cpp)

adaptive_json5_add_unit(adaptive_json5_complete_document_unit_tests complete_document_units
    complete_document_tests.cpp
    surrogate_warning_tests.cpp
    secure_mode_tests.cpp)

# Host concurrency units need threads; the parser target acquires no thread dependency.
find_package(Threads REQUIRED)
adaptive_json5_add_unit(adaptive_json5_concurrency_unit_tests concurrency_units
    concurrency_tests.cpp)
target_link_libraries(adaptive_json5_concurrency_unit_tests PRIVATE Threads::Threads)

adaptive_json5_add_unit(adaptive_json5_pure_memory_unit_tests
    pure_memory_units
    pure_memory_tests.cpp
    ../shared_infrastructure/global_allocation_probe.cpp)
# The import scan reads production sources; parsing itself stays in memory.
target_compile_definitions(adaptive_json5_pure_memory_unit_tests PRIVATE
    "ADAPTIVE_JSON5_SOURCE_DIR=\"${PROJECT_SOURCE_DIR}\"")

adaptive_json5_add_unit(adaptive_json5_grammar_evidence_unit_tests
    grammar_evidence_units
    grammar_evidence_tests.cpp)

adaptive_json5_add_unit(adaptive_json5_strict_json_unit_tests
    strict_json_units
    strict_json_tests.cpp)

adaptive_json5_add_unit(adaptive_json5_syntax_reason_unit_tests
    syntax_reason_units
    syntax_reason_tests.cpp)

# Issue #125: limit and access reasons, locations, unknown words and the error layout.
adaptive_json5_add_unit(adaptive_json5_error_reason_unit_tests
    error_reason_units
    error_reason_tests.cpp)

# Replaces the global allocator to prove formatting allocates nothing, so it stays in its own executable.
adaptive_json5_add_unit(adaptive_json5_diagnostic_format_unit_tests
    diagnostic_format_units
    diagnostic_format_tests.cpp
    ../shared_infrastructure/global_allocation_probe.cpp)

# Compile every public header in its own test translation unit, without private paths.
set(adaptive_json5_public_headers
    access_error_reason.hpp
    adaptive_json5.hpp
    diagnostic_format.hpp
    error.hpp
    input.hpp
    json5_document.hpp
    json5_value.hpp
    options.hpp
    parser.hpp
    resource_limit_reason.hpp
    result.hpp
    security_reason.hpp
    syntax_error_reason.hpp
    text_position.hpp
    version.hpp
    memory/accounted_storage.hpp
    memory/buffer_arena.hpp
    memory/document_storage_owner.hpp
    memory/owned_block.hpp
    memory/resource_limits.hpp
    memory/storage.hpp
    value/decoded_name_equal.hpp
    value/decoded_string.hpp
    value/document.hpp
    value/floating_conversion.hpp
    value/floating_conversion_policy.hpp
    value/integer_conversion.hpp
    value/member_lookup.hpp
    value/number_comparison.hpp
    value/number_kind.hpp
    value/numeric_conversion.hpp
    value/numeric_conversion_reason.hpp
    value/owned_number.hpp
    value/retained_source.hpp
    value/string_warning.hpp
    value/utf8_export.hpp
    value/value_index.hpp
    value/value_iterator.hpp
    value/value_kind.hpp
    value/value_view.hpp
    value/warning_list.hpp)
foreach(header IN LISTS adaptive_json5_public_headers)
    string(MAKE_C_IDENTIFIER "${header}" header_id)
    set(header_unit "${CMAKE_CURRENT_BINARY_DIR}/public_headers/${header_id}.cpp")
    file(GENERATE OUTPUT "${header_unit}"
        CONTENT "// Public-header unit compilation: no other includes.\n#include <adaptive_json5/${header}>\n")
    target_sources(adaptive_json5_public_library_unit_tests PRIVATE "${header_unit}")
endforeach()

# J5-093: the generated version header matches project(VERSION) and the build options.
adaptive_json5_add_unit(adaptive_json5_version_unit_tests version_units
    version_tests.cpp)
target_compile_definitions(adaptive_json5_version_unit_tests PRIVATE
    "ADAPTIVE_JSON5_TEST_PROJECT_VERSION=\"${PROJECT_VERSION}\""
    ADAPTIVE_JSON5_TEST_VERSION_MAJOR=${PROJECT_VERSION_MAJOR}
    ADAPTIVE_JSON5_TEST_VERSION_MINOR=${PROJECT_VERSION_MINOR}
    ADAPTIVE_JSON5_TEST_VERSION_PATCH=${PROJECT_VERSION_PATCH}
    ADAPTIVE_JSON5_TEST_EISEL_LEMIRE=$<BOOL:${ADAPTIVE_JSON5_EISEL_LEMIRE}>)

# The hosted convenience API is a separate optional target (J5-101), linked only here.
adaptive_json5_add_unit(adaptive_json5_hosted_parse_unit_tests hosted_parse_units
    hosted_parse_tests.cpp)
target_link_libraries(adaptive_json5_hosted_parse_unit_tests PRIVATE AdaptiveJSON5::hosted)

adaptive_json5_add_unit(adaptive_json5_json5_document_unit_tests json5_document_units
    json5_document_tests.cpp)

adaptive_json5_add_unit(adaptive_json5_json5_value_unit_tests json5_value_units
    json5_value_tests.cpp)

# One translation unit includes only the umbrella header; the coverage scan reads includes/.
adaptive_json5_add_unit(adaptive_json5_umbrella_header_unit_tests umbrella_header_units
    umbrella_header_tests.cpp
    umbrella_coverage_tests.cpp
    include_guard_tests.cpp)
target_compile_definitions(adaptive_json5_umbrella_header_unit_tests PRIVATE
    "ADAPTIVE_JSON5_SOURCE_DIR=\"${PROJECT_SOURCE_DIR}\"")
