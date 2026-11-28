// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 Razvan-Stefan Roman
#include "../../../tests/shared_infrastructure/document_provider.hpp"
#include "../../../tests/shared_infrastructure/utf16_units.hpp"
#include "adaptive_json5/access_error_reason.hpp"
#include "adaptive_json5/memory/accounted_storage.hpp"
#include "adaptive_json5/options.hpp"
#include "adaptive_json5/parser.hpp"
#include "adaptive_json5/value/decoded_name_equal.hpp"
#include "adaptive_json5/value/document.hpp"
#include "value/document_access.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <gtest/gtest.h>
#include <limits>
#include <optional>
#include <string>
#include <type_traits>
#include <utility>

namespace
{
  using namespace adaptive_json5;
  /* ===================================== Fixtures ===================================== */
  using adaptive_json5_test::document_provider;
  /* =================================== End Fixtures =================================== */
  /* =================================== Test_J5_028 =================================== */
  static_assert(std::is_nothrow_move_constructible_v<document>);
  static_assert(std::is_nothrow_destructible_v<document>);
  static_assert(!std::is_copy_constructible_v<document>);
  static_assert(!std::is_move_assignable_v<document>);
  static_assert(noexcept(std::declval<const document&>().iterate(value_index{})));
  static_assert(noexcept(std::declval<const document&>().lookup_member(value_index{},
                                                                       std::declval<const decoded_string&>())));
  /*
   * Distinct owned value alternatives remain observable.
   * Arrange: Create an empty document.
   * Act: Create and inspect one value.
   * Expect: The exact kind and content are retained.
   */
  TEST(J5_028_Document, ConstructsNull)
  {
    /* Arrange */
    document_provider provider;
    document doc = detail::document_access::create(provider.callbacks(), 8);
    /* Act */
    const auto index = detail::document_access::make_null(doc);
    ASSERT_TRUE(index.has_value());
    const auto view = doc.view(*index.value_if());
    /* Expect */
    ASSERT_TRUE(view.has_value());
    EXPECT_EQ(*view.value_if()->kind().value_if(), value_kind::null);
    EXPECT_EQ(doc.size(), 1u);
  }
  /* ----------------------------------------------------------------------------------- */
  /*
   * Distinct owned value alternatives remain observable.
   * Arrange: Create an empty document.
   * Act: Create and inspect one value.
   * Expect: The exact kind and content are retained.
   */
  TEST(J5_028_Document, ConstructsBoolean)
  {
    /* Arrange */
    document_provider provider;
    document doc = detail::document_access::create(provider.callbacks(), 8);
    /* Act */
    const auto index = detail::document_access::make_boolean(doc, true);
    ASSERT_TRUE(index.has_value());
    const auto view = doc.view(*index.value_if());
    /* Expect */
    ASSERT_TRUE(view.has_value());
    EXPECT_EQ(*view.value_if()->kind().value_if(), value_kind::boolean);
    EXPECT_EQ(doc.size(), 1u);
    EXPECT_TRUE(*view.value_if()->as_boolean().value_if());
  }
  /* ----------------------------------------------------------------------------------- */
  /*
   * Distinct owned value alternatives remain observable.
   * Arrange: Create an empty document.
   * Act: Create and inspect one value.
   * Expect: The exact kind and content are retained.
   */
  TEST(J5_028_Document, ConstructsArray)
  {
    /* Arrange */
    document_provider provider;
    document doc = detail::document_access::create(provider.callbacks(), 8);
    /* Act */
    const auto index = detail::document_access::make_array(doc);
    ASSERT_TRUE(index.has_value());
    const auto view = doc.view(*index.value_if());
    /* Expect */
    ASSERT_TRUE(view.has_value());
    EXPECT_EQ(*view.value_if()->kind().value_if(), value_kind::array);
    EXPECT_EQ(doc.size(), 1u);
    EXPECT_EQ(*view.value_if()->container_size().value_if(), 0u);
  }
  /* ----------------------------------------------------------------------------------- */
  /*
   * Distinct owned value alternatives remain observable.
   * Arrange: Create an empty document.
   * Act: Create and inspect one value.
   * Expect: The exact kind and content are retained.
   */
  TEST(J5_028_Document, ConstructsObject)
  {
    /* Arrange */
    document_provider provider;
    document doc = detail::document_access::create(provider.callbacks(), 8);
    /* Act */
    const auto index = detail::document_access::make_object(doc);
    ASSERT_TRUE(index.has_value());
    const auto view = doc.view(*index.value_if());
    /* Expect */
    ASSERT_TRUE(view.has_value());
    EXPECT_EQ(*view.value_if()->kind().value_if(), value_kind::object);
    EXPECT_EQ(doc.size(), 1u);
    EXPECT_EQ(*view.value_if()->container_size().value_if(), 0u);
  }
  /* ----------------------------------------------------------------------------------- */
  /*
   * Owned scalar payloads survive record growth and input mutation.
   * Arrange: Copy exact UTF-16 and numeric spelling.
   * Act: Transfer both payloads and force storage growth.
   * Expect: Views reacquire records and exact original payloads survive.
   */
  TEST(J5_028_Document, RetainsOwnedStringAndNumber)
  {
    /* Arrange */
    document_provider provider;
    document doc = detail::document_access::create(provider.callbacks(), 32);
    std::uint16_t units[] = {u'a', u'\0', static_cast<std::uint16_t>(0xD800)};
    auto text = decoded_string::copy_units(provider.callbacks(), units, 3);
    std::string spelling = "9007199254740993";
    auto number =
      owned_number::copy_spelling({spelling.data(), spelling.size()}, syntax_mode::json5, provider.callbacks(), 32);
    ASSERT_TRUE(text.has_value());
    ASSERT_TRUE(number.has_value());
    /* Act */
    const auto string_index = detail::document_access::make_string(doc, std::move(*text.value_if()));
    const auto number_index = detail::document_access::make_number(doc, std::move(*number.value_if()));
    ASSERT_TRUE(string_index.has_value());
    ASSERT_TRUE(number_index.has_value());
    const auto string_view = doc.view(*string_index.value_if());
    ASSERT_TRUE(string_view.has_value());
    for (std::size_t i{}; i < 20; ++i)
    {
      ASSERT_TRUE(detail::document_access::make_null(doc).has_value());
    }
    units[0] = u'z';
    spelling.assign(spelling.size(), '0');
    const auto string = string_view.value_if()->as_string();
    const auto number_view = doc.view(*number_index.value_if());
    ASSERT_TRUE(number_view.has_value());
    const auto stored_number = number_view.value_if()->as_number();
    /* Expect */
    ASSERT_TRUE(string.has_value());
    EXPECT_EQ((*string.value_if())->size(), 3u);
    EXPECT_EQ(*(*string.value_if())->unit_at(0).value_if(), u'a');
    EXPECT_EQ(*(*string.value_if())->unit_at(1).value_if(), u'\0');
    EXPECT_EQ(*(*string.value_if())->unit_at(2).value_if(), static_cast<std::uint16_t>(0xD800));
    ASSERT_TRUE(stored_number.has_value());
    const auto bytes = (*stored_number.value_if())->spelling();
    EXPECT_EQ(std::string(bytes.data, bytes.size), "9007199254740993");
    EXPECT_EQ(*string_view.value_if()->kind().value_if(), value_kind::string);
    EXPECT_EQ(*number_view.value_if()->kind().value_if(), value_kind::number);
  }
  /* ----------------------------------------------------------------------------------- */
  /* ================================= End Test_J5_028 ================================= */
  /* =================================== Test_J5_030 =================================== */
  /*
   * Repeated array values and nested containers retain direct-child order.
   * Arrange: Create an array with repeated booleans and a nested array.
   * Act: Attach children and enumerate them once.
   * Expect: Indexing and iteration agree without allocating or visiting descendants.
   */
  TEST(J5_030_Document, PreservesOrderAndSinglePassIteration)
  {
    /* Arrange */
    document_provider provider;
    document doc = detail::document_access::create(provider.callbacks(), 16);
    const auto array = detail::document_access::make_array(doc);
    const auto first = detail::document_access::make_boolean(doc, true);
    const auto second = detail::document_access::make_boolean(doc, true);
    const auto nested = detail::document_access::make_array(doc);
    const auto leaf = detail::document_access::make_null(doc);
    ASSERT_TRUE(array.has_value());
    ASSERT_TRUE(first.has_value());
    ASSERT_TRUE(second.has_value());
    ASSERT_TRUE(nested.has_value());
    ASSERT_TRUE(leaf.has_value());
    ASSERT_TRUE(detail::document_access::append_element(doc, *nested.value_if(), *leaf.value_if()).has_value());
    /* Act */
    ASSERT_TRUE(detail::document_access::append_element(doc, *array.value_if(), *first.value_if()).has_value());
    ASSERT_TRUE(detail::document_access::append_element(doc, *array.value_if(), *second.value_if()).has_value());
    ASSERT_TRUE(detail::document_access::append_element(doc, *array.value_if(), *nested.value_if()).has_value());
    auto iterator = doc.iterate(*array.value_if());
    ASSERT_TRUE(iterator.has_value());
    const auto attempts = provider.m_attempts;
    const std::array<value_kind, 3> expected{value_kind::boolean, value_kind::boolean, value_kind::array};
    /* Expect */
    const auto view = doc.view(*array.value_if());
    ASSERT_TRUE(view.has_value());
    EXPECT_EQ(*view.value_if()->container_size().value_if(), 3u);
    for (std::size_t i{}; i < expected.size(); ++i)
    {
      const auto next = iterator.value_if()->next();
      ASSERT_TRUE(next.has_value());
      ASSERT_TRUE(next.value_if()->has_value());
      EXPECT_EQ(*next.value_if()->value().kind().value_if(), expected[i]);
      const auto indexed = view.value_if()->element_at(i);
      ASSERT_TRUE(indexed.has_value());
      EXPECT_EQ(*indexed.value_if()->kind().value_if(), expected[i]);
    }
    for (std::int32_t i{}; i < 2; ++i)
    {
      const auto end = iterator.value_if()->next();
      ASSERT_TRUE(end.has_value());
      EXPECT_FALSE(end.value_if()->has_value());
    }
    EXPECT_EQ(provider.m_attempts, attempts);
  }
  /* ----------------------------------------------------------------------------------- */
  /* ================================= End Test_J5_030 ================================= */
  /* =================================== Test_J5_031 =================================== */
  /*
   * Lookup never silently chooses a duplicate member.
   * Arrange: Create an object with x, y, x and an empty name.
   * Act: Look up all outcome classes and enumerate every member.
   * Expect: Ambiguous and absent expose no value; all four members remain ordered.
   */
  TEST(J5_031_Document, PreservesDuplicatesAndReportsLookupOutcomes)
  {
    /* Arrange */
    document_provider provider;
    document doc = detail::document_access::create(provider.callbacks(), 16);
    const auto object = detail::document_access::make_object(doc);
    ASSERT_TRUE(object.has_value());
    // One-unit names "x", "y", "x"; the last entry is copied with length 0, giving "".
    const std::array<std::uint16_t, 4> names{0x78U, 0x79U, 0x78U, 0x00U};
    for (std::size_t i{}; i < names.size(); ++i)
    {
      auto name = decoded_string::copy_units(provider.callbacks(), &names[i], i == 3 ? 0 : 1);
      const auto child = detail::document_access::make_boolean(doc, i == 1);
      ASSERT_TRUE(name.has_value());
      ASSERT_TRUE(child.has_value());
      ASSERT_TRUE(
        detail::document_access::append_member(doc, *object.value_if(), std::move(*name.value_if()), *child.value_if())
          .has_value());
    }
    auto x = decoded_string::copy_units(provider.callbacks(), adaptive_json5_test::utf16(u"x").data(), 1);
    auto y = decoded_string::copy_units(provider.callbacks(), adaptive_json5_test::utf16(u"y").data(), 1);
    auto z = decoded_string::copy_units(provider.callbacks(), adaptive_json5_test::utf16(u"z").data(), 1);
    ASSERT_TRUE(x.has_value());
    ASSERT_TRUE(y.has_value());
    ASSERT_TRUE(z.has_value());
    decoded_string empty;
    /* Act */
    const auto attempts = provider.m_attempts;
    const auto duplicate = doc.lookup_member(*object.value_if(), *x.value_if());
    const auto unique = doc.lookup_member(*object.value_if(), *y.value_if());
    const auto absent = doc.lookup_member(*object.value_if(), *z.value_if());
    const auto empty_match = doc.lookup_member(*object.value_if(), empty);
    auto iterator = doc.iterate(*object.value_if());
    /* Expect */
    ASSERT_TRUE(duplicate.has_value());
    ASSERT_TRUE(unique.has_value());
    ASSERT_TRUE(absent.has_value());
    EXPECT_EQ(duplicate.value_if()->state, member_lookup_state::ambiguous);
    EXPECT_FALSE(duplicate.value_if()->value.has_value());
    EXPECT_EQ(absent.value_if()->state, member_lookup_state::absent);
    EXPECT_FALSE(absent.value_if()->value.has_value());
    EXPECT_EQ(unique.value_if()->state, member_lookup_state::unique);
    ASSERT_TRUE(unique.value_if()->value.has_value());
    EXPECT_TRUE(*unique.value_if()->value->as_boolean().value_if());
    ASSERT_TRUE(empty_match.has_value());
    EXPECT_EQ(empty_match.value_if()->state, member_lookup_state::unique);
    ASSERT_TRUE(iterator.has_value());
    for (std::size_t i{}; i < names.size(); ++i)
    {
      const auto child = iterator.value_if()->next();
      ASSERT_TRUE(child.has_value());
      ASSERT_TRUE(child.value_if()->has_value());
      const auto name = child.value_if()->value().member_name();
      ASSERT_TRUE(name.has_value());
      EXPECT_EQ((*name.value_if())->size(), i == 3 ? 0u : 1u);
      if (i != 3)
      {
        EXPECT_EQ(*(*name.value_if())->unit_at(0).value_if(), names[i]);
      }
      const auto view = doc.view(*object.value_if());
      ASSERT_TRUE(view.has_value());
      EXPECT_TRUE(view.value_if()->member_at(i).has_value());
    }
    EXPECT_EQ(provider.m_attempts, attempts);
  }
  /* ----------------------------------------------------------------------------------- */
  /* ================================= End Test_J5_031 ================================= */
  /* =================================== Test_J5_033 =================================== */
  /**
   * @brief Exact decoded-name fixtures without normalization or case folding.
   * @par Requirements
   * P030; J5-033.
   */
  struct name_case
  {
      std::u16string left;  // Input decoded UTF-16 units.
      std::u16string right; // Input comparison UTF-16 units.
      bool equal;           // Expected exact equality.
  };
  class J5_033_DecodedName : public testing::TestWithParam<name_case>
  {
  };
  /*
   * Compare exact decoded content.
   * Arrange: Copy parameter names through caller storage.
   * Act: Compare in both directions.
   * Expect: Literal equality expectations including NULs and surrogates.
   */
  TEST_P(J5_033_DecodedName, ComparesExactUnits)
  {
    /* Arrange */
    document_provider provider;
    const auto& input = GetParam();
    auto left = decoded_string::copy_units(provider.callbacks(), adaptive_json5_test::utf16(input.left).data(),
                                           input.left.size());
    auto right = decoded_string::copy_units(provider.callbacks(), adaptive_json5_test::utf16(input.right).data(),
                                            input.right.size());
    ASSERT_TRUE(left.has_value());
    ASSERT_TRUE(right.has_value());
    /* Act */
    const auto attempts = provider.m_attempts;
    const auto forward = decoded_name_equal(*left.value_if(), *right.value_if());
    const auto reverse = decoded_name_equal(*right.value_if(), *left.value_if());
    /* Expect */
    ASSERT_TRUE(forward.has_value());
    ASSERT_TRUE(reverse.has_value());
    EXPECT_EQ(*forward.value_if(), input.equal);
    EXPECT_EQ(*reverse.value_if(), input.equal);
    EXPECT_EQ(provider.m_attempts, attempts);
  }
  INSTANTIATE_TEST_SUITE_P(
    P030, J5_033_DecodedName,
    testing::Values(name_case{u"", u"", true}, name_case{u"x", u"x", true}, name_case{u"x", u"X", false},
                    name_case{u"x", u"xx", false}, name_case{u"abc", u"abd", false},
                    name_case{u"\u00e9", u"e\u0301", false},
                    name_case{std::u16string{u'a', u'\0', u'b'}, std::u16string{u'a', u'\0', u'b'}, true},
                    name_case{std::u16string{u'a', u'\0', u'b'}, std::u16string{u'a', u'\0', u'c'}, false},
                    name_case{std::u16string{static_cast<std::uint16_t>(0xD800)},
                              std::u16string{static_cast<std::uint16_t>(0xD800)}, true},
                    name_case{std::u16string{static_cast<std::uint16_t>(0xD800)},
                              std::u16string{static_cast<std::uint16_t>(0xDC00)}, false}));
  /* ================================= End Test_J5_033 ================================= */
  /* =================================== Test_J5_039 =================================== */
  /*
   * RejectsInvalidViewsAndWrongTypes.
   * Arrange: Create empty storage, an invalid view and all value kinds.
   * Act: Inspect invalid indices, scalar access and container mismatches.
   * Expect: Every ordinary invalid access is explicit and nonthrowing.
   */
  TEST(J5_039_Document, RejectsInvalidViewsAndWrongTypes)
  {
    /* Arrange */
    document_provider provider;
    document doc = detail::document_access::create(provider.callbacks(), 16);
    value_view invalid;
    decoded_string name;
    const auto null = detail::document_access::make_null(doc);
    const auto boolean = detail::document_access::make_boolean(doc, false);
    const auto array = detail::document_access::make_array(doc);
    const auto object = detail::document_access::make_object(doc);
    ASSERT_TRUE(null.has_value());
    ASSERT_TRUE(boolean.has_value());
    ASSERT_TRUE(array.has_value());
    ASSERT_TRUE(object.has_value());
    /* Act */
    const auto missing = doc.view(value_index{});
    document other = detail::document_access::create(provider.callbacks(), 1);
    const auto foreign = detail::document_access::make_null(other);
    ASSERT_TRUE(foreign.has_value());
    const auto outside = doc.view(*foreign.value_if());
    const auto scalar = doc.view(*null.value_if());
    ASSERT_TRUE(scalar.has_value());
    const auto array_view = doc.view(*array.value_if());
    ASSERT_TRUE(array_view.has_value());
    const auto object_view = doc.view(*object.value_if());
    ASSERT_TRUE(object_view.has_value());
    /* Expect */
    EXPECT_FALSE(missing.has_value());
    ASSERT_FALSE(outside.has_value());
    EXPECT_EQ(outside.error_if()->access_reason(), access_error_reason::foreign_index);
    EXPECT_EQ(missing.error_if()->code(), error_code::wrong_type_or_access);
    EXPECT_FALSE(doc.root().has_value());
    EXPECT_FALSE(invalid.kind().has_value());
    EXPECT_FALSE(invalid.as_boolean().has_value());
    EXPECT_FALSE(invalid.as_string().has_value());
    EXPECT_FALSE(invalid.as_number().has_value());
    EXPECT_FALSE(invalid.container_size().has_value());
    EXPECT_FALSE(invalid.member_name().has_value());
    EXPECT_FALSE(invalid.element_at(0).has_value());
    EXPECT_FALSE(invalid.member_at(0).has_value());
    EXPECT_FALSE(scalar.value_if()->as_boolean().has_value());
    EXPECT_FALSE(scalar.value_if()->as_string().has_value());
    EXPECT_FALSE(scalar.value_if()->as_number().has_value());
    EXPECT_FALSE(scalar.value_if()->container_size().has_value());
    EXPECT_FALSE(scalar.value_if()->member_name().has_value());
    EXPECT_FALSE(doc.iterate(*null.value_if()).has_value());
    EXPECT_FALSE(doc.iterate(value_index{}).has_value());
    EXPECT_FALSE(doc.lookup_member(*null.value_if(), name).has_value());
    EXPECT_FALSE(doc.lookup_member(*array.value_if(), name).has_value());
    EXPECT_FALSE(doc.lookup_member(value_index{}, name).has_value());
    EXPECT_FALSE(array_view.value_if()->member_at(0).has_value());
    EXPECT_FALSE(object_view.value_if()->element_at(0).has_value());
    EXPECT_FALSE(array_view.value_if()->element_at(0).has_value());
    EXPECT_FALSE(object_view.value_if()->member_at(0).has_value());
    EXPECT_FALSE(array_view.value_if()->element_at(std::numeric_limits<std::size_t>::max()).has_value());
    value_iterator iterator;
    EXPECT_FALSE(iterator.next().has_value());
    auto empty = doc.iterate(*array.value_if());
    ASSERT_TRUE(empty.has_value());
    const auto end = empty.value_if()->next();
    ASSERT_TRUE(end.has_value());
    EXPECT_FALSE(end.value_if()->has_value());
    const auto absent = doc.lookup_member(*object.value_if(), name);
    ASSERT_TRUE(absent.has_value());
    EXPECT_EQ(absent.value_if()->state, member_lookup_state::absent);
  }
  /* ----------------------------------------------------------------------------------- */
  /*
   * RejectsRelationshipChangesAtomically.
   * Arrange: Create detached containers, a scalar and an external name.
   * Act: Attempt wrong types, self attachment, cycles, reattachment and root reuse.
   * Expect: Failed attachment retains the name and root; detached child remains reusable.
   */
  TEST(J5_039_Document, RejectsRelationshipChangesAtomically)
  {
    /* Arrange */
    document_provider provider;
    document doc = detail::document_access::create(provider.callbacks(), 16);
    const auto outer = detail::document_access::make_array(doc);
    const auto inner = detail::document_access::make_array(doc);
    const auto object = detail::document_access::make_object(doc);
    const auto scalar = detail::document_access::make_null(doc);
    ASSERT_TRUE(outer.has_value());
    ASSERT_TRUE(inner.has_value());
    ASSERT_TRUE(object.has_value());
    ASSERT_TRUE(scalar.has_value());
    auto name = decoded_string::copy_units(provider.callbacks(), adaptive_json5_test::utf16(u"kept").data(), 4);
    ASSERT_TRUE(name.has_value());
    const auto attempts = provider.m_attempts;
    /* Act */
    EXPECT_FALSE(detail::document_access::append_element(doc, *scalar.value_if(), *inner.value_if()).has_value());
    EXPECT_FALSE(detail::document_access::append_element(doc, *object.value_if(), *scalar.value_if()).has_value());
    EXPECT_FALSE(
      detail::document_access::append_member(doc, *outer.value_if(), std::move(*name.value_if()), *scalar.value_if())
        .has_value());
    EXPECT_FALSE(detail::document_access::append_element(doc, *outer.value_if(), *outer.value_if()).has_value());
    EXPECT_FALSE(detail::document_access::append_element(doc, value_index{}, *inner.value_if()).has_value());
    EXPECT_FALSE(detail::document_access::append_element(doc, *outer.value_if(), value_index{}).has_value());
    ASSERT_TRUE(detail::document_access::append_element(doc, *outer.value_if(), *inner.value_if()).has_value());
    EXPECT_FALSE(detail::document_access::append_element(doc, *inner.value_if(), *outer.value_if()).has_value());
    EXPECT_FALSE(detail::document_access::append_element(doc, *outer.value_if(), *inner.value_if()).has_value());
    EXPECT_FALSE(detail::document_access::set_root(doc, *inner.value_if()).has_value());
    EXPECT_FALSE(detail::document_access::set_root(doc, value_index{}).has_value());
    ASSERT_TRUE(detail::document_access::set_root(doc, *outer.value_if()).has_value());
    EXPECT_FALSE(detail::document_access::set_root(doc, *object.value_if()).has_value());
    EXPECT_FALSE(detail::document_access::append_element(doc, *inner.value_if(), *outer.value_if()).has_value());
    /* Expect */
    EXPECT_EQ(name.value_if()->size(), 4u);
    EXPECT_EQ(*name.value_if()->unit_at(0).value_if(), u'k');
    ASSERT_TRUE(
      detail::document_access::append_member(doc, *object.value_if(), std::move(*name.value_if()), *scalar.value_if())
        .has_value());
    EXPECT_EQ(name.value_if()->size(), 0u);
    const auto root = doc.root();
    ASSERT_TRUE(root.has_value());
    EXPECT_EQ(*root.value_if()->container_size().value_if(), 1u);
    EXPECT_EQ(provider.m_attempts, attempts);
  }
  /* ----------------------------------------------------------------------------------- */
  /* ================================= End Test_J5_039 ================================= */
  /* =================================== Test_J5_040 =================================== */
  /*
   * MovesOwnedTreeAndReusesSource.
   * Arrange: Build a rooted object owning a named string.
   * Act: Move the owner and create a new root in the source.
   * Expect: New views observe retained content; both owners remain independent.
   */
  TEST(J5_040_Document, MovesOwnedTreeAndReusesSource)
  {
    /* Arrange */
    document_provider provider;
    document source = detail::document_access::create(provider.callbacks(), 16);
    const auto object = detail::document_access::make_object(source);
    ASSERT_TRUE(object.has_value());
    auto text = decoded_string::copy_units(provider.callbacks(), adaptive_json5_test::utf16(u"payload").data(), 7);
    auto name = decoded_string::copy_units(provider.callbacks(), adaptive_json5_test::utf16(u"key").data(), 3);
    ASSERT_TRUE(text.has_value());
    ASSERT_TRUE(name.has_value());
    const auto child = detail::document_access::make_string(source, std::move(*text.value_if()));
    ASSERT_TRUE(child.has_value());
    ASSERT_TRUE(
      detail::document_access::append_member(source, *object.value_if(), std::move(*name.value_if()), *child.value_if())
        .has_value());
    ASSERT_TRUE(detail::document_access::set_root(source, *object.value_if()).has_value());
    const auto attempts = provider.m_attempts;
    /* Act */
    document moved{std::move(source)};
    EXPECT_EQ(provider.m_attempts, attempts);
    EXPECT_EQ(source.size(), 0u);
    EXPECT_FALSE(source.root().has_value());
    const auto replacement = detail::document_access::make_boolean(source, false);
    ASSERT_TRUE(replacement.has_value());
    ASSERT_TRUE(detail::document_access::set_root(source, *replacement.value_if()).has_value());
    const auto root = moved.root();
    ASSERT_TRUE(root.has_value());
    const auto member = root.value_if()->member_at(0);
    ASSERT_TRUE(member.has_value());
    const auto stored = member.value_if()->as_string();
    /* Expect */
    ASSERT_TRUE(stored.has_value());
    EXPECT_EQ((*stored.value_if())->size(), 7u);
    EXPECT_EQ(*(*stored.value_if())->unit_at(6).value_if(), u'd');
    EXPECT_EQ(moved.size(), 2u);
    EXPECT_EQ(source.size(), 1u);
    EXPECT_FALSE(*source.root().value_if()->as_boolean().value_if());
  }
  /* ----------------------------------------------------------------------------------- */
  /*
   * DestroysDeepTreeWithoutFollowingChildren.
   * Arrange: Create many detached arrays.
   * Act: Attach each new parent above the previous subtree and destroy the owner.
   * Expect: Every record allocation is released exactly once.
   */
  TEST(J5_040_Document, DestroysDeepTreeWithoutFollowingChildren)
  {
    /* Arrange */
    document_provider provider;
    constexpr std::size_t depth = 2048;
    /* Act */
    {
      document doc = detail::document_access::create(provider.callbacks(), depth);
      auto first = detail::document_access::make_array(doc);
      ASSERT_TRUE(first.has_value());
      value_index subtree = *first.value_if();
      for (std::size_t i = 1; i < depth; ++i)
      {
        const auto parent = detail::document_access::make_array(doc);
        ASSERT_TRUE(parent.has_value());
        ASSERT_TRUE(detail::document_access::append_element(doc, *parent.value_if(), subtree).has_value());
        subtree = *parent.value_if();
      }
      ASSERT_TRUE(detail::document_access::set_root(doc, subtree).has_value());
      EXPECT_EQ(doc.size(), depth);
    }
    /* Expect */
    EXPECT_EQ(provider.m_live_bytes, 0u);
    EXPECT_EQ(provider.m_allocations, provider.m_releases);
  }
  /* ----------------------------------------------------------------------------------- */
  /* ================================= End Test_J5_040 ================================= */
  /* =================================== Test_J5_046 =================================== */
  /*
   * EnforcesRecordLimitsBeforeAllocation.
   * Arrange: Configure zero and exact record limits.
   * Act: Create at the boundary and attempt one value beyond it.
   * Expect: Explicit resource-limit failures preserve size and avoid allocation.
   */
  TEST(J5_046_Document, EnforcesRecordLimitsBeforeAllocation)
  {
    /* Arrange */
    document_provider provider;
    document zero = detail::document_access::create(provider.callbacks(), 0);
    document doc = detail::document_access::create(provider.callbacks(), 2);
    /* Act */
    const auto denied = detail::document_access::make_null(zero);
    EXPECT_EQ(provider.m_attempts, 0u);
    ASSERT_TRUE(detail::document_access::make_null(doc).has_value());
    ASSERT_TRUE(detail::document_access::make_boolean(doc, true).has_value());
    const auto attempts = provider.m_attempts;
    const auto excess = detail::document_access::make_array(doc);
    /* Expect */
    ASSERT_FALSE(denied.has_value());
    EXPECT_EQ(denied.error_if()->code(), error_code::resource_limit);
    ASSERT_FALSE(excess.has_value());
    EXPECT_EQ(excess.error_if()->code(), error_code::resource_limit);
    EXPECT_EQ(doc.size(), 2u);
    EXPECT_EQ(provider.m_attempts, attempts);
    document missing = detail::document_access::create({}, 1);
    const auto no_provider = detail::document_access::make_null(missing);
    ASSERT_FALSE(no_provider.has_value());
    EXPECT_EQ(no_provider.error_if()->code(), error_code::allocation_failure);
  }
  /* ----------------------------------------------------------------------------------- */
  /*
   * RetriesEveryRecordGrowthFailure.
   * Arrange: Choose each allocation in a seven-request growth sequence.
   * Act: Inject one growth failure, inspect old records, then retry.
   * Expect: Each targeted failure occurs and reuse reaches the exact limit.
   */
  TEST(J5_046_Document, RetriesEveryRecordGrowthFailure)
  {
    /* Arrange */
    constexpr std::size_t records = 33;
    /* Act */
    for (std::size_t fail = 1; fail <= 8; ++fail)
    {
      document_provider provider;
      provider.m_fail_on = fail;
      document doc = detail::document_access::create(provider.callbacks(), records);
      bool observed = false;
      std::array<value_index, records> indices{};
      for (std::size_t i{}; i < records; ++i)
      {
        const auto added = detail::document_access::make_boolean(doc, i % 2 == 0);
        if (!added.has_value())
        {
          observed = true;
          EXPECT_EQ(added.error_if()->code(), error_code::allocation_failure);
          EXPECT_EQ(doc.size(), i);
          for (std::size_t j{}; j < i; ++j)
          {
            const auto old = doc.view(indices[j]);
            ASSERT_TRUE(old.has_value());
            EXPECT_EQ(*old.value_if()->as_boolean().value_if(), j % 2 == 0);
          }
          provider.m_fail_on = 0;
          const auto retry = detail::document_access::make_boolean(doc, i % 2 == 0);
          ASSERT_TRUE(retry.has_value());
          EXPECT_EQ(retry.value_if()->position(), i);
          indices[i] = *retry.value_if();
        }
        else
        {
          indices[i] = *added.value_if();
        }
      }
      /* Expect */
      EXPECT_TRUE(observed);
      EXPECT_EQ(doc.size(), records);
    }
  }
  /* ----------------------------------------------------------------------------------- */
  /* ----------------------------------------------------------------------------------- */
  /* ================================= End Test_J5_046 ================================= */
  /* ==================================== Test_J5_033 ==================================== */
  /*
   * Exact names drive lookup outcomes as well as standalone equality.
   * Arrange: Store one member using the left name from each fixture.
   * Act: Look up its right name without changing the document.
   * Expect: A unique match only for exact decoded equality.
   */
  TEST_P(J5_033_DecodedName, LookupUsesExactUnits)
  {
    /* Arrange */
    document_provider provider;
    document doc = detail::document_access::create(provider.callbacks(), 2);
    const auto& input = GetParam();
    auto stored = decoded_string::copy_units(provider.callbacks(), adaptive_json5_test::utf16(input.left).data(),
                                             input.left.size());
    auto query = decoded_string::copy_units(provider.callbacks(), adaptive_json5_test::utf16(input.right).data(),
                                            input.right.size());
    ASSERT_TRUE(stored.has_value());
    ASSERT_TRUE(query.has_value());
    const auto object = detail::document_access::make_object(doc);
    const auto child = detail::document_access::make_null(doc);
    ASSERT_TRUE(object.has_value());
    ASSERT_TRUE(child.has_value());
    ASSERT_TRUE(
      detail::document_access::append_member(doc, *object.value_if(), std::move(*stored.value_if()), *child.value_if())
        .has_value());
    /* Act */
    const auto attempts = provider.m_attempts;
    const auto lookup = doc.lookup_member(*object.value_if(), *query.value_if());
    /* Expect */
    ASSERT_TRUE(lookup.has_value());
    EXPECT_EQ(lookup.value_if()->state, input.equal ? member_lookup_state::unique : member_lookup_state::absent);
    EXPECT_EQ(lookup.value_if()->value.has_value(), input.equal);
    if (input.equal)
    {
      EXPECT_EQ(*lookup.value_if()->value->kind().value_if(), value_kind::null);
    }
    EXPECT_EQ(provider.m_attempts, attempts);
  }
  /* ================================== End Test_J5_033 ================================== */
  /* ==================================== Test_J5_040 ==================================== */
  class J5_040_ValueMove : public testing::TestWithParam<value_kind>
  {
  };
  /*
   * Every value alternative survives a document ownership transfer.
   * Arrange: Create one selected root alternative.
   * Act: Move its owning document twice.
   * Expect: Exact kind and content survive, with empty reusable sources.
   */
  TEST_P(J5_040_ValueMove, PreservesEachRootAlternative)
  {
    /* Arrange */
    document_provider provider;
    document source = detail::document_access::create(provider.callbacks(), 1);
    auto text = decoded_string::copy_units(provider.callbacks(), adaptive_json5_test::utf16(u"").data(), 0);
    auto number = owned_number::copy_spelling({"-0", 2}, syntax_mode::json5, provider.callbacks(), 2);
    ASSERT_TRUE(text.has_value());
    ASSERT_TRUE(number.has_value());
    const auto make_root = [&]() noexcept -> result<value_index>
    {
      switch (GetParam())
      {
      case value_kind::null:
        return detail::document_access::make_null(source);
      case value_kind::boolean:
        return detail::document_access::make_boolean(source, true);
      case value_kind::string:
        return detail::document_access::make_string(source, std::move(*text.value_if()));
      case value_kind::number:
        return detail::document_access::make_number(source, std::move(*number.value_if()));
      case value_kind::array:
        return detail::document_access::make_array(source);
      case value_kind::object:
        return detail::document_access::make_object(source);
      }
      return result<value_index>::failure(error::without_location(error_code::wrong_type_or_access));
    };
    const auto index = make_root();
    ASSERT_TRUE(index.has_value());
    ASSERT_TRUE(detail::document_access::set_root(source, *index.value_if()).has_value());
    const auto attempts = provider.m_attempts;
    /* Act */
    document first{std::move(source)};
    document second{std::move(first)};
    const auto root = second.root();
    /* Expect */
    EXPECT_EQ(source.size(), 0u);
    EXPECT_EQ(first.size(), 0u);
    EXPECT_FALSE(source.root().has_value());
    EXPECT_FALSE(first.root().has_value());
    ASSERT_TRUE(root.has_value());
    EXPECT_EQ(*root.value_if()->kind().value_if(), GetParam());
    EXPECT_EQ(provider.m_attempts, attempts);
    if (GetParam() == value_kind::boolean)
    {
      EXPECT_TRUE(*root.value_if()->as_boolean().value_if());
    }
    if (GetParam() == value_kind::string)
    {
      const auto content = root.value_if()->as_string();
      ASSERT_TRUE(content.has_value());
      EXPECT_EQ((*content.value_if())->size(), 0u);
    }
    if (GetParam() == value_kind::number)
    {
      const auto content = root.value_if()->as_number();
      ASSERT_TRUE(content.has_value());
      const auto bytes = (*content.value_if())->spelling();
      EXPECT_EQ(std::string(bytes.data, bytes.size), "-0");
    }
    if (GetParam() == value_kind::array || GetParam() == value_kind::object)
    {
      EXPECT_EQ(*root.value_if()->container_size().value_if(), 0u);
    }
  }
  INSTANTIATE_TEST_SUITE_P(P030, J5_040_ValueMove,
                           testing::Values(value_kind::null, value_kind::boolean, value_kind::string,
                                           value_kind::number, value_kind::array, value_kind::object));
  /* ================================== End Test_J5_040 ================================== */
  /* =================================== Test_J5_039 ==================================== */
  /*
   * Arrange: A validated number whose spelling has been moved to another owner.
   * Act: Try to insert the empty moved-from number, then insert its valid owner.
   * Expect: Empty spelling is rejected without adding a record; the owner remains usable.
   */
  TEST(J5_039_ValueAccess, RejectsMovedFromNumberWithoutAddingRecord)
  {
    /* Arrange */
    document_provider provider;
    document values = detail::document_access::create(provider.callbacks(), 4);
    auto number = owned_number::copy_spelling({"12", 2}, syntax_mode::json5, provider.callbacks(), 2);
    ASSERT_TRUE(number.has_value());
    owned_number owner{std::move(*number.value_if())};
    /* Act */
    // A moved-from number is an ownership state, never a valid zero-length numeric token.
    const auto rejected = detail::document_access::make_number(values, std::move(*number.value_if()));
    /* Expect */
    ASSERT_FALSE(rejected.has_value());
    EXPECT_EQ(rejected.error_if()->code(), error_code::wrong_type_or_access);
    EXPECT_EQ(values.size(), 0u);
    const auto accepted = detail::document_access::make_number(values, std::move(owner));
    ASSERT_TRUE(accepted.has_value());
    EXPECT_EQ(values.size(), 1u);
  }
  /* ----------------------------------------------------------------------------------- */
  /*
   * Refuse to grow a parsed document's value storage.
   * Arrange: A document from parse_document, whose value storage was reserved exactly while parsing.
   * Act: Append a value through the internal construction access.
   * Expect: It fails with invalid_argument and leaves the document and accounting unchanged.
   */
  TEST(J5_039_AccessReason, RejectsGrowingAParsedDocument)
  {
    /* Arrange */
    document_provider provider;
    const parse_options options{};
    accounted_storage accounting{provider.callbacks(), options.limits.max_owned_bytes};
    const std::string text = "[1]";
    auto parsed = parse_document({text.data(), text.size()}, options, accounting);
    ASSERT_TRUE(parsed.has_value());
    document& values = parsed.value_if()->values;
    const std::size_t records = values.size();
    const std::size_t bytes = accounting.current_bytes();
    /* Act */
    const auto appended = detail::document_access::make_null(values);
    /* Expect */
    ASSERT_FALSE(appended.has_value());
    EXPECT_EQ(appended.error_if()->code(), error_code::wrong_type_or_access);
    EXPECT_EQ(appended.error_if()->access_reason(), access_error_reason::invalid_argument);
    EXPECT_EQ(values.size(), records);
    EXPECT_EQ(accounting.current_bytes(), bytes);
  }
  /* ================================= End Test_J5_039 ================================== */
} // namespace
