// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 Razvan-Stefan Roman
#include "adaptive_json5/value/value_view.hpp"

#include "adaptive_json5/access_error_reason.hpp"
#include "adaptive_json5/error.hpp"
#include "adaptive_json5/input.hpp"
#include "adaptive_json5/result.hpp"
#include "adaptive_json5/value/decoded_string.hpp"
#include "adaptive_json5/value/document.hpp"
#include "adaptive_json5/value/owned_number.hpp"
#include "adaptive_json5/value/value_index.hpp"
#include "adaptive_json5/value/value_iterator.hpp"
#include "adaptive_json5/value/value_kind.hpp"
#include "common/internal_link.hpp"
#include "value/container_links.hpp"
#include "value/utf8_name_equal.hpp"
#include "value/value_record.hpp"

#include <cstddef>
#include <optional>
#include <variant>

namespace adaptive_json5
{
  /**
   * @brief Resolve the current record through checked storage access.
   * @par Requirements
   * P030; J5-039.
   * @note Reacquires the record instead of retaining a growth-sensitive pointer.
   * @par ID SWU-VALUE-122
   */
  result<const detail::value_record*> value_view::record() const noexcept
  {
    if (m_storage == nullptr)
    {
      return result<const detail::value_record*>::failure(error::access_failure(access_error_reason::invalid_argument));
    }

    return m_storage->at(m_index);
  }

  /**
   * @brief Inspect the payload only when its stored type matches T.
   * @par Requirements
   * P030; J5-028; J5-039.
   * @note Returns a borrowed pointer without numeric or Boolean coercion.
   * @par ID SWU-VALUE-123
   */
  template <typename T>
  result<const T*> value_view::payload_as() const noexcept
  {
    const auto resolved = record();

    if (!resolved.has_value())
    {
      return result<const T*>::failure(*resolved.error_if());
    }

    const auto* payload = std::get_if<T>(&(*resolved.value_if())->payload);
    if (payload == nullptr)
    {
      return result<const T*>::failure(error::access_failure(access_error_reason::wrong_type));
    }

    return result<const T*>::success(payload);
  }

  /**
   * @brief Resolve a direct child by its zero-based source-order position.
   * @par Requirements
   * P030; J5-030; J5-031; J5-039.
   * @param position Direct-child ordinal, not a document record index.
   * @param object True for object members, false for array elements.
   * @note Requires document relationships maintained by validated operations.
   * Traversal is iterative and visits at most position plus one records.
   * P031 adds configurable work accounting.
   * @note A dangling child link reports internal_error (issue #125).
   * @par ID SWU-VALUE-124
   */
  result<value_view> value_view::child_at(std::size_t position, bool object) const noexcept
  {
    const auto resolved = record();
    if (!resolved.has_value())
    {
      return result<value_view>::failure(*resolved.error_if());
    }

    const auto& payload = (*resolved.value_if())->payload;
    // MISRA rule: RULE-0-1-1 cpp/misra/unnecessary-write-to-local-object
    // MISRA justification: Initialized at the declaration so that no path can read an indeterminate value;
    // every path assigns the real value before use. For constants and results, the value is read later in the
    // same function or template instantiation, which the tool does not track.
    // codeql::misra_deviation_next_line(DEV-007.26)
    const container_links* links = nullptr;

    if (object)
    {
      const auto* data = std::get_if<object_data>(&payload);
      if (data == nullptr)
      {
        return result<value_view>::failure(error::access_failure(access_error_reason::wrong_type));
      }

      links = &data->members;
    }
    else
    {
      const auto* data = std::get_if<array_data>(&payload);
      if (data == nullptr)
      {
        return result<value_view>::failure(error::access_failure(access_error_reason::wrong_type));
      }

      links = &data->elements;
    }

    // A count larger than the storage can only come from a corrupted record.
    if (links->count > m_storage->size())
    {
      return result<value_view>::failure(error::internal_fault());
    }

    if (position >= links->count)
    {
      return result<value_view>::failure(error::access_failure(access_error_reason::index_out_of_range));
    }

    value_index current = m_storage->issue(links->first.position());

    // MISRA rule: RULE-9-5-1 cpp/misra/legacy-for-statements-should-be-simple
    // MISRA justification: The loop is simple: one counter declared in the init-statement, compared with a
    // bound that the body does not modify, and changed only in the increment expression. The counter is
    // std::size_t or std::ptrdiff_t, which are integer types; the tool does not resolve the typedef.
    // codeql::misra_deviation_next_line(DEV-017.13)
    for (std::size_t ordinal{}; ordinal <= position; ++ordinal)
    {
      const auto child = m_storage->at(current);

      if (!child.has_value())
      {
        return result<value_view>::failure(detail::as_internal_fault(*child.error_if()));
      }

      const auto& child_record = **child.value_if();

      // record() and at() validated this container and child; the parent link is internal to that storage.
      if (!child_record.parent.is_set() || (child_record.parent.position() != m_index.position()) ||
          (child_record.member_name.has_value() != object))
      {
        return result<value_view>::failure(error::internal_fault());
      }

      if (ordinal == position)
      {
        return result<value_view>::success(value_view{*m_storage, current});
      }

      current = m_storage->issue(child_record.next_sibling.position());
    }

    return result<value_view>::failure(error::internal_fault());
  }

