// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 Razvan-Stefan Roman
#include "lexer/number/hexadecimal_lexer.hpp"

#include "adaptive_json5/error.hpp"
#include "adaptive_json5/options.hpp"
#include "adaptive_json5/result.hpp"
#include "input/cursor.hpp"
#include "lexer/number/number_token.hpp"
#include "lexer/string/hex_escape.hpp"
#include "unicode/unicode.hpp"
#include "unicode/utf8.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>

namespace adaptive_json5
{
  namespace
  {
    /**
     * @brief Consume the hexadecimal digits and leave the terminating character on the cursor.
     * @par Requirements
     * P026; J5-009; J5-021; J5-022; J5-041.
     * @par ID SWU-LEXER-061
     */
    status_result scan_hex_digits(cursor& candidate) noexcept
    {
      bool has_digits = false;

      while (true)
      {
        // Decode through a copy so an admitted terminator remains unconsumed.
        cursor lookahead = candidate;
        const auto decoded = decode_utf8(lookahead);

        if (!decoded.has_value())
        {
          return status_result::failure(*decoded.error_if());
        }

        const auto& character = *decoded.value_if();

        if (!character.has_value())
        {
          if (!has_digits)
          {
            return status_result::failure(error::syntax_at(candidate.offset(), syntax_error_reason::unexpected_end));
          }

          break;
        }

        const auto digit = hex_digit_value(character->value);

        if (digit.has_value())
        {
          // Recognize spelling without accumulating a potentially overflowing value.
          candidate = lookahead;
          has_digits = true;
        }
        else
        {
          if (!has_digits)
          {
            return status_result::failure(
              error::syntax_at(character->byte_offset, syntax_error_reason::invalid_number));
          }

          const std::uint32_t scalar = character->value;

          // These suffixes cannot turn a hexadecimal prefix into a valid number.
          if (is_identifier_part(scalar) || (scalar == 0x5CU) || (scalar == 0x2EU)) // '\\', '.'
          {
            return status_result::failure(
              error::syntax_at(character->byte_offset, syntax_error_reason::invalid_number));
          }

          break;
        }
      }
      return status_result::success();
    }
  } // namespace

  /**
   * @brief Recognize a hexadecimal numeric spelling without conversion.
   * @par Requirements
   * P026; J5-009; J5-021; J5-022; J5-041.
   * @param source Cursor positioned at a possible hexadecimal number.
   * @param mode Selected input syntax.
   * @return Source metadata, successful nullopt before another spelling,
   * or an explicit located error.
   * @note No-match and failure leave source unchanged.
   * Accepts one optional sign, 0x or 0X, and at least one hex digit.
   * Strict JSON rejects a recognized hexadecimal prefix at token start.
   * Missing digits report the next character's offset or EOF.
   * Identifier continuations, backslashes and decimal points after digits fail.
   * Malformed UTF-8 encountered during scanning reports an encoding error.
   * Other suffix/context validation remains P028 work.
   * Does not skip trivia, allocate, convert or own source text.
   * @par ID SWU-LEXER-017
   */
  result<std::optional<number_token>> consume_hexadecimal(cursor& source, syntax_mode mode) noexcept
  {
    using hexadecimal_result = result<std::optional<number_token>>;

    constexpr std::size_t c_ascii_byte_count = 1;
    constexpr std::size_t c_prefix_byte_count = 2;

    const std::size_t start = source.offset();

    // Keep optional sign consumption private until the complete operation succeeds.
    cursor candidate = source;
    const auto initial = candidate.peek();

    // MISRA rule: RULE-7-0-3 cpp/misra/no-character-numerical-value
    // MISRA justification: Tests whether the byte equals one specific character. An equality comparison between
    // two character operands does not use the numeric value; the tool reports the implicit promotion of both
    // operands to int. The parser compares UTF-8 input bytes with character literals, so it relies on an ASCII-
    // compatible execution character set, where these characters are contiguous ranges.
    // codeql::misra_deviation_next_line(DEV-015.74)
    if (initial.has_value() && ((*initial == '+') || (*initial == '-')))
    {
      candidate.advance(c_ascii_byte_count);
    }

    const auto zero = candidate.peek();
    const auto marker = candidate.peek(c_ascii_byte_count);

    // MISRA rule: RULE-7-0-3 cpp/misra/no-character-numerical-value
    // MISRA justification: Tests whether the byte equals one specific character. An equality comparison between
    // two character operands does not use the numeric value; the tool reports the implicit promotion of both
    // operands to int. The parser compares UTF-8 input bytes with character literals, so it relies on an ASCII-
    // compatible execution character set, where these characters are contiguous ranges.
    // codeql::misra_deviation_next_line(DEV-015.73)
    if (!zero.has_value() || (*zero != '0'))
    {
      return hexadecimal_result::success(std::nullopt);
    }

    // MISRA rule: RULE-7-0-3 cpp/misra/no-character-numerical-value
    // MISRA justification: Tests whether the byte equals one specific character. An equality comparison between
    // two character operands does not use the numeric value; the tool reports the implicit promotion of both
    // operands to int. The parser compares UTF-8 input bytes with character literals, so it relies on an ASCII-
    // compatible execution character set, where these characters are contiguous ranges.
    // codeql::misra_deviation_next_line(DEV-015.72)
    if (!marker.has_value() || ((*marker != 'x') && (*marker != 'X')))
    {
      return hexadecimal_result::success(std::nullopt);
    }

    if (mode == syntax_mode::strict_json)
    {
      return hexadecimal_result::failure(error::syntax_at(start, syntax_error_reason::not_allowed_in_strict_json));
    }

    candidate.advance(c_prefix_byte_count);
    const auto digits = scan_hex_digits(candidate);
    if (!digits.has_value())
    {
      return hexadecimal_result::failure(*digits.error_if());
    }

    const std::size_t end = candidate.offset();
    if (end < start)
    {
      return hexadecimal_result::failure(error::internal_fault());
    }

    const number_token token{number_kind::hexadecimal, start, end - start};
    auto completed = hexadecimal_result::success(std::optional<number_token>{token});

    source = candidate;
    return completed;
  }
} // namespace adaptive_json5
