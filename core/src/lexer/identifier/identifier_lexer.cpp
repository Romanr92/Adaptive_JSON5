// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 Razvan-Stefan Roman
#include "lexer/identifier/identifier_lexer.hpp"

#include "adaptive_json5/error.hpp"
#include "adaptive_json5/memory/storage.hpp"
#include "adaptive_json5/resource_limit_reason.hpp"
#include "adaptive_json5/result.hpp"
#include "adaptive_json5/syntax_error_reason.hpp"
#include "common/checked_size.hpp"
#include "input/cursor.hpp"
#include "lexer/identifier/identifier_token.hpp"
#include "lexer/string/unicode_escape.hpp"
#include "memory/decoded_string_builder.hpp"
#include "unicode/unicode.hpp"
#include "unicode/utf16.hpp"
#include "unicode/utf8.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>

namespace adaptive_json5
{
  namespace
  {
    /**
     * @brief Totals produced by one walk over an identifier.
     * @par Requirements
     * P022; P023; J5-019; J5-046.
     */
    // MISRA rule: RULE-15-0-1 cpp/misra/improperly-provided-special-member-functions-audit
    // MISRA justification: Audit result only: the class declares no special members of the listed kind, so the
    // compiler provides them implicitly and consistently (rule of zero). CodeQL cannot analyse them because
    // implicit members that are never odr-used are not in its database.
    // codeql::misra_deviation_next_line(DEV-020.30)
    struct identifier_walk
    {
        std::size_t units{};    // Decoded UTF-16 units; zero means no identifier started here.
        bool contains_escape{}; // True when any character was a Unicode escape.
    };

    /**
     * @brief Read the next identifier character, plain or as a Unicode escape.
     * @par Requirements
     * P022; P023; J5-019; J5-020.
     * @param lookahead Private cursor at the character; advanced past it on success.
     * @param escaped True when the character starts with a backslash.
     * @param character_offset Byte offset of the character, for located errors.
     * @return The character's scalar, successful nullopt at end of input, or a located error.
     * @par ID SWU-LEXER-057
     */
    result<std::optional<std::uint32_t>> next_identifier_scalar(cursor& lookahead, bool escaped,
                                                                std::size_t character_offset) noexcept
    {
      using scalar_result = result<std::optional<std::uint32_t>>;

      constexpr std::size_t c_backslash_byte_count = 1;

      if (escaped)
      {
        // The existing escape decoder expects the cursor after the backslash.
        lookahead.advance(c_backslash_byte_count);

        const auto decoded = consume_unicode_escape(lookahead);

        if (!decoded.has_value())
        {
          return scalar_result::failure(*decoded.error_if());
        }

        if (!decoded.value_if()->has_value())
        {
          // Other string escape forms are not identifier escapes.
          return scalar_result::failure(error::syntax_at(character_offset, syntax_error_reason::invalid_identifier));
        }

        return scalar_result::success(std::optional<std::uint32_t>{static_cast<std::uint32_t>(**decoded.value_if())});
      }

      const auto decoded = decode_utf8(lookahead);

      if (!decoded.has_value())
      {
        return scalar_result::failure(*decoded.error_if());
      }

      const auto& character = *decoded.value_if();

      if (!character.has_value())
      {
        return scalar_result::success(std::nullopt);
      }

      return scalar_result::success(std::optional<std::uint32_t>{character->value});
    }

