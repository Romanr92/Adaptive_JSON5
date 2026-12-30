// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 Razvan-Stefan Roman
#include "../../../tests/shared_infrastructure/guard_provider.hpp"
#include "adaptive_json5/error.hpp"
#include "adaptive_json5/value/floating_conversion.hpp"
#include "adaptive_json5/value/floating_conversion_policy.hpp"
#include "adaptive_json5/value/number_kind.hpp"
#include "adaptive_json5/value/numeric_conversion_reason.hpp"
#include "memory/work_budget.hpp"
#include "value/big_unsigned.hpp"
#include "value/floating_format.hpp"
#include "value/floating_special.hpp"
#include "value/number_analysis.hpp"

#include <cmath>
#include <cstddef>
#include <cstring>
#include <gtest/gtest.h>
#include <limits>
#include <ostream>
#include <type_traits>
#include <utility>

namespace
{
  using namespace adaptive_json5;
  using adaptive_json5::detail::big_unsigned;
  using adaptive_json5::detail::magnitude_order;
  /* ==================================== Fixtures ===================================== */
  using adaptive_json5_test::guard_provider;

  constexpr std::size_t c_ample_work = 1000000;

  /**
   * @brief Reserve the documented bound for a test literal, then append every digit.
   * @par Requirements
   * P038; J5-037; J5-046.
   * @param target Zero integer without a reservation, receiving the digits.
   * @param digits Decimal or uppercase hexadecimal digits without prefix or sign.
   * @param radix Spelling base passed unchanged to append_digit.
   * @param work Shared budget charged by each append.
   * @param extra_limbs Limbs reserved beyond the bound, for later shifts.
   * @return True when the reservation and every append succeeded.
   * @note Only maps characters to digit values; arithmetic remains in the unit under test.
   * The bound mirrors the production callers: decimal_digit_bits for decimal, four bits per hexadecimal digit.
   */
  bool load_digits(big_unsigned& target, const char* digits, std::uint32_t radix, work_budget& work,
                   std::size_t extra_limbs = 0)
  {
    const std::size_t count = std::strlen(digits);
    const auto bits = (radix == 16U) ? result<std::size_t>::success(count * 4U) : detail::decimal_digit_bits(count);
    const auto limbs = bits.has_value() ? detail::limbs_for_bits(*bits.value_if()) : bits;

    if (!limbs.has_value() || !target.reserve(*limbs.value_if() + extra_limbs).has_value())
    {
      return false;
    }

    for (const char* current = digits; *current != '\0'; ++current)
    {
      const char character = *current;
      const std::uint32_t value = ((character >= '0') && (character <= '9'))
                                    ? static_cast<std::uint32_t>(character - '0')
                                    : static_cast<std::uint32_t>(character - 'A') + 10U;

      if (!target.append_digit(value, radix, work).has_value())
      {
        return false;
      }
    }

    return true;
  }

  /**
   * @brief Compare two exact integers with an ample, isolated work budget.
   * @par Requirements
   * P038; J5-037.
   * @param left Left magnitude.
   * @param right Right magnitude.
   * @return Exact ordering; a failed comparison is reported as a test failure.
   */
  magnitude_order order_of(const big_unsigned& left, const big_unsigned& right)
  {
    work_budget work{c_ample_work};
    const auto order = left.compare(right, work);

    EXPECT_TRUE(order.has_value());

    return order.has_value() ? *order.value_if() : magnitude_order::less;
  }

  /**
   * @brief Print an ordering by name in parameterized failure messages.
   * @par Requirements
   * P038; J5-037.
   */
  [[maybe_unused]] std::ostream& operator<<(std::ostream& stream, magnitude_order value)
  {
    switch (value)
    {
    case magnitude_order::less:
      return stream << "less";
    case magnitude_order::equal:
      return stream << "equal";
    case magnitude_order::greater:
      return stream << "greater";
    }

    return stream << "unknown";
  }
  /* ================================== End Fixtures =================================== */
  /* =================================== Test_J5_037 =================================== */
  static_assert(!std::is_copy_constructible_v<big_unsigned>);
  static_assert(!std::is_move_constructible_v<big_unsigned>);
  static_assert(noexcept(std::declval<const big_unsigned&>().is_zero()));
  static_assert(noexcept(std::declval<const big_unsigned&>().bit_length()));

  /**
   * @brief Describe one exact bit-length expectation.
   * @par Requirements
   * P038; J5-037.
   */
  struct bit_length_case
  {
      const char* name;
      const char* digits;  // Input digits without prefix.
      std::uint32_t radix; // Input spelling base: 10 or 16.
      std::size_t bits;    // Expected significant bit count.
  };

  [[maybe_unused]] std::ostream& operator<<(std::ostream& stream, const bit_length_case& value)
  {
    return stream << value.name;
  }

  class BigUnsignedBitLengthUnits : public ::testing::TestWithParam<bit_length_case>
  {
  };

