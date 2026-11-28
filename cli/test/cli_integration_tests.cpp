// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 Razvan-Stefan Roman
#include "cli/cli_app.hpp"
#include "cli/cli_options.hpp"
#include "cli/inspect_command.hpp"
#include "cli/run_command.hpp"
#include "cli/validate_command.hpp"
#include "cli_fakes.hpp"

#include <array>
#include <clocale>
#include <cstddef>
#include <cstdint>
#include <gtest/gtest.h>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

// Cross-cutting units of the host CLI for #69: noexcept entry points, locale-independent
// output and the --max-* limits at their boundaries.

namespace
{
  using namespace adaptive_json5::cli;
  using adaptive_json5_test::fake_host;

  /* ======================================= Test_J5_003 ======================================= */
  /*
   * Compile-time checks: the CLI entry points are declared noexcept (J5-003).
   */
  static_assert(noexcept(run_cli(0, nullptr, std::declval<const environment&>())), "run_cli is noexcept");
  static_assert(noexcept(parse_arguments(0, nullptr)), "parse_arguments is noexcept");
  static_assert(noexcept(run_validate(std::declval<const options&>(), std::declval<const environment&>())),
                "run_validate is noexcept");
  static_assert(noexcept(run_inspect(std::declval<const options&>(), std::declval<const environment&>())),
                "run_inspect is noexcept");
  static_assert(noexcept(run_manifest(std::declval<const options&>(), std::declval<const environment&>())),
                "run_manifest is noexcept");
  /* ===================================== End Test_J5_003 ===================================== */

  /* ======================================= Test_J5_052 ======================================= */
  /**
   * @brief Switch LC_ALL to a decimal-comma locale for the test; restore on destruction.
   * @par Requirements
   * J5-052.
   */
  class comma_locale
  {
    public:
      comma_locale()
      {
        const char* const current = std::setlocale(LC_ALL, nullptr);
        m_previous = (current != nullptr) ? current : "C";
        constexpr std::array<const char*, 5> c_names{"de_DE.UTF-8", "de_DE.utf8", "de_DE", "German_Germany.1252",
                                                     "de-DE"};
        for (const char* name : c_names)
        {
          if (std::setlocale(LC_ALL, name) != nullptr)
          {
            m_active = std::localeconv()->decimal_point[0] == ',';
            break;
          }
        }
      }

      comma_locale(const comma_locale&) = delete;
      comma_locale& operator=(const comma_locale&) = delete;

      ~comma_locale()
      {
        static_cast<void>(std::setlocale(LC_ALL, m_previous.c_str()));
      }

      bool active() const noexcept
      {
        return m_active;
      }

    private:
      std::string m_previous;
      bool m_active{};
  };

  /*
   * Arrange: A JSON5 file with the decimal 1.5, in the default C locale.
   * Act: Run inspect in text and JSON format.
   * Expect: The double conversion is written as 1.5 (J5-052, J5-071); this case never
   *         skips, so it also runs where no decimal-comma locale is installed.
   */
  TEST(J5_052_CliDeterminism, InspectDoubleInTheCLocale)
  {
    /* Arrange */
    fake_host host;
    host.files["n.json5"] = "[1.5]";

    /* Act */
    const int text_exit = host.run({"inspect", "--syntax", "json5", "n.json5"});
    const std::string text = host.out;
    host.out.clear();
    const int json_exit = host.run({"inspect", "--diagnostics", "json", "--syntax", "json5", "n.json5"});
    const std::string json = host.out;

    /* Expect */
    EXPECT_EQ(text_exit, 0);
    EXPECT_EQ(json_exit, 0);
    EXPECT_NE(text.find("double 1.5)"), std::string::npos) << text;
    EXPECT_NE(json.find("\"double\": 1.5"), std::string::npos) << json;
  }

