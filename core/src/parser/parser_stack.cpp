// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 Razvan-Stefan Roman
#include "parser/parser_stack.hpp"

#include "adaptive_json5/error.hpp"
#include "adaptive_json5/memory/owned_block.hpp"
#include "adaptive_json5/memory/storage.hpp"
#include "adaptive_json5/resource_limit_reason.hpp"
#include "adaptive_json5/result.hpp"
#include "memory/work_budget.hpp"
#include "parser/parser_frame.hpp"

#include <cstddef>
#include <new>
#include <utility>

namespace adaptive_json5
{
  namespace detail
  {
    /**
     * @brief Address raw storage for one frame.
     * @par Requirements
     * P033; J5-046.
     * @note Private callers supply an index below allocated capacity.
     * No frame lifetime is assumed at this address.
     * @par ID SWU-PARSER-028
     */
    void* parser_stack::slot_address(const owned_block& storage, std::size_t index) noexcept
    {
      // MISRA rule: RULE-8-2-6 cpp/misra/int-to-pointer-cast-prohibited
      // MISRA justification: Compute the frame slot as a byte offset inside the allocated block so this
      // helper also works before a frame's lifetime has started.
      // codeql::misra_deviation_next_line(DEV-002.09)
      auto* bytes = static_cast<std::byte*>(storage.data());
      // MISRA rule: RULE-8-20-1 cpp/misra/unsigned-operation-with-constant-operands-wraps
      // MISRA justification: index is below the slot count of the block, and the block size (count * sizeof)
      // was computed with checked_multiply when it was allocated, so this product fits std::size_t.
      // codeql::misra_deviation_next_line(DEV-004.98)
      const std::size_t offset = index * sizeof(parser_frame);
      return bytes + offset;
    }

    /**
     * @brief Access an already constructed frame.
     * @par Requirements
     * P033; J5-040.
     * @note Private callers supply an index below m_size.
     * @par ID SWU-PARSER-029
     */
    parser_frame* parser_stack::live_frame(std::size_t index) noexcept
    {
      // MISRA rule: RULE-8-2-6 cpp/misra/int-to-pointer-cast-prohibited
      // MISRA justification: The caller supplies a slot that contains a live frame. Launder the typed
      // pointer to access the current frame even when the slot has been reused.
      // codeql::misra_deviation_next_line(DEV-002.10)
      return std::launder(static_cast<parser_frame*>(slot_address(m_storage, index)));
    }

    /**
     * @brief Access an already constructed frame without mutation.
     * @par Requirements
     * P033; J5-040.
     * @note Private callers supply an index below m_size.
     * @par ID SWU-PARSER-030
     */
    const parser_frame* parser_stack::live_frame(std::size_t index) const noexcept
    {
      // MISRA rule: RULE-8-2-6 cpp/misra/int-to-pointer-cast-prohibited
      // MISRA justification: The caller supplies a slot that contains a live frame. Launder the typed
      // pointer for read-only access to the current frame in the slot.
      // codeql::misra_deviation_next_line(DEV-002.11)
      return std::launder(static_cast<const parser_frame*>(slot_address(m_storage, index)));
    }

    /**
     * @brief Allocate exactly the given number of frames once, before any push.
     * @par Requirements
     * P033; J5-046; J5-048.
     * @param frames Exact number of frames, the pre-pass peak depth.
     * @return Success, resource_limit (depth), a provider failure, or internal_error when already reserved.
     * @note Failure leaves the stack unchanged.
     * @par ID SWU-PARSER-031
     */
    // MISRA rule: RULE-6-9-1 cpp/misra/type-aliases-declaration
    // MISRA justification: The declaration and the definition use the same alias (status_result for
    // result<void>, or the same callback alias). There is only one alias declaration; the tool compares the
    // alias across translation units and reports it as different.
    // codeql::misra_deviation_next_line(DEV-013.38)
    status_result parser_stack::reserve_exact(std::size_t frames) noexcept
    {
      // One reservation, made while empty, so nothing ever needs relocating.
      if ((m_capacity != 0) || (m_size != 0))
      {
        return status_result::failure(error::internal_fault());
      }

      if (frames > m_max_frames)
      {
        return status_result::failure(error::limit_without_location(resource_limit_reason::depth));
      }

      if (frames == 0)
      {
        return status_result::success();
      }

      auto allocation = allocate_array(m_provider, frames, sizeof(parser_frame), alignof(parser_frame));

      if (!allocation.has_value())
      {
        return status_result::failure(*allocation.error_if());
      }

      // MISRA rule: RULE-28-6-3 cpp/misra/object-used-while-in-potentially-moved-from-state
      // MISRA justification: The object is moved exactly once in this expression and is not read again
      // afterwards; the reported accesses are the operand expressions that form this same move (for example
      // value_if() on a result that still holds its value).
      // codeql::misra_deviation_next_line(DEV-024.16)
      m_storage = std::move(*allocation.value_if());
      m_capacity = frames;

      return status_result::success();
    }

    /**
     * @brief Construct an empty stack with an explicit frame limit.
     * @par Requirements
     * P033; J5-046; J5-048.
     * @note Construction allocates nothing. Zero permits no frames.
     * @par ID SWU-PARSER-032
     */
    parser_stack::parser_stack(const storage_callbacks& provider, std::size_t max_frames) noexcept
        : m_provider(provider), m_max_frames(max_frames)
    {
    }