  /**
   * @brief Describe one rejected append request.
   * @par Requirements
   * P038; J5-003; J5-037.
   */
  struct invalid_digit_case
  {
      const char* name;
      std::uint32_t digit; // Requested digit value.
      std::uint32_t radix; // Requested spelling base.
  };

  [[maybe_unused]] std::ostream& operator<<(std::ostream& stream, const invalid_digit_case& value)
  {
    return stream << value.name;
  }

  class BigUnsignedInvalidDigitUnits : public ::testing::TestWithParam<invalid_digit_case>
  {
  };

  /**
   * @brief Describe one ordering expectation between two decimal magnitudes.
   * @par Requirements
   * P038; J5-037.
   */
  struct compare_case
  {
      const char* name;
      const char* left;         // Left decimal digits.
      const char* right;        // Right decimal digits.
      magnitude_order expected; // Expected ordering of left relative to right.
  };

  [[maybe_unused]] std::ostream& operator<<(std::ostream& stream, const compare_case& value)
  {
    return stream << value.name;
  }

  class BigUnsignedCompareUnits : public ::testing::TestWithParam<compare_case>
  {
  };

  /**
   * @brief Describe one exact power-of-two scaling.
   * @par Requirements
   * P038; J5-037.
   */
  struct shift_case
  {
      const char* name;
      const char* value;    // Input decimal digits.
      std::size_t bits;     // Shift count in bits.
      const char* expected; // Expected decimal digits after shifting.
      std::size_t length;   // Expected significant bit count after shifting.
  };

  [[maybe_unused]] std::ostream& operator<<(std::ostream& stream, const shift_case& value)
  {
    return stream << value.name;
  }

  class BigUnsignedShiftUnits : public ::testing::TestWithParam<shift_case>
  {
  };

  /* Verify a new integer is zero without allocating or charging work.
   * Arrange: Construct an integer over a guarded provider.
   * Act: Query zero state and bit length.
   * Expect: Zero, a bit length of zero and no provider request.
   */
  TEST(J5_037_BigUnsigned, StartsAtZeroWithoutAllocation)
  {
    /* Arrange */
    guard_provider provider;
    const big_unsigned value{provider.callbacks()};
    /* Act */
    const bool zero = value.is_zero();
    const auto length = value.bit_length();
    /* Expect */
    EXPECT_TRUE(zero);
    ASSERT_TRUE(length.has_value());
    EXPECT_EQ(*length.value_if(), 0U);
    EXPECT_EQ(provider.m_attempts, 0U);
  }

  /* ----------------------------------------------------------------------------------- */

  /* Verify bit length is exact across limb boundaries for decimal and hexadecimal input.
   * Arrange: Append the case digits in the case radix.
   * Act: Query the bit length.
   * Expect: The exact significant bit count and matching zero state.
   */
  TEST_P(BigUnsignedBitLengthUnits, ReportsExactSignificantBits)
  {
    /* Arrange */
    const bit_length_case& param = GetParam();
    guard_provider provider;
    work_budget work{c_ample_work};
    big_unsigned value{provider.callbacks()};
    ASSERT_TRUE(load_digits(value, param.digits, param.radix, work));
    /* Act */
    const auto length = value.bit_length();
    /* Expect */
    ASSERT_TRUE(length.has_value());
    EXPECT_EQ(*length.value_if(), param.bits);
    EXPECT_EQ(value.is_zero(), param.bits == 0U);
  }

  INSTANTIATE_TEST_SUITE_P(J5_037_BigUnsigned, BigUnsignedBitLengthUnits,
                           ::testing::Values(bit_length_case{"LeadingZerosStayZero", "000", 10U, 0U},
                                             bit_length_case{"One", "1", 10U, 1U},
                                             bit_length_case{"FullFirstLimb", "65535", 10U, 16U},
                                             bit_length_case{"SecondLimb", "65536", 10U, 17U},
                                             bit_length_case{"TwoToSixtyFour", "18446744073709551616", 10U, 65U},
                                             bit_length_case{"HexTwoToSixtyFour", "10000000000000000", 16U, 65U},
                                             bit_length_case{"HexFiveFullLimbs", "FFFFFFFFFFFFFFFFFFFF", 16U, 80U},
                                             bit_length_case{"HexLeadingZeros", "0001", 16U, 1U}),
                           [](const ::testing::TestParamInfo<bit_length_case>& param_info)
                           {
                             return param_info.param.name;
                           });

  /* ----------------------------------------------------------------------------------- */

