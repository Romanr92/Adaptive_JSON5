// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 Razvan-Stefan Roman
#ifndef ADAPTIVE_JSON5_INTERNAL_VALUE_UTF8_NAME_EQUAL_HPP_
#define ADAPTIVE_JSON5_INTERNAL_VALUE_UTF8_NAME_EQUAL_HPP_

#include "adaptive_json5/result.hpp"
#include "adaptive_json5/value/decoded_string.hpp"

#include <string_view>

namespace adaptive_json5
{
  namespace detail
  {
    /**
     * @brief Compare a decoded member name with a UTF-8 name, without allocating.
     * @par Requirements
     * P030; J5-031; J5-033; J5-046.
     * @param name Decoded member name (UTF-16 units) stored in the document.
     * @param utf8 Name given by the caller, in UTF-8.
     * @return True when both spell exactly the same characters, false otherwise, or an
     * encoding error when the UTF-8 bytes reached before a difference are not valid.
     * @note Exact comparison: no normalization and no case folding, as reject_duplicates
     * uses. Stops at the first difference. Uses no storage.
     * @par ID SWU-VALUE-105
     */
    [[nodiscard]] result<bool> utf8_name_equal(const decoded_string& name, std::string_view utf8) noexcept;

    /**
     * @brief Check that a caller's member name is valid UTF-8.
     * @par Requirements
     * P030; J5-033; J5-039; #124.
     * @param utf8 Name given by the caller.
     * @return Success, or the encoding error of the first invalid sequence.
     * @note Reads the whole name once. Uses no storage.
     * @par ID SWU-VALUE-150
     */
    [[nodiscard]] result<void> validate_utf8_name(std::string_view utf8) noexcept;
  } // namespace detail
} // namespace adaptive_json5

#endif /* ADAPTIVE_JSON5_INTERNAL_VALUE_UTF8_NAME_EQUAL_HPP_ */
