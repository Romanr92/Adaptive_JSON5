// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 Razvan-Stefan Roman
#include "adaptive_json5/version.hpp"

#include <cstdint>
#include <gtest/gtest.h>
#include <string_view>

namespace
{
  using namespace adaptive_json5;

  /* ===================================== Test_J5_093_Version ===================================== */
  /*
   * Arrange: The generated version header and the version CMake passes to this test.
   * Act: Compare the header's values with project(AdaptiveJSON5 VERSION ...).
   * Expect: The same text and the same major, minor and patch numbers (J5-093).
   */
  TEST(J5_093_Version, HeaderMatchesTheCMakeVersion)
  {
    EXPECT_EQ(c_header_version.text, std::string_view{ADAPTIVE_JSON5_TEST_PROJECT_VERSION});
    EXPECT_EQ(c_header_version.major, static_cast<std::uint32_t>(ADAPTIVE_JSON5_TEST_VERSION_MAJOR));
    EXPECT_EQ(c_header_version.minor, static_cast<std::uint32_t>(ADAPTIVE_JSON5_TEST_VERSION_MINOR));
    EXPECT_EQ(c_header_version.patch, static_cast<std::uint32_t>(ADAPTIVE_JSON5_TEST_VERSION_PATCH));
  }

  /*
   * Arrange: This test is compiled with the same exception, RTTI and Eisel-Lemire settings as
   *          the library.
   * Act: Read the build options from the header.
   * Expect: They match the compiler's own feature macros and the CMake option (J5-093).
   */
  TEST(J5_093_Version, HeaderReportsTheBuildOptions)
  {
#if defined(__cpp_exceptions) || defined(__EXCEPTIONS)
    EXPECT_TRUE(c_header_version.exceptions);
#else
    EXPECT_FALSE(c_header_version.exceptions);
#endif
#if defined(__cpp_rtti) || defined(__GXX_RTTI)
    EXPECT_TRUE(c_header_version.rtti);
#else
    EXPECT_FALSE(c_header_version.rtti);
#endif
    EXPECT_EQ(c_header_version.eisel_lemire, ADAPTIVE_JSON5_TEST_EISEL_LEMIRE != 0);
  }

  /*
   * Arrange: The linked library and the headers from the same build.
   * Act: Call library_version().
   * Expect: Every field equals c_header_version, so a consumer can detect a mismatch (J5-093).
   */
  TEST(J5_093_Version, LibraryMatchesTheHeader)
  {
    const version_info library = library_version();
    EXPECT_EQ(library.major, c_header_version.major);
    EXPECT_EQ(library.minor, c_header_version.minor);
    EXPECT_EQ(library.patch, c_header_version.patch);
    EXPECT_EQ(library.text, c_header_version.text);
    EXPECT_EQ(library.exceptions, c_header_version.exceptions);
    EXPECT_EQ(library.rtti, c_header_version.rtti);
    EXPECT_EQ(library.eisel_lemire, c_header_version.eisel_lemire);
  }
} // namespace