    /**
     * @brief Walk one identifier, counting its units and optionally writing them.
     * @par Requirements
     * P022; P023; J5-019; J5-020; J5-041; J5-046.
     * @param source Cursor at a possible identifier start; after success, after the identifier.
     * @param max_units Maximum decoded UTF-16 units.
     * @param output Null to count only; otherwise a builder reserved for this identifier.
     * @return Unit totals, zero units for no-match, or a located error.
     * @note With a null output, performs no allocation (ADR 0003, decision 2).
     * resource_limit (string) is reported at the character that first exceeds max_units; the
     * engine names total_string instead when that limit was the smaller one.
     * @par ID SWU-LEXER-007
     */
    result<identifier_walk> walk_identifier(cursor& source, std::size_t max_units,
                                            decoded_string_builder* output) noexcept
    {
      using walk_result = result<identifier_walk>;

      // MISRA rule: RULE-5-13-4 cpp/misra/unsigned-integer-literals-not-appropriately-suffixed
      // MISRA justification: Empty-brace value-initialization contains no integer literal. The tool reports the
      // implicit zero of the initialization as an unsuffixed octal literal.
      // codeql::misra_deviation_next_line(DEV-010.13)
      identifier_walk walk{};
      bool first = true;

      while (true)
      {
        const std::size_t character_offset = source.offset();
        const auto next = source.peek();

        // Decode privately so a terminating character remains unconsumed.
        cursor lookahead = source;
        // MISRA rule: RULE-7-0-3 cpp/misra/no-character-numerical-value
        // MISRA justification: Tests whether the byte equals one specific character. An equality comparison
        // between two character operands does not use the numeric value; the tool reports the implicit
        // promotion of both operands to int. The parser compares UTF-8 input bytes with character literals, so
        // it relies on an ASCII-compatible execution character set, where these characters are contiguous
        // ranges.
        // codeql::misra_deviation_next_line(DEV-015.29)
        const bool escaped = next.has_value() && (*next == '\\');
        const auto next_scalar = next_identifier_scalar(lookahead, escaped, character_offset);

        if (!next_scalar.has_value())
        {
          return walk_result::failure(*next_scalar.error_if());
        }

        if (!next_scalar.value_if()->has_value())
        {
          break;
        }

        const std::uint32_t scalar = **next_scalar.value_if();

        const bool admitted = first ? is_identifier_start(scalar) : is_identifier_part(scalar);

        if (!admitted)
        {
          // An escape cannot hide an illegal character or terminate a name.
          if (escaped)
          {
            return walk_result::failure(error::syntax_at(character_offset, syntax_error_reason::invalid_identifier));
          }

          break;
        }

        // An invalid scalar keeps the encoder's code and reason, relocated to its character.
        const auto encoded = encode_utf16(scalar);

        if (!encoded.has_value())
        {
          return walk_result::failure(encoded.error_if()->relocated(character_offset));
        }

        const auto total = checked_add(walk.units, encoded.value_if()->size, resource_limit_reason::string);
        if ((!total.has_value()) || (*total.value_if() > max_units))
        {
          return walk_result::failure(error::limit_at(character_offset, resource_limit_reason::string));
        }

        if (output != nullptr)
        {
          // MISRA rule: RULE-9-5-1 cpp/misra/legacy-for-statements-should-be-simple
          // MISRA justification: The loop is simple: one counter declared in the init-statement, compared with
          // a bound that the body does not modify, and changed only in the increment expression. The counter is
          // std::size_t or std::ptrdiff_t, which are integer types; the tool does not resolve the typedef.
          // codeql::misra_deviation_next_line(DEV-017.16)
          for (std::size_t index{}; index < encoded.value_if()->size; ++index)
          {
            const auto appended = output->append_unit(encoded.value_if()->units[index]);
            if (!appended.has_value())
            {
              // Keep the builder's code and reason, located at the character being appended.
              return walk_result::failure(appended.error_if()->relocated(character_offset));
            }
          }
        }

        walk.units = *total.value_if();
        source = lookahead;
        first = false;
        walk.contains_escape = walk.contains_escape || escaped;
      }

      return walk_result::success(walk);
    }
  } // namespace