  /* Verify invalid digits and radices are rejected without changing the value.
   * Arrange: Load 12 in decimal and an equal reference.
   * Act: Append the case digit in the case radix.
   * Expect: wrong_type_or_access and an unchanged value.
   */
  TEST_P(BigUnsignedInvalidDigitUnits, RejectsWithoutMutation)
  {
    /* Arrange */
    const invalid_digit_case& param = GetParam();
    guard_provider provider;
    work_budget work{c_ample_work};
    big_unsigned value{provider.callbacks()};
    big_unsigned reference{provider.callbacks()};
    ASSERT_TRUE(load_digits(value, "12", 10U, work));
    ASSERT_TRUE(load_digits(reference, "12", 10U, work));
    /* Act */
    const auto appended = value.append_digit(param.digit, param.radix, work);
    /* Expect */
    ASSERT_FALSE(appended.has_value());
    EXPECT_EQ(appended.error_if()->code(), error_code::internal_error);
    EXPECT_EQ(order_of(value, reference), magnitude_order::equal);
  }

  INSTANTIATE_TEST_SUITE_P(J5_037_BigUnsigned, BigUnsignedInvalidDigitUnits,
                           ::testing::Values(invalid_digit_case{"DecimalDigitEqualsRadix", 10U, 10U},
                                             invalid_digit_case{"HexDigitInDecimal", 15U, 10U},
                                             invalid_digit_case{"HexDigitEqualsRadix", 16U, 16U},
                                             invalid_digit_case{"OctalRadix", 1U, 8U},
                                             invalid_digit_case{"ZeroRadix", 0U, 0U},
                                             invalid_digit_case{"ChunkEqualsRadix", 10000U, 10000U},
                                             invalid_digit_case{"FiveDigitChunk", 1U, 100000U}),
                           [](const ::testing::TestParamInfo<invalid_digit_case>& param_info)
                           {
                             return param_info.param.name;
                           });

  /* ----------------------------------------------------------------------------------- */

  /* Verify comparison orders values by limb count and by limb contents.
   * Arrange: Load the case's left and right decimal digits.
   * Act: Compare left with right.
   * Expect: The case ordering.
   */
  TEST_P(BigUnsignedCompareUnits, ReportsExactOrdering)
  {
    /* Arrange */
    const compare_case& param = GetParam();
    guard_provider provider;
    work_budget work{c_ample_work};
    big_unsigned left{provider.callbacks()};
    big_unsigned right{provider.callbacks()};
    ASSERT_TRUE(load_digits(left, param.left, 10U, work));
    ASSERT_TRUE(load_digits(right, param.right, 10U, work));
    /* Act */
    const magnitude_order order = order_of(left, right);
    /* Expect */
    EXPECT_EQ(order, param.expected);
  }

  INSTANTIATE_TEST_SUITE_P(J5_037_BigUnsigned, BigUnsignedCompareUnits,
                           ::testing::Values(compare_case{"ZeroEqualsZero", "0", "0", magnitude_order::equal},
                                             compare_case{"ZeroBelowOne", "0", "1", magnitude_order::less},
                                             compare_case{"FewerLimbsBelow", "65535", "65536", magnitude_order::less},
                                             compare_case{"MoreLimbsAbove", "65536", "65535", magnitude_order::greater},
                                             compare_case{"SameLimbsLowerTop", "65536", "65537", magnitude_order::less},
                                             compare_case{"SameLimbsHigherTop", "131072", "65537",
                                                          magnitude_order::greater},
                                             compare_case{"LargeEqual", "18446744073709551616", "18446744073709551616",
                                                          magnitude_order::equal}),
                           [](const ::testing::TestParamInfo<compare_case>& param_info)
                           {
                             return param_info.param.name;
                           });

  /* ----------------------------------------------------------------------------------- */

  /* Verify left shifts multiply by exact powers of two across whole and partial limbs.
   * Arrange: Load the case value and the expected shifted value.
   * Act: Shift the value by the case bit count.
   * Expect: The expected value and bit length.
   */
  TEST_P(BigUnsignedShiftUnits, MultipliesByPowerOfTwo)
  {
    /* Arrange */
    const shift_case& param = GetParam();
    guard_provider provider;
    work_budget work{c_ample_work};
    big_unsigned value{provider.callbacks()};
    big_unsigned expected{provider.callbacks()};
    // A shift needs its whole limbs plus one partial slot beyond the loaded value.
    ASSERT_TRUE(load_digits(value, param.value, 10U, work, (param.bits / 16U) + 1U));
    ASSERT_TRUE(load_digits(expected, param.expected, 10U, work));
    /* Act */
    const auto shifted = value.shift_left(param.bits, work);
    /* Expect */
    ASSERT_TRUE(shifted.has_value());
    EXPECT_EQ(order_of(value, expected), magnitude_order::equal);
    const auto length = value.bit_length();
    ASSERT_TRUE(length.has_value());
    EXPECT_EQ(*length.value_if(), param.length);
  }

