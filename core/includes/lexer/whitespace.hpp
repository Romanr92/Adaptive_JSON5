// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 Razvan-Stefan Roman
#ifndef ADAPTIVE_JSON5_INTERNAL_LEXER_WHITESPACE_HPP_
#define ADAPTIVE_JSON5_INTERNAL_LEXER_WHITESPACE_HPP_

#include "adaptive_json5/result.hpp"
#include "input/cursor.hpp"
#include "unicode/unicode.hpp"
#include "unicode/unicode_tables.hpp"

#include <cstddef>
#include <cstdint>

namespace adaptive_json5
{
  /**
   * @brief Original byte span and line count of consumed whitespace.
   * @par Requirements
   * P008; J5-011; J5-025.
   * @note CRLF contributes one line break. An empty run has zero
   * byte length and zero line breaks.
   */
  struct [[nodiscard]] whitespace_span
  {
      // MISRA rule: RULE-0-2-1 cpp/misra/unused-limited-visibility-variable
      // MISRA justification: Part of the span result returned to callers, so the result describes the complete
      // recognized range. Unit tests read the member to verify the range; production callers that only need
      // success ignore it.
      // codeql::misra_deviation_next_line(DEV-008.10)
      std::size_t byte_offset;
      // MISRA rule: RULE-0-2-1 cpp/misra/unused-limited-visibility-variable
      // MISRA justification: Part of the span result returned to callers, so the result describes the complete
      // recognized range. Unit tests read the member to verify the range; production callers that only need
      // success ignore it.
      // codeql::misra_deviation_next_line(DEV-008.09)
      std::size_t byte_length;
      // MISRA rule: RULE-0-2-1 cpp/misra/unused-limited-visibility-variable
      // MISRA justification: Part of the span result returned to callers, so the result describes the complete
      // recognized range. Unit tests read the member to verify the range; production callers that only need
      // success ignore it.
      // codeql::misra_deviation_next_line(DEV-008.08)
      std::size_t line_break_count;
  };

  /**
   * @brief Recognize JSON5 space characters other than line terminators.
   * @par Requirements
   * P008; J5-011; J5-025.
   * @param value Decoded Unicode scalar.
   * @return True for a named JSON5 space or admitted space separator.
   * @note Preserves Unicode 3.0 whitespace memberships alongside
   * the selected Unicode 17.0.0 category data.
   * @par ID SWU-LEXER-002
   */
  [[nodiscard]] inline constexpr bool is_json5_space(std::uint32_t value) noexcept
  {
    constexpr std::uint32_t c_horizontal_tab = 0x0009;
    constexpr std::uint32_t c_vertical_tab = 0x000B;
    constexpr std::uint32_t c_form_feed = 0x000C;
    constexpr std::uint32_t c_space = 0x0020;
    constexpr std::uint32_t c_no_break_space = 0x00A0;
    constexpr std::uint32_t c_byte_order_mark = 0xFEFF;

    // These characters are explicitly named by the JSON5 whitespace grammar.
    if ((value == c_horizontal_tab) || (value == c_vertical_tab) || (value == c_form_feed) || (value == c_space) ||
        (value == c_no_break_space) || (value == c_byte_order_mark))
    {
      return true;
    }

    // Recognize space separators from the selected modern Unicode data.
    if (is_unicode_space_separator(value))
    {
      return true;
    }

    // Preserve historical whitespace memberships whoose categories changed.
    // For example, U+200B was Zs in Unicode 3.0 but is Cf in modern data.
    return detail::contains_unicode(value, detail::c_unicode_3_space_separator_ranges);
  }

  /**
   * @brief Consume consecutive JSON5 spaces and line-terminator sequences.
   * @par Requirements
   * P008; J5-011; J5-025.
   * @param source Cursor positioned before possible whitespace.
   * @return The consumed byte span and number of line breaks,
   * or an explicit encoding error.
   * @note Stops before the first valid nonwhitespace character.
   * Encoding failure leaves source unchanged, including any preceding
   * whitespace from this attempted run. Requires no allocation.
   * This operation implements JSON5 whitespace, not strict JSON policy.
   * @par ID SWU-LEXER-051
   */
  [[nodiscard]] result<whitespace_span> skip_json5_whitespace(cursor& source) noexcept;
} // namespace adaptive_json5

#endif /* ADAPTIVE_JSON5_INTERNAL_LEXER_WHITESPACE_HPP_ */
