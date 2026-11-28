// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 Razvan-Stefan Roman
#ifndef ADAPTIVE_JSON5_INTERNAL_LEXER_STRING_LINE_CONTINUATION_HPP_
#define ADAPTIVE_JSON5_INTERNAL_LEXER_STRING_LINE_CONTINUATION_HPP_

#include "adaptive_json5/options.hpp"
#include "adaptive_json5/result.hpp"
#include "input/cursor.hpp"
#include "lexer/line_terminator.hpp"

#include <optional>

namespace adaptive_json5
{
  /**
   * @brief Consume a JSON5 line continuation after its backslash.
   * @par Requirements
   * P019; J5-017.
   * @param source Cursor immediately after an escape-introducing backslash.
   * @return The consumed terminator span, successful nullopt before another
   * character, or a located syntax/encoding error.
   * @note JSON5 accepts LF, CR, CRLF, U+2028 and U+2029.
   * Strict JSON rejects a recognized continuation without consuming it.
   * The returned span excludes the already-consumed backslash.
   * A matched continuation contributes no decoded string units.
   * EOF after the backslash reports syntax at the current end offset.
   * Failure and no-match leave source unchanged.
   * No allocation is performed.
   * @par ID SWU-LEXER-031
   */
  [[nodiscard]] result<std::optional<line_terminator_span>> consume_line_continuation(cursor& source,
                                                                                      syntax_mode mode) noexcept;
} // namespace adaptive_json5

#endif /* ADAPTIVE_JSON5_INTERNAL_LEXER_STRING_LINE_CONTINUATION_HPP_ */