  INSTANTIATE_TEST_SUITE_P(J5_037_BigUnsigned, BigUnsignedShiftUnits,
                           ::testing::Values(shift_case{"ZeroBits", "5", 0U, "5", 3U},
                                             shift_case{"ZeroValue", "0", 100U, "0", 0U},
                                             shift_case{"PartialWithinLimb", "3", 3U, "24", 5U},
                                             shift_case{"PartialAcrossLimb", "3", 17U, "393216", 19U},
                                             shift_case{"PartialWithoutCarry", "1", 15U, "32768", 16U},
                                             shift_case{"WholeLimbs", "1", 64U, "18446744073709551616", 65U},
                                             shift_case{"MultiLimbPartial", "65537", 20U, "68720525312", 37U}),
                           [](const ::testing::TestParamInfo<shift_case>& param_info)
                           {
                             return param_info.param.name;
                           });

  /* ----------------------------------------------------------------------------------- */

  /* Verify trivial shifts neither allocate nor charge work.
   * Arrange: Load 5 and keep a zero integer; record provider and work usage.
   * Act: Shift 5 by zero bits and zero by 100 bits.
   * Expect: Success with unchanged provider requests and consumed work.
   */
  TEST(J5_037_BigUnsigned, TrivialShiftsAreFree)
  {
    /* Arrange */
    guard_provider provider;
    work_budget work{c_ample_work};
    big_unsigned five{provider.callbacks()};
    big_unsigned zero{provider.callbacks()};
    ASSERT_TRUE(load_digits(five, "5", 10U, work));
    const std::size_t attempts = provider.m_attempts;
    const std::size_t consumed = work.consumed();
    /* Act */
    const auto no_bits = five.shift_left(0U, work);
    const auto zero_value = zero.shift_left(100U, work);
    /* Expect */
    EXPECT_TRUE(no_bits.has_value());
    EXPECT_TRUE(zero_value.has_value());
    EXPECT_EQ(provider.m_attempts, attempts);
    EXPECT_EQ(work.consumed(), consumed);
  }

  /* ----------------------------------------------------------------------------------- */

  /* Verify subtraction borrows across limbs and removes leading zero limbs.
   * Arrange: Load 2^64, one and the expected 2^64 - 1.
   * Act: Subtract one from 2^64.
   * Expect: 2^64 - 1 with 64 significant bits.
   */
  TEST(J5_037_BigUnsigned, SubtractsWithBorrowAndCanonicalLength)
  {
    /* Arrange */
    guard_provider provider;
    work_budget work{c_ample_work};
    big_unsigned value{provider.callbacks()};
    big_unsigned one{provider.callbacks()};
    big_unsigned expected{provider.callbacks()};
    ASSERT_TRUE(load_digits(value, "18446744073709551616", 10U, work));
    ASSERT_TRUE(load_digits(one, "1", 10U, work));
    ASSERT_TRUE(load_digits(expected, "18446744073709551615", 10U, work));
    /* Act */
    const auto difference = value.subtract(one, work);
    /* Expect */
    ASSERT_TRUE(difference.has_value());
    EXPECT_EQ(order_of(value, expected), magnitude_order::equal);
    const auto length = value.bit_length();
    ASSERT_TRUE(length.has_value());
    EXPECT_EQ(*length.value_if(), 64U);
  }

  /* ----------------------------------------------------------------------------------- */

  /* Verify self-subtraction yields canonical zero and negative results are rejected.
   * Arrange: Load 7, 8 and a reference 7.
   * Act: Subtract 8 from 7, then subtract 7 from itself.
   * Expect: wrong_type_or_access leaving 7 unchanged, then zero with no significant bits.
   */
  TEST(J5_037_BigUnsigned, RejectsNegativeDifferenceAndSelfSubtractsToZero)
  {
    /* Arrange */
    guard_provider provider;
    work_budget work{c_ample_work};
    big_unsigned seven{provider.callbacks()};
    big_unsigned eight{provider.callbacks()};
    big_unsigned reference{provider.callbacks()};
    ASSERT_TRUE(load_digits(seven, "7", 10U, work));
    ASSERT_TRUE(load_digits(eight, "8", 10U, work));
    ASSERT_TRUE(load_digits(reference, "7", 10U, work));
    /* Act */
    const auto negative = seven.subtract(eight, work);
    const magnitude_order after_rejection = order_of(seven, reference);
    const auto self = seven.subtract(seven, work);
    /* Expect */
    ASSERT_FALSE(negative.has_value());
    EXPECT_EQ(negative.error_if()->code(), error_code::internal_error);
    EXPECT_EQ(after_rejection, magnitude_order::equal);
    ASSERT_TRUE(self.has_value());
    EXPECT_TRUE(seven.is_zero());
    const auto length = seven.bit_length();
    ASSERT_TRUE(length.has_value());
    EXPECT_EQ(*length.value_if(), 0U);
  }

  /* ----------------------------------------------------------------------------------- */