  /**
   * @brief Validate one identifier and count its units without allocating.
   * @par Requirements
   * P022; P023; J5-019; J5-020; J5-041; J5-046; J5-047.
   * @param source Cursor positioned at a possible identifier start.
   * @param max_units Maximum decoded UTF-16 unit count.
   * @return The measurement, nullopt for no-match, or a located failure.
   * @note Performs no allocation (ADR 0003, decisions 2 and 7).
   * @par ID SWU-LEXER-008
   */
  result<std::optional<identifier_measure>> measure_identifier(cursor& source, std::size_t max_units) noexcept
  {
    using measure_result = result<std::optional<identifier_measure>>;

    const std::size_t start = source.offset();

    // Validate and count privately; publish nothing until the end.
    cursor counting = source;
    const auto counted = walk_identifier(counting, max_units, nullptr);

    if (!counted.has_value())
    {
      return measure_result::failure(*counted.error_if());
    }

    const identifier_walk& totals = *counted.value_if();

    // Every identifier character decodes to at least one unit, so zero units means no-match.
    if (totals.units == std::size_t{})
    {
      return measure_result::success(std::nullopt);
    }

    // MISRA rule: RULE-8-20-1 cpp/misra/unsigned-operation-with-constant-operands-wraps
    // MISRA justification: A cursor only moves forward, so the later offset is never below the earlier offset
    // it started from, and the difference is the number of bytes consumed.
    // codeql::misra_deviation_next_line(DEV-004.72)
    const identifier_measure measured{totals.units, start, counting.offset() - start, totals.contains_escape};

    source = counting;

    return measure_result::success(measured);
  }

  /**
   * @brief Consume an identifier with ordinary UTF-8 characters or Unicode escapes.
   * @par Requirements
   * P022; P023; J5-019; J5-020; J5-041; J5-046.
   * @param source Cursor positioned at a possible identifier start.
   * @param storage Caller-provided storage for decoded UTF-16 units.
   * @param max_units Maximum decoded UTF-16 unit count.
   * @return An owned token, successful nullopt for no-match,
   * or an explicit located error.
   * @note Only backslash-u followed by four hexadecimal digits is an escape.
   * Decoded escapes must satisfy the current start/part rule.
   * Illegal escaped characters and unsupported escape forms report the backslash offset.
   * Malformed Unicode escapes retain the decoder's error location.
   * No-match and failure leave source unchanged.
   * Recognition is independent of key/value context and syntax mode.
   * Strict JSON member-name rejection belongs to the context-aware caller.
   * Measures with measure_identifier, then makes one allocation of exactly that size (ADR 0003, decision 2).
   * The storage provider state must outlive a returned token.
   * @par ID SWU-LEXER-009
   */
  result<std::optional<identifier_token>> consume_identifier(cursor& source, const storage_callbacks& storage,
                                                             std::size_t max_units) noexcept
  {
    using identifier_result = result<std::optional<identifier_token>>;

    // First pass: the same measurement the parser's pre-pass uses, so both agree by construction.
    cursor counting = source;
    const auto measured = measure_identifier(counting, max_units);

    if (!measured.has_value())
    {
      return identifier_result::failure(*measured.error_if());
    }

    if (!measured.value_if()->has_value())
    {
      return identifier_result::success(std::nullopt);
    }

    const identifier_measure& totals = **measured.value_if();

    decoded_string_builder builder(storage, max_units);
    const auto reserved = builder.reserve_exact(totals.units);
    if (!reserved.has_value())
    {
      const error& failure = *reserved.error_if();

      // Owned-byte limits concern storage accounting, not an input position.
      if (failure.limit_reason() == resource_limit_reason::owned_bytes)
      {
        return identifier_result::failure(failure.unlocated());
      }

      // Other reservation failures retain the identifier's start location.
      return identifier_result::failure(failure.relocated(totals.byte_offset));
    }

    // Second pass: an identifier has no opening delimiter, so decoding starts at source itself.
    cursor decoding = source;
    const auto decoded = walk_identifier(decoding, max_units, &builder);

    if (!decoded.has_value())
    {
      return identifier_result::failure(*decoded.error_if());
    }

    // Both passes read the same bytes with the same code, so any difference is an internal error.
    if ((decoding.offset() != counting.offset()) || (decoded.value_if()->units != totals.units))
    {
      return identifier_result::failure(error::internal_fault());
    }

    identifier_token token{builder.finish(), totals.byte_offset, totals.byte_length, totals.contains_escape};

    // Prepare the owned result before committing the caller's position.
    auto completed = identifier_result::success(std::optional<identifier_token>{std::move(token)});

    source = counting;
    return completed;
  }
} // namespace adaptive_json5
