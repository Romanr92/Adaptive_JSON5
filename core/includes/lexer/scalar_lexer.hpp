// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 Razvan-Stefan Roman
#ifndef ADAPTIVE_JSON5_INTERNAL_LEXER_SCALAR_LEXER_HPP_
#define ADAPTIVE_JSON5_INTERNAL_LEXER_SCALAR_LEXER_HPP_

#include "adaptive_json5/memory/storage.hpp"
#include "adaptive_json5/options.hpp"
#include "adaptive_json5/result.hpp"
#include "input/cursor.hpp"
#include "lexer/scalar_token.hpp"
#include "lexer/string/string_checks.hpp"

#include <cstddef>
#include <limits>
#include <optional>

namespace adaptive_json5
{
  namespace detail
  {
    /**
     * @brief Validate a scalar boundary and publish a complete token.
     * @par Requirements
     * P028; J5-024; J5-041.
     * @param source Caller cursor updated only after complete success.
     * @param candidate Private cursor immediately after the spelling.
     * @param token Recognized scalar, transferred into the returned result.
     * @param mode Selected syntax.
     * @note Failure releases any owned token storage without advancing source.
     * No warning observer is invoked.
     * @par ID SWU-LEXER-024
     */
    [[nodiscard]] result<std::optional<scalar_token>>
    finish_scalar_token(cursor& source, cursor candidate, scalar_token token, syntax_mode mode) noexcept;
  } // namespace detail

  /**
   * @brief Recognize a primitive token with independent component limits.
   * @par Requirements
   * P028; P032; J5-009; J5-023; J5-024; J5-041; J5-046; J5-047.
   * @param source Cursor at a possible scalar value, after caller-managed trivia.
   * @param mode Selected syntax.
   * @param storage Caller-owned fallible storage provider.
   * @param max_string_units Maximum decoded units in a string token.
   * @param max_identifier_units Maximum temporary decoded identifier units.
   * @param max_exponent_digits Maximum decimal exponent digits.
   * @param sink Optional parser sink: reserve after the string is allocated, record during decoding.
   * @param checks Secure-mode checks for string values, normally value_string_checks();
   * the default applies none (CSR-07). Numbers, literals and identifiers are not checked.
   * @return A scalar token, successful nullopt at EOF or structural punctuation,
   * or an explicit located error.
   * @note No-match and failure leave source unchanged.
   * Unknown or escaped value names fail instead of becoming string values.
   * Does not skip trivia or join spellings across trivia.
   * Number/literal results contain source metadata without owning input.
   * String results own decoded storage and retain their warning metadata.
   * No warning observer callbacks are invoked; only a supplied sink is used, for strings.
   * Only strings allocate; literals and the rejection of other identifiers never do.
   * The storage provider state must outlive returned owned string content.
   * Temporary identifier units do not consume the string-content limit.
   * Container grammar, later trivia and complete document validation are separate.
   * Keep the alternative order identical to measure_scalar, which the counting pre-pass uses (ADR 0003, decision 7).
   * @par ID SWU-LEXER-025
   */
  [[nodiscard]] result<std::optional<scalar_token>>
  consume_scalar(cursor& source, syntax_mode mode, const storage_callbacks& storage, std::size_t max_string_units,
                 std::size_t max_identifier_units, std::size_t max_exponent_digits,
                 const string_warning_sink* sink = nullptr, string_checks checks = {}) noexcept;

  /**
   * @brief Recognize a primitive using the original shared decoded-unit limit.
   * @par Requirements
   * P028; J5-009; J5-023; J5-024; J5-041.
   * @param source Cursor at a possible scalar value, after caller-managed trivia.
   * @param mode Selected syntax.
   * @param storage Caller-owned fallible storage provider.
   * @param max_units Maximum decoded units for strings or temporary identifiers.
   * @return The independently limited overload's recognition result.
   * @note Preserves the original four-argument call behavior.
   * Permits any exponent digit count representable by size_t.
   * @par ID SWU-LEXER-026
   */
  [[nodiscard]] result<std::optional<scalar_token>>
  consume_scalar(cursor& source, syntax_mode mode, const storage_callbacks& storage, std::size_t max_units) noexcept;

  /**
   * @brief Recognize a primitive like consume_scalar, but measure it without allocating.
   * @par Requirements
   * P028; P032; J5-009; J5-023; J5-024; J5-041; J5-046; J5-047.
   * @param source Cursor at a possible scalar value, after caller-managed trivia.
   * @param mode Selected syntax.
   * @param max_string_units Maximum decoded units in a string token.
   * @param max_identifier_units Maximum decoded identifier units while rejecting unknown words.
   * @param max_exponent_digits Maximum decimal exponent digits.
   * @param warning_allowance Warnings that still fit the caller's diagnostic budget; the default never
   * limits. Passed to measure_string, so a string measurement carries the first excess warning.
   * @param checks Secure-mode checks for string values, normally value_string_checks();
   * the default applies none (CSR-07). Numbers, literals and identifiers are not checked.
   * @return A measurement, successful nullopt at EOF or structural punctuation,
   * or the same located error consume_scalar reports for the same input and limits.
   * @note Tries the alternatives in consume_scalar's order: string, number, literal, identifier.
   * No-match and failure leave source unchanged.
   * Performs no allocation and needs no storage provider (ADR 0003, decision 7).
   * Does not skip trivia or join spellings across trivia.
   * @par ID SWU-LEXER-028
   */
  [[nodiscard]] result<std::optional<scalar_measure>>
  measure_scalar(cursor& source, syntax_mode mode, std::size_t max_string_units, std::size_t max_identifier_units,
                 std::size_t max_exponent_digits,
                 std::size_t warning_allowance = std::numeric_limits<std::size_t>::max(),
                 string_checks checks = {}) noexcept;

} // namespace adaptive_json5

#endif /* ADAPTIVE_JSON5_INTERNAL_LEXER_SCALAR_LEXER_HPP_ */
