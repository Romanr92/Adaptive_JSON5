// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 Razvan-Stefan Roman
#ifndef ADAPTIVE_JSON5_INTERNAL_PARSER_PARSER_STACK_HPP_
#define ADAPTIVE_JSON5_INTERNAL_PARSER_PARSER_STACK_HPP_

#include "adaptive_json5/memory/owned_block.hpp"
#include "adaptive_json5/memory/storage.hpp"
#include "adaptive_json5/result.hpp"
#include "memory/work_budget.hpp"
#include "parser/parser_frame.hpp"

#include <cstddef>
#include <type_traits>

namespace adaptive_json5
{
  namespace detail
  {
    /**
     * @brief Own a bounded stack of open-container frames.
     * @par Requirements
     * P033; J5-003; J5-046; J5-048; J5-049.
     * @note Provider state must outlive this stack.
     * Use accounted callbacks to include frame storage in owned-byte accounting.
     * The caller separately reserves and releases resource-budget depth.
     * Storage is reserved once with reserve_exact() and never grows (ADR 0003, decision 7).
     * Cleanup is iterative and requires no allocation or work charge.
     */
    class [[nodiscard]] parser_stack
    {
      private:
        static_assert(std::is_nothrow_move_constructible_v<parser_frame>);
        static_assert(std::is_nothrow_destructible_v<parser_frame>);

        storage_callbacks m_provider;
        owned_block m_storage{};
        std::size_t m_size{};
        std::size_t m_capacity{};
        std::size_t m_max_frames;

        /**
         * @brief Address raw storage for one frame.
         * @par Requirements
         * P033; J5-046.
         * @note Private callers supply an index below allocated capacity.
         * No frame lifetime is assumed at this address.
         * @par ID SWU-PARSER-028
         */
        [[nodiscard]] static void* slot_address(const owned_block& storage, std::size_t index) noexcept;

        /**
         * @brief Access an already constructed frame.
         * @par Requirements
         * P033; J5-040.
         * @note Private callers supply an index below m_size.
         * @par ID SWU-PARSER-029
         */
        [[nodiscard]] parser_frame* live_frame(std::size_t index) noexcept;

        /**
         * @brief Access an already constructed frame without mutation.
         * @par Requirements
         * P033; J5-040.
         * @note Private callers supply an index below m_size.
         * @par ID SWU-PARSER-030
         */
        [[nodiscard]] const parser_frame* live_frame(std::size_t index) const noexcept;

      public:
        /**
         * @brief Construct an empty stack with an explicit frame limit.
         * @par Requirements
         * P033; J5-046; J5-048.
         * @note Construction allocates nothing. Zero permits no frames.
         * @par ID SWU-PARSER-032
         */
        parser_stack(const storage_callbacks& provider, std::size_t max_frames) noexcept;

        /**
         * @brief Destroy live frames before releasing their raw storage.
         * @par Requirements
         * P033; J5-040; J5-048.
         * @note Cleanup is iterative and does not charge work.
         * @par ID SWU-PARSER-033
         */
        ~parser_stack() noexcept;

        /**
         * @brief Copying is not allowed.
         * @par Requirements
         * P033; J5-048.
         * @note The stack belongs to one parse operation; its frames own pending names.
         */
        parser_stack(const parser_stack&) = delete;

        /**
         * @brief Copy assignment is not allowed.
         * @par Requirements
         * P033; J5-048.
         * @note Same reason as the copy constructor.
         */
        parser_stack& operator=(const parser_stack&) = delete;

        /**
         * @brief Moving is not allowed.
         * @par Requirements
         * P033; J5-048.
         * @note The stack stays at a stable address for its whole parse operation; callers
         * borrow frames through top().
         */
        parser_stack(parser_stack&&) = delete;

        /**
         * @brief Move assignment is not allowed.
         * @par Requirements
         * P033; J5-048.
         * @note Same reason as the move constructor.
         */
        parser_stack& operator=(parser_stack&&) = delete;

        /**
         * @brief Allocate exactly the given number of frames once, before any push.
         * @par Requirements
         * P033; J5-046; J5-048.
         * @param frames Exact number of frames, the pre-pass peak depth.
         * @return Success, resource_limit (depth) above the frame limit, a provider failure, or
         * internal_error when storage was already allocated.
         * @note Zero frames allocate nothing. Charges no work: nothing is relocated
         * (ADR 0003, decision 7). Failure leaves the stack unchanged.
         * @par ID SWU-PARSER-031
         */
        // MISRA rule: RULE-6-9-1 cpp/misra/type-aliases-declaration
        // MISRA justification: The declaration and the definition use the same alias (status_result for
        // result<void>, or the same callback alias). There is only one alias declaration; the tool compares the
        // alias across translation units and reports it as different.
        // codeql::misra_deviation_next_line(DEV-013.41)
        [[nodiscard]] status_result reserve_exact(std::size_t frames) noexcept;

        /**
         * @brief Push an externally held frame after checking limits and storage.
         * @par Requirements
         * P033; J5-046; J5-048; J5-049; J5-051.
         * @note frame must not reside inside this stack.
         * A push beyond the reserve_exact() capacity fails with internal_error and never allocates.
         * Failure preserves frames and the incoming frame.
         * Each push attempt passing the frame limit costs one work unit.
         * Successful work charges are not refunded after later failure.
         * @par ID SWU-PARSER-034
         */
        // MISRA rule: RULE-6-9-1 cpp/misra/type-aliases-declaration
        // MISRA justification: The declaration and the definition use the same alias (status_result for
        // result<void>, or the same callback alias). There is only one alias declaration; the tool compares the
        // alias across translation units and reports it as different.
        // codeql::misra_deviation_next_line(DEV-013.40)
        [[nodiscard]] status_result push(parser_frame&& frame, work_budget& work) noexcept;

        /**
         * @brief Inspect the innermost open container.
         * @par Requirements
         * P033; J5-013.
         * @return Pointer to the top frame, or nullptr when empty.
         * @note Removal or destruction can invalidate the pointer.
         * @par ID SWU-PARSER-035
         */
        [[nodiscard]] parser_frame* top() noexcept;

        /**
         * @brief Inspect the innermost container without mutation.
         * @par Requirements
         * P033; J5-013.
         * @return Pointer to the top frame, or nullptr when empty.
         * @par ID SWU-PARSER-036
         */
        [[nodiscard]] const parser_frame* top() const noexcept;

        /**
         * @brief Remove the innermost frame if present.
         * @par Requirements
         * P033; J5-040; J5-048.
         * @return True when a frame was removed.
         * @note Performs no allocation or work charge.
         * @par ID SWU-PARSER-037
         */
        [[nodiscard]] bool pop() noexcept;

        /**
         * @brief Destroy all frames while retaining reusable raw storage.
         * @par Requirements
         * P033; J5-040; J5-048.
         * @note Also works after work-budget exhaustion.
         * @par ID SWU-PARSER-038
         */
        void clear() noexcept;

        /**
         * @brief Return the number of live frames.
         * @par Requirements
         * P033; J5-048.
         * @par ID SWU-PARSER-039
         */
        [[nodiscard]] std::size_t size() const noexcept;
    };
  } // namespace detail
} // namespace adaptive_json5

#endif /* ADAPTIVE_JSON5_INTERNAL_PARSER_PARSER_STACK_HPP_ */