  /* Verify assignment copies independently and self-assignment is free.
   * Arrange: Load a two-limb source, an empty destination and a reference value.
   * Act: Assign, modify the source, then self-assign the destination.
   * Expect: Destination keeps the copied value; self-assignment charges no work.
   */
  TEST(J5_037_BigUnsigned, AssignsIndependentCopy)
  {
    /* Arrange */
    guard_provider provider;
    work_budget work{c_ample_work};
    big_unsigned source{provider.callbacks()};
    big_unsigned destination{provider.callbacks()};
    big_unsigned reference{provider.callbacks()};
    ASSERT_TRUE(load_digits(source, "65537", 10U, work));
    ASSERT_TRUE(load_digits(reference, "65537", 10U, work));
    ASSERT_TRUE(destination.reserve(2U).has_value());
    /* Act */
    const auto copied = destination.assign(source, work);
    const auto modified = source.append_digit(9U, 10U, work);
    const std::size_t consumed = work.consumed();
    const auto self = destination.assign(destination, work);
    /* Expect */
    ASSERT_TRUE(copied.has_value());
    ASSERT_TRUE(modified.has_value());
    ASSERT_TRUE(self.has_value());
    EXPECT_EQ(work.consumed(), consumed);
    EXPECT_EQ(order_of(destination, reference), magnitude_order::equal);
    EXPECT_EQ(order_of(source, reference), magnitude_order::greater);
  }

  /* ----------------------------------------------------------------------------------- */

  /* Verify documented work charges for append, compare and shift.
   * Arrange: Load two equal two-limb integers (65536) and fresh budgets.
   * Act: Append a digit, compare equal-length values and shift by one bit.
   * Expect: 2n+1, 1+n and 1+n+(n+1) units, where n = 2 limbs before each call.
   */
  TEST(J5_037_BigUnsigned, ChargesDocumentedWorkUnits)
  {
    /* Arrange */
    guard_provider provider;
    work_budget setup{c_ample_work};
    big_unsigned value{provider.callbacks()};
    big_unsigned other{provider.callbacks()};
    ASSERT_TRUE(load_digits(value, "65536", 10U, setup));
    ASSERT_TRUE(load_digits(other, "65536", 10U, setup));
    work_budget append_work{c_ample_work};
    work_budget compare_work{c_ample_work};
    work_budget shift_work{c_ample_work};
    /* Act */
    const auto appended = value.append_digit(0U, 10U, append_work);
    const auto compared = other.compare(other, compare_work);
    const auto shifted = other.shift_left(1U, shift_work);
    /* Expect */
    ASSERT_TRUE(appended.has_value());
    ASSERT_TRUE(compared.has_value());
    ASSERT_TRUE(shifted.has_value());
    EXPECT_EQ(append_work.consumed(), 5U);
    EXPECT_EQ(compare_work.consumed(), 3U);
    EXPECT_EQ(shift_work.consumed(), 6U);
  }

  /* ----------------------------------------------------------------------------------- */

  /* Verify work exhaustion is reported before mutation and permits retry.
   * Arrange: Load 65536 (two limbs) and a 4-unit budget, below every needed charge.
   * Act: Append and shift with the small budget, then append with an ample one.
   * Expect: resource_limit preserving the value, then a successful append.
   */
  TEST(J5_037_BigUnsigned, WorkExhaustionPreservesValueAndAllowsRetry)
  {
    /* Arrange */
    guard_provider provider;
    work_budget setup{c_ample_work};
    big_unsigned value{provider.callbacks()};
    big_unsigned reference{provider.callbacks()};
    ASSERT_TRUE(load_digits(value, "65536", 10U, setup));
    ASSERT_TRUE(load_digits(reference, "65536", 10U, setup));
    work_budget small{4U};
    /* Act */
    const auto appended = value.append_digit(0U, 10U, small);
    const auto shifted = value.shift_left(1U, small);
    const magnitude_order after_failures = order_of(value, reference);
    const auto retried = value.append_digit(0U, 10U, setup);
    /* Expect */
    ASSERT_FALSE(appended.has_value());
    EXPECT_EQ(appended.error_if()->code(), error_code::resource_limit);
    ASSERT_FALSE(shifted.has_value());
    EXPECT_EQ(shifted.error_if()->code(), error_code::resource_limit);
    EXPECT_EQ(small.consumed(), 0U);
    EXPECT_EQ(after_failures, magnitude_order::equal);
    EXPECT_TRUE(retried.has_value());
  }

  /* ----------------------------------------------------------------------------------- */

