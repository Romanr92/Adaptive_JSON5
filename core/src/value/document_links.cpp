// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 Razvan-Stefan Roman
#include "value/document_links.hpp"

#include "adaptive_json5/access_error_reason.hpp"
#include "adaptive_json5/error.hpp"
#include "adaptive_json5/input.hpp"
#include "adaptive_json5/resource_limit_reason.hpp"
#include "adaptive_json5/result.hpp"
#include "adaptive_json5/value/decoded_string.hpp"
#include "adaptive_json5/value/document.hpp"
#include "adaptive_json5/value/value_index.hpp"
#include "common/checked_size.hpp"
#include "common/internal_link.hpp"
#include "value/container_links.hpp"
#include "value/record_link.hpp"
#include "value/value_record.hpp"

#include <cstddef>
#include <optional>
#include <utility>
#include <variant>

namespace adaptive_json5
{
  namespace detail
  {
    namespace
    {
      /**
       * @brief Reject attaching a subtree beneath one of its own descendants.
       * @par Requirements
       * P030; J5-039; J5-040.
       * @note Bounded by the stored record count; used only by the public builder path.
       * @note A dangling ancestor link reports internal_error (issue #125).
       * @par ID SWU-VALUE-045
       */
      [[nodiscard]] status_result reject_ancestor_cycle(const value_storage& values, value_index parent,
                                                        value_index child) noexcept
      {
        // attach_child() validated parent and child through at(); ancestor links originate in that same storage.
        // A detached subtree must not be attached beneath one of its own descendants.
        value_index ancestor = parent;
        std::size_t remaining = values.size();

        while (ancestor.is_set())
        {
          if ((remaining == 0) || (ancestor.position() == child.position()))
          {
            return status_result::failure(error::access_failure(access_error_reason::invalid_argument));
          }

          const auto resolved = values.at(ancestor);

          if (!resolved.has_value())
          {
            return status_result::failure(as_internal_fault(*resolved.error_if()));
          }

          ancestor = values.issue((*resolved.value_if())->parent.position());
          --remaining;
        }

        return status_result::success();
      }

      namespace
      {
        /**
         * @brief Select the array elements or object members that will receive the child.
         * @par Requirements
         * P030; P036; J5-030; J5-031; J5-039; J5-040; J5-041.
         * @par ID SWU-VALUE-196
         */
        result<container_links*> child_links(value_record& parent_record, const decoded_string* member_name) noexcept
        {
          // MISRA rule: RULE-0-1-1 cpp/misra/unnecessary-write-to-local-object
          // MISRA justification: Initialized at the declaration so that no path can read an indeterminate value;
          // every path assigns the real value before use. For constants and results, the value is read later in
          // the same function or template instantiation, which the tool does not track.
          // codeql::misra_deviation_next_line(DEV-007.24)
          container_links* links = nullptr;

          if (member_name == nullptr)
          {
            auto* array = std::get_if<array_data>(&parent_record.payload);
            if (array == nullptr)
            {
              return result<container_links*>::failure(error::access_failure(access_error_reason::wrong_type));
            }

            links = &array->elements;
          }
          else
          {
            auto* object = std::get_if<object_data>(&parent_record.payload);
            if (object == nullptr)
            {
              return result<container_links*>::failure(error::access_failure(access_error_reason::wrong_type));
            }

            links = &object->members;
          }
          return result<container_links*>::success(links);
        }

        /**
         * @brief Resolve and validate the current tail before transferring ownership to the parent.
         * @par Requirements
         * P030; P036; J5-030; J5-031; J5-039; J5-040; J5-041.
         * @par ID SWU-VALUE-197
         */
        result<value_record*> find_last_child(value_storage& values, value_index parent,
                                              const container_links& links) noexcept
        {
          value_record* previous_last = nullptr;

          if (links.count == 0)
          {
            if (links.first.is_set() || links.last.is_set())
            {
              return result<value_record*>::failure(error::internal_fault());
            }
          }
          else
          {
            if (!links.first.is_set() || !links.last.is_set())
            {
              return result<value_record*>::failure(error::internal_fault());
            }

            const auto last_result = values.at(values.issue(links.last.position()));

            if (!last_result.has_value())
            {
              return result<value_record*>::failure(as_internal_fault(*last_result.error_if()));
            }

            previous_last = *last_result.value_if();

            // at() validated parent and the last record; its parent link was created within this storage.
            if (!previous_last->parent.is_set() || (previous_last->parent.position() != parent.position()) ||
                previous_last->next_sibling.is_set())
            {
              return result<value_record*>::failure(error::internal_fault());
            }
          }
          return result<value_record*>::success(previous_last);
        }

