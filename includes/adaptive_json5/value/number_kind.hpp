// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 Razvan-Stefan Roman
#ifndef ADAPTIVE_JSON5_VALUE_NUMBER_KIND_HPP_
#define ADAPTIVE_JSON5_VALUE_NUMBER_KIND_HPP_

#include <cstdint>
namespace adaptive_json5
{
  /**
   * @brief Identify the recognized numeric spelling family.
   * @par Requirements
   * P025; P026; P027; J5-021; J5-022.
   * @note Classification does not perform numeric conversion.
   */
  enum class number_kind : std::uint8_t
  {
    decimal,
    hexadecimal,
    infinity,
    nan
  };

} // namespace adaptive_json5
#endif
