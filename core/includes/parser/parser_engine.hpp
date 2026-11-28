// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 Razvan-Stefan Roman
#ifndef ADAPTIVE_JSON5_INTERNAL_PARSER_PARSER_ENGINE_HPP_
#define ADAPTIVE_JSON5_INTERNAL_PARSER_PARSER_ENGINE_HPP_

#include "adaptive_json5/error.hpp"
#include "adaptive_json5/input.hpp"
#include "adaptive_json5/memory/accounted_storage.hpp"
#include "adaptive_json5/memory/owned_block.hpp"
#include "adaptive_json5/memory/storage.hpp"
#include "adaptive_json5/options.hpp"
#include "adaptive_json5/result.hpp"
#include "adaptive_json5/value/document.hpp"
#include "adaptive_json5/value/string_warning.hpp"
#include "adaptive_json5/value/value_index.hpp"
#include "adaptive_json5/value/warning_list.hpp"
#include "input/cursor.hpp"
#include "lexer/member_name_lexer.hpp"
#include "lexer/scalar_token.hpp"
#include "memory/resource_budget.hpp"
#include "memory/work_budget.hpp"
#include "parser/parser_dispatch.hpp"
#include "parser/parser_frame.hpp"
#include "parser/parser_stack.hpp"

#include <array>
#include <cstddef>

namespace adaptive_json5
{
  namespace detail
  {
    /**
     * @brief Own one completed value tree and its consumed input length.
     * @par Requirements
     * P033; P037; J5-013; J5-026; J5-027; J5-040; J5-041.
     * @note The document has an established root.
     * consumed_bytes includes leading trivia.
     * run() stops immediately after the root without validating remaining input.
     * run_complete() includes trailing trivia and requires complete consumption.
     * warnings holds every retained string and member-name warning in source order.
     * The caller's accounting object and storage provider must outlive values.
     */
    // MISRA rule: RULE-15-0-1 cpp/misra/improperly-provided-special-member-functions-audit
    // MISRA justification: Audit result only: the class declares no special members of the listed kind, so the
    // compiler provides them implicitly and consistently (rule of zero). CodeQL cannot analyse them because
    // implicit members that are never odr-used are not in its database.
    // codeql::misra_deviation_next_line(DEV-020.44)
    struct [[nodiscard]] parsed_value_tree
    {
        document values;
        std::size_t consumed_bytes{};
        warning_list warnings;
    };

    /**
     * @brief Construct a private value tree using iterative container frames.
     * @par Requirements
     * P033; P034; P035; J5-013; J5-027; J5-048.
     * @note Internal operation object; construct a fresh instance for each run.
     * Single use: after any result, construct a new engine to parse again.
     * Resource reservations are not rolled back after failure; the failed state is
     * discarded as a whole and owned storage is released by destructors (ADR 0003, decision 9).
     * Partial documents are never returned after failure.
     * No recursive descent is used.
     */
    // MISRA rule: RULE-15-0-1 cpp/misra/improperly-provided-special-member-functions-audit
    // MISRA justification: Audit result only: the class declares no special members of the listed kind, so the
    // compiler provides them implicitly and consistently (rule of zero). CodeQL cannot analyse them because
    // implicit members that are never odr-used are not in its database.
    // codeql::misra_deviation_next_line(DEV-020.43)
    class [[nodiscard]] parser_engine
    {
      private:
        /**
         * @brief Enter and open a container, restoring the value reservation if construction fails.
         * @par Requirements
         * P033; P034; P035; J5-013; J5-027; J5-028; J5-048.
         * @par ID SWU-PARSER-057
         */
        // MISRA rule: RULE-6-9-1 cpp/misra/type-aliases-declaration
        // MISRA justification: The declaration and the definition use the same alias (status_result for
        // result<void>, or the same callback alias). There is only one alias declaration; the tool compares the
        // alias across translation units and reports it as different.
        // codeql::misra_deviation_next_line(DEV-013.42)
        [[nodiscard]] status_result open_value_container(bool member) noexcept;

        /**
         * @brief Charge construction work, append the scalar and publish its source span and cursor.
         * @par Requirements
         * P033; P034; P035; J5-013; J5-027; J5-028; J5-048.
         * @par ID SWU-PARSER-056
         */
        // MISRA rule: RULE-6-9-1 cpp/misra/type-aliases-declaration
        // MISRA justification: The declaration and the definition use the same alias (status_result for
        // result<void>, or the same callback alias). There is only one alias declaration; the tool compares the
        // alias across translation units and reports it as different.
        // codeql::misra_deviation_next_line(DEV-013.43)
        [[nodiscard]] status_result append_scanned_scalar(scalar_token& token, source_span span) noexcept;

