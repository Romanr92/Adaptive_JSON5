// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 Razvan-Stefan Roman
#include "memory/resource_budget.hpp"

#include "adaptive_json5/error.hpp"
#include "adaptive_json5/memory/resource_limits.hpp"
#include "adaptive_json5/resource_limit_reason.hpp"
#include "adaptive_json5/result.hpp"

#include <cstddef>

namespace adaptive_json5
{
  /**
   * @brief Check whether an additional amount fits without overflowing.
   * @par Requirements
   * P031; J5-047; J5-048; issue #125.
   * @param current Amount already reserved.
   * @param additional Amount to add.
   * @param limit Inclusive maximum for current + additional.
   * @param reason Limit being checked; every caller names its own resource_limits field.
   * @return Success, or resource_limit carrying reason without a location; the engine
   * adds the location of the offending token.
   * @note Subtraction is evaluated only after validating current.
   * @par ID SWU-MEMORY-056
   */
  status_result resource_budget::check_addition(std::size_t current, std::size_t additional, std::size_t limit,
                                                resource_limit_reason reason) noexcept
  {
    // Subtraction avoids overflowing a speculative current + additional.
    if ((current > limit) || (additional > (limit - current)))
    {
      return status_result::failure(error::limit_without_location(reason));
    }

    return status_result::success();
  }

  /**
   * @brief Begin accounting with no resources reserved.
   * @par Requirements
   * P031; J5-047.
   * @note Every size_t limit is supported, including zero.
   * Cross-limit inequalities are not inherently invalid configurations.
   * @par ID SWU-MEMORY-057
   */
  resource_budget::resource_budget(const resource_limits& limits) noexcept : m_limits(limits) {}

  /**
   * @brief Check the complete supplied input size before processing.
   * @par Requirements
   * P031; J5-047.
   * @note Repeated checks do not accumulate input bytes.
   * @par ID SWU-MEMORY-058
   */
  status_result resource_budget::check_input(std::size_t bytes) const noexcept
  {
    return check_addition(c_no_resources, bytes, m_limits.max_input_bytes, resource_limit_reason::input);
  }

  /**
   * @brief Check one numeric spelling and its exponent digit count.
   * @par Requirements
   * P031; J5-047; J5-048.
   * @note The caller supplies zero exponent digits when no exponent exists.
   * This operation checks lengths, not numeric grammar or exponent magnitude.
   * Call during scanning before accepting a byte that exceeds either limit.
   * @par ID SWU-MEMORY-059
   */
  status_result resource_budget::check_number(std::size_t bytes, std::size_t exponent_digits) const noexcept
  {
    const auto spelling =
      check_addition(c_no_resources, bytes, m_limits.max_number_bytes, resource_limit_reason::number_bytes);

    if (!spelling.has_value())
    {
      return status_result::failure(*spelling.error_if());
    }

    return check_addition(c_no_resources, exponent_digits, m_limits.max_exponent_digits,
                          resource_limit_reason::exponent_digits);
  }

  /**
   * @brief Reserve one value and optionally its object-member entry.
   * @par Requirements
   * P031; J5-047.
   * @param member True when this value is a direct object member.
   * @note The root, array elements and detached nonmember values use false.
   * Both limits are checked before either counter changes.
   * @par ID SWU-MEMORY-060
   */
  status_result resource_budget::reserve_value(bool member) noexcept
  {
    const auto node = check_addition(m_nodes, c_single_resource, m_limits.max_nodes, resource_limit_reason::nodes);

    if (!node.has_value())
    {
      return status_result::failure(*node.error_if());
    }

    if (member)
    {
      const auto entry =
        check_addition(m_members, c_single_resource, m_limits.max_members, resource_limit_reason::members);

      if (!entry.has_value())
      {
        return status_result::failure(*entry.error_if());
      }
    }

    // MISRA rule: RULE-8-20-1 cpp/misra/unsigned-operation-with-constant-operands-wraps
    // MISRA justification: The node limit was checked above, so m_nodes stays at most the configured maximum.
    // codeql::misra_deviation_next_line(DEV-004.139)
    ++m_nodes;

    if (member)
    {
      // MISRA rule: RULE-8-20-1 cpp/misra/unsigned-operation-with-constant-operands-wraps
      // MISRA justification: The member limit was checked above, so m_members stays at most the configured
      // maximum.
      // codeql::misra_deviation_next_line(DEV-004.138)
      ++m_members;
    }

    return status_result::success();
  }

