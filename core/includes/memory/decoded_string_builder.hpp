// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 Razvan-Stefan Roman
#ifndef ADAPTIVE_JSON5_INTERNAL_MEMORY_DECODED_STRING_BUILDER_HPP_
#define ADAPTIVE_JSON5_INTERNAL_MEMORY_DECODED_STRING_BUILDER_HPP_

#include "adaptive_json5/memory/owned_block.hpp"
#include "adaptive_json5/memory/storage.hpp"
#include "adaptive_json5/result.hpp"
#include "adaptive_json5/value/decoded_string.hpp"

#include <cstddef>
#include <cstdint>

namespace adaptive_json5
{
  /**
   * @brief Accumulate decoded UTF-16 units in caller-provided storage.
   * @par Requirements
   * P013; J5-018; J5-029; J5-040.
   * @note The provider state must outlive the builder and its allocations.
   * Storage is reserved once with reserve_exact; appends never allocate (ADR 0003, decision 2).
   * Appending past the reservation fails with internal_error and preserves content.
   * max_units bounds the reservation in units; total-memory accounting is separate.
   */
  class [[nodiscard]] decoded_string_builder
  {
    private:
      storage_callbacks m_provider;
      owned_block m_storage{};
      std::size_t m_size{};
      std::size_t m_capacity{};
      std::size_t m_max_units;

      /**
       * @brief Append units from an independent readable array.
       * @par Requirements
       * P013; J5-018; J5-029.
       * @note Private callers provide a valid nonempty local array.
       * The entire append must fit the reservation before any unit is written.
       * @par ID SWU-MEMORY-020
       */
      [[nodiscard]] status_result append_units(const std::uint16_t* units, std::size_t count) noexcept;

    public:
      /**
       * @brief Construct an empty builder with an explicit unit limit.
       * @par Requirements
       * P013; J5-029; J5-040.
       * @note Construction allocates nothing.
       * A zero limit permits only empty content.
       * @par ID SWU-MEMORY-021
       */
      decoded_string_builder(const storage_callbacks& provider, std::size_t max_units) noexcept;

      /**
       * @brief Copying is not allowed.
       * @par Requirements
       * P021; J5-046.
       * @note A string under construction has one owner of its reserved storage.
       */
      decoded_string_builder(const decoded_string_builder&) = delete;

      /**
       * @brief Copy assignment is not allowed.
       * @par Requirements
       * P021; J5-046.
       * @note Same reason as the copy constructor.
       */
      decoded_string_builder& operator=(const decoded_string_builder&) = delete;

      /**
       * @brief Moving is not allowed.
       * @par Requirements
       * P021; J5-046.
       * @note The builder stays with its owner while the string is decoded; finish() hands
       * the result over instead.
       */
      decoded_string_builder(decoded_string_builder&&) = delete;

      /**
       * @brief Move assignment is not allowed.
       * @par Requirements
       * P021; J5-046.
       * @note Same reason as the move constructor.
       */
      decoded_string_builder& operator=(decoded_string_builder&&) = delete;

      /**
       * @brief Release any accumulated storage.
       * @par Requirements
       * P013; J5-040.
       */
      ~decoded_string_builder() noexcept = default;

      /**
       * @brief Reserve storage for exactly the given number of units.
       * @par Requirements
       * P013; J5-029; J5-040; J5-046.
       * @param units Exact decoded size counted by the caller's first pass.
       * @return Success, internal_error above the unit limit (the caller's counting pass
       * already enforced it), allocation_failure, or
       * internal_error when content or a reservation already exists.
       * @note Makes at most one allocation; zero units allocate nothing.
       * Appends up to units then never allocate (ADR 0003, decision 2).
       * @par ID SWU-MEMORY-022
       */
      [[nodiscard]] status_result reserve_exact(std::size_t units) noexcept;

      /**
       * @brief Append one exact UTF-16 unit.
       * @par Requirements
       * P013; J5-018; J5-029.
       * @note NUL and lone surrogate units are preserved.
       * @par ID SWU-MEMORY-023
       */
      [[nodiscard]] status_result append_unit(std::uint16_t unit) noexcept;

      /**
       * @brief Append the UTF-16 representation of one Unicode scalar.
       * @par Requirements
       * P013; J5-018.
       * @note An invalid scalar returns an encoding error.
       * A surrogate pair is appended completely or not at all.
       * @par ID SWU-MEMORY-024
       */
      [[nodiscard]] status_result append_scalar(std::uint32_t scalar) noexcept;

      /**
       * @brief Transfer accumulated storage into an immutable string.
       * @par Requirements
       * P013; J5-018; J5-029; J5-040.
       * @return Completed string owning the existing allocation.
       * @note Performs no allocation or content copy and cannot fail.
       * The returned string owns exactly the reserved storage.
       * The builder becomes empty and can be reused with its original
       * provider and unit limit. Repeated finish returns an empty string.
       * @par ID SWU-MEMORY-025
       */
      [[nodiscard]] decoded_string finish() noexcept;

      /**
       * @brief Return the number of accumulated UTF-16 units.
       * @par Requirements
       * P013; J5-029.
       * @par ID SWU-MEMORY-026
       */
      [[nodiscard]] std::size_t size() const noexcept;
  };
} // namespace adaptive_json5

#endif // ADAPTIVE_JSON5_INTERNAL_MEMORY_DECODED_STRING_BUILDER_HPP_
