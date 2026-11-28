# SPDX-License-Identifier: Apache-2.0
# Copyright 2026 Razvan-Stefan Roman
adaptive_json5_add_unit(adaptive_json5_storage_unit_tests storage_units
    storage_tests.cpp)

adaptive_json5_add_unit(adaptive_json5_accounted_storage_unit_tests resource_guards_units
    accounted_storage_tests.cpp)

adaptive_json5_add_unit(adaptive_json5_buffer_arena_unit_tests buffer_arena_units
    buffer_arena_tests.cpp)
