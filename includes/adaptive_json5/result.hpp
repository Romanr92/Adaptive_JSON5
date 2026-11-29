// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 Razvan-Stefan Roman
#ifndef ADAPTIVE_JSON5_RESULT_HPP_
#define ADAPTIVE_JSON5_RESULT_HPP_

#include "adaptive_json5/error.hpp"

#include <cstddef>
#include <optional>
#include <type_traits>
#include <utility>
#include <variant>

namespace adaptive_json5
{
  /**
   * @brief Result containing either a success value or an error.
   * @par Requirements
   * P002; J5-003; J5-045.
   * @note Alternatives are stored inline and inspected without throwing.
   * Assignment is disabled. Copying is available only for copyable payloads.
   */
  template <typename T, typename E = error>
  // MISRA rule: RULE-15-0-1 cpp/misra/improperly-provided-special-member-functions-audit
  // MISRA rule: RULE-4-1-2 cpp/misra/implicit-declaration-of-copy-constructor
  // MISRA justification: Audit result only: the class declares no special members of the listed kind, so the
  // compiler provides them implicitly and consistently (rule of zero). CodeQL cannot analyse them because
  // implicit members that are never odr-used are not in its database. The copy constructor and copy assignment
  // are explicitly declared in the class (= default or = delete), so nothing relies on a deprecated implicit
  // declaration.
  // codeql::misra_deviation_next_line(DEV-020.12)
  class [[nodiscard]] result
  {
      /**
       * @brief Require non-throwing construction and destruction.
       * @par Requirements
       * P002; J5-003; J5-045.
       * @note Move-only success values are supported.
       */

      // Success construction transfers the value into inline storage.
      static_assert(std::is_nothrow_move_constructible_v<T>, "T must support non-throwing move construction");

      // Permit move-only values; when copying is available, it must not throw.
      static_assert(!std::is_copy_constructible_v<T> || std::is_nothrow_copy_constructible_v<T>,
                    "Copy construction of T must be non-throwing when available");

      // Destroying the active value must not throw.
      static_assert(std::is_nothrow_destructible_v<T>, "T must support non-throwing destruction");

      // Failure construction and copying a result must safely copy its error.
      static_assert(std::is_nothrow_copy_constructible_v<E>, "E must support non-throwing copy construction");

      // Moving a failed result must safely transfer its error.
      static_assert(std::is_nothrow_move_constructible_v<E>, "E must support non-throwing move construction");

      static_assert(std::is_nothrow_destructible_v<E>, "E must support non-throwing destruction");

    private:
      // MISRA rule: RULE-5-13-4 cpp/misra/unsigned-integer-literals-not-appropriately-suffixed
      // MISRA justification: Empty-brace value-initialization contains no integer literal. The tool reports the
      // implicit zero of the initialization as an unsuffixed octal literal.
      // codeql::misra_deviation_next_line(DEV-010.12)
      static constexpr std::size_t c_value_index = 0;
      static constexpr std::size_t c_error_index = 1;

      /**
       * @brief Default construction is not allowed.
       * @par Requirements
       * P002; J5-003.
       * @note Every result is either a success or a failure; callers choose explicitly
       * through success() or failure().
       */
      result() = delete;

      // Variant manages the lifetime of the active value or error
      std::variant<T, E> m_storage;

      /**
       * @brief Initialize the success alternative directly.
       * @par Requirements
       * P002; J5-003.
       * @par ID SWU-API-010
       */
      constexpr result(std::in_place_index_t<c_value_index>, T&& value) noexcept
          : m_storage(std::in_place_index<c_value_index>, std::move(value))
      {
      }

      /**
       * @brief Initialize the error alternative directly.
       * @par Requirements
       * P002; J5-003; J5-045.
       * @par ID SWU-API-011
       */
      constexpr result(std::in_place_index_t<c_error_index>, E&& reason) noexcept
          : m_storage(std::in_place_index<c_error_index>, std::move(reason))
      {
      }

    public:
      /**
       * @brief Construct a successful result containing a value.
       * @par Requirements
       * P002; J5-003.
       * @par ID SWU-API-012
       */
      [[nodiscard]] static constexpr result success(T value) noexcept
      {
        return result{std::in_place_index<c_value_index>, std::move(value)};
      }

      /**
       * @brief Construct a failed result containing an error.
       * @par Requirements
       * P002; J5-003; J5-045.
       * @par ID SWU-API-013
       */
      [[nodiscard]] static constexpr result failure(E reason) noexcept
      {
        return result{std::in_place_index<c_error_index>, std::move(reason)};
      }

      /**
       * @brief Copy a result when its alternatives support copying.
       * @par Requirements
       * P002; J5-003.
       */
      result(const result&) noexcept = default;

      /**
       * @brief Move the active alternative into another result.
       * @par Requirements
       * P002; J5-003.
       */
      // MISRA rule: RULE-18-4-1 cpp/misra/exception-unfriendly-function-must-be-noexcept
      // MISRA justification: The move operation is declared noexcept in both its declaration and its
      // definition. The tool does not see the specifier in the -fno-exceptions analysis build.
      // codeql::misra_deviation_next_line(DEV-022.01)
      result(result&&) noexcept = default;

      /**
       * @brief Copy assignment is not allowed.
       * @par Requirements
       * P002; J5-003.
       * @note Assignment would have to switch a live value or error in place; construct a
       * new result instead.
       */
      result& operator=(const result&) = delete;

