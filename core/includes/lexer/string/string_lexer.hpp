// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 Razvan-Stefan Roman
#ifndef ADAPTIVE_JSON5_INTERNAL_LEXER_STRING_STRING_LEXER_HPP_
#define ADAPTIVE_JSON5_INTERNAL_LEXER_STRING_STRING_LEXER_HPP_

#include "adaptive_json5/memory/storage.hpp"
#include "adaptive_json5/options.hpp"
#include "adaptive_json5/result.hpp"
#include "input/cursor.hpp"
#include "lexer/string/string_boundary.hpp"
#include "lexer/string/string_checks.hpp"
#include "lexer/string/string_token.hpp"

#include <cstddef>
#include <limits>
#include <optional>

namespace adaptive_json5
{
  namespace detail
  {
    /**
     * @brief Deliver warnings from an already validated string body.
     * @par Requirements
     * P021; J5-017.
     * @param source Copy of the cursor immediately after the opening quote.
     * @note Requires the same unchanged input validated by the first pass.
     * The observer must satisfy string_warning_observer's lifetime contract.
     * Performs no allocation and does not modify the caller's cursor.
     * @par ID SWU-LEXER-039
     */
    // MISRA rule: RULE-6-9-1 cpp/misra/type-aliases-declaration
    // MISRA justification: The declaration and the definition use the same alias (status_result for
    // result<void>, or the same callback alias). There is only one alias declaration; the tool compares the
    // alias across translation units and reports it as different.
    // codeql::misra_deviation_next_line(DEV-013.39)
    [[nodiscard]] status_result notify_string_warnings(cursor source, string_quote quote, syntax_mode mode,
                                                       const string_warning_observer& observer) noexcept;
  } // namespace detail

  /**
   * @brief Validate one complete quoted string and count its units without allocating.
   * @par Requirements
   * P021; J5-014; J5-015; J5-016; J5-017; J5-018; J5-041; J5-046; J5-047.
   * @param source Cursor positioned at a possible opening quote.
   * @param mode Selected input syntax.
   * @param max_units Maximum decoded UTF-16 units.
   * @param warning_allowance Warnings that still fit the caller's diagnostic budget; the default never limits.
   * @param checks Secure-mode checks; the default applies none (CSR-07).
   * @return The measurement, successful nullopt before nonquote input or EOF,
   * or the same located failure consume_string reports for the same input.
   * @note Success consumes through the matching closing quote only.
   * No-match and failure leave the caller's cursor unchanged.
   * Performs no allocation and invokes no warning callbacks (ADR 0003, decisions 2 and 7).
   * Does not skip trivia or validate input following the closing quote.
   * A secure-mode violation is reported only after the rest of the string is valid, as
   * error_code::security_policy covering the first offending character or escape.
   * Under checks.reject_unpaired_surrogate an unpaired surrogate is that violation instead of
   * a warning, so it is not counted.
   * More warnings than warning_allowance are not a failure: the measurement carries the
   * first excess one as excess_warning, so the caller can report its exact offset (issue #125).
   * @par ID SWU-LEXER-040
   */
  [[nodiscard]] result<std::optional<string_measure>>
  measure_string(cursor& source, syntax_mode mode, std::size_t max_units,
                 std::size_t warning_allowance = std::numeric_limits<std::size_t>::max(),
                 string_checks checks = {}) noexcept;

  /**
   * @brief Consume one complete quoted string into owned decoded storage.
   * @par Requirements
   * P021; J5-014; J5-015; J5-016; J5-017; J5-018; J5-041; J5-046.
   * @param source Cursor positioned at a possible opening quote.
   * @param mode Selected input syntax.
   * @param storage Caller-owned fallible storage provider.
   * @param max_units Maximum decoded UTF-16 unit capacity.
   * @param observer Optional observer for all successful-string warnings.
   * @param sink Optional parser sink: reserve after the string is allocated, record during decoding.
   * @param checks Secure-mode checks; the default applies none (CSR-07). Applied in the
   * measuring pass, so a violation is reported before any allocation.
   * @return Owned token, successful nullopt before nonquote input or EOF,
   * or an explicit located failure.
   * @note Success consumes through the matching closing quote only.
   * No-match and failure leave the caller's cursor unchanged.
   * Counts units first, then makes one allocation of exactly that size (ADR 0003, decision 2).
   * Partial owned storage is released on failure.
   * No warning callbacks occur for a string that fails validation or storage.
   * Input must remain unchanged throughout both passes and callbacks.
   * Observer callbacks must satisfy string_warning_observer's contract.
   * Does not skip trivia or validate input following the closing quote.
   * max_units is a component limit, not complete parser memory accounting.
   * @par ID SWU-LEXER-041
   */
  [[nodiscard]] result<std::optional<string_token>>
  consume_string(cursor& source, syntax_mode mode, const storage_callbacks& storage, std::size_t max_units,
                 string_warning_observer observer = {}, const string_warning_sink* sink = nullptr,
                 string_checks checks = {}) noexcept;
} // namespace adaptive_json5

#endif /* ADAPTIVE_JSON5_INTERNAL_LEXER_STRING_STRING_LEXER_HPP_ */
