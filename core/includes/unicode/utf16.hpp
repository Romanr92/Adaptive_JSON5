// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 Razvan-Stefan Roman
#ifndef ADAPTIVE_JSON5_INTERNAL_UNICODE_UTF16_HPP_
#define ADAPTIVE_JSON5_INTERNAL_UNICODE_UTF16_HPP_

#include "adaptive_json5/result.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace adaptive_json5
{
  /**
   * @brief Hold the UTF-16 representation of one Unicode scalar.
   * @par Requirements
   * P013; J5-018.
   * @note Only the first size entries contain output units.
   * These units are stored inline without allocation.
   */
  // MISRA rule: RULE-15-0-1 cpp/misra/improperly-provided-special-member-functions-audit
  // MISRA justification: Audit result only: the class declares no special members of the listed kind, so the
  // compiler provides them implicitly and consistently (rule of zero). CodeQL cannot analyse them because
  // implicit members that are never odr-used are not in its database.
  // codeql::misra_deviation_next_line(DEV-020.28)
  struct [[nodiscard]] encoded_utf16
  {
      static constexpr std::size_t c_first_unit_index = 0;
      static constexpr std::size_t c_second_unit_index = 1;
      static constexpr std::size_t c_single_unit_count = 1;
      static constexpr std::size_t c_surrogate_pair_unit_count = 2;

      std::array<std::uint16_t, c_surrogate_pair_unit_count> units{};
      std::size_t size = c_first_unit_index;
  };

  /**
   * @brief Convert one Unicode scalar into one or two UTF-16 units.
   * @par Requirements
   * P013; J5-018.
   * @return Encoded units, or encoding error for an invalid scalar.
   * @note Surrogates are rejected as scalar inputs.
   * Escaped UTF-16 units must be preserved separately without this conversion.
   * @par ID SWU-UNICODE-006
   */
  [[nodiscard]] result<encoded_utf16> encode_utf16(std::uint32_t scalar) noexcept;
} // namespace adaptive_json5

#endif // ADAPTIVE_JSON5_INTERNAL_UNICODE_UTF16_HPP_
