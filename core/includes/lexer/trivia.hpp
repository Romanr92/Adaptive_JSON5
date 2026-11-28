// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 Razvan-Stefan Roman
#ifndef ADAPTIVE_JSON5_INTERNAL_LEXER_TRIVIA_HPP_
#define ADAPTIVE_JSON5_INTERNAL_LEXER_TRIVIA_HPP_

#include "adaptive_json5/options.hpp"
#include "adaptive_json5/result.hpp"
#include "input/cursor.hpp"

#include <cstddef>

namespace adaptive_json5
{
  /**
   * @brief Original byte range consumed as trivia.
   * @par Requirements
   * P011; J5-012; J5-024.
   * @note Describes borrowed input without owning its bytes.
   * An empty run has zero byte length.
   */
  struct [[nodiscard]] trivia_span
  {
      // MISRA rule: RULE-0-2-1 cpp/misra/unused-limited-visibility-variable
      // MISRA justification: Part of the span result returned to callers, so the result describes the complete
      // recognized range. Unit tests read the member to verify the range; production callers that only need
      // success ignore it.
      // codeql::misra_deviation_next_line(DEV-008.12)
      std::size_t byte_offset;
      // MISRA rule: RULE-0-2-1 cpp/misra/unused-limited-visibility-variable
      // MISRA justification: Part of the span result returned to callers, so the result describes the complete
      // recognized range. Unit tests read the member to verify the range; production callers that only need
      // success ignore it.
      // codeql::misra_deviation_next_line(DEV-008.11)
      std::size_t byte_length;
  };

  /**
   * @brief Consume whitespace admitted by strict JSON.
   * @par Requirements
   * P011; J5-010.
   * @param source Cursor positioned before possible whitespace.
   * @return Success, or an explicit encoding error.
   * @note Admits only space, horizontal tab, carriage return and line feed.
   * Stops before the first other valid character.
   * Encoding failure leaves source unchanged.
   * Requires no allocation and throws no exceptions.
   * @par ID SWU-LEXER-049
   */
  [[nodiscard]] status_result skip_strict_json_whitespace(cursor& source) noexcept;

  /**
   * @brief Consume consecutive whitespace and comments admitted by the mode.
   * @par Requirements
   * P011; J5-010; J5-012; J5-024.
   * @param source Cursor positioned between tokens.
   * @param mode Selected input language.
   * @return The consumed trivia span, or an explicit encoding or syntax error.
   * @note Strict JSON rejects comment openers at their opening slash.
   * Stops before the first nontrivia character.
   * Failure leaves source unchanged, including preceding trivia in this run.
   * Requires no allocation and throws no exceptions.
   * Call between tokens, never inside a token spelling.
   * @par ID SWU-LEXER-050
   */
  [[nodiscard]] result<trivia_span> skip_trivia(cursor& source, syntax_mode mode) noexcept;
} // namespace adaptive_json5

#endif /* ADAPTIVE_JSON5_INTERNAL_LEXER_TRIVIA_HPP_ */
