// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 Razvan-Stefan Roman
#include "unicode/utf8.hpp"

#include "adaptive_json5/error.hpp"
#include "adaptive_json5/result.hpp"
#include "input/cursor.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>

namespace adaptive_json5
{
  namespace
  {
    /**
     * @brief UTF-8 leading-byte boundaries and payload masks.
     * @par Requirements
     * P005; J5-009.
     */
    constexpr std::byte c_ascii_max{0x7F};

    constexpr std::byte c_two_byte_lead_min{0xC2};
    constexpr std::byte c_two_byte_lead_max{0xDF};
    constexpr std::byte c_three_byte_lead_min{0xE0};
    constexpr std::byte c_three_byte_lead_max{0xEF};
    constexpr std::byte c_four_byte_lead_min{0xF0};
    constexpr std::byte c_four_byte_lead_max{0xF4};

    constexpr std::byte c_continuation_min{0x80};
    constexpr std::byte c_continuation_max{0xBF};

    constexpr std::byte c_two_byte_payload_mask{0x1F};
    constexpr std::byte c_three_byte_payload_mask{0x0F};
    constexpr std::byte c_four_byte_payload_mask{0x07};
    constexpr std::byte c_continuation_payload_mask{0x3F};

    // These second-byte restrictions prevent overlong encodings,
    // encoded surrogates and values above U+10FFFF.
    constexpr std::byte c_surrogate_sensitive_lead{0xED};
    constexpr std::byte c_e0_second_min{0xA0};
    constexpr std::byte c_ed_second_max{0x9F};
    constexpr std::byte c_f0_second_min{0x90};
    constexpr std::byte c_f4_second_max{0x8F};

    constexpr std::uint32_t c_continuation_payload_bits = 6;

    constexpr std::size_t c_ascii_byte_count = 1;
    constexpr std::size_t c_two_byte_count = 2;
    constexpr std::size_t c_three_byte_count = 3;
    constexpr std::size_t c_four_byte_count = 4;
    constexpr std::size_t c_first_continuation_index = 1;

  } // namespace

  namespace
  {
    /**
     * @brief Check the lead-specific continuation bounds that exclude overlong sequences and invalid scalars.
     * @par Requirements
     * P005; J5-009.
     * @par ID SWU-UNICODE-009
     */
    bool invalid_second_byte(std::byte lead, std::byte byte) noexcept
    {
      // E0/F0 need a lower bound to prevent longer-than-necessary encodings.
      // ED needs an upper bound to exclude surrogate values U+D800–U+DFFF.
      // F4 needs an upper bound to prevent values above U+10FFFF.
      return (((lead == c_three_byte_lead_min) && (byte < c_e0_second_min)) ||
              ((lead == c_surrogate_sensitive_lead) && (byte > c_ed_second_max)) ||
              ((lead == c_four_byte_lead_min) && (byte < c_f0_second_min)) ||
              ((lead == c_four_byte_lead_max) && (byte > c_f4_second_max)));
    }

