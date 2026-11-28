// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 Razvan-Stefan Roman
#ifndef ADAPTIVE_JSON5_INTERNAL_LEXER_STRING_STRING_TOKEN_HPP_
#define ADAPTIVE_JSON5_INTERNAL_LEXER_STRING_STRING_TOKEN_HPP_

#include "adaptive_json5/result.hpp"
#include "adaptive_json5/value/decoded_string.hpp"
#include "adaptive_json5/value/string_warning.hpp"

#include <cstddef>
#include <optional>

namespace adaptive_json5
{
  /**
   * @brief Observe one warning from a successfully recognized string.
   * @par Requirements
   * P021; J5-017.
   * @param context Caller-owned observer state.
   * @param warning Warning descriptor, valid for the duration of this call.
   * @note The observer must copy the descriptor if it needs to retain it.
   * It must not throw, modify the input, or modify the source cursor.
   * It must not invalidate the storage provider or its allocations.
   * No recoverable callback failure is supported.
   */
  using string_warning_function = void (*)(void* context, const string_warning& warning) noexcept;

  /**
   * @brief Borrow an optional caller-owned warning observer.
   * @par Requirements
   * P021; J5-017.
   * @note A null notify pointer disables callbacks.
   * context may be nullptr for a stateless observer.
   * Observer state must remain valid throughout the lexer call.
   * Notifications occur in source order only after complete string success.
   */
  // MISRA rule: RULE-15-0-1 cpp/misra/improperly-provided-special-member-functions-audit
  // MISRA justification: Audit result only: the class declares no special members of the listed kind, so the
  // compiler provides them implicitly and consistently (rule of zero). CodeQL cannot analyse them because
  // implicit members that are never odr-used are not in its database.
  // codeql::misra_deviation_next_line(DEV-020.25)
  struct [[nodiscard]] string_warning_observer
  {
      void* context = nullptr;
      string_warning_function notify = nullptr;
  };

  /**
   * @brief Reserve resources for one validated string before it is decoded.
   * @par Requirements
   * P039; J5-017; J5-046; J5-047.
   * @param context Caller-owned sink state.
   * @param units Decoded UTF-16 units of the string.
   * @param warning_count Warnings the decode walk will record.
   * @return Success, or the caller's failure, which consume_string returns unchanged.
   */
  using string_reserve_function = status_result (*)(void* context, std::size_t units,
                                                    std::size_t warning_count) noexcept;

  /**
   * @brief Borrow an optional parser sink that records warnings during the decode walk.
   * @par Requirements
   * P039; J5-017; J5-046; J5-049.
   * @note Used only by the parser engine (ADR 0003, decision 10, D); string_warning_observer
   * keeps its own contract for other callers.
   * reserve is called once per string, after its decoded storage is allocated and before
   * decoding; record is then called for each warning in source order during the decode walk.
   * If decoding fails after reserve, some warnings may already be recorded; the parser then
   * abandons its state (ADR 0003, decision 9). Both functions are required.
   */
  // MISRA rule: RULE-15-0-1 cpp/misra/improperly-provided-special-member-functions-audit
  // MISRA justification: Audit result only: the class declares no special members of the listed kind, so the
  // compiler provides them implicitly and consistently (rule of zero). CodeQL cannot analyse them because
  // implicit members that are never odr-used are not in its database.
  // codeql::misra_deviation_next_line(DEV-020.24)
  struct [[nodiscard]] string_warning_sink
  {
      void* context = nullptr;
      // MISRA rule: RULE-6-9-1 cpp/misra/type-aliases-declaration
      // MISRA justification: The declaration and the definition use the same alias (status_result for
      // result<void>, or the same callback alias). There is only one alias declaration; the tool compares the
      // alias across translation units and reports it as different.
      // codeql::misra_deviation_next_line(DEV-013.24)
      string_reserve_function reserve = nullptr;
      string_warning_function record = nullptr;
  };

  /**
   * @brief Own one decoded string token and its source metadata.
   * @par Requirements
   * P021; J5-014; J5-015; J5-016; J5-017; J5-018; J5-041.
   * @note value owns its decoded units independently of caller input.
   * Its storage provider state must outlive the owned value.
   * byte_offset and byte_length include both source quotation marks.
   * Warning spans refer to original input byte positions.
   * warning_count counts all raw separator warnings.
   * first_warning is present exactly when warning_count is nonzero.
   * Warning metadata is retained even when callbacks are disabled.
   */
  // MISRA rule: RULE-15-0-1 cpp/misra/improperly-provided-special-member-functions-audit
  // MISRA justification: Audit result only: the class declares no special members of the listed kind, so the
  // compiler provides them implicitly and consistently (rule of zero). CodeQL cannot analyse them because
  // implicit members that are never odr-used are not in its database.
  // codeql::misra_deviation_next_line(DEV-020.23)
  struct [[nodiscard]] string_token
  {
      decoded_string value{};
      std::size_t byte_offset{};
      std::size_t byte_length{};
      std::size_t warning_count{};
      std::optional<string_warning> first_warning{};
  };

  /**
   * @brief Describe one validated quoted string without owning its decoded units.
   * @par Requirements
   * P021; J5-017; J5-046; J5-047.
   * @note byte_offset and byte_length include both source quotation marks.
   * warning_count counts all raw separator warnings.
   * first_warning is present exactly when warning_count is nonzero.
   * excess_warning is the warning at zero-based index warning_allowance, present exactly
   * when warning_count exceeds the allowance passed to measure_string (issue #125).
   * Owns nothing, so it can be produced and discarded without a storage provider.
   */
  // MISRA rule: RULE-15-0-1 cpp/misra/improperly-provided-special-member-functions-audit
  // MISRA justification: Audit result only: the class declares no special members of the listed kind, so the
  // compiler provides them implicitly and consistently (rule of zero). CodeQL cannot analyse them because
  // implicit members that are never odr-used are not in its database.
  // codeql::misra_deviation_next_line(DEV-020.22)
  struct [[nodiscard]] string_measure
  {
      std::size_t units{};
      std::size_t byte_offset{};
      std::size_t byte_length{};
      std::size_t warning_count{};
      std::optional<string_warning> first_warning{};
      std::optional<string_warning> excess_warning{};
  };
} // namespace adaptive_json5

#endif /* ADAPTIVE_JSON5_INTERNAL_LEXER_STRING_STRING_TOKEN_HPP_ */
