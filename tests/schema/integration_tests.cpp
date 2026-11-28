// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 Razvan-Stefan Roman
#include "adaptive_json5/memory/accounted_storage.hpp"
#include "adaptive_json5/memory/buffer_arena.hpp"
#include "adaptive_json5/options.hpp"
#include "adaptive_json5/parser.hpp"
#include "adaptive_json5/schema.hpp"
#include "schema_test_storage.hpp"

#include <array>
#include <atomic>
#include <clocale>
#include <cstddef>
#include <cstdlib>
#include <gtest/gtest.h>
#include <optional>
#include <string>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

// Cross-cutting integration units of the schema engine for #69: exception independence,
// determinism, concurrency, reuse, failure injection and budget boundaries.

namespace
{
  using namespace adaptive_json5;
  using adaptive_json5_test::schema_test_storage;

  /**
   * @brief Compile text alone in a fresh registry with the given storage and limits.
   * @par Requirements
   * J5-046; J5-066.
   * @note The registry and its storage are destroyed before returning (J5-066).
   */
  result<compiled_schema, schema_error> compile_text(const std::string& text, schema_test_storage& result_provider,
                                                     schema_test_storage& scratch_provider,
                                                     schema_compile_limits limits = {})
  {
    schema_test_storage registry_provider;
    accounted_storage storage{registry_provider.callbacks(), 1U << 22U};
    auto registry = schema_registry::create(storage, 1U);
    if (!registry.has_value())
    {
      return result<compiled_schema, schema_error>::failure(*registry.error_if());
    }
    const auto added = registry.value_if()->add({text.data(), text.size()});
    if (!added.has_value())
    {
      return result<compiled_schema, schema_error>::failure(*added.error_if());
    }
    compile_options options{};
    options.limits = limits;
    options.result_storage = result_provider.callbacks();
    options.scratch_storage = scratch_provider.callbacks();
    return compile_schema(*registry.value_if(), c_default_schema_base_uri, schema_dialect::draft_07, options);
  }

  /**
   * @brief A compiled schema that outlives its registry.
   * @par Requirements
   * J5-066.
   */
  struct compiled_fixture
  {
      schema_test_storage result_provider;
      std::optional<compiled_schema> compiled;

      explicit compiled_fixture(const std::string& text)
      {
        schema_test_storage scratch_provider;
        auto outcome = compile_text(text, result_provider, scratch_provider);
        EXPECT_TRUE(outcome.has_value()) << text;
        if (outcome.has_value())
        {
          compiled.emplace(std::move(*outcome.value_if()));
        }
      }
  };

  /**
   * @brief A parsed JSON5 instance owning its values.
   * @par Requirements
   * J5-040.
   */
  struct parsed_fixture
  {
      schema_test_storage provider;
      accounted_storage accounting;
      std::optional<parsed_document> parsed;

      explicit parsed_fixture(const std::string& text, parse_options options = {})
          : accounting(provider.callbacks(), options.limits.max_owned_bytes)
      {
        auto outcome = parse_document({text.data(), text.size()}, options, accounting);
        EXPECT_TRUE(outcome.has_value()) << text;
        if (outcome.has_value())
        {
          parsed.emplace(std::move(*outcome.value_if()));
        }
      }
  };

  /**
   * @brief Outcome of one validation: 1 valid, 0 invalid, otherwise the error code.
   * @par Requirements
   * J5-063.
   */
  struct outcome_summary
  {
      int verdict = -1;
      std::optional<schema_error_code> code{};
      std::optional<schema_limit_reason> reason{};
  };

  /**
   * @brief Validate with fresh work and report storage; checks the work storage is released.
   * @par Requirements
   * J5-051; J5-063.
   */
  outcome_summary run_validate(const compiled_schema& schema, const parsed_fixture& instance,
                               validation_options options = {})
  {
    schema_test_storage work_provider;
    schema_test_storage report_provider;
    options.work_storage = work_provider.callbacks();
    options.report_storage = report_provider.callbacks();
    outcome_summary summary{};
    {
      const auto outcome = validate(schema, instance.parsed->values, options);
      EXPECT_EQ(work_provider.live_bytes, 0U);
      if (outcome.has_value())
      {
        summary.verdict = outcome.value_if()->valid() ? 1 : 0;
      }
      else
      {
        summary.code = outcome.error_if()->code();
        summary.reason = outcome.error_if()->limit_reason();
      }
    }
    return summary;
  }

  /**
   * @brief A text of count nested `{"not": ...}` levels around true.
   * @par Requirements
   * J5-048.
   */
  std::string nested_not(std::size_t count)
  {
    std::string text;
    for (std::size_t level = 0U; level < count; ++level)
    {
      text += R"({"not": )";
    }
    text += "true";
    text.append(count, '}');
    return text;
  }

  /**
   * @brief A text of count nested arrays around 0.
   * @par Requirements
   * J5-048.
   */
  std::string nested_array(std::size_t count, const char* leaf = "0")
  {
    return std::string(count, '[') + leaf + std::string(count, ']');
  }

