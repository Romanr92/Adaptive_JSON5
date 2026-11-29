// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 Razvan-Stefan Roman
#include "lexer/scalar_lexer.hpp"

#include "adaptive_json5/error.hpp"
#include "adaptive_json5/input.hpp"
#include "adaptive_json5/memory/storage.hpp"
#include "adaptive_json5/options.hpp"
#include "adaptive_json5/result.hpp"
#include "adaptive_json5/syntax_error_reason.hpp"
#include "input/cursor.hpp"
#include "lexer/identifier/identifier_lexer.hpp"
#include "lexer/number/number_lexer.hpp"
#include "lexer/number/number_token.hpp"
#include "lexer/punctuation.hpp"
#include "lexer/scalar_token.hpp"
#include "lexer/string/string_checks.hpp"
#include "lexer/string/string_lexer.hpp"
#include "lexer/string/string_token.hpp"
#include "lexer/token_boundary.hpp"
#include "unicode/unicode.hpp"
#include "unicode/utf8.hpp"

#include <array>
#include <cstddef>
#include <limits>
#include <optional>
#include <string_view>
#include <utility>

namespace
{
  using adaptive_json5::literal_kind;

  /**
   * @brief Pair one value-literal spelling with its token kind.
   * @par Requirements
   * P028; J5-023; J5-046.
   */
  // MISRA rule: RULE-15-0-1 cpp/misra/improperly-provided-special-member-functions-audit
  // MISRA justification: Audit result only: the class declares no special members of the listed kind, so the
  // compiler provides them implicitly and consistently (rule of zero). CodeQL cannot analyse them because
  // implicit members that are never odr-used are not in its database.
  // codeql::misra_deviation_next_line(DEV-020.29)
  struct literal_spelling
  {
      std::string_view text;
      literal_kind kind;
  };

  // MISRA rule: RULE-4-1-2 cpp/misra/redeclaration-of-static-constexpr-data-member
  // MISRA justification: c_literal_spelling is a namespace-scope constexpr variable, not a static data member,
  // and it is declared only once.
  // codeql::misra_deviation_next_line(DEV-009.01)
  constexpr std::array<literal_spelling, 3> c_literal_spelling{{{"null", literal_kind::null_literal},
                                                                {"true", literal_kind::true_literal},
                                                                {"false", literal_kind::false_literal}}};

  /**
   * @brief Report whether the character after a spelling could extend an identifier.
   * @par Requirements
   * P028; J5-020; J5-046.
   * @param after Copy of the cursor immediately after the matched spelling.
   * @return True for a backslash, an identifier-part character or malformed UTF-8.
   * @note Performs no allocation. True means "not provably a literal", so the caller
   * defers to the identifier path, which reports today's exact error.
   * @par ID SWU-LEXER-022
   */
  bool may_continue_identifier(adaptive_json5::cursor after) noexcept
  {
    const auto next = after.peek();
    if (!next.has_value())
    {
      return false;
    }

    // An escape could decode to an identifier part, as in true\u0041.
    // MISRA rule: RULE-7-0-3 cpp/misra/no-character-numerical-value
    // MISRA justification: Tests whether the byte equals one specific character. An equality comparison between
    // two character operands does not use the numeric value; the tool reports the implicit promotion of both
    // operands to int. The parser compares UTF-8 input bytes with character literals, so it relies on an ASCII-
    // compatible execution character set, where these characters are contiguous ranges.
    // codeql::misra_deviation_next_line(DEV-015.28)
    if (*next == '\\')
    {
      return true;
    }

    const auto decoded = adaptive_json5::decode_utf8(after);
    // Let the identifier path report malformed UTF-8 with its usual location.
    if (!decoded.has_value())
    {
      return true;
    }

    const auto& character = *decoded.value_if();
    return (character.has_value() && adaptive_json5::is_identifier_part(character->value));
  }

