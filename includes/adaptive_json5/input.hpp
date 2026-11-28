// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 Razvan-Stefan Roman
#ifndef ADAPTIVE_JSON5_INPUT_HPP_
#define ADAPTIVE_JSON5_INPUT_HPP_

#include <cstddef>

namespace adaptive_json5
{
  /**
   * @brief Borrowed, immutable input bytes with an explicit length.
   * @par Requirements
   * J5-004.
   * @note No terminating NUL is required. Embedded zero bytes count
   * toward size and do not terminate the input.
   * The caller retains ownership and keeps the bytes alive and
   * unchanged while an operation reads them.
   * A nonzero size requires data to address at least size readable bytes.
   */
  // MISRA rule: RULE-15-0-1 cpp/misra/improperly-provided-special-member-functions-audit
  // MISRA justification: Audit result only: the class declares no special members of the listed kind, so the
  // compiler provides them implicitly and consistently (rule of zero). CodeQL cannot analyse them because
  // implicit members that are never odr-used are not in its database.
  // codeql::misra_deviation_next_line(DEV-020.14)
  struct [[nodiscard]] input_view
  {
      const char* data = nullptr;
      std::size_t size = 0;
  };

  /**
   * @brief Describe a range in the original input using byte offsets.
   * @par Requirements
   * P032; J5-041; J5-044.
   * @note byte_offset is zero-based and byte_length counts bytes.
   * The range includes its first byte and excludes its end position.
   * Contains no pointer and does not retain ownership of source text.
   * Construction does not validate the range against an input.
   * Consumers must validate bounds before accessing source bytes.
   */
  // MISRA rule: RULE-15-0-1 cpp/misra/improperly-provided-special-member-functions-audit
  // MISRA justification: Audit result only: the class declares no special members of the listed kind, so the
  // compiler provides them implicitly and consistently (rule of zero). CodeQL cannot analyse them because
  // implicit members that are never odr-used are not in its database.
  // codeql::misra_deviation_next_line(DEV-020.13)
  struct [[nodiscard]] source_span
  {
      std::size_t byte_offset{};
      std::size_t byte_length{};
  };
} // namespace adaptive_json5

#endif /* ADAPTIVE_JSON5_INPUT_HPP_ */