        /**
         * @brief Recognize a scalar within the remaining work budget and account for its decoded string bytes.
         * @par Requirements
         * P033; P034; P035; J5-013; J5-027; J5-028; J5-048.
         * @par ID SWU-PARSER-055
         */
        // MISRA rule: RULE-6-9-1 cpp/misra/type-aliases-declaration
        // MISRA justification: The declaration and the definition use the same alias (status_result for
        // result<void>, or the same callback alias). There is only one alias declaration; the tool compares the
        // alias across translation units and reports it as different.
        // codeql::misra_deviation_next_line(DEV-013.44)
        [[nodiscard]] status_result read_scalar_value() noexcept;

        /**
         * @brief Apply name policies and store the pending name before advancing the input cursor.
         * @par Requirements
         * P033; P035; P036; J5-032; J5-033; J5-049; J5-017; J5-019; J5-020; J5-048.
         * @par ID SWU-PARSER-058
         */
        // MISRA rule: RULE-6-9-1 cpp/misra/type-aliases-declaration
        // MISRA justification: The declaration and the definition use the same alias (status_result for
        // result<void>, or the same callback alias). There is only one alias declaration; the tool compares the
        // alias across translation units and reports it as different.
        // codeql::misra_deviation_next_line(DEV-013.45)
        [[nodiscard]] status_result accept_scanned_name(parser_frame& frame, member_name_token& name,
                                                        std::size_t end) noexcept;

        /**
         * @brief Reserve a nesting level and record its container kind in the counting stack.
         * @par Requirements
         * P033; P034; P035; J5-013; J5-017; J5-027; J5-046; J5-047; J5-048; issue #125.
         * @par ID SWU-PARSER-061
         */
        // MISRA rule: RULE-6-9-1 cpp/misra/type-aliases-declaration
        // MISRA justification: The declaration and the definition use the same alias (status_result for
        // result<void>, or the same callback alias). There is only one alias declaration; the tool compares the
        // alias across translation units and reports it as different.
        // codeql::misra_deviation_next_line(DEV-013.46)
        [[nodiscard]] status_result count_open_container(char opening) noexcept;

        /**
         * @brief Reserve decoded string units and diagnostics or enforce the number spelling limit.
         * @par Requirements
         * P033; P034; P035; J5-013; J5-017; J5-027; J5-046; J5-047; J5-048; issue #125.
         * @par ID SWU-PARSER-060
         */
        // MISRA rule: RULE-6-9-1 cpp/misra/type-aliases-declaration
        // MISRA justification: The declaration and the definition use the same alias (status_result for
        // result<void>, or the same callback alias). There is only one alias declaration; the tool compares the
        // alias across translation units and reports it as different.
        // codeql::misra_deviation_next_line(DEV-013.47)
        [[nodiscard]] status_result reserve_measured_scalar(const scalar_measure& value) noexcept;

        /**
         * @brief Measure the scalar and reserve its resources before completing the counting transition.
         * @par Requirements
         * P033; P034; P035; J5-013; J5-017; J5-027; J5-046; J5-047; J5-048; issue #125.
         * @par ID SWU-PARSER-059
         */
        // MISRA rule: RULE-6-9-1 cpp/misra/type-aliases-declaration
        // MISRA justification: The declaration and the definition use the same alias (status_result for
        // result<void>, or the same callback alias). There is only one alias declaration; the tool compares the
        // alias across translation units and reports it as different.
        // codeql::misra_deviation_next_line(DEV-013.48)
        [[nodiscard]] status_result count_scalar_value() noexcept;
        struct counting_policy;
        struct building_policy;

        /**
         * @brief Charge each dispatch, skip trivia and advance the selected pass until its root is complete.
         * @par Requirements
         * P033; P037; J5-026; J5-046; J5-047; J5-048; J5-049.
         * @par ID SWU-PARSER-067
         */
        template <typename Policy>
        // MISRA rule: RULE-6-9-1 cpp/misra/type-aliases-declaration
        // MISRA justification: The declaration and the definition use the same alias (status_result for
        // result<void>, or the same callback alias). There is only one alias declaration; the tool compares the
        // alias across translation units and reports it as different.
        // codeql::misra_deviation_next_line(DEV-013.49)
        [[nodiscard]] status_result walk_document() noexcept;