  /**
   * @brief Recognize null, true or false by comparing source bytes.
   * @par Requirements
   * P028; J5-023; J5-046.
   * @param source Cursor at a possible value literal; not advanced.
   * @return The literal token when the bytes spell a complete literal, otherwise nullopt.
   * @note Never decodes into storage and never calls storage callbacks (ADR 0003, decision 3).
   * @par ID SWU-LEXER-023
   */
  std::optional<adaptive_json5::literal_token> match_literal_bytes(const adaptive_json5::cursor& source) noexcept
  {
    for (const literal_spelling& literal : c_literal_spelling)
    {
      bool matches = true;
      // MISRA rule: RULE-9-5-1 cpp/misra/legacy-for-statements-should-be-simple
      // MISRA justification: The loop is simple: one counter declared in the init-statement, compared with a
      // bound that the body does not modify, and changed only in the increment expression. The counter is
      // std::size_t or std::ptrdiff_t, which are integer types; the tool does not resolve the typedef.
      // codeql::misra_deviation_next_line(DEV-017.15)
      for (std::size_t index{}; index < literal.text.size(); ++index)
      {
        const auto byte = source.peek(index);
        // MISRA rule: RULE-7-0-3 cpp/misra/no-character-numerical-value
        // MISRA justification: Tests whether the byte equals one specific character. An equality comparison
        // between two character operands does not use the numeric value; the tool reports the implicit
        // promotion of both operands to int. The parser compares UTF-8 input bytes with character literals, so
        // it relies on an ASCII-compatible execution character set, where these characters are contiguous
        // ranges.
        // codeql::misra_deviation_next_line(DEV-015.27)
        if ((!byte.has_value()) || (*byte != literal.text[index]))
        {
          matches = false;
          break;
        }
      }

      if (!matches)
      {
        continue;
      }

      adaptive_json5::cursor after = source;
      after.advance(literal.text.size());

      // Trueish is one unknown identifier, not true followed by junk.
      if (may_continue_identifier(after))
      {
        return std::nullopt;
      }

      return adaptive_json5::literal_token{literal.kind, source.offset(), literal.text.size()};
    }

    return std::nullopt;
  }
} // namespace

