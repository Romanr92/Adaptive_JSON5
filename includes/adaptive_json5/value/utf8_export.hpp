// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 Razvan-Stefan Roman
#ifndef ADAPTIVE_JSON5_VALUE_UTF8_EXPORT_HPP_
#define ADAPTIVE_JSON5_VALUE_UTF8_EXPORT_HPP_

#include "adaptive_json5/result.hpp"
#include "adaptive_json5/value/decoded_string.hpp"

#include <cstddef>

namespace adaptive_json5
{
  /**
   * @brief Calculate the checked UTF-8 size of a decoded string.
   * @par Requirements
   * P013; J5-018; J5-029.
   * @return Required bytes, encoding error for unpaired surrogates,
   * or resource_limit (output_capacity) if the byte count cannot be represented.
   * @note No terminating NUL is included. Performs no allocation.
   * @par ID SWU-VALUE-103
   */
  [[nodiscard]] result<std::size_t> utf8_size(const decoded_string& source) noexcept;

  /**
   * @brief Export a decoded string into caller-provided UTF-8 storage.
   * @par Requirements
   * P013; J5-018; J5-029.
   * @param destination Writable char array of capacity bytes.
   * May be nullptr when the required output size is zero.
   * @return Bytes written, encoding error for unpaired surrogates,
   * resource_limit (output_capacity) for insufficient capacity or size overflow,
   * or wrong_type_or_access (invalid_argument) for a null nonempty destination.
   * @note No allocation or terminating NUL. Embedded NUL is preserved.
   * Validation and capacity failures leave the destination unchanged.
   * Source and destination storage must not overlap.
   * The source must remain unchanged throughout this call.
   * @par ID SWU-VALUE-104
   */
  [[nodiscard]] result<std::size_t> export_utf8(const decoded_string& source, char* destination,
                                                std::size_t capacity) noexcept;
} // namespace adaptive_json5

#endif /* ADAPTIVE_JSON5_VALUE_UTF8_EXPORT_HPP_ */