  /**
   * @brief Borrow a storage owner and a document-relative value index.
   * @par Requirements
   * P030; J5-039; J5-040.
   * @note The storage must remain alive at the same address.
   * Construction does not validate the index; accessors perform that check.
   * @par ID SWU-VALUE-125
   */
  value_view::value_view(const detail::value_storage& storage, value_index index) noexcept
      : m_storage(&storage), m_index(index)
  {
  }

  /**
   * @brief Return the stored value type without conversion.
   * @par Requirements
   * P030; J5-028; J5-039.
   * @par ID SWU-VALUE-126
   */
  result<value_kind> value_view::kind() const noexcept
  {
    const auto resolved = record();
    if (!resolved.has_value())
    {
      return result<value_kind>::failure(*resolved.error_if());
    }

    const auto& payload = (*resolved.value_if())->payload;

    if (std::holds_alternative<std::monostate>(payload))
    {
      return result<value_kind>::success(value_kind::null);
    }
    if (std::holds_alternative<bool>(payload))
    {
      return result<value_kind>::success(value_kind::boolean);
    }
    if (std::holds_alternative<decoded_string>(payload))
    {
      return result<value_kind>::success(value_kind::string);
    }
    if (std::holds_alternative<owned_number>(payload))
    {
      return result<value_kind>::success(value_kind::number);
    }
    if (std::holds_alternative<array_data>(payload))
    {
      return result<value_kind>::success(value_kind::array);
    }
    if (std::holds_alternative<object_data>(payload))
    {
      return result<value_kind>::success(value_kind::object);
    }

    return result<value_kind>::failure(error::internal_fault());
  }

  /**
   * @brief Read a Boolean value without accepting numeric substitutes.
   * @par Requirements
   * P030; J5-028; J5-039.
   * @par ID SWU-VALUE-127
   */
  result<bool> value_view::as_boolean() const noexcept
  {
    const auto boolean = payload_as<bool>();

    if (!boolean.has_value())
    {
      return result<bool>::failure(*boolean.error_if());
    }

    return result<bool>::success(**boolean.value_if());
  }

  /**
   * @brief Borrow decoded string content after checking the value type.
   * @par Requirements
   * P030; J5-028; J5-039; J5-040.
   * @note The returned pointer is invalidated by storage growth or destruction.
   * @par ID SWU-VALUE-128
   */
  result<const decoded_string*> value_view::as_string() const noexcept
  {
    return payload_as<decoded_string>();
  }

  /**
   * @brief Borrow an owned number after checking the value type.
   * @par Requirements
   * P030; J5-028; J5-039; J5-040.
   * @note Performs no numeric conversion.
   * The returned pointer is invalidated by storage growth or destruction.
   * @par ID SWU-VALUE-129
   */
  result<const owned_number*> value_view::as_number() const noexcept
  {
    return payload_as<owned_number>();
  }

  /**
   * @brief Copy this value's optional original source range.
   * @par Requirements
   * P032; J5-039; J5-041.
   * @return Stored span, successful nullopt when absent, or an access failure.
   * @note Absence of metadata is distinct from an invalid view.
   * Returned metadata owns no input text and extends no input lifetime.
   * The copied span remains valid independently of record storage.
   * @par ID SWU-VALUE-130
   */
  result<std::optional<adaptive_json5::source_span>> value_view::source_span() const noexcept
  {
    const auto resolved = record();

    if (!resolved.has_value())
    {
      return result<std::optional<adaptive_json5::source_span>>::failure(*resolved.error_if());
    }

    return result<std::optional<adaptive_json5::source_span>>::success((*resolved.value_if())->source_span);
  }

  /**
   * @brief Return the direct element or member count.
   * @par Requirements
   * P030; J5-030; J5-031; J5-039.
   * @note Rejects scalar values rather than treating them as empty containers.
   * @par ID SWU-VALUE-131
   */
  result<std::size_t> value_view::container_size() const noexcept
  {
    const auto resolved = record();

    if (!resolved.has_value())
    {
      return result<std::size_t>::failure(*resolved.error_if());
    }

    const auto& payload = (*resolved.value_if())->payload;

    if (const auto* array = std::get_if<array_data>(&payload); array != nullptr)
    {
      return result<std::size_t>::success(array->elements.count);
    }

    if (const auto* object = std::get_if<object_data>(&payload); object != nullptr)
    {
      return result<std::size_t>::success(object->members.count);
    }

    return result<std::size_t>::failure(error::access_failure(access_error_reason::wrong_type));
  }

