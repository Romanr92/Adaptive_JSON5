// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 Razvan-Stefan Roman
#ifndef ADAPTIVE_JSON5_INTERNAL_UNICODE_UTF8_HPP_
#define ADAPTIVE_JSON5_INTERNAL_UNICODE_UTF8_HPP_

#include "adaptive_json5/result.hpp"
#include "input/cursor.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>

namespace adaptive_json5
{
  /**
   * @brief One decoded Unicode scalar and its original byte span.
   * @par Requirements
   * P005; J5-009.
   * @note Contains no ownership of input storage.
   */
  struct [[nodiscard]] decoded_character
  {
      std::uint32_t value;
      std::size_t byte_offset;
      std::size_t byte_length;
  };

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
  [[nodiscard]] result<std::optional<decoded_character>> decode_utf8(cursor& source) noexcept;
} // namespace adaptive_json5

#endif /* ADAPTIVE_JSON5_INTERNAL_UNICODE_UTF8_HPP_ */