        /**
         * @brief Transfer the optional name and update both ends of the validated sibling chain.
         * @par Requirements
         * P030; P036; J5-030; J5-031; J5-039; J5-040; J5-041.
         * @par ID SWU-VALUE-198
         */
        void publish_child_links(value_record& child_record, value_record* previous_last, container_links& links,
                                 value_index parent, value_index child, decoded_string* member_name,
                                 std::optional<source_span> name_span, std::size_t count) noexcept
        {
          // All fallible checks precede ownership transfer and relationship change.
          if (member_name != nullptr)
          {
            static_cast<void>(child_record.member_name.emplace(std::move(*member_name)));
            child_record.member_name_source_span = name_span;
          }

          child_record.parent = record_link{parent.position()};

          if (previous_last == nullptr)
          {
            links.first = record_link{child.position()};
          }
          else
          {
            previous_last->next_sibling = record_link{child.position()};
          }

          links.last = record_link{child.position()};
          links.count = count;
        }

        /**
         * @brief Check that optional member-name metadata has a name and fits inside the input.
         * @par Requirements
         * P030; P036; J5-030; J5-031; J5-039; J5-040; J5-041.
         * @par ID SWU-VALUE-199
         */
        status_result validate_member_span(const decoded_string* member_name, std::optional<source_span> name_span,
                                           std::size_t input_size) noexcept
        {
          // Validate source metadata before transferring the name or attaching the child.
          if (name_span.has_value())
          {
            if (member_name == nullptr)
            {
              return status_result::failure(error::access_failure(access_error_reason::invalid_argument));
            }

            const auto span = *name_span;

            // Subtraction avoids overflowing the end of the supplied source range.
            if ((span.byte_offset > input_size) || (span.byte_length > (input_size - span.byte_offset)))
            {
              return status_result::failure(error::access_failure(access_error_reason::invalid_argument));
            }
          }
          return status_result::success();
        }
      } // namespace