  /**
   * @brief Borrow an array element by zero-based source-order position.
   * @par Requirements
   * P030; J5-030; J5-039; J5-040.
   * @note Rejects nonarrays (wrong_type) and out-of-range positions (index_out_of_range).
   * Linear traversal; repeated indexed enumeration has quadratic total cost.
   * @par ID SWU-VALUE-132
   */
  result<value_view> value_view::element_at(std::size_t position) const noexcept
  {
    return child_at(position, false);
  }

  /**
   * @brief Borrow an object member's value by zero-based source-order position.
   * @par Requirements
   * P030; J5-031; J5-039; J5-040.
   * @note Includes every duplicate-name occurrence.
   * Rejects nonobjects (wrong_type) and out-of-range positions (index_out_of_range).
   * Linear traversal; repeated indexed enumeration has quadratic total cost.
   * @par ID SWU-VALUE-133
   */
  result<value_view> value_view::member_at(std::size_t position) const noexcept
  {
    return child_at(position, true);
  }

  /**
   * @brief Borrow the decoded name attached to an object-member value.
   * @par Requirements
   * P030; J5-031; J5-039; J5-040.
   * @note An empty member name succeeds; an absent name is an access error.
   * The returned pointer is invalidated by storage growth or destruction.
   * @par ID SWU-VALUE-134
   */
  result<const decoded_string*> value_view::member_name() const noexcept
  {
    const auto resolved = record();

    if (!resolved.has_value())
    {
      return result<const decoded_string*>::failure(*resolved.error_if());
    }

    const auto& name = (*resolved.value_if())->member_name;
    if (!name.has_value())
    {
      return result<const decoded_string*>::failure(error::access_failure(access_error_reason::wrong_type));
    }

    return result<const decoded_string*>::success(&*name);
  }

  /**
   * @brief Copy an object member name's optional original source range.
   * @par Requirements
   * P036; J5-032; J5-039; J5-041; J5-044.
   * @return Stored span, successful nullopt when metadata is absent,
   * or an access failure when the view is invalid or has no member name.
   * @note An empty decoded member name is valid.
   * Quoted-name spans include their quotation marks.
   * Returned metadata contains no source pointer and performs no allocation.
   * @par ID SWU-VALUE-135
   */
  result<std::optional<adaptive_json5::source_span>> value_view::member_name_source_span() const noexcept
  {
    using span_result = result<std::optional<adaptive_json5::source_span>>;

    const auto resolved = record();

    if (!resolved.has_value())
    {
      return span_result::failure(*resolved.error_if());
    }

    const auto& member = **resolved.value_if();

    // A missing name is invalid access; missing source metadata is permitted.
    if (!member.member_name.has_value())
    {
      return span_result::failure(error::access_failure(access_error_reason::wrong_type));
    }

    return span_result::success(member.member_name_source_span);
  }

  namespace
  {
    /**
     * @brief Check the object member count and endpoints before beginning a name lookup.
     * @par Requirements
     * P030; J5-030; J5-031; J5-033; J5-039; #124.
     * @par ID SWU-VALUE-220
     */
    status_result validate_member_links(const container_links& links, std::size_t storage_size) noexcept
    {
      // A count larger than the storage can only come from a corrupted record.
      if (links.count > storage_size)
      {
        return status_result::failure(error::internal_fault());
      }

      // The start and end of the member list must match the count, as value_iterator::create() checks.
      const bool endpoints_valid = (links.count == 0U) ? (!links.first.is_set() && !links.last.is_set())
                                                       : (links.first.is_set() && links.last.is_set());

      if (!endpoints_valid)
      {
        return status_result::failure(error::internal_fault());
      }
      return status_result::success();
    }

    /**
     * @brief Check parent identity, member-name presence and agreement with the recorded tail.
     * @par Requirements
     * P030; J5-030; J5-031; J5-033; J5-039; #124.
     * @par ID SWU-VALUE-221
     */
    status_result validate_member_record(const detail::value_record& member, value_index parent, value_index current,
                                         const container_links& links, std::size_t ordinal) noexcept
    {
      // record() and at() validated this container and member; its parent link is internal to that storage.
      if ((!member.parent.is_set()) || (member.parent.position() != parent.position()) ||
          (!member.member_name.has_value()))
      {
        return status_result::failure(error::internal_fault());
      }

      // The count and the end of the chain must agree, as value_iterator::next() checks;
      // the last member must also be the one the object records as last.
      // at() validated current above; links.last is retained within the same validated container.
      const bool last_member = ((ordinal + 1U) == links.count);

      if ((last_member == member.next_sibling.is_set()) ||
          (last_member && (current.position() != links.last.position())))
      {
        return status_result::failure(error::internal_fault());
      }
      return status_result::success();
    }
  } // namespace

