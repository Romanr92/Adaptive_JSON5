// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 Razvan-Stefan Roman
#include "adaptive_json5/memory/document_storage_owner.hpp"

#include <utility>

namespace adaptive_json5
{
  namespace detail
  {
    /**
     * @brief Adopt a stable storage block and its destruction operation.
     * @par Requirements
     * J5-040; J5-046.
     * @par ID SWU-MEMORY-027
     */
    document_storage_owner::document_storage_owner(void* block, accounted_storage* accounting,
                                                   void (*release)(void*) noexcept) noexcept
        : m_block(block), m_accounting(accounting), m_release(release)
    {
    }

    /**
     * @brief Destroy the owned control block, if ownership remains.
     * @par Requirements
     * J5-040; J5-051.
     * @par ID SWU-MEMORY-028
     */
    document_storage_owner::~document_storage_owner() noexcept
    {
      if (m_block != nullptr)
      {
        m_release(m_block);
      }
    }

    /**
     * @brief Transfer the pointers and leave the original owner empty.
     * @par Requirements
     * J5-040; J5-051.
     * @par ID SWU-MEMORY-029
     */
    // MISRA rule: RULE-15-0-2 cpp/misra/invalid-signature-for-special-member-function
    // MISRA rule: RULE-18-4-1 cpp/misra/exception-unfriendly-function-must-be-noexcept
    // MISRA justification: The move operation is declared noexcept in both its declaration and its definition.
    // The tool does not see the specifier in the -fno-exceptions analysis build.
    // codeql::misra_deviation_next_line(DEV-021.05)
    document_storage_owner::document_storage_owner(document_storage_owner&& other) noexcept
        : m_block(std::exchange(other.m_block, nullptr)), m_accounting(std::exchange(other.m_accounting, nullptr)),
          m_release(std::exchange(other.m_release, nullptr))
    {
    }

    /**
     * @brief Borrow accounting without changing storage ownership.
     * @par Requirements
     * J5-040; J5-046.
     * @par ID SWU-MEMORY-030
     */
    [[nodiscard]] accounted_storage* document_storage_owner::accounting() const noexcept
    {
      return m_accounting;
    }

  } // namespace detail
} // namespace adaptive_json5