  /* ======================================= Test_J5_003 ======================================= */
  /*
   * Compile-time checks: every public schema entry point is declared noexcept (J5-003).
   */
  static_assert(noexcept(schema_registry::create(std::declval<accounted_storage&>(), 1U)), "create is noexcept");
  static_assert(noexcept(std::declval<schema_registry&>().add(input_view{})), "add is noexcept");
  static_assert(noexcept(std::declval<schema_registry&>().add(std::string_view{}, input_view{})),
                "add with a base URI is noexcept");
  static_assert(noexcept(compile_schema(std::declval<const schema_registry&>(), c_default_schema_base_uri,
                                        schema_dialect::draft_07, std::declval<const compile_options&>())),
                "compile_schema is noexcept");
  static_assert(noexcept(validate(std::declval<const compiled_schema&>(), std::declval<const document&>(),
                                  std::declval<const validation_options&>())),
                "validate is noexcept");
  static_assert(noexcept(format_assertion_supported(std::string_view{})), "format query is noexcept");
  static_assert(std::is_nothrow_move_constructible<schema_registry>::value, "registry move");
  static_assert(std::is_nothrow_move_constructible<compiled_schema>::value, "compiled schema move");
  static_assert(std::is_nothrow_move_constructible<validation_report>::value, "report move");
  static_assert(std::is_nothrow_destructible<schema_registry>::value, "registry destruction");
  static_assert(std::is_nothrow_destructible<compiled_schema>::value, "compiled schema destruction");
  static_assert(std::is_nothrow_destructible<validation_report>::value, "report destruction");
  static_assert(noexcept(std::declval<const validation_report&>().valid()), "valid is noexcept");
  static_assert(noexcept(std::declval<const validation_report&>().diagnostic(0U)), "diagnostic is noexcept");
  static_assert(noexcept(std::declval<const compiled_schema&>().node_count()), "node_count is noexcept");