    /**
     * @brief Destroy live frames before releasing their raw storage.
     * @par Requirements
     * P033; J5-040; J5-048.
     * @note Cleanup is iterative and does not charge work.
     * @par ID SWU-PARSER-033
     */
    parser_stack::~parser_stack() noexcept
    {
      clear();
    }

    /**
     * @brief Push an externally held frame after checking limits and storage.
     * @par Requirements
     * P033; J5-046; J5-048; J5-049; J5-051.
     * @note frame must not reside inside this stack.
     * Failure preserves frames and the incoming frame.
     * Each push attempt passing the frame limit costs one work unit.
     * Successful work charges are not refunded after later failure.
     * @par ID SWU-PARSER-034
     */
    // MISRA rule: RULE-6-9-1 cpp/misra/type-aliases-declaration
    // MISRA justification: The declaration and the definition use the same alias (status_result for
    // result<void>, or the same callback alias). There is only one alias declaration; the tool compares the
    // alias across translation units and reports it as different.
    // codeql::misra_deviation_next_line(DEV-013.37)
    status_result parser_stack::push(parser_frame&& frame, work_budget& work) noexcept
    {
      if (m_size >= m_max_frames)
      {
        return status_result::failure(error::limit_without_location(resource_limit_reason::depth));
      }

      const auto charged = work.charge(1);

      if (!charged.has_value())
      {
        return status_result::failure(*charged.error_if());
      }

      // Frames are reserved once from the pre-pass peak depth, so needing more means the passes disagree.
      if (m_size >= m_capacity)
      {
        return status_result::failure(error::internal_fault());
      }

      // MISRA rule: RULE-21-6-3 cpp/misra/advanced-memory-management-used
      // MISRA justification: Start the frame's lifetime in the accounted block after checking slot capacity.
      // codeql::misra_deviation_next_line(DEV-001.03)
      ::new (slot_address(m_storage, m_size)) parser_frame(std::move(frame));
      // MISRA rule: RULE-8-20-1 cpp/misra/unsigned-operation-with-constant-operands-wraps
      // MISRA justification: push() checked m_size against the reserved capacity, so the increment stays within
      // it.
      // codeql::misra_deviation_next_line(DEV-004.97)
      ++m_size;

      return status_result::success();
    }

    /**
     * @brief Inspect the innermost open container.
     * @par Requirements
     * P033; J5-013.
     * @return Pointer to the top frame, or nullptr when empty.
     * @note Growth, removal or destruction can invalidate the pointer.
     * @par ID SWU-PARSER-035
     */
    parser_frame* parser_stack::top() noexcept
    {
      // MISRA rule: RULE-8-20-1 cpp/misra/unsigned-operation-with-constant-operands-wraps
      // MISRA justification: The condition handles m_size == 0 first, so m_size - 1 is the last frame's index.
      // codeql::misra_deviation_next_line(DEV-004.96)
      return (m_size == 0) ? nullptr : live_frame(m_size - 1);
    }

    /**
     * @brief Inspect the innermost container without mutation.
     * @par Requirements
     * P033; J5-013.
     * @return Pointer to the top frame, or nullptr when empty.
     * @par ID SWU-PARSER-036
     */
    const parser_frame* parser_stack::top() const noexcept
    {
      // MISRA rule: RULE-8-20-1 cpp/misra/unsigned-operation-with-constant-operands-wraps
      // MISRA justification: The condition handles m_size == 0 first, so m_size - 1 is the last frame's index.
      // codeql::misra_deviation_next_line(DEV-004.95)
      return (m_size == 0) ? nullptr : live_frame(m_size - 1);
    }

    /**
     * @brief Remove the innermost frame if present.
     * @par Requirements
     * P033; J5-040; J5-048.
     * @return True when a frame was removed.
     * @note Performs no allocation or work charge.
     * @par ID SWU-PARSER-037
     */
    bool parser_stack::pop() noexcept
    {
      if (m_size == 0)
      {
        return false;
      }

      // MISRA rule: RULE-8-20-1 cpp/misra/unsigned-operation-with-constant-operands-wraps
      // MISRA justification: The check above returns when the stack is empty, so m_size is at least one.
      // codeql::misra_deviation_next_line(DEV-004.94)
      --m_size;
      // MISRA rule: RULE-21-6-3 cpp/misra/advanced-memory-management-used
      // MISRA justification: End the removed frame's lifetime while keeping its slot available for reuse.
      // The next push constructs a new frame before the slot is read again.
      // codeql::misra_deviation_next_line(DEV-001.04)
      live_frame(m_size)->~parser_frame();
      return true;
    }

    /**
     * @brief Destroy all frames while retaining reusable raw storage.
     * @par Requirements
     * P033; J5-040; J5-048.
     * @note Also works after work-budget exhaustion.
     * @par ID SWU-PARSER-038
     */
    void parser_stack::clear() noexcept
    {
      // pop() reports false once no frame is left.
      bool removed = pop();

      while (removed)
      {
        removed = pop();
      }
    }

    /**
     * @brief Return the number of live frames.
     * @par Requirements
     * P033; J5-048.
     * @par ID SWU-PARSER-039
     */
    std::size_t parser_stack::size() const noexcept
    {
      return m_size;
    }
  } // namespace detail
} // namespace adaptive_json5
