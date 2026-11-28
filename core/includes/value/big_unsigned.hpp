// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 Razvan-Stefan Roman
#ifndef ADAPTIVE_JSON5_INTERNAL_VALUE_BIG_UNSIGNED_HPP_
#define ADAPTIVE_JSON5_INTERNAL_VALUE_BIG_UNSIGNED_HPP_

#include "adaptive_json5/memory/owned_block.hpp"
#include "adaptive_json5/memory/storage.hpp"
#include "adaptive_json5/result.hpp"
#include "memory/work_budget.hpp"

#include <cstddef>
#include <cstdint>

namespace adaptive_json5::detail
{
  /**
   * @brief Describe the ordering of two exact unsigned magnitudes.
   * @par Requirements
   * P038; J5-037.
   * @par Outcomes
   * - less: The left magnitude is smaller.
   * - equal: Both magnitudes have the same value.
   * - greater: The left magnitude is larger.
   * @note Describes magnitude only; signs and non-finite values are handled separately.
   */
  enum class magnitude_order : std::uint8_t
  {
    less,
    equal,
    greater
  };

  /**
   * @brief Upper bound on the bits of an integer below 10^digits.
   * @par Requirements
   * P038; J5-037; J5-046.
   * @param digits Number of decimal digits, or the exponent of a power of ten.
   * @return ceil(digits * 10 / 3) bits, or resource_limit on overflow.
   * @note 10/3 is above log2(10), so the bound is never too small (ADR 0003, decision 1).
   * @par ID SWU-VALUE-005
   */
  [[nodiscard]] result<std::size_t> decimal_digit_bits(std::size_t digits) noexcept;

  /**
   * @brief Convert a bit bound to the limbs to reserve, with one limb of margin.
   * @par Requirements
   * P038; J5-037; J5-046.
   * @param bits Upper bound on significant bits.
   * @return ceil(bits / 16) + 1 limbs, or resource_limit on overflow.
   * @par ID SWU-VALUE-006
   */
  [[nodiscard]] result<std::size_t> limbs_for_bits(std::size_t bits) noexcept;

  /**
   * @brief Own an exact unsigned integer using fallible caller storage.
   * @par Requirements
   * P038; J5-003; J5-037; J5-046; J5-048.
   * @note Zero has no significant limbs. Initial construction requires no allocation.
   * Storage is reserved once with reserve(); later operations never allocate and fail with
   * internal_error beyond the reservation (ADR 0003, decision 1).
   * Limbs contain 16 significant bits, least significant first.
   * The provider state must outlive this object and its allocations.
   * Use accounted-storage callbacks to enforce a shared scratch-byte ceiling.
   * Copying and moving are initially unavailable.
   *
   */
  class [[nodiscard]] big_unsigned
  {
    private:
      /**
       * @brief Shift limbs from most to least significant within the prevalidated destination capacity.
       * @par Requirements
       * P038; J5-003; J5-037; J5-046; J5-048.
       * @par ID SWU-VALUE-194
       */
      void shift_reserved_limbs(std::size_t whole_limbs, std::uint32_t partial_bits,
                                std::size_t significant_count) noexcept;
      storage_callbacks m_provider;
      owned_block m_storage{};
      std::size_t m_size{};
      std::size_t m_capacity{};

    public:
      /**
       * @brief Construct zero without allocating storage.
       * @par Requirements
       * P038; J5-046.
       * @param provider Fallible storage provider borrowed for future allocations.
       * @par ID SWU-VALUE-007
       */
      explicit big_unsigned(const storage_callbacks& provider) noexcept;

      /**
       * @brief Release any owned limb storage through its original provider.
       * @par Requirements
       * P038; J5-040; J5-046.
       * @note Performs no allocation.
       */
      ~big_unsigned() noexcept = default;

      /**
       * @brief Copying is not allowed.
       * @par Requirements
       * P038; J5-037; J5-046.
       * @note A copy needs storage, which can fail; use assign(), which reports the failure.
       */
      big_unsigned(const big_unsigned&) = delete;

      /**
       * @brief Copy assignment is not allowed.
       * @par Requirements
       * P038; J5-037; J5-046.
       * @note Use assign(), which copies into the reservation and reports failure.
       */
      big_unsigned& operator=(const big_unsigned&) = delete;

      /**
       * @brief Moving is not allowed.
       * @par Requirements
       * P038; J5-037.
       * @note An integer stays with the scope that reserved it; no caller needs to move one.
       */
      big_unsigned(big_unsigned&&) = delete;

      /**
       * @brief Move assignment is not allowed.
       * @par Requirements
       * P038; J5-037.
       * @note Same reason as the move constructor.
       */
      big_unsigned& operator=(big_unsigned&&) = delete;

      /**
       * @brief Reserve limb storage for an upper bound before loading any digits.
       * @par Requirements
       * P038; J5-037; J5-046.
       * @param limbs Upper bound on the limbs this integer will hold.
       * @return Success, a provider failure (allocation_failure or the accounting ceiling's
       * resource_limit), or internal_error when the integer is nonzero or already reserved.
       * @note Makes at most one allocation; zero limbs allocate nothing.
       * Charges no work: the storage is not zero-filled, and its size is checked by the
       * provider's byte ceiling (ADR 0003, decision 1c).
       * @par ID SWU-VALUE-008
       */
      [[nodiscard]] status_result reserve(std::size_t limbs) noexcept;