  /*
   * Arrange: An invalid schema, an allocation failure and an exhausted budget.
   * Act: Compile and validate, in whichever exception mode this binary was built.
   * Expect: Each failure is an explicit error value with the same code in both modes (J5-003).
   */
  TEST(J5_003_SchemaExceptionIndependence, FailuresAreErrorValuesInThisMode)
  {
    /* Arrange */
    schema_test_storage result_provider;
    schema_test_storage scratch_provider;
    schema_test_storage failing_provider;
    failing_provider.fail_on = 1U;
    const compiled_fixture schema{R"({"items": {"type": "integer"}})"};
    const parsed_fixture instance{"[1, 2, 3]"};
    validation_options tight{};
    tight.budget.max_work_steps = 1U;

    /* Act */
    const auto invalid = compile_text(R"({"type": 5})", result_provider, scratch_provider);
    const auto exhausted = compile_text("{}", failing_provider, scratch_provider);
    const auto limited = run_validate(*schema.compiled, instance, tight);

    /* Expect */
    ASSERT_FALSE(invalid.has_value());
    EXPECT_EQ(invalid.error_if()->code(), schema_error_code::invalid_schema);
    ASSERT_FALSE(exhausted.has_value());
    EXPECT_EQ(exhausted.error_if()->code(), schema_error_code::allocation_failure);
    EXPECT_EQ(limited.code, std::optional<schema_error_code>{schema_error_code::resource_limit});
    EXPECT_EQ(limited.reason, std::optional<schema_limit_reason>{schema_limit_reason::max_work_steps});
  }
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
            m_active = true;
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
        return m_active && (std::localeconv()->decimal_point[0] == ',');
      }

    private:
      std::string m_previous;
      bool m_active{};
  };

  /**
   * @brief Set (or replace) an environment variable for the test.
   * @par Requirements
   * J5-052.
   */
  void set_environment(const char* name, const char* value)
  {
#if defined(_WIN32)
    static_cast<void>(_putenv_s(name, value));
#else
    static_cast<void>(setenv(name, value, 1));
#endif
  }

  struct determinism_case
  {
      const char* name;
      const char* schema;   // Input: schema text.
      const char* instance; // Input: instance text.
      int verdict;          // Expected: 1 valid, 0 invalid.
  };

  class J5_052_SchemaDeterminism : public testing::TestWithParam<determinism_case>
  {
  };

  /*
   * Arrange: The same cases in the default C locale and unchanged environment.
   * Act: Validate twice, each time with a freshly compiled schema and parsed instance.
   * Expect: The Draft-07 verdict both times (J5-052); this case never skips, so it also runs
   *         where no decimal-comma locale is installed.
   */
  TEST_P(J5_052_SchemaDeterminism, SameVerdictInTheCLocale)
  {
    /* Arrange */
    const auto& fixture = GetParam();
    const compiled_fixture first{fixture.schema};
    const compiled_fixture second{fixture.schema};
    const parsed_fixture instance{fixture.instance};
    ASSERT_TRUE(first.compiled.has_value());
    ASSERT_TRUE(second.compiled.has_value());

    /* Act */
    const auto once = run_validate(*first.compiled, instance);
    const auto again = run_validate(*second.compiled, instance);

    /* Expect */
    EXPECT_EQ(once.verdict, fixture.verdict);
    EXPECT_EQ(again.verdict, fixture.verdict);
  }

  //-----------------------------------------------------------------------------------------
  /*
   * Arrange: Number, multipleOf, format and pattern cases; a decimal-comma locale and changed
   *          TZ/LANG environment variables.
   * Act: Validate in the C locale, then again under the changed locale and environment.
   * Expect: The same verdict both times (J5-052); skipped when no decimal-comma locale exists.
   */
  TEST_P(J5_052_SchemaDeterminism, SameVerdictUnderChangedLocaleAndEnvironment)
  {
    /* Arrange */
    const auto& fixture = GetParam();
    const compiled_fixture schema{fixture.schema};
    const parsed_fixture instance{fixture.instance};
    ASSERT_TRUE(schema.compiled.has_value());

    /* Act */
    const auto before = run_validate(*schema.compiled, instance);
    int after = -1;
    bool switched = false;
    {
      const comma_locale locale;
      switched = locale.active();
      set_environment("TZ", "UTC+11");
      set_environment("LANG", "de_DE.UTF-8");
      set_environment("LC_NUMERIC", "de_DE.UTF-8");
      const compiled_fixture again{fixture.schema};
      const parsed_fixture reparsed{fixture.instance};
      after = run_validate(*again.compiled, reparsed).verdict;
    }
    if (!switched)
    {
      GTEST_SKIP() << "no decimal-comma locale available";
    }

    /* Expect */
    EXPECT_EQ(before.verdict, fixture.verdict);
    EXPECT_EQ(after, fixture.verdict);
  }

  INSTANTIATE_TEST_SUITE_P(
    Cases, J5_052_SchemaDeterminism,
    testing::Values(determinism_case{"DecimalMinimum", R"({"minimum": 1.5})", "1.25", 0},
                    determinism_case{"DecimalMaximum", R"({"maximum": 1.5})", "1.5", 1},
                    determinism_case{"MultipleOfDecimal", R"({"multipleOf": 0.1})", "0.3", 1},
                    determinism_case{"MultipleOfDecimalFails", R"({"multipleOf": 0.1})", "0.35", 0},
                    determinism_case{"ExponentConst", R"({"const": 1.5e3})", "1500", 1},
                    determinism_case{"EnumDecimal", R"({"enum": [2.5]})", "2.50", 1},
                    determinism_case{"PatternDigits", R"({"pattern": "^[0-9]+\\.[0-9]+$"})", R"("1.5")", 1},
                    determinism_case{"PatternRejectsComma", R"({"pattern": "^[0-9]+\\.[0-9]+$"})", R"("1,5")", 0},
                    determinism_case{"PatternWordClass", R"({"pattern": "^\\w+$"})", R"("straße")", 0}),
    [](const testing::TestParamInfo<determinism_case>& case_info)
    {
      return std::string{case_info.param.name};
    });
  /* ===================================== End Test_J5_052 ===================================== */

  /* ======================================= Test_J5_050 ======================================= */
  /*
   * Arrange: Eight threads, each with its own registry and storage.
   * Act: Compile the same and different schemas concurrently, then validate with each result.
   * Expect: Every thread gets the sequential outcome; invalid schemas fail alike (J5-050).
   */
  TEST(J5_050_SchemaConcurrency, ConcurrentCompilesWithSeparateRegistries)
  {
    /* Arrange */
    const std::array<std::string, 2> texts{R"({"properties": {"a": {"$ref": "#"}}, "maxProperties": 2})",
                                           R"({"type": 7})"};
    const parsed_fixture instance{R"({"a": {"a": {}}})"};
    std::vector<int> outcomes(8U, -2);
    std::vector<std::thread> threads;

    /* Act */
    for (std::size_t index = 0U; index < outcomes.size(); ++index)
    {
      threads.emplace_back(
        [&texts, &instance, &outcomes, index]()
        {
          for (int repeat = 0; repeat < 20; ++repeat)
          {
            schema_test_storage result_provider;
            schema_test_storage scratch_provider;
            const auto compiled = compile_text(texts[index % 2U], result_provider, scratch_provider);
            if (!compiled.has_value())
            {
              outcomes[index] = (compiled.error_if()->code() == schema_error_code::invalid_schema) ? -1 : -3;
              continue;
            }
            outcomes[index] = run_validate(*compiled.value_if(), instance).verdict;
          }
        });
    }
    for (auto& thread : threads)
    {
      thread.join();
    }

    /* Expect */
    for (std::size_t index = 0U; index < outcomes.size(); ++index)
    {
      EXPECT_EQ(outcomes[index], ((index % 2U) == 0U) ? 1 : -1) << index;
    }
  }

  //-----------------------------------------------------------------------------------------
  /*
   * Arrange: One compiled schema; threads validating a valid instance, an invalid instance, an
   *          instance with failing work storage and an instance with an exhausted budget.
   * Act: Validate repeatedly and concurrently, each thread with its own work storage.
   * Expect: Each thread gets its sequential outcome; failures in one context do not affect the
   *         others, and every storage is balanced (J5-050, J5-066).
   */
  TEST(J5_050_SchemaConcurrency, MixedSuccessFailureAndExhaustedContexts)
  {
    /* Arrange */
    const compiled_fixture schema{R"({"items": {"anyOf": [{"type": "string"}, {"$ref": "#"}]}, "maxItems": 3})"};
    const parsed_fixture valid{R"(["a", ["b", ["c"]]])"};
    const parsed_fixture invalid{"[1, 2, 3, 4]"};
    std::vector<outcome_summary> results(8U);
    std::vector<std::thread> threads;

    /* Act */
    for (std::size_t index = 0U; index < results.size(); ++index)
    {
      threads.emplace_back(
        [&schema, &valid, &invalid, &results, index]()
        {
          for (int repeat = 0; repeat < 30; ++repeat)
          {
            const std::size_t kind = index % 4U;
            if (kind == 2U)
            {
              schema_test_storage work_provider;
              schema_test_storage report_provider;
              work_provider.fail_on = 1U;
              validation_options options{};
              options.work_storage = work_provider.callbacks();
              options.report_storage = report_provider.callbacks();
              const auto outcome = validate(*schema.compiled, valid.parsed->values, options);
              results[index].code =
                outcome.has_value() ? std::nullopt : std::optional<schema_error_code>{outcome.error_if()->code()};
              continue;
            }
            validation_options options{};
            options.budget.max_depth = (kind == 3U) ? 1U : options.budget.max_depth;
            results[index] = run_validate(*schema.compiled, (kind == 1U) ? invalid : valid, options);
          }
        });
    }
    for (auto& thread : threads)
    {
      thread.join();
    }

    /* Expect */
    for (std::size_t index = 0U; index < results.size(); ++index)
    {
      switch (index % 4U)
      {
      case 0U:
        EXPECT_EQ(results[index].verdict, 1) << index;
        break;
      case 1U:
        EXPECT_EQ(results[index].verdict, 0) << index;
        break;
      case 2U:
        EXPECT_EQ(results[index].code, std::optional<schema_error_code>{schema_error_code::allocation_failure})
          << index;
        break;
      default:
        EXPECT_EQ(results[index].reason, std::optional<schema_limit_reason>{schema_limit_reason::max_depth}) << index;
        break;
      }
    }
  }
  /* ===================================== End Test_J5_050 ===================================== */

  /* ======================================= Test_J5_051 ======================================= */
  /*
   * Arrange: One registry and its storage.
   * Act: Add a malformed resource, then a valid one; compile with failing result storage, then
   *      with working storage; compile with an exhausted step limit, then with the default.
   * Expect: Each failure leaves the registry reusable and publishes nothing; the later
   *         operations succeed; all storage is balanced (J5-051).
   */
  TEST(J5_051_SchemaReuse, RegistryIsReusableAfterSyntaxOomAndLimitFailures)
  {
    /* Arrange */
    schema_test_storage registry_provider;
    accounted_storage storage{registry_provider.callbacks(), 1U << 22U};
    auto registry = schema_registry::create(storage, 2U);
    ASSERT_TRUE(registry.has_value());
    const std::string malformed{R"({"type": )"};
    const std::string text{R"({"items": {"$ref": "#"}, "minItems": 1})"};

    /* Act */
    const auto bad_add = registry.value_if()->add({malformed.data(), malformed.size()});
    const std::size_t size_after_bad_add = registry.value_if()->size();
    const auto good_add = registry.value_if()->add({text.data(), text.size()});
    std::vector<schema_error_code> failures;
    for (const std::size_t fail_on : {std::size_t{1U}, std::size_t{0U}})
    {
      schema_test_storage result_provider;
      schema_test_storage scratch_provider;
      result_provider.fail_on = fail_on;
      compile_options options{};
      options.result_storage = result_provider.callbacks();
      options.scratch_storage = scratch_provider.callbacks();
      const auto compiled =
        compile_schema(*registry.value_if(), c_default_schema_base_uri, schema_dialect::draft_07, options);
      failures.push_back(compiled.has_value() ? schema_error_code{} : compiled.error_if()->code());
      EXPECT_EQ(scratch_provider.live_bytes, 0U);
    }
    for (const std::size_t steps : {std::size_t{1U}, schema_compile_limits{}.max_compile_steps})
    {
      schema_test_storage result_provider;
      schema_test_storage scratch_provider;
      compile_options options{};
      options.limits.max_compile_steps = steps;
      options.result_storage = result_provider.callbacks();
      options.scratch_storage = scratch_provider.callbacks();
      const auto compiled =
        compile_schema(*registry.value_if(), c_default_schema_base_uri, schema_dialect::draft_07, options);
      failures.push_back(compiled.has_value() ? schema_error_code{} : compiled.error_if()->code());
      if (!compiled.has_value())
      {
        EXPECT_EQ(result_provider.live_bytes, 0U);
      }
    }

    /* Expect */
    EXPECT_FALSE(bad_add.has_value());
    EXPECT_EQ(size_after_bad_add, 0U);
    EXPECT_TRUE(good_add.has_value());
    EXPECT_EQ(registry.value_if()->size(), 1U);
    EXPECT_EQ(failures, (std::vector<schema_error_code>{schema_error_code::allocation_failure, schema_error_code{},
                                                        schema_error_code::resource_limit, schema_error_code{}}));
  }

  //-----------------------------------------------------------------------------------------
  /*
   * Arrange: One compiled schema and one work storage provider reused across runs.
   * Act: Alternate valid, invalid, allocation-failing and budget-exhausted validations.
   * Expect: Each run gets its own outcome, the work storage is empty after every run and the
   *         compiled schema is unchanged (J5-051, J5-066).
   */
  TEST(J5_051_SchemaReuse, WorkStorageIsReusableAfterFailures)
  {
    /* Arrange */
    const compiled_fixture schema{R"({"items": {"type": "integer"}, "uniqueItems": true})"};
    const parsed_fixture valid{"[1, 2, 3]"};
    const parsed_fixture invalid{"[1, 1]"};
    schema_test_storage work_provider;
    schema_test_storage report_provider;
    const std::size_t nodes = schema.compiled->node_count();
    std::vector<int> verdicts;

    /* Act */
    for (int round = 0; round < 3; ++round)
    {
      for (int kind = 0; kind < 4; ++kind)
      {
        validation_options options{};
        work_provider.attempts = 0U;
        work_provider.fail_on = (kind == 2) ? 1U : 0U;
        options.budget.max_work_steps = (kind == 3) ? 1U : options.budget.max_work_steps;
        options.work_storage = work_provider.callbacks();
        options.report_storage = report_provider.callbacks();
        const auto outcome = validate(
          *schema.compiled, ((kind == 1) || (kind == 3)) ? invalid.parsed->values : valid.parsed->values, options);
        verdicts.push_back(outcome.has_value() ? (outcome.value_if()->valid() ? 1 : 0)
                                               : (10 + static_cast<int>(outcome.error_if()->code())));
        EXPECT_EQ(work_provider.live_bytes, 0U);
      }
    }

    /* Expect */
    const int oom = 10 + static_cast<int>(schema_error_code::allocation_failure);
    const int limit = 10 + static_cast<int>(schema_error_code::resource_limit);
    EXPECT_EQ(verdicts, (std::vector<int>{1, 0, oom, limit, 1, 0, oom, limit, 1, 0, oom, limit}));
    EXPECT_EQ(schema.compiled->node_count(), nodes);
  }
  /* ===================================== End Test_J5_051 ===================================== */

  /* ======================================= Test_J5_063 ======================================= */
  /*
   * Arrange: A schema whose first item fails an assertion and whose later items exhaust the
   *          work budget, cancellation or work storage; collect-all mode.
   * Act: Validate.
   * Expect: The operational failure wins: an error value, not an invalid report, so an
   *         assertion failure followed by exhaustion stays distinguishable (J5-063).
   */
  TEST(J5_063_SchemaOutcomes, AssertionFailureThenOperationalFailureIsAnError)
  {
    /* Arrange */
    const compiled_fixture schema{R"({"items": {"type": "string"}})"};
    const parsed_fixture instance{"[1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12]"};
    validation_options collect{};
    collect.mode = evaluation_mode::collect_all;
    const auto complete = run_validate(*schema.compiled, instance, collect);
    validation_options limited = collect;
    limited.budget.max_work_steps = 6U;
    std::atomic<int> polls{0};
    validation_options cancelled = collect;
    cancelled.cancellation.context = &polls;
    cancelled.cancellation.poll = [](void* context) noexcept
    {
      return static_cast<std::atomic<int>*>(context)->fetch_add(1) >= 3;
    };

    /* Act */
    const auto exhausted = run_validate(*schema.compiled, instance, limited);
    const auto stopped = run_validate(*schema.compiled, instance, cancelled);

    /* Expect */
    EXPECT_EQ(complete.verdict, 0);
    EXPECT_EQ(exhausted.verdict, -1);
    EXPECT_EQ(exhausted.code, std::optional<schema_error_code>{schema_error_code::resource_limit});
    EXPECT_EQ(exhausted.reason, std::optional<schema_limit_reason>{schema_limit_reason::max_work_steps});
    EXPECT_EQ(stopped.verdict, -1);
    EXPECT_EQ(stopped.code, std::optional<schema_error_code>{schema_error_code::cancelled});
  }
  /* ===================================== End Test_J5_063 ===================================== */

  /* ======================================= Test_J5_098 ======================================= */
  /*
   * Arrange: A schema using $ref, combinators, pattern, uniqueItems and format; result storage
   *          failing at each allocation attempt in turn.
   * Act: Compile until an attempt succeeds, then validate with work and report storage failing
   *      at each attempt in turn.
   * Expect: Every failure is allocation_failure with no result, all storage is balanced and the
   *         sweep ends in the unfailed outcome (J5-045, J5-046, J5-098), in this exception mode.
   */
  TEST(J5_098_SchemaFaultInjection, FailsEveryAllocationOfCompileAndValidate)
  {
    /* Arrange */
    const std::string text{
      R"({"definitions": {"s": {"type": "string", "pattern": "^[a-z]+$", "format": "hostname"}},)"
      R"( "type": "array", "uniqueItems": true,)"
      R"( "items": {"anyOf": [{"$ref": "#/definitions/s"}, {"type": "integer", "multipleOf": 3}]}})"};
    const parsed_fixture instance{R"(["ab", 3, "c", 4])"};
    std::size_t compile_failures = 0U;
    std::optional<compiled_fixture> kept;

    /* Act */
    for (std::size_t fail_on = 1U; fail_on < 10000U; ++fail_on)
    {
      schema_test_storage result_provider;
      schema_test_storage scratch_provider;
      result_provider.fail_on = fail_on;
      scratch_provider.fail_on = fail_on;
      const auto compiled = compile_text(text, result_provider, scratch_provider);
      EXPECT_EQ(scratch_provider.live_bytes, 0U) << fail_on;
      if (compiled.has_value())
      {
        break;
      }
      ASSERT_EQ(compiled.error_if()->code(), schema_error_code::allocation_failure) << fail_on;
      ++compile_failures;
    }
    kept.emplace(text);
    ASSERT_TRUE(kept->compiled.has_value());
    std::size_t validate_failures = 0U;
    int final_verdict = -1;
    for (std::size_t fail_on = 1U; fail_on < 10000U; ++fail_on)
    {
      schema_test_storage work_provider;
      schema_test_storage report_provider;
      work_provider.fail_on = fail_on;
      report_provider.fail_on = fail_on;
      validation_options options{};
      options.mode = evaluation_mode::collect_all;
      options.work_storage = work_provider.callbacks();
      options.report_storage = report_provider.callbacks();
      const auto outcome = validate(*kept->compiled, instance.parsed->values, options);
      EXPECT_EQ(work_provider.live_bytes, 0U) << fail_on;
      if (outcome.has_value())
      {
        final_verdict = outcome.value_if()->valid() ? 1 : 0;
        break;
      }
      ASSERT_EQ(outcome.error_if()->code(), schema_error_code::allocation_failure) << fail_on;
      ++validate_failures;
    }

    /* Expect */
    EXPECT_GT(compile_failures, 0U);
    EXPECT_GT(validate_failures, 0U);
    EXPECT_EQ(final_verdict, 0);
  }
  /* ===================================== End Test_J5_098 ===================================== */

  /* ======================================= Test_J5_101 ======================================= */
  /**
   * @brief Fixed, statically allocated byte buffers for a heap-free schema run.
   * @par Requirements
   * J5-101.
   * @note Static storage keeps the buffers off the test thread's stack.
   */
  struct fixed_buffers
  {
      alignas(std::max_align_t) std::array<std::byte, 1U << 20U> registry;
      alignas(std::max_align_t) std::array<std::byte, 1U << 20U> result;
      alignas(std::max_align_t) std::array<std::byte, 1U << 22U> scratch;
      alignas(std::max_align_t) std::array<std::byte, 1U << 20U> instance;
      alignas(std::max_align_t) std::array<std::byte, 1U << 16U> work;
      alignas(std::max_align_t) std::array<std::byte, 1U << 16U> report;
  };

  /**
   * @brief The buffers of J5_101_FixedStorage.
   * @par Requirements
   * J5-101.
   */
  fixed_buffers& buffers()
  {
    static fixed_buffers storage{};
    return storage;
  }

  /**
   * @brief Outcome of one heap-free run: compile error, validate error or verdict.
   * @par Requirements
   * J5-101.
   */
  struct fixed_run
  {
      std::optional<schema_error_code> compile_error{};
      std::optional<schema_error_code> validate_error{};
      int verdict = -1;
      std::size_t live = 0U; // Live arena allocations after everything is destroyed.
  };

  /**
   * @brief Register, compile and validate using only buffer_arena storage of the given sizes.
   * @par Requirements
   * J5-101; J5-046.
   */
  fixed_run run_fixed(std::size_t scratch_bytes, std::size_t work_bytes, const std::string& schema_text,
                      const std::string& instance_text)
  {
    fixed_buffers& memory = buffers();
    buffer_arena registry_arena{memory.registry.data(), memory.registry.size()};
    buffer_arena result_arena{memory.result.data(), memory.result.size()};
    buffer_arena scratch_arena{memory.scratch.data(), scratch_bytes};
    buffer_arena instance_arena{memory.instance.data(), memory.instance.size()};
    buffer_arena work_arena{memory.work.data(), work_bytes};
    buffer_arena report_arena{memory.report.data(), memory.report.size()};
    fixed_run run{};
    {
      accounted_storage registry_storage{registry_arena.callbacks(), memory.registry.size()};
      auto registry = schema_registry::create(registry_storage, 1U);
      EXPECT_TRUE(registry.has_value());
      EXPECT_TRUE(registry.value_if()->add({schema_text.data(), schema_text.size()}).has_value());
      accounted_storage instance_storage{instance_arena.callbacks(), parse_options{}.limits.max_owned_bytes};
      auto instance = parse_document({instance_text.data(), instance_text.size()}, parse_options{}, instance_storage);
      EXPECT_TRUE(instance.has_value());
      compile_options compile{};
      compile.result_storage = result_arena.callbacks();
      compile.scratch_storage = scratch_arena.callbacks();
      auto compiled =
        compile_schema(*registry.value_if(), c_default_schema_base_uri, schema_dialect::draft_07, compile);
      if (!compiled.has_value())
      {
        run.compile_error = compiled.error_if()->code();
      }
      else
      {
        validation_options options{};
        options.mode = evaluation_mode::collect_all;
        options.work_storage = work_arena.callbacks();
        options.report_storage = report_arena.callbacks();
        const auto report = validate(*compiled.value_if(), instance.value_if()->values, options);
        if (report.has_value())
        {
          run.verdict = report.value_if()->valid() ? 1 : 0;
        }
        else
        {
          run.validate_error = report.error_if()->code();
        }
        EXPECT_EQ(work_arena.live_allocations(), 0U);
      }
      EXPECT_EQ(scratch_arena.live_allocations(), 0U);
    }
    run.live = registry_arena.live_allocations() + result_arena.live_allocations() + scratch_arena.live_allocations() +
               instance_arena.live_allocations() + work_arena.live_allocations() + report_arena.live_allocations();
    return run;
  }

  /*
   * Arrange: A schema with $ref, anyOf, pattern and uniqueItems; an instance; every storage a
   *          buffer_arena over a fixed static buffer (no heap, no OS service).
   * Act: Register, compile and validate with ample buffers; then with the scratch buffer and
   *      the work buffer shrunk until each operation runs out of space.
   * Expect: The ample runs give the Draft-07 verdicts; each exhausted run returns
   *         allocation_failure from the operation whose buffer is too small; no arena has a
   *         live allocation afterwards (J5-101, J5-046, J5-051).
   */
  TEST(J5_101_FixedStorage, SchemaRunsInFixedCallerBuffers)
  {
    /* Arrange */
    const std::string schema{R"({"definitions": {"s": {"type": "string", "pattern": "^[a-z]+$"}}, "uniqueItems": true,)"
                             R"( "items": {"anyOf": [{"$ref": "#/definitions/s"}, {"type": "integer"}]}})"};
    const std::string valid{R"(["ab", 1, "c"])"};
    const std::string invalid{R"(["ab", "ab", "C"])"};
    const std::size_t scratch_bytes = buffers().scratch.size();
    const std::size_t work_bytes = buffers().work.size();

    /* Act */
    const fixed_run passes = run_fixed(scratch_bytes, work_bytes, schema, valid);
    const fixed_run fails = run_fixed(scratch_bytes, work_bytes, schema, invalid);
    const fixed_run no_scratch = run_fixed(4096U, work_bytes, schema, valid);
    const fixed_run no_work = run_fixed(scratch_bytes, 64U, schema, valid);

    /* Expect */
    EXPECT_EQ(passes.verdict, 1);
    EXPECT_EQ(fails.verdict, 0);
    EXPECT_EQ(no_scratch.compile_error, std::optional<schema_error_code>{schema_error_code::allocation_failure});
    EXPECT_EQ(no_work.compile_error, std::nullopt);
    EXPECT_EQ(no_work.validate_error, std::optional<schema_error_code>{schema_error_code::allocation_failure});
    EXPECT_EQ(passes.live + fails.live + no_scratch.live + no_work.live, 0U);
  }
  /* ===================================== End Test_J5_101 ===================================== */

  /* ======================================= Test_J5_048 ======================================= */
  /*
   * Arrange: Schemas nested to the parser's maximum depth (512), equal and above it.
   * Act: Register and compile them, which also runs the Draft-07 meta-schema check.
   * Expect: Depth 512 compiles and validates; depth 513 is rejected with a resource limit at
   *         registration, before any compile work (J5-048). The meta-schema check has no depth
   *         budget of its own (finding A3), so the equal case shows it stays bounded.
   */
  TEST(J5_048_SchemaTraversal, MetaSchemaCheckAtTheParserDepthBoundary)
  {
    /* Arrange */
    const std::size_t limit = resource_limits{}.max_depth;
    schema_test_storage result_provider;
    schema_test_storage scratch_provider;
    const parsed_fixture instance{"1"};

    /* Act */
    const auto equal = compile_text(nested_not(limit), result_provider, scratch_provider);
    schema_test_storage above_result;
    schema_test_storage above_scratch;
    const auto above = compile_text(nested_not(limit + 1U), above_result, above_scratch);

    /* Expect */
    ASSERT_TRUE(equal.has_value()) << static_cast<int>(equal.error_if()->code());
    // The default validation max_depth equals the parser depth, so the deepest schema needs a
    // larger evaluation budget; with the default it is a depth limit, not a verdict.
    validation_options deep{};
    deep.budget.max_depth = 4U * limit;
    EXPECT_EQ(run_validate(*equal.value_if(), instance, deep).verdict, ((limit % 2U) == 0U) ? 1 : 0);
    EXPECT_EQ(run_validate(*equal.value_if(), instance).reason,
              std::optional<schema_limit_reason>{schema_limit_reason::max_depth});
    EXPECT_EQ(scratch_provider.live_bytes, 0U);
    ASSERT_FALSE(above.has_value());
    EXPECT_EQ(above.error_if()->code(), schema_error_code::resource_limit);
  }

  //-----------------------------------------------------------------------------------------
  /*
   * Arrange: A recursive schema and arrays nested below, at and above the max_depth budget.
   * Act: Find the smallest max_depth that validates the deepest instance, then validate with
   *      that budget minus one and plus one.
   * Expect: Below the boundary is max_depth exhaustion; equal and above validate; the work
   *         storage is released every time (J5-048, J5-065).
   */
  TEST(J5_048_SchemaTraversal, DepthBudgetBoundaryOnDeepInstances)
  {
    /* Arrange */
    const compiled_fixture schema{R"({"items": {"$ref": "#"}})"};
    const parsed_fixture instance{nested_array(400U)};
    std::size_t needed = 0U;
    for (std::size_t depth = 1U; depth < 4096U; ++depth)
    {
      validation_options options{};
      options.budget.max_depth = depth;
      options.budget.max_reference_steps = 100000U;
      if (run_validate(*schema.compiled, instance, options).verdict == 1)
      {
        needed = depth;
        break;
      }
    }
    ASSERT_GT(needed, 400U);
    validation_options below{};
    below.budget.max_depth = needed - 1U;
    below.budget.max_reference_steps = 100000U;
    validation_options equal = below;
    equal.budget.max_depth = needed;
    validation_options above = below;
    above.budget.max_depth = needed + 1U;

    /* Act */
    const auto under = run_validate(*schema.compiled, instance, below);
    const auto at = run_validate(*schema.compiled, instance, equal);
    const auto over = run_validate(*schema.compiled, instance, above);

    /* Expect */
    EXPECT_EQ(under.reason, std::optional<schema_limit_reason>{schema_limit_reason::max_depth});
    EXPECT_EQ(at.verdict, 1);
    EXPECT_EQ(over.verdict, 1);
  }
  /* ===================================== End Test_J5_048 ===================================== */

  /* ======================================= Test_J5_065 ======================================= */
  struct budget_case
  {
      const char* name;
      const char* schema;                     // Input: schema text.
      const char* instance;                   // Input: pathological instance text.
      schema_limit_reason reason;             // Expected: limit reported one below the boundary.
      std::size_t validation_budget::* field; // Input: the budget under test.
  };

  class J5_065_SchemaBudgetBoundaries : public testing::TestWithParam<budget_case>
  {
  };

  /*
   * Arrange: Repeated $ref, branch-heavy combinators, deep uniqueItems, an expensive pattern,
   *          a huge multipleOf exponent and many collected items.
   * Act: Find the smallest value of the budget that completes, then run one below, equal and
   *      one above.
   * Expect: Below is the matching operational limit; equal and above give the same verdict;
   *         the work storage is released each time (J5-049, J5-065).
   */
  TEST_P(J5_065_SchemaBudgetBoundaries, BelowEqualAbove)
  {
    /* Arrange */
    const auto& fixture = GetParam();
    const compiled_fixture schema{fixture.schema};
    const parsed_fixture instance{fixture.instance};
    ASSERT_TRUE(schema.compiled.has_value());
    const auto with = [&fixture](std::size_t value)
    {
      validation_options options{};
      options.budget.*fixture.field = value;
      return options;
    };
    std::size_t needed = 0U;
    for (std::size_t value = 1U; value < (1U << 20U); value = (value < 64U) ? (value + 1U) : (value + value / 8U))
    {
      if (!run_validate(*schema.compiled, instance, with(value)).code.has_value())
      {
        needed = value;
        break;
      }
    }
    ASSERT_GT(needed, 0U);
    // Refine downwards to the exact boundary after the geometric search.
    while ((needed > 1U) && !run_validate(*schema.compiled, instance, with(needed - 1U)).code.has_value())
    {
      --needed;
    }

    /* Act */
    const auto below = run_validate(*schema.compiled, instance, with(needed - 1U));
    const auto equal = run_validate(*schema.compiled, instance, with(needed));
    const auto above = run_validate(*schema.compiled, instance, with(needed + 1U));

    /* Expect */
    if (needed > 1U)
    {
      EXPECT_EQ(below.code, std::optional<schema_error_code>{schema_error_code::resource_limit});
      EXPECT_EQ(below.reason, std::optional<schema_limit_reason>{fixture.reason});
    }
    EXPECT_GE(equal.verdict, 0);
    EXPECT_EQ(above.verdict, equal.verdict);
  }

  INSTANTIATE_TEST_SUITE_P(
    Cases, J5_065_SchemaBudgetBoundaries,
    testing::Values(
      budget_case{"RepeatedReference",
                  R"({"definitions": {"a": {"$ref": "#/definitions/b"}, "b": {"type": "integer"}},)"
                  R"( "items": {"$ref": "#/definitions/a"}})",
                  "[1, 2, 3, 4, 5, 6, 7, 8]", schema_limit_reason::max_reference_steps,
                  &validation_budget::max_reference_steps},
      budget_case{"BranchHeavy", R"({"items": {"anyOf": [{"type": "string"}, {"type": "null"}, {"type": "integer"}]}})",
                  "[1, 2, 3, 4, 5, 6]", schema_limit_reason::max_branch_evaluations,
                  &validation_budget::max_branch_evaluations},
      budget_case{"DeepUniqueItems", R"({"uniqueItems": true})", "[[[[[[[1]]]]]], [[[[[[2]]]]]], [[[[[[3]]]]]]]",
                  schema_limit_reason::max_equality_steps, &validation_budget::max_equality_steps},
      budget_case{"ExpensivePattern", R"({"pattern": "^(a|a)*(a|b)*c$"})", R"("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaab")",
                  schema_limit_reason::max_regex_steps, &validation_budget::max_regex_steps},
      budget_case{"HugeMultipleOfExponent", R"({"multipleOf": 1e-300})", "1e300", schema_limit_reason::max_work_steps,
                  &validation_budget::max_work_steps},
      budget_case{"DeepInstance", R"({"items": {"$ref": "#"}})", "[[[[[[[[[[[[[[[[1]]]]]]]]]]]]]]]]",
                  schema_limit_reason::max_depth, &validation_budget::max_depth}),
    [](const testing::TestParamInfo<budget_case>& case_info)
    {
      return std::string{case_info.param.name};
    });
  /* ===================================== End Test_J5_065 ===================================== */
} // namespace