      /**
       * @brief Validate and link a child without any ancestor traversal.
       * @par Requirements
       * P030; P036; J5-030; J5-031; J5-039; J5-040; J5-041.
       * @note O(1): every check inspects at most the parent, child and previous last sibling.
       * @note A dangling last link reports internal_error (issue #125).
       * @par ID SWU-VALUE-046
       */
      [[nodiscard]] status_result link_child(value_storage& values, value_index root, value_index parent,
                                             value_index child, decoded_string* member_name,
                                             std::optional<source_span> name_span, std::size_t input_size) noexcept
      {
        const auto metadata = validate_member_span(member_name, name_span, input_size);
        if (!metadata.has_value())
        {
          return status_result::failure(*metadata.error_if());
        }

        const auto parent_result = values.at(parent);

        if (!parent_result.has_value())
        {
          return status_result::failure(*parent_result.error_if());
        }

        const auto child_result = values.at(child);

        if (!child_result.has_value())
        {
          return status_result::failure(*child_result.error_if());
        }

        auto& parent_record = **parent_result.value_if();
        auto& child_record = **child_result.value_if();

        // at() validated parent and child above; root is a link retained by this same storage.
        if ((parent.position() == child.position()) || ((root.is_set()) && (root.position() == child.position())))
        {
          return status_result::failure(error::access_failure(access_error_reason::invalid_argument));
        }

        if (child_record.parent.is_set() || child_record.next_sibling.is_set() ||
            child_record.member_name.has_value() || child_record.member_name_source_span.has_value())
        {
          return status_result::failure(error::access_failure(access_error_reason::invalid_argument));
        }

        const auto selected = child_links(parent_record, member_name);
        if (!selected.has_value())
        {
          return status_result::failure(*selected.error_if());
        }
        auto* links = *selected.value_if();

        const auto new_count = checked_add(links->count, static_cast<std::size_t>(1U), resource_limit_reason::nodes);

        if (!new_count.has_value())
        {
          return status_result::failure(*new_count.error_if());
        }

        const auto last = find_last_child(values, parent, *links);
        if (!last.has_value())
        {
          return status_result::failure(*last.error_if());
        }
        auto* previous_last = *last.value_if();

        publish_child_links(child_record, previous_last, *links, parent, child, member_name, name_span,
                            *new_count.value_if());
        return status_result::success();
      }
    } // namespace
    /**
     * @brief Attach a detached child at the end of an ordered container.
     * @par Requirements
     * P030; P036; J5-032; J5-041; J5-030; J5-031; J5-039; J5-040.
     * @param values Storage belonging to one document.
     * @param root Current document root, possibly unset.
     * @param parent Index of the destination array or object.
     * @param child Index of a detached value or detached subtree.
     * @param member_name External owned name for an object, or nullptr for an array.
     * @param name_span Optional original member-name token range.
     * @param input_size Original input size used to validate name_span.
     * @return Success or an explicit relationship/access error.
     * @note Supplied indices must belong to values; at() validates owner identity before record access.
     * Existing relationships must have been created through validated document operations.
     * Rejects an existing parent, root reuse, self-attachment and ancestor cycles.
     * Object names are preserved exactly, including empty and repeated names.
     * Failure leaves relationships and the supplied name unchanged.
     * Success transfers the supplied name, if present.
     * Performs no allocation or recursive traversal.
     * Ancestor inspection is bounded by the stored record count; used by the public builder.
     * A supplied name span requires member_name and must fit input_size.
     * Success stores the optional name span together with the transferred name.
     * Failure also preserves existing child metadata.
     * @par ID SWU-VALUE-047
     */
    status_result attach_child(value_storage& values, value_index root, value_index parent, value_index child,
                               decoded_string* member_name, std::optional<source_span> name_span,
                               std::size_t input_size) noexcept
    {
      const auto parent_record = values.at(parent);
      if (!parent_record.has_value())
      {
        return status_result::failure(*parent_record.error_if());
      }

      const auto child_record = values.at(child);
      if (!child_record.has_value())
      {
        return status_result::failure(*child_record.error_if());
      }

      // Internal subtree attachment validates ownership above before checking ancestor cycles.
      const auto acyclic = reject_ancestor_cycle(values, parent, child);

      if (!acyclic.has_value())
      {
        return acyclic;
      }

      return link_child(values, root, parent, child, member_name, name_span, input_size);
    }

    /**
     * @brief Attach a detached child to a parent that is itself detached, without ancestor traversal.
     * @par Requirements
     * P033; P034; P035; P036; J5-030; J5-031; J5-039; J5-040; J5-041; J5-048.
     * @param values Storage belonging to one document.
     * @param root Current document root, possibly unset.
     * @param parent Index of a detached destination array or object.
     * @param child Index of a detached value or detached subtree.
     * @param member_name External owned name for an object, or nullptr for an array.
     * @param name_span Optional original member-name token range.
     * @param input_size Original input size used to validate name_span.
     * @return Success or an explicit relationship/access error.
     * @note Rejects an attached parent: a parent without ancestors makes cycles impossible.
     * O(1) and loop-free; otherwise identical to attach_child, including atomic failure.
     * Used by the parser, whose open containers stay detached until they close.
     * @note The parser is the only caller, so every access failure, including an unresolvable index, a
     * rejected child or an out-of-input span, reports internal_error (issue #125).
     * @par ID SWU-VALUE-048
     */
    status_result attach_to_detached_parent(value_storage& values, value_index root, value_index parent,
                                            value_index child, decoded_string* member_name,
                                            std::optional<source_span> name_span, std::size_t input_size) noexcept
    {
      const auto parent_result = values.at(parent);

      if (!parent_result.has_value())
      {
        return status_result::failure(as_internal_fault(*parent_result.error_if()));
      }

      // A parent without a parent has no ancestors, so no cycle is possible and no walk is needed.
      if ((*parent_result.value_if())->parent.is_set())
      {
        return status_result::failure(error::internal_fault());
      }

      const auto linked = link_child(values, root, parent, child, member_name, name_span, input_size);

      if (!linked.has_value())
      {
        // The parser is the only caller, so a rejected child or span means the parser is wrong.
        return status_result::failure(as_internal_fault(*linked.error_if()));
      }

      return linked;
    }

  } // namespace detail
} // namespace adaptive_json5
