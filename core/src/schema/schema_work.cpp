// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 Razvan-Stefan Roman
#include "schema/schema_work.hpp"

#include "adaptive_json5/result.hpp"
#include "adaptive_json5/schema/schema_budget.hpp"
#include "adaptive_json5/schema/schema_error.hpp"
#include "adaptive_json5/schema/validation_options.hpp"

#include <cstddef>

namespace adaptive_json5::detail
{
  /**
   * @brief Start a run with no steps charged.
   * @par Requirements
   * P043; J5-065.
   * @par ID SWU-SCHEMA-016
   */
  schema_work::schema_work(const validation_budget& budget, const cancellation_callback& cancellation) noexcept
      : m_budget(budget), m_cancellation(cancellation)
  {
  }

  /**
   * @brief Charge one evaluation step.
   * @par Requirements
   * P043; J5-049; J5-065; ADR 0006 decisions 5 and 7.
   * @par ID SWU-SCHEMA-017
   */
  result<void, schema_error> schema_work::step() noexcept
  {
    if ((m_cancellation.poll != nullptr) && m_cancellation.poll(m_cancellation.context))
    {
      return result<void, schema_error>::failure(schema_error::of(schema_error_code::cancelled));
    }

    if (m_work_steps >= m_budget.max_work_steps)
    {
      return result<void, schema_error>::failure(schema_error::limit(schema_limit_reason::max_work_steps));
    }

    // MISRA rule: RULE-8-20-1 cpp/misra/unsigned-operation-with-constant-operands-wraps
    // MISRA justification: Index, offset and count arithmetic on std::size_t is bounded by a preceding check, the
    // loop condition or a container size, so it cannot wrap; CodeQL does not follow these run-time bounds.
    // codeql::misra_deviation_next_line(DEV-101.70)
    ++m_work_steps;
    return result<void, schema_error>::success();
  }

  /**
   * @brief Charge one work step, then one unit of a category counter.
   * @par Requirements
   * P045; P046; J5-065; ADR 0006 decision 5.
   * @par ID SWU-SCHEMA-123
   */
  result<void, schema_error> schema_work::charge(std::size_t& counter, std::size_t limit,
                                                 schema_limit_reason reason) noexcept
  {
    const auto stepped = step();
    if (!stepped.has_value())
    {
      return stepped;
    }
    if (counter >= limit)
    {
      return result<void, schema_error>::failure(schema_error::limit(reason));
    }
    // MISRA rule: RULE-8-20-1 cpp/misra/unsigned-operation-with-constant-operands-wraps
    // MISRA justification: Index, offset and count arithmetic on std::size_t is bounded by a preceding check, the
    // loop condition or a container size, so it cannot wrap; CodeQL does not follow these run-time bounds.
    // codeql::misra_deviation_next_line(DEV-101.69)
    ++counter;
    return result<void, schema_error>::success();
  }

  /**
   * @brief Charge one node visited by deep equality (const, enum, uniqueItems).
   * @par Requirements
   * P045; J5-061; J5-065.
   * @par ID SWU-SCHEMA-124
   */
  result<void, schema_error> schema_work::equality_step() noexcept
  {
    return charge(m_equality_steps, m_budget.max_equality_steps, schema_limit_reason::max_equality_steps);
  }

  /**
   * @brief Charge one `$ref` traversal.
   * @par Requirements
   * P046; J5-056; J5-065.
   * @par ID SWU-SCHEMA-125
   */
  result<void, schema_error> schema_work::reference_step() noexcept
  {
    return charge(m_reference_steps, m_budget.max_reference_steps, schema_limit_reason::max_reference_steps);
  }

  /**
   * @brief Charge one subschema evaluation under anyOf, oneOf, allOf, not or if.
   * @par Requirements
   * P046; J5-065.
   * @par ID SWU-SCHEMA-126
   */
  result<void, schema_error> schema_work::branch_step() noexcept
  {
    return charge(m_branch_evaluations, m_budget.max_branch_evaluations, schema_limit_reason::max_branch_evaluations);
  }

  /**
   * @brief Charge units pattern-matcher thread steps (no work step, no cancellation poll).
   * @par Requirements
   * P049; J5-049; J5-065.
   * @par ID SWU-SCHEMA-231
   */
  result<void, schema_error> schema_work::regex_steps(std::size_t units) noexcept
  {
    if (units > (m_budget.max_regex_steps - m_regex_steps))
    {
      return result<void, schema_error>::failure(schema_error::limit(schema_limit_reason::max_regex_steps));
    }
    // MISRA rule: RULE-8-20-1 cpp/misra/unsigned-operation-with-constant-operands-wraps
    // MISRA justification: Index, offset, count and code-point arithmetic is bounded by a preceding check, the loop
    // condition, a container size or the Unicode range (code points <= 0x10FFFF, surrogate halves checked before
    // combining), so it cannot wrap; CodeQL does not follow these run-time bounds.
    // codeql::misra_deviation_next_line(DEV-101.155)
    m_regex_steps += units;
    return result<void, schema_error>::success();
  }

  /**
   * @brief Return the number of steps charged so far.
   * @par Requirements
   * P043; J5-065.
   * @par ID SWU-SCHEMA-018
   */
  std::size_t schema_work::work_steps() const noexcept
  {
    return m_work_steps;
  }

  /**
   * @brief Return the budget this run is checked against.
   * @par Requirements
   * P043; J5-065.
   * @par ID SWU-SCHEMA-019
   */
  // MISRA rule: RULE-6-8-4 cpp/misra/member-functions-refqualified
  // MISRA justification: Move construction and accessors are noexcept and leave the source empty; members have
  // default member initializers, so none is read before it is set.
  // codeql::misra_deviation_next_line(DEV-109.6)
  const validation_budget& schema_work::budget() const noexcept
  {
    return m_budget;
  }
} // namespace adaptive_json5::detail