  /* Verify a failed reservation leaves zero and can be retried.
   * Arrange: A zero integer and a provider failing its next request.
   * Act: Reserve two limbs, then retry without failure and append 65536.
   * Expect: allocation_failure leaving zero; the retry makes one allocation and holds the value.
   */
  TEST(J5_037_BigUnsigned, ReservationFailurePreservesZeroAndAllowsRetry)
  {
    /* Arrange */
    guard_provider provider;
    work_budget work{c_ample_work};
    big_unsigned value{provider.callbacks()};
    big_unsigned reference{provider.callbacks()};
    ASSERT_TRUE(load_digits(reference, "65536", 10U, work));
    const std::size_t allocations = provider.m_allocations;
    provider.m_fail_on = provider.m_attempts + 1U;
    /* Act */
    const auto failed = value.reserve(2U);
    const bool zero_after_failure = value.is_zero();
    provider.m_fail_on = 0U;
    const auto retried = value.reserve(2U);
    bool loaded = retried.has_value();
    for (const std::uint32_t digit : {6U, 5U, 5U, 3U, 6U})
    {
      loaded = loaded && value.append_digit(digit, 10U, work).has_value();
    }
    /* Expect */
    ASSERT_FALSE(failed.has_value());
    EXPECT_EQ(failed.error_if()->code(), error_code::allocation_failure);
    EXPECT_TRUE(zero_after_failure);
    EXPECT_TRUE(loaded);
    EXPECT_EQ(provider.m_allocations, allocations + 1U);
    EXPECT_EQ(order_of(value, reference), magnitude_order::equal);
  }

  /* ----------------------------------------------------------------------------------- */

  /* Verify an integer is reserved at most once, while zero, and zero limbs allocate nothing.
   * Arrange: A zero integer over a guarded provider.
   * Act: Reserve zero limbs, then two limbs, then two limbs again.
   * Expect: Success without a request, success with one allocation, then wrong_type_or_access without a request.
   */
  TEST(J5_037_BigUnsigned, ReservesOnceWhileZero)
  {
    /* Arrange */
    guard_provider provider;
    big_unsigned value{provider.callbacks()};
    /* Act */
    const auto empty = value.reserve(0U);
    const std::size_t attempts_after_empty = provider.m_attempts;
    const auto first = value.reserve(2U);
    const std::size_t attempts_after_first = provider.m_attempts;
    const auto repeated = value.reserve(2U);
    /* Expect */
    EXPECT_TRUE(empty.has_value());
    EXPECT_EQ(attempts_after_empty, 0U);
    EXPECT_TRUE(first.has_value());
    EXPECT_EQ(attempts_after_first, 1U);
    ASSERT_FALSE(repeated.has_value());
    EXPECT_EQ(repeated.error_if()->code(), error_code::internal_error);
    EXPECT_EQ(provider.m_attempts, attempts_after_first);
    EXPECT_TRUE(value.is_zero());
  }

  /* ----------------------------------------------------------------------------------- */

  /* Verify the zero and exhausted-work edges of reserve, subtract and assign.
   * Arrange: A loaded value 12345, a zero value and an empty work budget.
   * Act: Reserve the loaded value again, subtract with no work, subtract zero, assign with no work and
   *      assign from zero.
   * Expect: internal_error for the reservation, resource_limit (work) for the exhausted calls with the
   *         value kept, and the zero operations leave 12345 and zero.
   */
  TEST(J5_037_BigUnsigned, HandlesZeroOperandsAndExhaustedWork)
  {
    /* Arrange */
    guard_provider provider;
    work_budget work{c_ample_work};
    big_unsigned value{provider.callbacks()};
    big_unsigned zero{provider.callbacks()};
    big_unsigned target{provider.callbacks()};
    ASSERT_TRUE(load_digits(value, "12345", 10U, work));
    ASSERT_TRUE(target.reserve(2U).has_value());
    work_budget none{0U};
    /* Act */
    const auto reserved = value.reserve(1U);
    const auto starved_subtract = value.subtract(value, none);
    const auto zero_subtract = value.subtract(zero, work);
    const auto starved_assign = target.assign(value, none);
    const auto zero_assign = target.assign(zero, work);
    /* Expect */
    ASSERT_FALSE(reserved.has_value());
    EXPECT_EQ(reserved.error_if()->code(), error_code::internal_error);
    ASSERT_FALSE(starved_subtract.has_value());
    EXPECT_EQ(starved_subtract.error_if()->limit_reason(), resource_limit_reason::work);
    EXPECT_TRUE(zero_subtract.has_value());
    ASSERT_FALSE(starved_assign.has_value());
    EXPECT_EQ(starved_assign.error_if()->limit_reason(), resource_limit_reason::work);
    EXPECT_TRUE(zero_assign.has_value());
    EXPECT_TRUE(target.is_zero());
    EXPECT_FALSE(value.is_zero());
  }

  /* ----------------------------------------------------------------------------------- */