        /**
         * @brief Dispatch a selected grammar action to the counting or building policy.
         * @par Requirements
         * P033; P037; J5-026; J5-046; J5-047; J5-048; J5-049.
         * @par ID SWU-PARSER-066
         */
        template <typename Policy>
        // MISRA rule: RULE-6-9-1 cpp/misra/type-aliases-declaration
        // MISRA justification: The declaration and the definition use the same alias (status_result for
        // result<void>, or the same callback alias). There is only one alias declaration; the tool compares the
        // alias across translation units and reports it as different.
        // codeql::misra_deviation_next_line(DEV-013.50)
        [[nodiscard]] status_result apply_action(parser_action action) noexcept;

        /**
         * @brief Consume trailing trivia and require end of input when parsing a complete document.
         * @par Requirements
         * P033; P037; J5-026; J5-046; J5-047; J5-048; J5-049.
         * @par ID SWU-PARSER-068
         */
        // MISRA rule: RULE-6-9-1 cpp/misra/type-aliases-declaration
        // MISRA justification: The declaration and the definition use the same alias (status_result for
        // result<void>, or the same callback alias). There is only one alias declaration; the tool compares the
        // alias across translation units and reports it as different.
        // codeql::misra_deviation_next_line(DEV-013.51)
        [[nodiscard]] status_result finish_input(bool complete) noexcept;
        /**
         * @brief Reserve a value and select the container or scalar action for the current pass.
         * @par Requirements
         * P033; P034; P035; J5-013; J5-027; J5-048.
         * @par ID SWU-PARSER-072
         */
        template <typename Policy>
        // MISRA rule: RULE-6-9-1 cpp/misra/type-aliases-declaration
        // MISRA justification: The declaration and the definition use the same alias (status_result for
        // result<void>, or the same callback alias). There is only one alias declaration; the tool compares the
        // alias across translation units and reports it as different.
        // codeql::misra_deviation_next_line(DEV-013.52)
        [[nodiscard]] status_result walk_value() noexcept;

        /**
         * @brief Validate a colon or comma and advance the common grammar state and cursor together.
         * @par Requirements
         * P033; P034; P035; J5-013; J5-027; J5-048.
         * @par ID SWU-PARSER-073
         */
        // MISRA rule: RULE-6-9-1 cpp/misra/type-aliases-declaration
        // MISRA justification: The declaration and the definition use the same alias (status_result for
        // result<void>, or the same callback alias). There is only one alias declaration; the tool compares the
        // alias across translation units and reports it as different.
        // codeql::misra_deviation_next_line(DEV-013.53)
        [[nodiscard]] status_result advance_separator(parser_state& state, parser_action action) noexcept;

        input_view m_input;
        parse_options m_options;
        storage_callbacks m_storage;
        std::size_t m_owned_byte_limit;

        cursor m_source;
        document m_document;
        resource_budget m_resources;
        work_budget m_work;
        parser_stack m_frames;

        value_index m_root{};
        warning_list m_warnings;

        // Counting pre-pass state (ADR 0003, decision 7). The innermost container keeps its full
        // grammar state; each open level keeps one bit, set for an object (decision 7, D1).
        static constexpr std::size_t c_inline_nesting_bits = 512;
        static constexpr std::size_t c_bits_per_byte = 8;

        // MISRA rule: RULE-5-13-4 cpp/misra/unsigned-integer-literals-not-appropriately-suffixed
        // MISRA justification: Empty-brace value-initialization contains no integer literal. The tool reports
        // the implicit zero of the initialization as an unsuffixed octal literal.
        // codeql::misra_deviation_next_line(DEV-010.15)
        parser_frame m_count_top{};
        std::size_t m_count_depth{};
        bool m_count_root_done{};
        std::array<std::byte, c_inline_nesting_bits / c_bits_per_byte> m_inline_kinds{};
        owned_block m_extra_kinds{};

        /**
         * @brief Address the nesting-kind bits for the current pre-pass.
         * @par Requirements
         * P033; J5-046; J5-048.
         * @note The inline array unless max_depth exceeded it and extra bits were allocated.
         * @par ID SWU-PARSER-017
         */
        [[nodiscard]] std::byte* nesting_kinds() noexcept;

