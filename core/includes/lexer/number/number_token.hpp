// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 Razvan-Stefan Roman
#ifndef ADAPTIVE_JSON5_INTERNAL_LEXER_NUMBER_NUMBER_TOKEN_HPP_
#define ADAPTIVE_JSON5_INTERNAL_LEXER_NUMBER_NUMBER_TOKEN_HPP_

#include "adaptive_json5/value/number_kind.hpp"

#include <cstddef>

namespace adaptive_json5
{

  /**
   * @brief Describe a recognized numeric token in original input bytes.
   * @par Requirements
   * P025; P026; P027; J5-021; J5-022; J5-041.
   * @note Contains source metadata only and owns no input text.
   * byte_offset and byte_length include any leading sign.
   * Reading the original spelling requires the original input.
   * Owned numeric spelling and exact-value representation belong to P029.
   * A decimal token is not required to fit a machine numeric type.
   */
  // MISRA rule: RULE-15-0-1 cpp/misra/improperly-provided-special-member-functions-audit
  // MISRA justification: Audit result only: the class declares no special members of the listed kind, so the
  // compiler provides them implicitly and consistently (rule of zero). CodeQL cannot analyse them because
  // implicit members that are never odr-used are not in its database.
  // codeql::misra_deviation_next_line(DEV-020.17)
  struct [[nodiscard]] number_token
  {
      number_kind kind = number_kind::decimal;
      std::size_t byte_offset{};
      std::size_t byte_length{};
  };
} // namespace adaptive_json5

#endif /* ADAPTIVE_JSON5_INTERNAL_LEXER_NUMBER_NUMBER_TOKEN_HPP_ */
