// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 Razvan-Stefan Roman
#include "unicode/utf16.hpp"

#include "adaptive_json5/error.hpp"
#include "adaptive_json5/result.hpp"

#include <cstdint>

namespace adaptive_json5
{
  /**
   * @brief Convert one Unicode scalar into one or two UTF-16 units.
   * @par Requirements
   * P013; J5-018.
   * @return Encoded units, or encoding error for an invalid scalar.
   * @note Surrogates are rejected as scalar inputs.
   * Escaped UTF-16 units must be preserved separately without this conversion.
   * @par ID SWU-UNICODE-006
   */
  result<encoded_utf16> encode_utf16(std::uint32_t scalar) noexcept
  {
    constexpr std::uint32_t c_max_scalar = 0x10FFFF;
    constexpr std::uint32_t c_high_surrogate_min = 0xD800;
    constexpr std::uint32_t c_low_surrogate_max = 0xDFFF;
    constexpr std::uint32_t c_bmp_max = 0xFFFF;
    constexpr std::uint32_t c_supplementary_offset = 0x10000;
    constexpr std::uint32_t c_low_surrogate_min = 0xDC00;
    constexpr std::uint32_t c_payload_mask = 0x3FF;
    constexpr std::uint32_t c_surrogate_payload_bits = 10;

    // Surrogate code points are units, not valid Unicode scalars.
    if ((scalar > c_max_scalar) || ((scalar >= c_high_surrogate_min) && (scalar <= c_low_surrogate_max)))
    {
      return result<encoded_utf16>::failure(error::without_location(error_code::encoding));
    }

    // MISRA rule: RULE-5-13-4 cpp/misra/unsigned-integer-literals-not-appropriately-suffixed
    // MISRA justification: Empty-brace value-initialization contains no integer literal. The tool reports the
    // implicit zero of the initialization as an unsuffixed octal literal.
    // codeql::misra_deviation_next_line(DEV-010.23)
    encoded_utf16 output{};

    if (scalar <= c_bmp_max)
    {
      output.units[encoded_utf16::c_first_unit_index] = static_cast<std::uint16_t>(scalar);
      output.size = encoded_utf16::c_single_unit_count;
    }
    else
    {
      // remove the BMP range so the remaining value fits into two ten-bit payloads.
      const std::uint32_t payload = scalar - c_supplementary_offset;

      output.units[encoded_utf16::c_first_unit_index] =
        static_cast<std::uint16_t>(c_high_surrogate_min + (payload >> c_surrogate_payload_bits));
      output.units[encoded_utf16::c_second_unit_index] =
        static_cast<std::uint16_t>(c_low_surrogate_min + (payload & c_payload_mask));
      output.size = encoded_utf16::c_surrogate_pair_unit_count;
    }

    return result<encoded_utf16>::success(output);
  }
} // namespace adaptive_json5
