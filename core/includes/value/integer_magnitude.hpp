// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 Razvan-Stefan Roman
#ifndef ADAPTIVE_JSON5_INTERNAL_VALUE_INTEGER_MAGNITUDE_HPP_
#define ADAPTIVE_JSON5_INTERNAL_VALUE_INTEGER_MAGNITUDE_HPP_

#include "adaptive_json5/result.hpp"
#include "adaptive_json5/value/owned_number.hpp"
#include "memory/work_budget.hpp"

#include <cstdint>

namespace adaptive_json5::detail
{
  /**
   * @brief Retain an exact integer magnitude separately from its original sign.
   * @par Requirements
   * P038; J5-035; J5-038.
   * @note Negative zero retains negative set to true and magnitude equal to zero.
   * Contains no borrowed pointers and owns no allocated storage.
   */
  // MISRA rule: RULE-15-0-1 cpp/misra/improperly-provided-special-member-functions-audit
  // MISRA justification: Audit result only: the class declares no special members of the listed kind, so the
  // compiler provides them implicitly and consistently (rule of zero). CodeQL cannot analyse them because
  // implicit members that are never odr-used are not in its database.
  // codeql::misra_deviation_next_line(DEV-020.51)
  struct [[nodiscard]] integer_magnitude
  {
      std::uintmax_t magnitude{};
      bool negative{};
  };

  /**
   * @brief Append one numeric digit without exceeding an inclusive magnitude limit.
   * @par Requirements
   * P038; J5-003; J5-035.
   * @param current Previously accumulated unsigned magnitude.
   * @param digit Numeric digit value, not its character encoding.
   * @param radix Supported base: 10 or 16.
   * @param maximum Inclusive permitted magnitude.
   * @return Updated magnitude or an explicit error.
   * @note Invalid radix or digit returns internal_error (callers pass lexer-validated digits).
   * Exceeding maximum returns numeric_conversion with out_of_range.
   * Performs constant bounded work without allocation.
   * The enclosing conversion must account for each digit-processing step.
   * @par ID SWU-VALUE-056
   */
  [[nodiscard]] result<std::uintmax_t> append_integer_digit(std::uintmax_t current, std::uint32_t digit,
                                                            std::uint32_t radix, std::uintmax_t maximum) noexcept;

  /**
   * @brief Read a finite integral number into a bounded unsigned magnitude.
   * @par Requirements
   * P038; J5-003; J5-035; J5-036; J5-038; J5-048.
   * @param number Borrowed validated number whose spelling remains unchanged.
   * @param maximum Inclusive permitted magnitude, independent of sign.
   * @param work Shared work budget for analysis and magnitude construction.
   * @return Exact magnitude and original sign, or an explicit error.
   * @note Empty spelling returns wrong_type_or_access (invalid_argument).
   * Explicit infinity or NaN returns numeric_conversion with non_finite.
   * Finite nonintegral values return numeric_conversion with non_integral.
   * Integral values exceeding maximum return numeric_conversion with out_of_range.
   * Work-budget failures retain resource_limit.
   * Accepts integral decimal fraction/exponent forms and hexadecimal spellings.
   * Preserves negative zero. Performs no allocation or floating-point conversion.
   * Reuses analyse_number and charges its analysis scan through work.
   * Before further spelling processing, charges one additional spelling.size.
   * Before each appended decimal zero, charges one additional work unit.
   * Additional spelling processing uses at most two forward scans.
   * Exponent handling must not overflow or expand an unbounded numeric value.
   * @par ID SWU-VALUE-057
   */
  [[nodiscard]] result<integer_magnitude> read_integer_magnitude(const owned_number& number, std::uintmax_t maximum,
                                                                 work_budget& work) noexcept;
} // namespace adaptive_json5::detail

#endif /* ADAPTIVE_JSON5_INTERNAL_VALUE_INTEGER_MAGNITUDE_HPP_ */
