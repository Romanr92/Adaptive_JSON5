// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 Razvan-Stefan Roman
#include "lexer/comment.hpp"

#include "adaptive_json5/error.hpp"
#include "adaptive_json5/result.hpp"
#include "input/cursor.hpp"
#include "lexer/line_terminator.hpp"
#include "unicode/utf8.hpp"

#include <cstddef>
#include <optional>

namespace adaptive_json5
{
  /**
   * @brief Consume a // comment if one begins at the current position.
   * @par Requirements
   * P009; J5-012.
   * @param source Cursor over borrowed UTF-8 input.
   * @return A comment span, successful std::nullopt when no comment starts
   * here, or an explicit encoding error.
   * @note Leaves the terminating line break unread.
   * No match or encoding failure leaves source unchanged.
   * Requires no allocation and throws no exceptions.
   * @par ID SWU-LEXER-003
   */
  result<std::optional<comment_span>> consume_line_comment(cursor& source) noexcept
  {
    using comment_result = result<std::optional<comment_span>>;

    constexpr char c_slash = '/';
    constexpr std::size_t c_opener_byte_count = 2;

    const auto first = source.peek();
    const auto second = source.peek(1);

    // MISRA rule: RULE-7-0-3 cpp/misra/no-character-numerical-value
    // MISRA justification: Tests whether the byte equals one specific character. An equality comparison between
    // two character operands does not use the numeric value; the tool reports the implicit promotion of both
    // operands to int. The parser compares UTF-8 input bytes with character literals, so it relies on an ASCII-
    // compatible execution character set, where these characters are contiguous ranges.
    // codeql::misra_deviation_next_line(DEV-015.44)
    if ((!first.has_value()) || (!second.has_value()) || (*first != c_slash) || (*second != c_slash))
    {
      return comment_result::success(std::nullopt);
    }

    const std::size_t start = source.offset();

    // Copy the cursor not the input bytes and work on this copy so a failure can't advance the caller's cursor.
    cursor candidate = source;
    candidate.advance(c_opener_byte_count);

    while (!candidate.is_at_end())
    {

      // Decode each character once; validating ignored contents keeps malformed UTF-8 from
      // passing unnoticed.
      cursor next = candidate;
      const auto decoded = decode_utf8(next);

      if (!decoded.has_value())
      {
        return comment_result::failure(*decoded.error_if());
      }

      const auto& character = *decoded.value_if();

      // The terminator ends the comment but is not part of it; test it on a copy so
      // candidate stays before the whole sequence.
      cursor terminator_end = next;

      if ((!character.has_value()) || complete_line_terminator(character->value, terminator_end))
      {
        break;
      }

      candidate = next;
    }

    const std::size_t end = candidate.offset();
    if (end < start)
    {
      return comment_result::failure(error::internal_fault());
    }

    // Position counts bytes, so this also works for multibyte characters.
    const std::size_t length = end - start;
    source = candidate;

    return comment_result::success(std::optional<comment_span>{comment_span{start, length}});
  }

  /**
   * @brief Consume a block comment through its first closing delimiter.
   * @par Requirements
   * P010; J5-012.
   * @param source Cursor over borrowed UTF-8 input.
   * @return A comment span, successful std::nullopt when no block comment
   * begins here, or an explicit encoding or syntax error.
   * @note Includes both delimiters and does not nest comments.
   * An unterminated comment reports a syntax error at its opening slash.
   * No match or failure leaves source unchanged.
   * Requires no allocation and throws no exceptions.
   * This recognizer does not enforce strict JSON mode.
   * @par ID SWU-LEXER-004
   */
  result<std::optional<comment_span>> consume_block_comment(cursor& source) noexcept
  {
    using comment_result = result<std::optional<comment_span>>;

    constexpr char c_slash = '/';
    constexpr char c_asterisk = '*';
    constexpr std::size_t c_delimiter_byte_count = 2;

    const auto first = source.peek();
    const auto second = source.peek(1);

    // Keep line comments and unrelated slash-prefixed input for other recognizers.
    // MISRA rule: RULE-7-0-3 cpp/misra/no-character-numerical-value
    // MISRA justification: Tests whether the byte equals one specific character. An equality comparison between
    // two character operands does not use the numeric value; the tool reports the implicit promotion of both
    // operands to int. The parser compares UTF-8 input bytes with character literals, so it relies on an ASCII-
    // compatible execution character set, where these characters are contiguous ranges.
    // codeql::misra_deviation_next_line(DEV-015.43)
    if ((!first.has_value()) || (!second.has_value()) || (*first != c_slash) || (*second != c_asterisk))
    {
      return comment_result::success(std::nullopt);
    }

    const std::size_t start = source.offset();

    // An incomplete or malformed comment must not publish partial advancement.
    cursor candidate = source;
    candidate.advance(c_delimiter_byte_count);

    while (!candidate.is_at_end())
    {
      const auto current = candidate.peek();
      const auto following = candidate.peek(1);

      // Only the first closer matters: embedded openers do not create nesting
      // MISRA rule: RULE-7-0-3 cpp/misra/no-character-numerical-value
      // MISRA justification: Tests whether the byte equals one specific character. An equality comparison
      // between two character operands does not use the numeric value; the tool reports the implicit promotion
      // of both operands to int. The parser compares UTF-8 input bytes with character literals, so it relies on
      // an ASCII-compatible execution character set, where these characters are contiguous ranges.
      // codeql::misra_deviation_next_line(DEV-015.42)
      if (current.has_value() && following.has_value() && (*current == c_asterisk) && (*following == c_slash))
      {
        candidate.advance(c_delimiter_byte_count);

        const std::size_t end = candidate.offset();
        if (end < start)
        {
          return comment_result::failure(error::internal_fault());
        }

        const std::size_t length = end - start;
        source = candidate;

        return comment_result::success(std::optional<comment_span>{comment_span{start, length}});
      }

      // Validate all contents, including text that the parser will discard
      const auto decoded = decode_utf8(candidate);

      if (!decoded.has_value())
      {
        return comment_result::failure(*decoded.error_if());
      }
    }

    const std::size_t end = candidate.offset();
    if (end < start)
    {
      return comment_result::failure(error::internal_fault());
    }

    // Report where the closer was expected, and cover the open comment so tools can highlight it.
    const source_span open_comment{start, end - start};

    return comment_result::failure(
      error::syntax_at_range(candidate.offset(), open_comment, syntax_error_reason::unterminated_comment));
  }
} // namespace adaptive_json5
