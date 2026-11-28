// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 Razvan-Stefan Roman
#include "adaptive_json5/value/decoded_name_equal.hpp"

#include "adaptive_json5/result.hpp"
#include "adaptive_json5/value/decoded_string.hpp"

#include <cstddef>
#include <cstdint>

namespace adaptive_json5
{
  /**
   * @brief Compare decoded member names by their exact UTF-16 units.
   * @par Requirements
   * P030; J5-031; J5-033; J5-039.
   * @param left First decoded name.
   * @param right Second decoded name.
   * @return Exact equality or an explicit unit-access failure.
   * @note Performs no allocation, normalization or case folding.
   * Embedded NUL and surrogate units participate unchanged.
   * Work is linear in the number of units examined.
   * @par ID SWU-VALUE-016
   */
  result<bool> decoded_name_equal(const decoded_string& left, const decoded_string& right) noexcept
  {
    if (left.size() != right.size())
    {
      return result<bool>::success(false);
    }

    // MISRA rule: RULE-9-5-1 cpp/misra/legacy-for-statements-should-be-simple
    // MISRA justification: The loop is simple: one counter declared in the init-statement, compared with a
    // bound that the body does not modify, and changed only in the increment expression. The counter is
    // std::size_t or std::ptrdiff_t, which are integer types; the tool does not resolve the typedef.
    // codeql::misra_deviation_next_line(DEV-017.26)
    for (std::size_t index{}; index < left.size(); ++index)
    {
      const auto left_unit = left.unit_at(index);

      if (!left_unit.has_value())
      {
        return result<bool>::failure(*left_unit.error_if());
      }

      const auto right_unit = right.unit_at(index);

      if (!right_unit.has_value())
      {
        return result<bool>::failure(*right_unit.error_if());
      }

      // Compare decoded units without transforming their content.
      if (static_cast<std::uint32_t>(*left_unit.value_if()) != static_cast<std::uint32_t>(*right_unit.value_if()))
      {
        return result<bool>::success(false);
      }
    }

    return result<bool>::success(true);
  }
} // namespace adaptive_json5
