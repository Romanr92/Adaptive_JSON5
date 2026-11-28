// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 Razvan-Stefan Roman
#ifndef ADAPTIVE_JSON5_MEMORY_RESOURCE_LIMITS_HPP_
#define ADAPTIVE_JSON5_MEMORY_RESOURCE_LIMITS_HPP_

#include <cstddef>

namespace adaptive_json5
{
  /**
   * @brief Configure finite resource ceilings for one operation.
   * @par Requirements
   * P031; J5-047; J5-048; J5-049.
   * @note Limits are inclusive: consuming exactly the limit is permitted.
   * Zero permits no consumption of the corresponding resource.
   * No value acts as an unlimited sentinel.
   * These settings describe limits; construction performs no allocation.
   * Enforcement and checked arithmetic belong to the resource guards.
   */
  // MISRA rule: RULE-15-0-1 cpp/misra/improperly-provided-special-member-functions-audit
  // MISRA justification: Audit result only: the class declares no special members of the listed kind, so the
  // compiler provides them implicitly and consistently (rule of zero). CodeQL cannot analyse them because
  // implicit members that are never odr-used are not in its database.
  // codeql::misra_deviation_next_line(DEV-020.15)
  struct [[nodiscard]] resource_limits
  {
      // Bound the complete supplied input, including whitespace and comments.
      std::size_t max_input_bytes = 16384;

      // Count simultaneously open arrays and objects; scalar roots have depth zero.
      std::size_t max_depth = 512;

      // Count all document values, including the root and container values.
      std::size_t max_nodes = 1024;

      // Count object members across the whole document, including duplicate names.
      std::size_t max_members = 1024;

      // Bound each decoded string value or member name in UTF-16 units.
      std::size_t max_string_units = 4096;

      // Bound the sum of decoded string-value and member-name units.
      std::size_t max_total_string_units = 16384;

      // Bound each complete numeric spelling in input bytes.
      std::size_t max_number_bytes = 1024;

      // Count exponent digits, including leading zeros but excluding its sign.
      std::size_t max_exponent_digits = 1024;

      // Bound simultaneously outstanding requested allocation bytes.
      std::size_t max_owned_bytes = 524288;

      // Bound retained diagnostic entries, including warning entries.
      std::size_t max_diagnostics = 16;

      // Bound cumulative charged work using operation-specific accounting rules.
      // The default is 8 x max_input_bytes: scale it with the input limit (ADR 0003, decision 7b).
      // Every 16384-byte worst case of ADR 0003 parses within it with reject-duplicates off.
      std::size_t max_work_units = 131072;
  };
} // namespace adaptive_json5

#endif /* ADAPTIVE_JSON5_MEMORY_RESOURCE_LIMITS_HPP_ */