        /**
         * @brief Count one value without building it: reserve its resources and validate it.
         * @par Requirements
         * P033; P034; P035; J5-013; J5-017; J5-027; J5-046; J5-047; J5-048; issue #125.
         * @note Reports the same errors as read_value and allocates nothing (ADR 0003, decision 7).
         * Charges the same scanning work as read_value, but no construction or decode work.
         * Too many warnings report resource_limit (diagnostics) at the first warning that does not fit.
         * @par ID SWU-PARSER-018
         */
        // MISRA rule: RULE-6-9-1 cpp/misra/type-aliases-declaration
        // MISRA justification: The declaration and the definition use the same alias (status_result for
        // result<void>, or the same callback alias). There is only one alias declaration; the tool compares the
        // alias across translation units and reports it as different.
        // codeql::misra_deviation_next_line(DEV-013.36)
        [[nodiscard]] status_result count_value() noexcept;

        /**
         * @brief Count one member name without decoding it.
         * @par Requirements
         * P033; P035; J5-017; J5-019; J5-020; J5-046; J5-047; issue #125.
         * @note Reports the same errors as read_name except duplicate names, which are checked
         * only in the build pass (ADR 0003, decision 7, C1). Allocates nothing.
         * Too many warnings report resource_limit (diagnostics) at the first warning that does not fit.
         * @par ID SWU-PARSER-019
         */
        // MISRA rule: RULE-6-9-1 cpp/misra/type-aliases-declaration
        // MISRA justification: The declaration and the definition use the same alias (status_result for
        // result<void>, or the same callback alias). There is only one alias declaration; the tool compares the
        // alias across translation units and reports it as different.
        // codeql::misra_deviation_next_line(DEV-013.35)
        [[nodiscard]] status_result count_name() noexcept;

        /**
         * @brief Consume a dispatched colon or comma in the pre-pass.
         * @par Requirements
         * P033; P034; P035; J5-013; J5-027.
         * @note Same validation and errors as consume_separator.
         * @par ID SWU-PARSER-020
         */
        // MISRA rule: RULE-6-9-1 cpp/misra/type-aliases-declaration
        // MISRA justification: The declaration and the definition use the same alias (status_result for
        // result<void>, or the same callback alias). There is only one alias declaration; the tool compares the
        // alias across translation units and reports it as different.
        // codeql::misra_deviation_next_line(DEV-013.34)
        [[nodiscard]] status_result count_separator(parser_action action) noexcept;

        /**
         * @brief Close the innermost container in the pre-pass.
         * @par Requirements
         * P033; P034; P035; J5-013; J5-027; J5-048.
         * @note Uses check_container_close, like close_container, so errors are identical.
         * @par ID SWU-PARSER-021
         */
        // MISRA rule: RULE-6-9-1 cpp/misra/type-aliases-declaration
        // MISRA justification: The declaration and the definition use the same alias (status_result for
        // result<void>, or the same callback alias). There is only one alias declaration; the tool compares the
        // alias across translation units and reports it as different.
        // codeql::misra_deviation_next_line(DEV-013.33)
        [[nodiscard]] status_result count_close() noexcept;

        /**
         * @brief Record a completed value in the pre-pass: finish the root or advance the parent.
         * @par Requirements
         * P033; P034; P035; J5-013.
         * @par ID SWU-PARSER-022
         */
        // MISRA rule: RULE-6-9-1 cpp/misra/type-aliases-declaration
        // MISRA justification: The declaration and the definition use the same alias (status_result for
        // result<void>, or the same callback alias). There is only one alias declaration; the tool compares the
        // alias across translation units and reports it as different.
        // codeql::misra_deviation_next_line(DEV-013.32)
        [[nodiscard]] status_result count_completed_value() noexcept;

        /**
         * @brief Run the counting pre-pass over the whole document.
         * @par Requirements
         * P033; P037; J5-026; J5-046; J5-047; J5-048; J5-049.
         * @param complete True to also require complete input consumption, as run_complete does.
         * @return Success with the counts held in m_resources, or the first error.
         * @note Allocates nothing with max_depth up to 512; above that, one block of nesting bits
         * that is released before returning. Leaves m_source where the pre-pass stopped.
         * @par ID SWU-PARSER-023
         */
        // MISRA rule: RULE-6-9-1 cpp/misra/type-aliases-declaration
        // MISRA justification: The declaration and the definition use the same alias (status_result for
        // result<void>, or the same callback alias). There is only one alias declaration; the tool compares the
        // alias across translation units and reports it as different.
        // codeql::misra_deviation_next_line(DEV-013.31)
        [[nodiscard]] status_result count_document(bool complete) noexcept;

