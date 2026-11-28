// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 Razvan-Stefan Roman
#include "adaptive_json5/value/retained_source.hpp"

#include "adaptive_json5/access_error_reason.hpp"
#include "adaptive_json5/error.hpp"
#include "adaptive_json5/input.hpp"
#include "adaptive_json5/memory/owned_block.hpp"
#include "adaptive_json5/memory/storage.hpp"
#include "adaptive_json5/result.hpp"

#include <cstring>
#include <utility>

namespace adaptive_json5
{
  /**
   * @brief Allocate exactly the input size, then copy the bytes.
   * @par Requirements
   * P039; J5-003; J5-041; J5-046.
   * @par ID SWU-VALUE-100
   */
  result<retained_source> retained_source::copy(input_view input, const storage_callbacks& storage) noexcept
  {
    using source_result = result<retained_source>;

    if ((input.data == nullptr) && (input.size != 0))
    {
      return source_result::failure(error::access_failure(access_error_reason::invalid_argument));
    }

    retained_source retained{};

    // Empty input has nothing to keep, so it makes no provider call.
    if (input.size == 0)
    {
      return source_result::success(std::move(retained));
    }

    auto allocation = allocate_block(storage, input.size, alignof(char));

    if (!allocation.has_value())
    {
      return source_result::failure(*allocation.error_if());
    }

    // MISRA rule: RULE-24-5-2 cpp/misra/no-memory-functions-from-c-string
    // MISRA justification: std::memcpy copies bytes between non-overlapping buffers whose sizes were checked
    // when the storage was allocated. In C++17 this is the defined way to copy a trivially copyable object
    // representation to or from untyped storage without alignment or aliasing assumptions.
    // codeql::misra_deviation_next_line(DEV-023.06)
    static_cast<void>(std::memcpy(allocation.value_if()->data(), input.data, input.size));
    // MISRA rule: RULE-28-6-3 cpp/misra/object-used-while-in-potentially-moved-from-state
    // MISRA justification: The object is moved exactly once in this expression and is not read again
    // afterwards; the reported accesses are the operand expressions that form this same move (for example
    // value_if() on a result that still holds its value).
    // codeql::misra_deviation_next_line(DEV-024.11)
    retained.m_bytes = std::move(*allocation.value_if());

    return source_result::success(std::move(retained));
  }

  /**
   * @brief An owned block without data means nothing was retained.
   * @par Requirements
   * P039; J5-041.
   * @par ID SWU-VALUE-101
   */
  bool retained_source::is_retained() const noexcept
  {
    return m_bytes.data() != nullptr;
  }

  /**
   * @brief Expose the owned bytes as a borrowed view.
   * @par Requirements
   * P039; J5-041; J5-044.
   * @par ID SWU-VALUE-102
   */
  input_view retained_source::text() const noexcept
  {
    // MISRA rule: RULE-8-2-6 cpp/misra/int-to-pointer-cast-prohibited
    // MISRA justification: The block holds the retained copy of the caller's char input (J5-041).
    // Return a char view bounded by the size of that copy.
    // codeql::misra_deviation_next_line(DEV-002.19)
    return input_view{static_cast<const char*>(m_bytes.data()), m_bytes.size()};
  }
} // namespace adaptive_json5
