// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 Razvan-Stefan Roman
#ifndef ADAPTIVE_JSON5_VALUE_VALUE_ITERATOR_HPP_
#define ADAPTIVE_JSON5_VALUE_VALUE_ITERATOR_HPP_

#include "adaptive_json5/result.hpp"
#include "adaptive_json5/value/value_index.hpp"
#include "adaptive_json5/value/value_view.hpp"

#include <cstddef>
#include <optional>

namespace adaptive_json5
{
  struct container_links;
  namespace detail
  {
    class value_storage;
    struct value_record;
  } // namespace detail
  /**
   * @brief Traverse direct array elements or object members in source order.
   * @par Requirements
   * P030; J5-030; J5-031; J5-039; J5-040.
   * @note Borrows storage without extending its lifetime.
   * Moving or destroying the owning document invalidates this iterator.
   * Do not modify document relationships during iteration.
   * Traversal allocates nothing and follows no nested descendants.
   * A default-constructed iterator is invalid.
   */
  // MISRA rule: RULE-15-0-1 cpp/misra/improperly-provided-special-member-functions-audit
  // MISRA justification: Audit result only: the class declares no special members of the listed kind, so the
  // compiler provides them implicitly and consistently (rule of zero). CodeQL cannot analyse them because
  // implicit members that are never odr-used are not in its database.
  // codeql::misra_deviation_next_line(DEV-020.45)
  class [[nodiscard]] value_iterator
  {
    private:
      const detail::value_storage* m_storage = nullptr;
      value_index m_parent{};
      value_index m_next{};
      std::size_t m_remaining{};
      bool m_object{};

      /**
       * @brief Retain the validated container's direct-child traversal state.
       * @par Requirements
       * P030; J5-030; J5-031; J5-039.
       * @par ID SWU-VALUE-106
       */
      value_iterator(const detail::value_storage& storage, value_index parent, const container_links& links,
                     bool object) noexcept;

    public:
      /**
       * @brief Construct an invalid iterator without borrowing storage.
       * @par Requirements
       * P030; J5-039.
       */
      constexpr value_iterator() noexcept = default;

      /**
       * @brief Begin direct-child iteration over an array or object.
       * @par Requirements
       * P030; J5-030; J5-031; J5-039.
       * @note Rejects scalar values and invalid container indices.
       * Requires relationships maintained by validated document operations.
       * @par ID SWU-VALUE-107
       */
      [[nodiscard]] static result<value_iterator> create(const detail::value_storage& storage,
                                                         value_index parent) noexcept;

      /**
       * @brief Return the next direct child or successful end of iteration.
       * @par Requirements
       * P030; J5-030; J5-031; J5-039; J5-040.
       * @note Failure leaves traversal state unchanged.
       * Repeated calls after completion return successful empty optionals.
       * Each call performs constant work; P031 adds work accounting.
       * @note A dangling sibling link reports internal_error (issue #125).
       * @par ID SWU-VALUE-108
       */
      [[nodiscard]] result<std::optional<value_view>> next() noexcept;
  };
} // namespace adaptive_json5

#endif /* ADAPTIVE_JSON5_VALUE_VALUE_ITERATOR_HPP_ */