  /* Verify results beyond the reservation fail before mutation and never allocate.
   * Arrange: Load 65535 into exactly one reserved limb; keep a destination with no reservation.
   * Act: Append a digit, shift by three bits and copy into the destination.
   * Expect: wrong_type_or_access for each, unchanged values and no provider request.
   */
  TEST(J5_037_BigUnsigned, ResultsBeyondReservationFailWithoutMutation)
  {
    /* Arrange */
    guard_provider provider;
    work_budget work{c_ample_work};
    big_unsigned value{provider.callbacks()};
    big_unsigned reference{provider.callbacks()};
    big_unsigned destination{provider.callbacks()};
    ASSERT_TRUE(value.reserve(1U).has_value());
    for (const std::uint32_t digit : {6U, 5U, 5U, 3U, 5U})
    {
      ASSERT_TRUE(value.append_digit(digit, 10U, work).has_value());
    }
    ASSERT_TRUE(load_digits(reference, "65535", 10U, work));
    const std::size_t attempts = provider.m_attempts;
    /* Act */
    const auto grown = value.append_digit(0U, 10U, work);
    const auto shifted = value.shift_left(3U, work);
    const auto copied = destination.assign(value, work);
    /* Expect */
    for (const auto* failure : {&grown, &shifted, &copied})
    {
      ASSERT_FALSE(failure->has_value());
      EXPECT_EQ(failure->error_if()->code(), error_code::internal_error);
    }
    EXPECT_EQ(order_of(value, reference), magnitude_order::equal);
    EXPECT_TRUE(destination.is_zero());
    EXPECT_EQ(provider.m_attempts, attempts);
  }

  /* ----------------------------------------------------------------------------------- */

  /* Verify decimal chunks of two to four digits equal digit-by-digit loading.
   * Arrange: A reserved integer and a reference loaded from "1234567890".
   * Act: Append 1, 2345 (radix 10000), 678 (radix 1000) and 90 (radix 100).
   * Expect: Equal magnitudes.
   */
  TEST(J5_037_BigUnsigned, AppendsDecimalChunks)
  {
    /* Arrange */
    guard_provider provider;
    work_budget work{c_ample_work};
    big_unsigned value{provider.callbacks()};
    big_unsigned reference{provider.callbacks()};
    ASSERT_TRUE(load_digits(reference, "1234567890", 10U, work));
    ASSERT_TRUE(value.reserve(3U).has_value());
    /* Act */
    const auto first = value.append_digit(1U, 10U, work);
    const auto four = value.append_digit(2345U, 10000U, work);
    const auto three = value.append_digit(678U, 1000U, work);
    const auto two = value.append_digit(90U, 100U, work);
    /* Expect */
    for (const auto* appended : {&first, &four, &three, &two})
    {
      EXPECT_TRUE(appended->has_value());
    }
    EXPECT_EQ(order_of(value, reference), magnitude_order::equal);
  }

  /* ----------------------------------------------------------------------------------- */

  /* Verify the reservation bounds and their overflow reporting.
   * Arrange: Digit and bit counts at the edges of the formulas, and the size_t maximum.
   * Act: Compute decimal_digit_bits and limbs_for_bits.
   * Expect: ceil(10d/3) bits, ceil(b/16)+1 limbs, and resource_limit on overflow.
   */
  TEST(J5_037_BigUnsigned, ReservationBoundsRoundUpAndReportOverflow)
  {
    /* Arrange */
    constexpr std::size_t c_max = std::numeric_limits<std::size_t>::max();
    /* Act */
    const auto zero_bits = detail::decimal_digit_bits(0U);
    const auto one_bits = detail::decimal_digit_bits(1U);
    const auto three_bits = detail::decimal_digit_bits(3U);
    const auto twenty_bits = detail::decimal_digit_bits(20U);
    const auto overflow_bits = detail::decimal_digit_bits(c_max);
    const auto zero_limbs = detail::limbs_for_bits(0U);
    const auto full_limbs = detail::limbs_for_bits(16U);
    const auto partial_limbs = detail::limbs_for_bits(17U);
    const auto overflow_limbs = detail::limbs_for_bits(c_max);
    /* Expect */
    ASSERT_TRUE(zero_bits.has_value() && one_bits.has_value() && three_bits.has_value() && twenty_bits.has_value());
    EXPECT_EQ(*zero_bits.value_if(), 0U);
    EXPECT_EQ(*one_bits.value_if(), 4U);
    EXPECT_EQ(*three_bits.value_if(), 10U);
    // 10^20 needs 67 bits; the bound must not be smaller.
    EXPECT_EQ(*twenty_bits.value_if(), 67U);
    ASSERT_FALSE(overflow_bits.has_value());
    EXPECT_EQ(overflow_bits.error_if()->code(), error_code::resource_limit);
    ASSERT_TRUE(zero_limbs.has_value() && full_limbs.has_value() && partial_limbs.has_value());
    EXPECT_EQ(*zero_limbs.value_if(), 1U);
    EXPECT_EQ(*full_limbs.value_if(), 2U);
    EXPECT_EQ(*partial_limbs.value_if(), 3U);
    ASSERT_FALSE(overflow_limbs.has_value());
    EXPECT_EQ(overflow_limbs.error_if()->code(), error_code::resource_limit);
  }
  /* ================================= End Test_J5_037 ================================= */
  /* =================================== Test_J5_038 =================================== */
  static_assert(detail::supports_floating_conversion<float>() == std::numeric_limits<float>::is_iec559);
  static_assert(detail::supports_floating_conversion<double>() == std::numeric_limits<double>::is_iec559);
  static_assert(!detail::supports_floating_conversion<std::int32_t>());