  /**
   * @brief Release a matching value reservation during rollback.
   * @par Requirements
   * P031; J5-047.
   * @param member Must match the original reservation.
   * @return Success, or internal_error when no matching value reservation is held.
   * @note Callers must associate releases with their own reservations.
   * Invalid counter underflow is reported without changing either counter.
   * @par ID SWU-MEMORY-061
   */
  status_result resource_budget::release_value(bool member) noexcept
  {
    if ((m_nodes == c_no_resources) || (member && (m_members == c_no_resources)) || (!member && (m_nodes == m_members)))
    {
      return status_result::failure(error::internal_fault());
    }

    // MISRA rule: RULE-8-20-1 cpp/misra/unsigned-operation-with-constant-operands-wraps
    // MISRA justification: The check above returns an internal fault when no node is accounted, so m_nodes is
    // at least one.
    // codeql::misra_deviation_next_line(DEV-004.137)
    --m_nodes;

    if (member)
    {
      // MISRA rule: RULE-8-20-1 cpp/misra/unsigned-operation-with-constant-operands-wraps
      // MISRA justification: Only a node accounted as a member is released here, so m_members is at least one.
      // codeql::misra_deviation_next_line(DEV-004.136)
      --m_members;
    }

    return status_result::success();
  }

  /**
   * @brief Reserve one additional simultaneously open container.
   * @par Requirements
   * P031; J5-047; J5-048.
   * @note Call before growing parser storage for the new nesting level.
   * @par ID SWU-MEMORY-062
   */
  status_result resource_budget::enter_container() noexcept
  {
    const auto entered = check_addition(m_depth, c_single_resource, m_limits.max_depth, resource_limit_reason::depth);

    if (!entered.has_value())
    {
      return status_result::failure(*entered.error_if());
    }

    // MISRA rule: RULE-8-20-1 cpp/misra/unsigned-operation-with-constant-operands-wraps
    // MISRA justification: The depth limit was checked above, so m_depth stays at most the configured maximum.
    // codeql::misra_deviation_next_line(DEV-004.135)
    ++m_depth;

    // The pre-pass sizes the frame stack from the deepest point, not the final depth.
    if (m_depth > m_peak_depth)
    {
      m_peak_depth = m_depth;
    }

    return status_result::success();
  }

  /**
   * @brief Release one open-container reservation.
   * @par Requirements
   * P031; J5-047; J5-048.
   * @return Success, or internal_error when no container reservation is held.
   * @note Closing or rolling back a container releases its depth.
   * @par ID SWU-MEMORY-063
   */
  status_result resource_budget::leave_container() noexcept
  {
    if (m_depth == c_no_resources)
    {
      return status_result::failure(error::internal_fault());
    }

    // MISRA rule: RULE-8-20-1 cpp/misra/unsigned-operation-with-constant-operands-wraps
    // MISRA justification: The check above returns an internal fault at depth zero, so m_depth is at least one.
    // codeql::misra_deviation_next_line(DEV-004.134)
    --m_depth;
    return status_result::success();
  }

  /**
   * @brief Reserve additional decoded units for one string or member name.
   * @par Requirements
   * P031; J5-047.
   * @param current_units Units already reserved for this particular string.
   * @param additional_units New units to reserve before growing its storage.
   * @note current_units must describe this string's existing reservations.
   * Checks both per-string and aggregate limits before changing accounting.
   * @par ID SWU-MEMORY-064
   */
  status_result resource_budget::reserve_string_units(std::size_t current_units, std::size_t additional_units) noexcept
  {
    const auto individual =
      check_addition(current_units, additional_units, m_limits.max_string_units, resource_limit_reason::string);

    if (!individual.has_value())
    {
      return status_result::failure(*individual.error_if());
    }

    const auto total = check_addition(m_string_units, additional_units, m_limits.max_total_string_units,
                                      resource_limit_reason::total_string);

    if (!total.has_value())
    {
      return status_result::failure(*total.error_if());
    }

    // MISRA rule: RULE-8-20-1 cpp/misra/unsigned-operation-with-constant-operands-wraps
    // MISRA justification: checked_add() above computed the new total within the limit, so this addition cannot
    // wrap.
    // codeql::misra_deviation_next_line(DEV-004.133)
    m_string_units += additional_units;
    return status_result::success();
  }