namespace adaptive_json5
{
  namespace
  {
    /**
     * @brief Measure an unknown value word, including a sign before it.
     * @par Requirements
     * P028; J5-009; J5-041; issue #155.
     * @param source Cursor at the word or at its sign; not moved.
     * @param max_identifier_units Maximum decoded identifier units.
     * @return The word's range starting at the sign, nullopt when no word follows,
     * or the identifier lexer's located failure.
     * @note Only a sign before I or N gets here; the number lexer rejects other signed spellings.
     * @par ID SWU-LEXER-056
     */
    [[nodiscard]] result<std::optional<source_span>> measure_unknown_word(const adaptive_json5::cursor& source,
                                                                          std::size_t max_identifier_units) noexcept
    {
      using word_result = result<std::optional<source_span>>;
      cursor word = source;
      const std::size_t start = word.offset();
      const auto sign = word.peek();

      if (sign.has_value() && ((*sign == std::optional<char>{'-'}) || (*sign == std::optional<char>{'+'})))
      {
        word.advance(1);
      }

      const auto identifier = measure_identifier(word, max_identifier_units);
      if (!identifier.has_value())
      {
        return word_result::failure(*identifier.error_if());
      }

      if (!identifier.value_if()->has_value())
      {
        return word_result::success(std::nullopt);
      }

      return word_result::success(source_span{start, word.span_from(start).size});
    }
  } // namespace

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
    result<std::optional<scalar_token>> finish_scalar_token(cursor& source, cursor candidate, scalar_token token,
                                                            syntax_mode mode) noexcept
    {
      using scalar_result = result<std::optional<scalar_token>>;

      const auto boundary = check_unquoted_token_boundary(candidate, mode);
      if (!boundary.has_value())
      {
        return scalar_result::failure(*boundary.error_if());
      }

      auto completed = scalar_result::success(std::optional<scalar_token>{std::move(token)});

      source = candidate;

      return completed;
    }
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
   * No warning callbacks are exposed or invoked by this operation.
   * Only strings allocate; literals and the rejection of other identifiers never do.
   * The storage provider state must outlive returned owned string content.
   * Temporary identifier units do not consume the string-content limit.
   * Container grammar, later trivia and complete document validation are separate.
   * Keep the alternative order identical to measure_scalar, which the counting pre-pass uses (ADR 0003, decision 7).
   * @par ID SWU-LEXER-025
   */
  result<std::optional<scalar_token>> consume_scalar(cursor& source, syntax_mode mode, const storage_callbacks& storage,
                                                     std::size_t max_string_units, std::size_t max_identifier_units,
                                                     std::size_t max_exponent_digits, const string_warning_sink* sink,
                                                     string_checks checks) noexcept
  {
    using scalar_result = result<std::optional<scalar_token>>;

    const std::size_t start = source.offset();
    if (!source.peek().has_value())
    {
      return scalar_result::success(std::nullopt);
    }

    // Leave structural tokens available to the container parser.
    cursor punctuation_source = source;
    const auto punctuation = consume_punctuation(punctuation_source);
    if (punctuation.has_value())
    {
      return scalar_result::success(std::nullopt);
    }

    cursor candidate = source;

    // Delay public success until the following boundary also validates.
    auto string = consume_string(candidate, mode, storage, max_string_units, {}, sink, checks);
    if (!string.has_value())
    {
      return scalar_result::failure(*string.error_if());
    }

    auto& string_value = *string.value_if();

    if (string_value.has_value())
    {
      // MISRA rule: RULE-28-6-3 cpp/misra/object-used-while-in-potentially-moved-from-state
      // MISRA justification: The object is moved exactly once in this expression and is not read again
      // afterwards; the reported accesses are the operand expressions that form this same move (for example
      // value_if() on a result that still holds its value).
      // codeql::misra_deviation_next_line(DEV-024.03)
      scalar_token token{std::in_place_type<string_token>, std::move(*string_value)};
      return detail::finish_scalar_token(source, candidate, std::move(token), mode);
    }

    auto number = detail::consume_number_spelling(candidate, mode, max_exponent_digits);
    if (!number.has_value())
    {
      return scalar_result::failure(*number.error_if());
    }

    const auto& number_value = *number.value_if();

    if (number_value.has_value())
    {
      scalar_token token{std::in_place_type<number_token>, *number_value};
      return detail::finish_scalar_token(source, candidate, std::move(token), mode);
    }

    // Literals need no decoded copy, so recognize them before the allocating identifier path.
    const auto literal = match_literal_bytes(candidate);
    if (literal.has_value())
    {
      candidate.advance(literal->byte_length);
      scalar_token token{std::in_place_type<literal_token>, *literal};

      return detail::finish_scalar_token(source, candidate, std::move(token), mode);
    }

    // Measure the rejected word without allocating, and include any leading sign (issue #155).
    const auto word = measure_unknown_word(candidate, max_identifier_units);
    if (!word.has_value())
    {
      return scalar_result::failure(*word.error_if());
    }

    if (!word.value_if()->has_value())
    {
      return scalar_result::failure(error::syntax_at(start, syntax_error_reason::unexpected_character));
    }

    const source_span& range = **word.value_if();
    return scalar_result::failure(
      error::syntax_at_range(range.byte_offset, range, syntax_error_reason::unknown_literal));
  }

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
  result<std::optional<scalar_token>> consume_scalar(cursor& source, syntax_mode mode, const storage_callbacks& storage,
                                                     std::size_t max_units) noexcept
  {
    return consume_scalar(source, mode, storage, max_units, max_units, std::numeric_limits<std::size_t>::max());
  }

