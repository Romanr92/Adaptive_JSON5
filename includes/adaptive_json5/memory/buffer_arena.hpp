// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 Razvan-Stefan Roman
#ifndef ADAPTIVE_JSON5_MEMORY_BUFFER_ARENA_HPP_
#define ADAPTIVE_JSON5_MEMORY_BUFFER_ARENA_HPP_

#include "adaptive_json5/memory/storage.hpp"
#include "adaptive_json5/result.hpp"

#include <cstddef>

namespace adaptive_json5
{
  /**
   * @brief Provide fallible storage from one caller-supplied byte buffer.
   * @par Requirements
   * P003; J5-046; J5-051; J5-101.
   * @note Allocates by advancing through the buffer and uses no heap or global state.
   * Releasing the most recent allocation returns its bytes at once (last in, first out),
   * so scoped temporary storage such as numeric scratch does not use up the buffer.
   * Other released blocks are reused only once every allocation has been released, which
   * resets the arena to the start of the buffer. Alignment padding before a returned
   * block stays used until that reset.
   * A request that does not fit reports allocation_failure and changes nothing.
   * The buffer and this object must outlive every allocation. This object's address is
   * the callbacks' context, so it must not move while allocations exist.
   * Combine with accounted_storage to enforce max_owned_bytes.
   * Not synchronized: use one arena per thread or synchronize externally.
   */
  class [[nodiscard]] buffer_arena
  {
    private:
      std::byte* m_begin;
      std::size_t m_capacity;
      std::size_t m_used{};
      std::size_t m_live{};

      /**
       * @brief Take the next aligned part of the buffer that fits.
       * @par Requirements
       * P003; J5-046.
       * @return Aligned storage, or allocation_failure when the rest of the buffer is too small.
       * @note Called through allocate_block() with nonzero bytes and a validated power-of-two
       * alignment. Failure changes nothing.
       * @par ID SWU-MEMORY-010
       */
      [[nodiscard]] static result<void*> allocate_callback(void* context, std::size_t bytes,
                                                           std::size_t alignment) noexcept;

      /**
       * @brief Count one release, return the most recent block and reset the arena when none remain.
       * @par Requirements
       * P003; J5-040; J5-051.
       * @note A block that ends at the used mark is returned immediately; other blocks are
       * reused only after the last live allocation is released.
       * A release without a live allocation is ignored.
       * @par ID SWU-MEMORY-011
       */
      static void deallocate_callback(void* context, void* address, std::size_t bytes,
                                      std::size_t /* alignment */) noexcept;

    public:
      /**
       * @brief Use a caller-supplied byte buffer as allocation space.
       * @par Requirements
       * P003; J5-046; J5-101.
       * @param buffer Start of the caller's buffer; it must outlive every allocation.
       * @param size Usable bytes in buffer.
       *
       * @note A null buffer gives an arena with no capacity. Performs no allocation.
       * @par ID SWU-MEMORY-012
       */
      buffer_arena(void* buffer, std::size_t size) noexcept;

      /**
       * @brief End the arena.
       * @par Requirements
       * J5-040.
       * @note Every allocation must already be released; the buffer itself belongs to the caller.
       */
      ~buffer_arena() noexcept = default;

      /**
       * @brief Copying is not allowed.
       * @par Requirements
       * J5-046.
       * @note Two arenas over one buffer would hand out the same memory twice.
       */
      buffer_arena(const buffer_arena&) = delete;

      /**
       * @brief Copy assignment is not allowed.
       * @par Requirements
       * J5-046.
       * @note Same reason as the copy constructor.
       */
      buffer_arena& operator=(const buffer_arena&) = delete;

      /**
       * @brief Moving is not allowed.
       * @par Requirements
       * J5-040; J5-046.
       * @note Allocations keep this object's address as their callback context, so it must
       * stay where it is until every allocation is released.
       */
      buffer_arena(buffer_arena&&) = delete;

      /**
       * @brief Move assignment is not allowed.
       * @par Requirements
       * J5-040; J5-046.
       * @note Same reason as the move constructor.
       */
      buffer_arena& operator=(buffer_arena&&) = delete;

      /**
       * @brief Borrow callbacks that allocate from this arena.
       * @par Requirements
       * P003; J5-046.
       * @return Callbacks whose context is this object.
       * @note Pass them to accounted_storage, or use them directly with allocate_block().
       * @par ID SWU-MEMORY-013
       */
      [[nodiscard]] storage_callbacks callbacks() noexcept;

      /**
       * @brief Report the buffer size this arena allocates from.
       * @par Requirements
       * J5-046.
       * @par ID SWU-MEMORY-014
       */
      [[nodiscard]] std::size_t capacity() const noexcept;

      /**
       * @brief Report the bytes consumed so far, including alignment padding.
       * @par Requirements
       * J5-046.
       * @note Returns to zero when the last live allocation is released.
       * @par ID SWU-MEMORY-015
       */
      [[nodiscard]] std::size_t used() const noexcept;

      /**
       * @brief Report how many allocations have not been released yet.
       * @par Requirements
       * J5-040; J5-046.
       * @par ID SWU-MEMORY-016
       */
      [[nodiscard]] std::size_t live_allocations() const noexcept;
  };
} // namespace adaptive_json5

#endif /* ADAPTIVE_JSON5_MEMORY_BUFFER_ARENA_HPP_ */