  /**
   * @brief Release decoded-unit reservations during rollback.
   * @par Requirements
   * P031; J5-047.
   * @note units must belong to reservations owned by the caller.
   * Does not release any allocation; storage ownership is separate.
   * @return Success, or internal_error when units exceed the reserved units; the
   * counter is left unchanged.
   * @par ID SWU-MEMORY-065
   */
  status_result resource_budget::release_string_units(std::size_t units) noexcept
  {
    if (units > m_string_units)
    {
      return status_result::failure(error::internal_fault());
    }

    m_string_units -= units;
    return status_result::success();
  }

  /**
   * @brief Report the decoded-unit allowance for the next string or member name.
   * @par Requirements
   * P031; J5-047.
   * @return min(max_string_units, max_total_string_units - reserved units).
   * @note Single source for the lexer limit; reserves nothing and changes no state.
   * Returns zero if the reserved total ever exceeded the aggregate limit.
   * @par ID SWU-MEMORY-066
   */
  std::size_t resource_budget::string_unit_allowance() const noexcept
  {
    // Validate before subtracting so a broken invariant cannot wrap around.
    if (m_string_units > m_limits.max_total_string_units)
    {
      return c_no_resources;
    }

    const std::size_t remaining = m_limits.max_total_string_units - m_string_units;

    return (m_limits.max_string_units < remaining) ? m_limits.max_string_units : remaining;
  }

  /**
   * @brief Report how many more diagnostic entries fit.
   * @par Requirements
   * P031; J5-017; J5-047; issue #125.
   * @return max_diagnostics - reserved diagnostic entries.
   * @note Reserves nothing and changes no state. The counting pass passes it to the
   * lexers, which mark the first warning that does not fit.
   * Returns zero if the reserved count ever exceeded the limit.
   * @par ID SWU-MEMORY-077
   */
  std::size_t resource_budget::diagnostic_allowance() const noexcept
  {
    // Validate before subtracting so a broken invariant cannot wrap around.
    if (m_diagnostics > m_limits.max_diagnostics)
    {
      return c_no_resources;
    }

    return m_limits.max_diagnostics - m_diagnostics;
  }

  /**
   * @brief Reserve one retained diagnostic entry.
   * @par Requirements
   * P031; J5-047.
   * @note Call before allocating or publishing the entry.
   * A minimal result/error value does not consume a diagnostic entry.
   * @par ID SWU-MEMORY-067
   */
  status_result resource_budget::reserve_diagnostic() noexcept
  {
    const auto diagnostic =
      check_addition(m_diagnostics, c_single_resource, m_limits.max_diagnostics, resource_limit_reason::diagnostics);

    if (!diagnostic.has_value())
    {
      return status_result::failure(*diagnostic.error_if());
    }

    // MISRA rule: RULE-8-20-1 cpp/misra/unsigned-operation-with-constant-operands-wraps
    // MISRA justification: The diagnostic limit was checked above, so the count stays at most the configured
    // maximum.
    // codeql::misra_deviation_next_line(DEV-004.132)
    ++m_diagnostics;
    return status_result::success();
  }

  /**
   * @brief Release one retained or rolled-back diagnostic reservation.
   * @par Requirements
   * P031; J5-047.
   * @return Success, or internal_error when no diagnostic reservation is held.
   * @par ID SWU-MEMORY-068
   */
  status_result resource_budget::release_diagnostic() noexcept
  {
    if (m_diagnostics == c_no_resources)
    {
      return status_result::failure(error::internal_fault());
    }

    // MISRA rule: RULE-8-20-1 cpp/misra/unsigned-operation-with-constant-operands-wraps
    // MISRA justification: The check above returns an internal fault when no diagnostic is accounted, so the
    // count is at least one.
    // codeql::misra_deviation_next_line(DEV-004.131)
    --m_diagnostics;
    return status_result::success();
  }

  /**
   * @brief Report the number of value reservations currently held.
   * @par Requirements
   * P031; J5-046;
   * J5-047.
   * @note Changes no state.
   * @par ID SWU-MEMORY-069
   */
  std::size_t resource_budget::reserved_nodes() const noexcept
  {
    return m_nodes;
  }

  /**
   * @brief Report the deepest nesting reserved at any time.
   * @par Requirements
   * P031; J5-046; J5-048.

   * * @note Changes no state.
   * @par ID SWU-MEMORY-070
   */
  std::size_t resource_budget::peak_depth() const noexcept
  {
    return m_peak_depth;
  }
} // namespace adaptive_json5