  /**
   * @brief Describe one special-value classification and its expected outcome.
   * @par Requirements
   * P038; J5-037; J5-038.
   */
  struct special_case
  {
      const char* name;
      detail::number_analysis analysis;  // Input analysis of a validated number.
      floating_non_finite_policy policy; // Input non-finite policy.
      bool fails;                        // Whether the helper returns non_finite.
      bool produces_value;               // Whether success holds a value rather than nullopt.
      double expected;                   // Expected value when produced; NaN means any NaN.
  };

  [[maybe_unused]] std::ostream& operator<<(std::ostream& stream, const special_case& value)
  {
    return stream << value.name;
  }

  class FloatingSpecialUnits : public ::testing::TestWithParam<special_case>
  {
  };

  constexpr double c_infinity = std::numeric_limits<double>::infinity();
  constexpr double c_nan = std::numeric_limits<double>::quiet_NaN();
  constexpr auto c_reject = floating_non_finite_policy::reject;
  constexpr auto c_allow = floating_non_finite_policy::allow;

  /* Verify exact zero keeps its sign, finite nonzero values defer and non-finite values follow policy.
   * Arrange: Select the case analysis and non-finite policy.
   * Act: Convert through the double and float special-value helpers.
   * Expect: The same outcome for both destinations, including the sign of zero and infinity.
   */
  TEST_P(FloatingSpecialUnits, AppliesSignAndNonFinitePolicy)
  {
    /* Arrange */
    const special_case& param = GetParam();
    floating_conversion_options options{};
    options.non_finite = param.policy;
    /* Act */
    const auto as_double = detail::convert_special_floating<double>(param.analysis, options);
    const auto as_float = detail::convert_special_floating<float>(param.analysis, options);
    /* Expect */
    ASSERT_EQ(as_double.has_value(), !param.fails);
    ASSERT_EQ(as_float.has_value(), !param.fails);
    if (param.fails)
    {
      EXPECT_EQ(as_double.error_if()->code(), error_code::numeric_conversion);
      ASSERT_TRUE(as_double.error_if()->numeric_reason().has_value());
      EXPECT_EQ(*as_double.error_if()->numeric_reason(), numeric_conversion_reason::non_finite);
      ASSERT_TRUE(as_float.error_if()->numeric_reason().has_value());
      EXPECT_EQ(*as_float.error_if()->numeric_reason(), numeric_conversion_reason::non_finite);
      return;
    }
    ASSERT_EQ(as_double.value_if()->has_value(), param.produces_value);
    ASSERT_EQ(as_float.value_if()->has_value(), param.produces_value);
    if (!param.produces_value)
    {
      return;
    }
    const double double_value = **as_double.value_if();
    const double float_value = static_cast<double>(**as_float.value_if());
    if (std::isnan(param.expected))
    {
      EXPECT_TRUE(std::isnan(double_value));
      EXPECT_TRUE(std::isnan(float_value));
      return;
    }
    EXPECT_EQ(double_value, param.expected);
    EXPECT_EQ(float_value, param.expected);
    EXPECT_EQ(std::signbit(double_value), std::signbit(param.expected));
    EXPECT_EQ(std::signbit(float_value), std::signbit(param.expected));
  }

  INSTANTIATE_TEST_SUITE_P(
    J5_038_FloatingSpecial, FloatingSpecialUnits,
    ::testing::Values(
      special_case{"PositiveDecimalZero", {number_kind::decimal, false, true, true}, c_reject, false, true, 0.0},
      special_case{"NegativeDecimalZero", {number_kind::decimal, true, true, true}, c_reject, false, true, -0.0},
      special_case{"NegativeHexZero", {number_kind::hexadecimal, true, true, true}, c_reject, false, true, -0.0},
      special_case{"FiniteNonzeroDefers", {number_kind::decimal, true, false, false}, c_reject, false, false, 0.0},
      special_case{"HexNonzeroDefers", {number_kind::hexadecimal, false, false, true}, c_allow, false, false, 0.0},
      special_case{"RejectInfinity", {number_kind::infinity, false, false, false}, c_reject, true, false, 0.0},
      special_case{"RejectNaN", {number_kind::nan, false, false, false}, c_reject, true, false, 0.0},
      special_case{"AllowInfinity", {number_kind::infinity, false, false, false}, c_allow, false, true, c_infinity},
      special_case{
        "AllowNegativeInfinity", {number_kind::infinity, true, false, false}, c_allow, false, true, -c_infinity},
      special_case{"AllowNaN", {number_kind::nan, true, false, false}, c_allow, false, true, c_nan}),
    [](const ::testing::TestParamInfo<special_case>& param_info)
    {
      return param_info.param.name;
    });
  /* ================================= End Test_J5_038 ================================= */
} // namespace