  /**
   * @brief Find the unique object member with the given UTF-8 name in one pass.
   * @par Requirements
   * P030; J5-030; J5-031; J5-033; J5-039; #124.
   * @note Walks next_sibling once with the parent and name checks of child_at() and the
   * end-of-chain checks of value_iterator, so the cost is linear in the member count instead
   * of quadratic.
   * @note A dangling member link reports internal_error (issue #125).
   * @par ID SWU-VALUE-157
   */
  result<value_view> value_view::find_member(std::string_view name) const noexcept
  {
    const auto resolved = record();

    if (!resolved.has_value())
    {
      return result<value_view>::failure(*resolved.error_if());
    }

    const auto* data = std::get_if<object_data>(&((*resolved.value_if())->payload));

    if (data == nullptr)
    {
      return result<value_view>::failure(error::access_failure(access_error_reason::wrong_type));
    }

    const auto checked = validate_member_links(data->members, m_storage->size());
    if (!checked.has_value())
    {
      return result<value_view>::failure(*checked.error_if());
    }
    const container_links& links = data->members;

    // utf8_name_equal() stops at the first difference, so check the whole name once here.
    const auto valid = detail::validate_utf8_name(name);

    if (!valid.has_value())
    {
      return result<value_view>::failure(*valid.error_if());
    }

    std::optional<value_index> found{};
    value_index current = m_storage->issue(data->members.first.position());

    // Every member is checked, so a name that occurs twice is detected instead of resolved.
    // MISRA rule: RULE-9-5-1 cpp/misra/legacy-for-statements-should-be-simple
    // MISRA justification: The loop is simple: one counter declared in the init-statement, compared with a
    // bound that the body does not modify, and changed only in the increment expression. The counter is
    // std::size_t or std::ptrdiff_t, which are integer types; the tool does not resolve the typedef.
    // codeql::misra_deviation_next_line(DEV-017.12)
    for (std::size_t ordinal{}; ordinal < data->members.count; ++ordinal)
    {
      const auto child = m_storage->at(current);

      if (!child.has_value())
      {
        return result<value_view>::failure(detail::as_internal_fault(*child.error_if()));
      }

      const auto& member = **child.value_if();

      const auto valid_member = validate_member_record(member, m_index, current, links, ordinal);
      if (!valid_member.has_value())
      {
        return result<value_view>::failure(*valid_member.error_if());
      }

      // validate_member_record() rejects a member without a name; a missing one means that invariant broke.
      if (!member.member_name.has_value())
      {
        return result<value_view>::failure(error::internal_fault());
      }

      const auto equal = detail::utf8_name_equal(*member.member_name, name);

      if (!equal.has_value())
      {
        return result<value_view>::failure(*equal.error_if());
      }

      if (*equal.value_if())
      {
        // Preserved duplicates are never resolved silently (J5-031).
        if (found.has_value())
        {
          return result<value_view>::failure(error::access_failure(access_error_reason::duplicate_member));
        }

        found = current;
      }

      current = m_storage->issue(member.next_sibling.position());
    }

    if (!found.has_value())
    {
      return result<value_view>::failure(error::access_failure(access_error_reason::absent_member));
    }

    return result<value_view>::success(value_view{*m_storage, *found});
  }

  /**
   * @brief Return the tagged index retained by this view.
   * @par Requirements
   * P030; J5-039; J5-040.
   * @return Stored index, or invalid_argument for a default view.
   * @note Performs no allocation and does not extend storage lifetime.
   */
  result<value_index> value_view::index() const noexcept
  {
    if (m_storage == nullptr)
    {
      return result<value_index>::failure(error::access_failure(access_error_reason::invalid_argument));
    }

    return result<value_index>::success(m_index);
  }

  /**
   * @brief Begin linear direct-child iteration over this array or object.
   * @par Requirements
   * P030; J5-030; J5-031; J5-039; J5-048; SSR-02; #154.
   * @par ID SWU-VALUE-179
   */
  result<value_iterator> value_view::children() const noexcept
  {
    if (m_storage == nullptr)
    {
      return result<value_iterator>::failure(error::access_failure(access_error_reason::invalid_argument));
    }

    // create() rejects scalars (wrong_type) and damaged child lists (internal_error).
    return value_iterator::create(*m_storage, m_index);
  }
} // namespace adaptive_json5