      /**
       * @brief Move assignment is not allowed.
       * @par Requirements
       * P002; J5-003.
       * @note Same reason as copy assignment.
       */
      result& operator=(result&&) = delete;

      /**
       * @brief Destroy the active value or error.
       * @par Requirements
       * P002; J5-003.
       * @note Declared so that all five special members are explicit; the variant destroys the
       * active alternative without throwing (see the static assertions above).
       */
      ~result() noexcept = default;

      /**
       * @brief Report whether the result contains a success value.
       * @par Requirements
       * P002; J5-003.
       * @par ID SWU-API-014
       */
      [[nodiscard]] constexpr bool has_value() const noexcept
      {
        return m_storage.index() == c_value_index;
      }

      /**
       * @brief Inspect the success value without modifying it.
       * @par Requirements
       * P002; J5-003.
       * @return Pointer to the stored value, or nullptr on failure.
       * @note The pointer remains dependent on this result's lifetime.
       * @par ID SWU-API-015
       */
      [[nodiscard]] constexpr const T* value_if() const noexcept
      {
        // Select by index so identical value and error types are supported.
        return std::get_if<c_value_index>(&m_storage);
      }

      /**
       * @brief Access the success value for modification or ownership transfer.
       * @par Requirements
       * P002; J5-003.
       * @return Pointer to the stored value, or nullptr on failure.
       * @note The pointer remains dependent on this result's lifetime.
       * @par ID SWU-API-016
       */
      [[nodiscard]] constexpr T* value_if() noexcept
      {
        return std::get_if<c_value_index>(&m_storage);
      }

      /**
       * @brief Inspect the failure information without modifying it.
       * @par Requirements
       * P002; J5-003; J5-045.
       * @return Pointer to the stored error, or nullptr on success.
       * @note The pointer remains dependent on this result's lifetime.
       * @par ID SWU-API-017
       */
      [[nodiscard]] constexpr const E* error_if() const noexcept
      {
        // Checked access returns nullptr when error alternative is inactive.
        return std::get_if<c_error_index>(&m_storage);
      }
  };

  /**
   * @brief Non-throwing success/error result without a success payload.
   * @par Requirements
   * P002; J5-003; J5-045.
   * @note Failure information is stored inline without allocation.
   * error_if() returns nullptr on success. Otherwise, its pointer refers
   * to error storage owned by this result.
   */
  template <typename E>
  // MISRA rule: RULE-15-0-1 cpp/misra/improperly-provided-special-member-functions-audit
  // MISRA justification: Audit result only: the class declares no special members of the listed kind, so the
  // compiler provides them implicitly and consistently (rule of zero). CodeQL cannot analyse them because
  // implicit members that are never odr-used are not in its database.
  // codeql::misra_deviation_next_line(DEV-020.11)
  class [[nodiscard]] result<void, E>
  {
      /**
       * @brief Reject error types incompatible with non-throwing operations.
       * @par Requirements
       * P002; J5-003; J5-045.
       * @note These checks verify exception guarantees, not allocation behavior.
       */

      // Failure construction copies the error into its inline storage.
      static_assert(std::is_nothrow_copy_constructible_v<E>, "E must support non-throwing copy construction");

      // Moving a result must preserve the non-throwing contract.
      static_assert(std::is_nothrow_move_constructible_v<E>, "E must support non-throwing move construction");

      // The compiler-generated assignment operators also operate on E.
      static_assert(std::is_nothrow_copy_assignable_v<E>, "E must support non-throwing copy assignment");

      static_assert(std::is_nothrow_move_assignable_v<E>, "E must support non-throwing move assignment");

      // Destroying a result must safely destroy its active error.
      static_assert(std::is_nothrow_destructible_v<E>, "E must support non-throwing destruction");

    public:
      /**
       * @brief Construct success without a payload.
       * @par Requirements
       * P002; J5-003.
       * @par ID SWU-API-018
       */
      [[nodiscard]] static constexpr result success() noexcept
      {
        return result{};
      }

      /**
       * @brief Construct failure with a payload.
       * @par Requirements
       * P002; J5-003.
       * @par ID SWU-API-019
       */
      [[nodiscard]] static constexpr result failure(E reason) noexcept
      {
        return result{reason};
      }

      /**
       * @brief Report whether this result is a success.
       * @par Requirements
       * P002; J5-003.
       * @par ID SWU-API-020
       */
      [[nodiscard]] constexpr bool has_value() const noexcept
      {
        return !m_error.has_value();
      }

      /**
       * @brief Inspect the failure information, or nullptr on success.
       * @par Requirements
       * P002; J5-003; J5-045.
       * @par ID SWU-API-021
       */
      [[nodiscard]] constexpr const E* error_if() const noexcept
      {
        return m_error ? &*m_error : nullptr;
      }

    private:
      constexpr result() noexcept = default;

      /**
       * @brief Construct a failure holding reason.
       * @par Requirements
       * P002; J5-003; J5-045.
       * @par ID SWU-API-022
       */
      constexpr explicit result(E reason) noexcept : m_error(reason) {}

      std::optional<E> m_error;
  };

  /**
   * @brief Success/error result using the library's minimal error type.
   * @par Requirements
   * P002; J5-003; J5-045.
   */
  using status_result = result<void>;
} // namespace adaptive_json5

#endif /* ADAPTIVE_JSON5_RESULT_HPP_ */
