// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 Razvan-Stefan Roman
#include "adaptive_json5/value/decoded_string.hpp"
#include "value/utf8_name_equal.hpp"

#include <gtest/gtest.h>
#include <string_view>

namespace
{
  using namespace adaptive_json5;
  /* =================================== Test_J5_033 ==================================== */
  /*
   * Arrange: An empty decoded name and caller names whose first byte is not valid UTF-8.
   * Act: Compare them with utf8_name_equal, without the validation value_view::member runs first.
   * Expect: The documented encoding error of the first invalid sequence, not true or false.
   */
  TEST(J5_033_Utf8NameEqual, ReportsAnInvalidFirstSequence)
  {
    /* Arrange */
    const decoded_string name{};
    constexpr std::string_view invalid_byte{"\xFF", 1U};
    constexpr std::string_view truncated_sequence{"\xC3", 1U};
    /* Act */
    const auto invalid = detail::utf8_name_equal(name, invalid_byte);
    const auto truncated = detail::utf8_name_equal(name, truncated_sequence);
    /* Expect */
    ASSERT_FALSE(invalid.has_value());
    EXPECT_EQ(invalid.error_if()->code(), error_code::encoding);
    ASSERT_FALSE(truncated.has_value());
    EXPECT_EQ(truncated.error_if()->code(), error_code::encoding);
  }

  /*
   * Arrange: An empty decoded name and an empty caller name.
   * Act: Compare them.
   * Expect: Equal, because both end at the same position.
   */
  TEST(J5_033_Utf8NameEqual, EmptyNamesAreEqual)
  {
    /* Arrange */
    const decoded_string name{};
    /* Act */
    const auto equal = detail::utf8_name_equal(name, std::string_view{});
    /* Expect */
    ASSERT_TRUE(equal.has_value());
    EXPECT_TRUE(*equal.value_if());
  }
  /* ================================= End Test_J5_033 ================================= */
} // namespace