      /**
       * @brief Report whether the exact value is zero.
       * @par Requirements
       * P038; J5-037.
       * @note Performs constant work without allocation.
       * @par ID SWU-VALUE-009
       */
      [[nodiscard]] bool is_zero() const noexcept;

      /**
       * @brief Report the number of significant binary digits.
       * @par Requirements
       * P038; J5-003; J5-037.
       * @return Zero for zero; otherwise the position of the highest set bit plus one or explicit error.
       * @note Inspects only the most significant limb; performs no allocation or work charge.
       * @par ID SWU-VALUE-010
       */
      [[nodiscard]] result<std::size_t> bit_length() const noexcept;

      /**
       * @brief Multiply by a supported radix and add a digit or decimal chunk.
       * @par Requirements
       * P038; J5-003; J5-037; J5-046; J5-048.
       * @param digit Numeric digit or decimal chunk value below radix.
       * @param radix Supported multiplier: 10, 100, 1000, 10000 or 16.
       * @param work Shared budget charged before limb processing.
       * @return Success or an explicit access/resource failure.
       * @note Decimal multipliers append one to four digits; radix 16 appends
       * one hexadecimal digit. Invalid radix/digit returns internal_error.
       * Charges two work units per existing limb plus one.
       * Failure preserves the integer; successful work charges are not refunded.
       * Never allocates; a carry beyond the reservation fails before mutation.
       * @par ID SWU-VALUE-011
       */
      [[nodiscard]] status_result append_digit(std::uint32_t digit, std::uint32_t radix, work_budget& work) noexcept;

      /**
       * @brief Compare this exact magnitude with another.
       * @par Requirements
       * P038; J5-003; J5-037; J5-048.
       * @param other Borrowed magnitude to compare against.
       * @param work Shared budget charged before traversal.
       * @return Exact ordering or an explicit resource failure.
       * @note Allocates nothing and modifies neither integer.
       * Charges one setup unit and, for equal limb counts, one unit per limb.
       * Reserves the full traversal charge even when a difference is found early.
       * Relies on zero having no limbs and nonzero values having no leading zero limbs.
       * @par ID SWU-VALUE-012
       */
      [[nodiscard]] result<magnitude_order> compare(const big_unsigned& other, work_budget& work) const noexcept;

      /**
       * @brief Multiply this exact magnitude by a power of two.
       * @par Requirements
       * P038; J5-003; J5-037; J5-046; J5-048.
       * @param bit_count Number of binary positions to shift left.
       * @param work Shared budget charged before traversal or allocation.
       * @return Success or an explicit storage/resource failure.
       * @note A zero shift or zero value succeeds without allocation or work charge.
       * Failure preserves the integer; successful work charges are not refunded.
       * Shifts in place; a result beyond the reservation fails with internal_error before mutation.
       * Charges one setup unit, one per source limb and one per destination slot.
       * A partial-limb shift needs one additional slot, possibly unused.
       * Unused capacity does not count as a significant limb.
       * @par ID SWU-VALUE-013
       */
      [[nodiscard]] status_result shift_left(std::size_t bit_count, work_budget& work) noexcept;

      /**
       * @brief Subtract another magnitude without producing a negative result.
       * @par Requirements
       * P038; J5-003; J5-037; J5-048.
       * @param other Borrowed magnitude to subtract; may refer to this object.
       * @param work Shared budget charged before traversal and mutation.
       * @return Success, internal_error for a negative result,
       * or an explicit resource failure.
       * @note Allocates nothing. Failure preserves the integer.
       * Charges comparison work first.
       * For a nonzero subtrahend, additionally charges two units per original
       * destination limb plus one before mutation.
       * Removes zero most-significant limbs from the significant count.
       * Existing storage remains allocated, including when the result is zero.
       * @par ID SWU-VALUE-014
       */
      [[nodiscard]] status_result subtract(const big_unsigned& other, work_budget& work) noexcept;

      /**
       * @brief Copy another exact magnitude using this object's storage provider.
       * @par Requirements
       * P038; J5-003; J5-037; J5-046; J5-048.
       * @param other Borrowed source magnitude; may refer to this object.
       * @param work Shared budget charged before allocation or traversal.
       * @return Success or an explicit storage/resource failure.
       * @note Self-assignment succeeds without allocation or work charge.
       * Other copies charge one setup unit plus one unit per source limb.
       * Failure preserves the destination; successful charges are not refunded.
       * Copying zero retains existing storage but clears the significant count.
       * Copies into the reservation; a larger source fails with internal_error.
       * @par ID SWU-VALUE-015
       */
      [[nodiscard]] status_result assign(const big_unsigned& other, work_budget& work) noexcept;
  };
} // namespace adaptive_json5::detail

#endif /* ADAPTIVE_JSON5_INTERNAL_VALUE_BIG_UNSIGNED_HPP_ */
