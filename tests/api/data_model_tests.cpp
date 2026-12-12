// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 Razvan-Stefan Roman
//
// Data-model assumptions of the parser library (J5-101, #136, review FS-06). Each assumption
// documented in docs/embedded.md has a compile-time check and, where it can be observed, a
// run-time check, so a target that does not meet it fails to build or fails a named case.
#include "adaptive_json5/adaptive_json5.hpp"

#include <climits>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <gtest/gtest.h>
#include <limits>
#include <type_traits>

namespace
{
  using namespace adaptive_json5;

  /* Verify a byte has eight bits, so one char holds exactly one UTF-8 code unit.
   * Arrange: The implementation's CHAR_BIT and unsigned char range.
   * Act: Compare them with an octet.
   * Expect: CHAR_BIT is 8 and unsigned char spans 0..255.
   */
  TEST(J5_101_DataModel, BytesAreOctets)
  {
    static_assert(CHAR_BIT == 8, "UTF-8 input is read one octet per char");
    static_assert(std::numeric_limits<unsigned char>::max() == 255U, "unsigned char must hold one octet");
    EXPECT_EQ(sizeof(std::byte), 1U);
  }

  /* Verify signed integers use two's complement.
   * Arrange: Minimum values and the conversion of -1 to unsigned.
   * Act: Compare them with the two's-complement results.
   * Expect: INT64_MIN is -INT64_MAX - 1, and -1 converts to all bits set.
   */
  TEST(J5_101_DataModel, SignedIntegersAreTwosComplement)
  {
    static_assert(std::numeric_limits<std::int64_t>::min() == -std::numeric_limits<std::int64_t>::max() - 1,
                  "integer conversion relies on the two's-complement range");
    static_assert(static_cast<std::uint32_t>(std::int32_t{-1}) == UINT32_MAX, "-1 must convert to all bits set");
    const std::int32_t minus_one = -1;
    std::uint32_t bits = 0U;
    std::memcpy(&bits, &minus_one, sizeof(bits));
    EXPECT_EQ(bits, UINT32_MAX);
  }

  /* Verify the fixed-width and pointer-sized integer types the library uses exist.
   * Arrange: std::int64_t, std::uint64_t, std::uint32_t and std::uintptr_t.
   * Act: Round-trip an object address through std::uintptr_t.
   * Expect: The types exist and the address survives the round trip.
   */
  TEST(J5_101_DataModel, FixedWidthAndPointerSizedIntegersExist)
  {
    static_assert(sizeof(std::int64_t) == 8U && sizeof(std::uint64_t) == 8U && sizeof(std::uint32_t) == 4U,
                  "fixed-width integers must be available");
    static_assert(sizeof(std::uintptr_t) >= sizeof(void*), "std::uintptr_t must hold an object address");
    int object = 0;
    void* const original = &object;
    // Test-only: the library reads addresses this way for alignment and overlap checks (DEV-003).
    const auto address = reinterpret_cast<std::uintptr_t>(original);
    EXPECT_EQ(reinterpret_cast<void*>(address), original);
  }

  /* Verify every public object fits the strictest fundamental alignment.
   * Arrange: The alignment of std::max_align_t and of the public document and value types.
   * Act: Compare them.
   * Expect: max_align_t has a power-of-two alignment no smaller than any public type's.
   */
  TEST(J5_101_DataModel, PublicTypesNeedNoExtendedAlignment)
  {
    constexpr std::size_t c_max = alignof(std::max_align_t);
    static_assert((c_max & (c_max - 1U)) == 0U, "alignments are powers of two");
    static_assert(alignof(json5_document) <= c_max && alignof(json5_value) <= c_max && alignof(error) <= c_max &&
                    alignof(value_view) <= c_max && alignof(storage_callbacks) <= c_max,
                  "caller storage aligned to max_align_t must hold every public object");
    EXPECT_GE(c_max, alignof(std::uint64_t));
  }

  /* Verify the execution character set is ASCII-compatible for the characters the grammar uses.
   * Arrange: Character literals for JSON5 punctuation, digits and letters.
   * Act: Compare their values with the UTF-8 octets the parser matches.
   * Expect: Each literal has its ASCII value, and digits are contiguous.
   */
  TEST(J5_101_DataModel, ExecutionCharactersAreAscii)
  {
    static_assert('"' == 0x22 && '\'' == 0x27 && '{' == 0x7B && '}' == 0x7D && '[' == 0x5B && ']' == 0x5D,
                  "punctuation must have its ASCII value");
    static_assert(('9' - '0') == 9 && 'A' == 0x41 && 'a' == 0x61 && '\n' == 0x0A,
                  "digits, letters and LF must have their ASCII values");
    const char multibyte[] = "\xE2\x80\xA8"; // U+2028 LINE SEPARATOR in UTF-8
    EXPECT_EQ(static_cast<unsigned char>(multibyte[0]), 0xE2U);
  }

  /* Verify float and double are IEEE 754 binary32 and binary64, as the exact conversions assume.
   * Arrange: std::numeric_limits for float and double.
   * Act: Check the IEC 559 flag and the significand widths.
   * Expect: Both are IEC 559 with 24 and 53 significand bits.
   */
  TEST(J5_101_DataModel, FloatingTypesAreIeee754)
  {
    static_assert(std::numeric_limits<double>::is_iec559 && std::numeric_limits<double>::digits == 53,
                  "double must be IEEE 754 binary64");
    static_assert(std::numeric_limits<float>::is_iec559 && std::numeric_limits<float>::digits == 24,
                  "float must be IEEE 754 binary32");
    EXPECT_EQ(std::ldexp(1.0, -1074), std::numeric_limits<double>::denorm_min());
  }
} // namespace