        /**
         * @brief Count, reserve exactly, then build one root value.
         * @par Requirements
         * P033; P037; J5-013; J5-026; J5-040; J5-046; J5-048; J5-049.
         * @param complete True to require complete input consumption.
         * @note Shared body of run() and run_complete() (ADR 0003, decision 7).
         * @par ID SWU-PARSER-025
         */
        [[nodiscard]] result<parsed_value_tree> parse(bool complete) noexcept;

        /**
         * @brief Start a container or construct and accept a scalar value.
         * @par Requirements
         * P033; P034; P035; J5-013; J5-027; J5-028; J5-048.
         * @note Reserve node/member resources before construction and depth
         * before growing container frames.
         * Scalar decoding uses the remaining aggregate string allowance.
         * Failure preserves the source cursor but may change private state;
         * the failed engine must be abandoned.
         * Failed container opening releases its matching reservations.
         * Successful work charges are not refunded.
         * @par ID SWU-PARSER-010
         */
        // MISRA rule: RULE-6-9-1 cpp/misra/type-aliases-declaration
        // MISRA justification: The declaration and the definition use the same alias (status_result for
        // result<void>, or the same callback alias). There is only one alias declaration; the tool compares the
        // alias across translation units and reports it as different.
        // codeql::misra_deviation_next_line(DEV-013.30)
        [[nodiscard]] status_result read_value() noexcept;

        /**
         * @brief Decode and retain the innermost object's next member name.
         * @par Requirements
         * P033; P035; P036; J5-032; J5-033; J5-049; J5-017; J5-019; J5-020; J5-048.
         * @note Limits lexical growth to the remaining decoded-unit allowance.
         * Success retains the name and selects object_colon.
         * Retains only the first warning descriptor and counts all warnings.
         * Failure preserves the source cursor and pending name.
         * Earlier budget reservations are not rolled back after later failure;
         * the failed engine must be abandoned.
         * Under reject_duplicates, checks completed members of the same object
         * before committing the name or cursor.
         * Duplicate failures retain both original name-token spans.
         * Preserve-all bypasses duplicate scanning.
         * @par ID SWU-PARSER-011
         */
        // MISRA rule: RULE-6-9-1 cpp/misra/type-aliases-declaration
        // MISRA justification: The declaration and the definition use the same alias (status_result for
        // result<void>, or the same callback alias). There is only one alias declaration; the tool compares the
        // alias across translation units and reports it as different.
        // codeql::misra_deviation_next_line(DEV-013.29)
        [[nodiscard]] status_result read_name() noexcept;

        /**
         * @brief Consume a dispatched colon or comma and update its frame.
         * @par Requirements
         * P033; P034; P035; J5-013; J5-027.
         * @note Validates action, state and punctuation before mutation.
         * Success consumes exactly one byte.
         * Failure preserves the cursor and frame.
         * Dispatch work is charged by run().
         * @par ID SWU-PARSER-012
         */
        // MISRA rule: RULE-6-9-1 cpp/misra/type-aliases-declaration
        // MISRA justification: The declaration and the definition use the same alias (status_result for
        // result<void>, or the same callback alias). There is only one alias declaration; the tool compares the
        // alias across translation units and reports it as different.
        // codeql::misra_deviation_next_line(DEV-013.28)
        [[nodiscard]] status_result consume_separator(parser_action action) noexcept;

        /**
         * @brief Close the innermost container and accept its completed value.
         * @par Requirements
         * P033; P034; P035; J5-013; J5-027; J5-048.
         * @note Successful closure records the span and removes the frame.
         * Releases depth before accepting the completed value.
         * Failure requires abandoning this engine; earlier internal mutations
         * are not rolled back after a later attachment failure.
         * The source cursor is committed only after all steps succeed.
         * @par ID SWU-PARSER-013
         */
        // MISRA rule: RULE-6-9-1 cpp/misra/type-aliases-declaration
        // MISRA justification: The declaration and the definition use the same alias (status_result for
        // result<void>, or the same callback alias). There is only one alias declaration; the tool compares the
        // alias across translation units and reports it as different.
        // codeql::misra_deviation_next_line(DEV-013.27)
        [[nodiscard]] status_result finish_container() noexcept;

        /**
         * @brief Attach a completed value or record the completed root.
         * @par Requirements
         * P033; P034; P035; J5-013; J5-027.
         * @note Reuse attach_parsed_value when a parent frame exists.
         * Otherwise record m_root without publishing the document yet.
         * @par ID SWU-PARSER-014
         */
        // MISRA rule: RULE-6-9-1 cpp/misra/type-aliases-declaration
        // MISRA justification: The declaration and the definition use the same alias (status_result for
        // result<void>, or the same callback alias). There is only one alias declaration; the tool compares the
        // alias across translation units and reports it as different.
        // codeql::misra_deviation_next_line(DEV-013.26)
        [[nodiscard]] status_result accept_completed_value(value_index completed) noexcept;