    /**
     * @brief Validate the remaining bytes and advance the cursor only after the scalar is complete.
     * @par Requirements
     * P005; J5-009.
     * @par ID SWU-UNICODE-010
     */
    result<std::optional<decoded_character>> decode_continuations(cursor& source, std::size_t start, std::byte lead,
                                                                  std::size_t byte_count, std::uint32_t scalar) noexcept
    {
      using decode_result = result<std::optional<decoded_character>>;
      // Use lookahead so incomplete or malformed input never partially advances.
      // MISRA rule: RULE-9-5-1 cpp/misra/legacy-for-statements-should-be-simple
      // MISRA justification: The loop is simple: one counter declared in the init-statement, compared with a
      // bound that the body does not modify, and changed only in the increment expression. The counter is
      // std::size_t or std::ptrdiff_t, which are integer types; the tool does not resolve the typedef.
      // codeql::misra_deviation_next_line(DEV-017.24)
      for (std::size_t index = c_first_continuation_index; index < byte_count; ++index)
      {
        const auto next = source.peek(index);

        if (!next.has_value())
        {
          // The leading byte promised more bytes than remain in the input.
          return decode_result::failure(error::at_offset(error_code::encoding, start));
        }

        // Interpret the byte as an octet, even when plain char is signed (see lead above).
        // MISRA rule: RULE-7-0-3 cpp/misra/no-character-numerical-value
        // MISRA justification: Tests whether the byte equals one specific character. An equality comparison
        // between two character operands does not use the numeric value; the tool reports the implicit promotion
        // of both operands to int. The parser compares UTF-8 input bytes with character literals, so it relies on
        // an ASCII-compatible execution character set, where these characters are contiguous ranges.
        // codeql::misra_deviation_next_line(DEV-015.80)
        const auto byte = static_cast<std::byte>(static_cast<std::uint8_t>(*next));

        if ((byte < c_continuation_min) || (byte > c_continuation_max))
        {
          // A continuation must have the bit pattern 10xxxxxx (80–BF).
          return decode_result::failure(error::at_offset(error_code::encoding, start));
        }

        if (index == c_first_continuation_index)
        {
          if (invalid_second_byte(lead, byte))
          {
            // The byte has the continuation pattern, but this combination is invalid.
            return decode_result::failure(error::at_offset(error_code::encoding, start));
          }
        }

        // Make room for six more bits, remove the byte's 10 prefix, and append its payload.
        scalar =
          ((scalar << c_continuation_payload_bits) | static_cast<std::uint32_t>(byte & c_continuation_payload_mask));
      }

      // Commit cursor advancement only after the complete sequence validates.
      source.advance(byte_count);

      return decode_result::success(std::optional<decoded_character>{decoded_character{scalar, start, byte_count}});
    }
  } // namespace

  /**
   * @brief Decode one UTF-8 scalar from the current cursor position.
   * @par Requirements
   * P005; J5-009.
   * @param source Cursor over valid borrowed input storage.
   * @return A decoded character, successful std::nullopt at EOF,
   * or an explicit encoding error.
   * @note Requires no allocation. Encoding failure reports the sequence's
   * starting byte offset and leaves the cursor unchanged.
   * BOM, NUL and noncharacters are decoded without applying grammar policy.
   * @par ID SWU-UNICODE-008
   */
  result<std::optional<decoded_character>> decode_utf8(cursor& source) noexcept
  {
    using decode_result = result<std::optional<decoded_character>>;

    const std::size_t start = source.offset();
    const auto first = source.peek();

    if (!first.has_value())
    {
      return decode_result::success(std::nullopt);
    }

    // Plain char may be signed, and casting a negative value straight to std::byte is undefined in
    // C++17; std::uint8_t wraps it modulo 256 to the octet first.
    // MISRA rule: RULE-7-0-3 cpp/misra/no-character-numerical-value
    // MISRA justification: Tests whether the byte equals one specific character. An equality comparison between
    // two character operands does not use the numeric value; the tool reports the implicit promotion of both
    // operands to int. The parser compares UTF-8 input bytes with character literals, so it relies on an ASCII-
    // compatible execution character set, where these characters are contiguous ranges.
    // codeql::misra_deviation_next_line(DEV-015.81)
    const auto lead = static_cast<std::byte>(static_cast<std::uint8_t>(*first));

    if (lead <= c_ascii_max)
    {
      source.advance(c_ascii_byte_count);

      return decode_result::success(std::optional<decoded_character>{
        decoded_character{static_cast<std::uint32_t>(lead), start, c_ascii_byte_count}});
    }

    const bool two_byte = (lead >= c_two_byte_lead_min) && (lead <= c_two_byte_lead_max);
    const bool three_byte = (lead >= c_three_byte_lead_min) && (lead <= c_three_byte_lead_max);
    const bool four_byte = (lead >= c_four_byte_lead_min) && (lead <= c_four_byte_lead_max);

    if (!two_byte && !three_byte && !four_byte)
    {
      // Reject an invalid leading byte without advancing the cursor.
      return decode_result::failure(error::at_offset(error_code::encoding, start));
    }

    // Two, three or four bytes, keeping the lead byte's five, four or three payload bits.
    const std::size_t byte_count = two_byte ? c_two_byte_count : (three_byte ? c_three_byte_count : c_four_byte_count);
    const std::byte payload_mask =
      two_byte ? c_two_byte_payload_mask : (three_byte ? c_three_byte_payload_mask : c_four_byte_payload_mask);
    std::uint32_t scalar = static_cast<std::uint32_t>(lead & payload_mask);

    return decode_continuations(source, start, lead, byte_count, scalar);
  }
} // namespace adaptive_json5