  //-----------------------------------------------------------------------------------------
  /*
   * Arrange: A JSON5 file with the decimal 1.5; the process locale switched to one whose
   *          decimal separator is a comma.
   * Act: Run inspect in text and JSON format.
   * Expect: The double conversion is written as 1.5 in both, as in the C locale (J5-052,
   *         J5-071). Finding G1: put_double uses snprintf("%.17g"), which follows LC_NUMERIC,
   *         so this fails until the formatting is locale-independent (for example std::to_chars).
   */
  TEST(J5_052_CliDeterminism, InspectDoubleIgnoresTheProcessLocale)
  {
    /* Arrange */
    fake_host host;
    host.files["n.json5"] = "[1.5]";
    const comma_locale locale;
    if (!locale.active())
    {
      GTEST_SKIP() << "no decimal-comma locale available";
    }

    /* Act */
    const int text_exit = host.run({"inspect", "--syntax", "json5", "n.json5"});
    const std::string text = host.out;
    host.out.clear();
    const int json_exit = host.run({"inspect", "--diagnostics", "json", "--syntax", "json5", "n.json5"});
    const std::string json = host.out;

    /* Expect */
    EXPECT_EQ(text_exit, 0);
    EXPECT_EQ(json_exit, 0);
    EXPECT_NE(text.find("double 1.5)"), std::string::npos) << text;
    EXPECT_EQ(text.find("1,5"), std::string::npos) << text;
    EXPECT_NE(json.find("\"double\": 1.5"), std::string::npos) << json;
    EXPECT_EQ(json.find("1,5"), std::string::npos) << json;
  }
  /* ===================================== End Test_J5_052 ===================================== */

  /* ======================================= Test_J5_047 ======================================= */
  struct limit_case
  {
      const char* name;
      const char* option;   // Input: the --max-* option under test.
      const char* document; // Input: the validated JSON text.
      std::size_t boundary; // Expected: smallest accepted value (the document's usage).
  };

  class J5_047_CliLimits : public testing::TestWithParam<limit_case>
  {
  };

  /*
   * Arrange: A JSON document whose usage of one limit is known.
   * Act: Run validate with the limit one below, equal to and one above that usage.
   * Expect: Below exits 2 with an "exceed" diagnostic; equal and above exit 0; no storage is left
   *         allocated (J5-047, J5-049, J5-070).
   */
  TEST_P(J5_047_CliLimits, BelowEqualAbove)
  {
    /* Arrange */
    const auto& fixture = GetParam();
    fake_host host;
    host.files["in.json"] = fixture.document;
    const auto run_with = [&host, &fixture](std::size_t value)
    {
      host.out.clear();
      host.err.clear();
      return host.run({"validate", "--syntax", "json", fixture.option, std::to_string(value), "in.json"});
    };

    /* Act */
    const int below = run_with(fixture.boundary - 1U);
    const std::string below_output = host.out + host.err;
    const int equal = run_with(fixture.boundary);
    const int above = run_with(fixture.boundary + 1U);

    /* Expect */
    EXPECT_EQ(below, 2);
    EXPECT_NE(below_output.find("exceed"), std::string::npos) << below_output;
    EXPECT_EQ(equal, 0) << host.err;
    EXPECT_EQ(above, 0) << host.err;
  }

  INSTANTIATE_TEST_SUITE_P(Cases, J5_047_CliLimits,
                           testing::Values(limit_case{"InputBytes", "--max-input-bytes", "[1, 2, 3]", 9U},
                                           limit_case{"Depth", "--max-depth", "[[[1]]]", 3U},
                                           limit_case{"Nodes", "--max-nodes", "[1, 2, 3]", 4U},
                                           limit_case{"Members", "--max-members", R"({"a": 1, "b": 2, "c": 3})", 3U},
                                           limit_case{"StringUnits", "--max-string-units", R"(["abcde"])", 5U}),
                           [](const testing::TestParamInfo<limit_case>& case_info)
                           {
                             return std::string{case_info.param.name};
                           });

#if defined(ADAPTIVE_JSON5_CLI_HAS_SCHEMA)
  //-----------------------------------------------------------------------------------------
  /*
   * Arrange: A schema and an instance, each sized to the --max-input-bytes boundary.
   * Act: Validate with --schema at the boundary of the larger file and one below it.
   * Expect: The bound applies to the schema file too: below exits 2, equal exits 0 (J5-047).
   */
  TEST(J5_047_CliLimits, InputBytesBoundsTheSchemaFile)
  {
    /* Arrange */
    fake_host host;
    host.files["s.json"] = R"({"type": "array"})";
    host.files["in.json"] = "[1]";
    const std::size_t boundary = host.files["s.json"].size();

    /* Act */
    const int below = host.run({"validate", "--syntax", "json", "--max-input-bytes", std::to_string(boundary - 1U),
                                "--schema", "s.json", "in.json"});
    const int equal = host.run(
      {"validate", "--syntax", "json", "--max-input-bytes", std::to_string(boundary), "--schema", "s.json", "in.json"});

    /* Expect */
    EXPECT_EQ(below, 2);
    EXPECT_EQ(equal, 0) << host.err;
  }
#endif
  /* ===================================== End Test_J5_047 ===================================== */
} // namespace