        // Set by the warning-sink hooks while one value or name is lexed (ADR 0003, decision 10, D).
        bool m_string_reserved{};
        bool m_warning_record_failed{};

        /**
         * @brief Sink reserve hook: reserve units, diagnostics and warning slots for one string.
         * @par Requirements
         * P039; J5-017; J5-041; J5-046; J5-047.
         * @param context The engine.
         * @param units Decoded units of the string.
         * @param warning_count Warnings the decode walk will record.
         * @return Success, or an explicit diagnostic-limit, unit-limit or storage failure.
         * @note Called by consume_string after the string's own allocation, so the order is the
         * one used before: string allocation, units, diagnostics, then warning-table slots.
         * Failure may leave partial reservations; the engine must then be abandoned.
         * @par ID SWU-PARSER-015
         */
        // MISRA rule: RULE-6-9-1 cpp/misra/type-aliases-declaration
        // MISRA justification: The declaration and the definition use the same alias (status_result for
        // result<void>, or the same callback alias). There is only one alias declaration; the tool compares the
        // alias across translation units and reports it as different.
        // codeql::misra_deviation_next_line(DEV-013.25)
        [[nodiscard]] static status_result reserve_string(void* context, std::size_t units,
                                                          std::size_t warning_count) noexcept;

        /**
         * @brief Sink record hook: append one warning into a reserved warning-table slot.
         * @par Requirements
         * P039; J5-017; J5-041.
         * @param context The engine.
         * @param warning Warning found by the decode walk, in source order.
         * @note A failed append means the reservation and the walk disagree; it is reported after
         * lexing as internal_error.
         * @par ID SWU-PARSER-016
         */
        static void record_warning(void* context, const string_warning& warning) noexcept;

        /**
         * @brief Complete a parse failure with the location the engine knows.
         * @par Requirements
         * J5-043; J5-044; J5-047; issue #125.
         * @param failure Failure returned by parse().
         * @return The failure from locate_limit() at the current cursor offset.
         * @note A failed step neither advances the cursor nor changes the budget, so the cursor
         * is at the start of the failing token and the string allowance is the one the lexer saw.
         * @par ID SWU-PARSER-048
         */
        [[nodiscard]] error located_failure(const error& failure) const noexcept;

      public:
        /**
         * @brief Prepare private state without allocating parser storage.
         * @par Requirements
         * P033; J5-040; J5-047; J5-048.
         * @note accounting and its upstream provider must outlive returned data.
         * Input must remain alive and unchanged throughout run().
         * @par ID SWU-PARSER-024
         */
        parser_engine(input_view input, const parse_options& options, accounted_storage& accounting) noexcept;

        /**
         * @brief Construct one root value and return its consumed prefix.
         * @par Requirements
         * P033; P034; P035; J5-013; J5-027; J5-040; J5-048.
         * @note Invoke once on a fresh engine.
         * Single use: after any result, construct a new engine to parse again.
         * Counts in an allocation-free pre-pass, reserves records and frames exactly once,
         * then builds; syntax and limit failures occur before any allocation (ADR 0003, decision 7).
         * This internal operation does not validate trailing input.
         * Every failure requires abandoning this engine instance.
         * Limit failures without a location are reported at the failing token (located_failure()).
         * @par ID SWU-PARSER-026
         */
        [[nodiscard]] result<parsed_value_tree> run() noexcept;

        /**
         * @brief Construct one root and require complete input consumption.
         * @par Requirements
         * P037; J5-026; J5-049; J5-051.
         * @note Invoke once on a fresh engine instead of run().
         * Single use: after any result, construct a new engine to parse again.
         * Admits trailing trivia according to the selected syntax mode.
         * The pre-pass also checks trailing content, so it fails before any allocation.
         * Success sets consumed_bytes to the complete input size.
         * Failure returns no tree; discard this engine instance.
         * Limit failures without a location are reported at the failing token (located_failure()).
         * @par ID SWU-PARSER-027
         */
        [[nodiscard]] result<parsed_value_tree> run_complete() noexcept;
    };
  } // namespace detail
} // namespace adaptive_json5

#endif /* ADAPTIVE_JSON5_INTERNAL_PARSER_PARSER_ENGINE_HPP_ */
