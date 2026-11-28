// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 Razvan-Stefan Roman
#ifndef ADAPTIVE_JSON5_PARSER_HPP_
#define ADAPTIVE_JSON5_PARSER_HPP_

#include "adaptive_json5/input.hpp"
#include "adaptive_json5/memory/accounted_storage.hpp"
#include "adaptive_json5/options.hpp"
#include "adaptive_json5/result.hpp"
#include "adaptive_json5/value/document.hpp"
#include "adaptive_json5/value/retained_source.hpp"
#include "adaptive_json5/value/warning_list.hpp"

namespace adaptive_json5
{
  /**
   * @brief Own a successfully parsed complete document and all of its warnings.
   * @par Requirements
   * P037; P039; J5-017; J5-026; J5-040; J5-041; J5-051.
   * @note values has an established root.
   * warnings holds every warning in source order; each one consumed a max_diagnostics entry.
   * The input bytes need not remain alive after parsing succeeds.
   * The originating accounting object and its provider must outlive values and warnings.
   * source holds a copy of the input only when parse_options::source_text requests it.
   */
  // MISRA rule: RULE-15-0-1 cpp/misra/improperly-provided-special-member-functions-audit
  // MISRA justification: Audit result only: the class declares no special members of the listed kind, so the
  // compiler provides them implicitly and consistently (rule of zero). CodeQL cannot analyse them because
  // implicit members that are never odr-used are not in its database.
  // codeql::misra_deviation_next_line(DEV-020.35)
  struct [[nodiscard]] parsed_document
  {
      document values;
      warning_list warnings;
      retained_source source;
  };

  /**
   * @brief Parse exactly one root value surrounded by mode-valid trivia.
   * @par Requirements
   * P037; P039; J5-026; J5-040; J5-041; J5-047; J5-049; J5-051.
   * @param input Borrowed bytes, alive and unchanged throughout this call.
   * @param options Syntax, duplicate policy and resource limits.
   * @param accounting Caller-owned storage accounting at a stable address.
   * @return Owned complete document or an explicit failure.
   * @note Rejects empty input, trivia-only input and trailing nontrivia.
   * Any admitted value type may be the root.
   * accounting.byte_limit() must equal options.limits.max_owned_bytes.
   * accounting and its provider must outlive the returned document.
   * Existing allocations through accounting share its byte ceiling.
   * Failure publishes no document and releases this call's allocations.
   * Each call uses fresh parsing state; accounting remains reusable.
   * Every warning is retained; more warnings than max_diagnostics fail with resource_limit.
   * Retained source text is copied only after the complete input is accepted;
   * a failed copy publishes no document.
   * No caller warning callbacks are invoked.
   * Limits, failure/retry behavior and memory sizing: docs/memory-and-limits.md.
   * Thread safety: uses no global mutable state, so concurrent calls are safe when each
   * uses its own accounting object. input and options are only read and may be shared.
   * An accounting object or provider shared between threads needs caller synchronization.
   * @par ID SWU-PARSER-001
   */
  [[nodiscard]] result<parsed_document> parse_document(input_view input, const parse_options& options,
                                                       accounted_storage& accounting) noexcept;
} // namespace adaptive_json5

#endif /* ADAPTIVE_JSON5_PARSER_HPP_ */