  namespace
  {
    /**
     * @brief Validate a scalar boundary and publish a complete measurement.
     * @par Requirements
     * P028; J5-024; J5-041; J5-047.
     * @param source Caller cursor updated only after complete success.
     * @param candidate Private cursor immediately after the spelling.
     * @param measured Recognized scalar description.
     * @param mode Selected syntax.
     * @return The measurement, or the boundary error with source unchanged.
     * @note The measuring counterpart of detail::finish_scalar_token.
     * @par ID SWU-LEXER-027
     */
    result<std::optional<scalar_measure>>
    finish_scalar_measure(cursor& source, cursor candidate, const scalar_measure& measured, syntax_mode mode) noexcept
    {
      using measure_result = result<std::optional<scalar_measure>>;

      // A value must not run straight into another unquoted character, for example "trueA" or "1x".
      const auto boundary = check_unquoted_token_boundary(candidate, mode);

      if (!boundary.has_value())
      {
        return measure_result::failure(*boundary.error_if());
      }

      source = candidate;
      return measure_result::success(measured);
    }
  } // namespace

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
   * @return A measurement, nullopt at EOF or structural punctuation, or a located error.
   * @note Keeps consume_scalar's order so both report the same errors (ADR 0003, decision 7).
   * @par ID SWU-LEXER-028
   */
  result<std::optional<scalar_measure>> measure_scalar(cursor& source, syntax_mode mode, std::size_t max_string_units,
                                                       std::size_t max_identifier_units,
                                                       std::size_t max_exponent_digits, std::size_t warning_allowance,
                                                       string_checks checks) noexcept
  {
    using measure_result = result<std::optional<scalar_measure>>;

    const std::size_t start = source.offset();
    if (!source.peek().has_value())
    {
      return measure_result::success(std::nullopt);
    }

    // Leave structural tokens available to the container parser.
    cursor punctuation_source = source;
    if (consume_punctuation(punctuation_source).has_value())
    {
      return measure_result::success(std::nullopt);
    }

    cursor candidate = source;

    const auto string = measure_string(candidate, mode, max_string_units, warning_allowance, checks);

    if (!string.has_value())
    {
      return measure_result::failure(*string.error_if());
    }

    // Success can still mean "no string here"; only then try the next alternative.
    if (string.value_if()->has_value())
    {
      const scalar_measure measured{std::in_place_type<string_measure>, **string.value_if()};
      return finish_scalar_measure(source, candidate, measured, mode);
    }

    const auto number = detail::consume_number_spelling(candidate, mode, max_exponent_digits);

    if (!number.has_value())
    {
      return measure_result::failure(*number.error_if());
    }

    // Success can still mean "no number here"; only then try the next alternative.
    if (number.value_if()->has_value())
    {
      const scalar_measure measured{std::in_place_type<number_token>, **number.value_if()};
      return finish_scalar_measure(source, candidate, measured, mode);
    }

    // Literals are matched by bytes, exactly as consume_scalar does (ADR 0003, decision 3).
    const auto literal = match_literal_bytes(candidate);
    if (literal.has_value())
    {
      candidate.advance(literal->byte_length);
      const scalar_measure measured{std::in_place_type<literal_token>, *literal};
      return finish_scalar_measure(source, candidate, measured, mode);
    }

    // Measure the rejected word without allocating, and include any leading sign (issue #155).
    const auto word = measure_unknown_word(candidate, max_identifier_units);
    if (!word.has_value())
    {
      return measure_result::failure(*word.error_if());
    }

    if (!word.value_if()->has_value())
    {
      return measure_result::failure(error::syntax_at(start, syntax_error_reason::unexpected_character));
    }

    const source_span& range = **word.value_if();
    return measure_result::failure(
      error::syntax_at_range(range.byte_offset, range, syntax_error_reason::unknown_literal));
  }
} // namespace adaptive_json5
