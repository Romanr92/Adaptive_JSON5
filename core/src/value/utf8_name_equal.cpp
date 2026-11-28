// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 Razvan-Stefan Roman
#include "value/utf8_name_equal.hpp"

#include "adaptive_json5/input.hpp"
#include "adaptive_json5/result.hpp"
#include "adaptive_json5/value/decoded_string.hpp"
#include "input/cursor.hpp"
#include "unicode/utf16.hpp"
#include "unicode/utf8.hpp"

#include <cstddef>
#include <cstdint>

namespace adaptive_json5
{
  namespace detail
  {
    /**
     * @brief Compare a decoded member name with a UTF-8 name, without allocating.
     * @par Requirements
     * P030; J5-031; J5-033; J5-046.
     * @return True for the same characters, false otherwise, or the UTF-8 decoding error.
     * @par ID SWU-VALUE-105
     */
    result<bool> utf8_name_equal(const decoded_string& name, std::string_view utf8) noexcept
    {
      using equal_result = result<bool>;

      cursor source{input_view{utf8.data(), utf8.size()}};
      std::size_t position{};

      while (true)
      {
        const auto decoded = decode_utf8(source);

        if (!decoded.has_value())
        {
          return equal_result::failure(*decoded.error_if());
        }

        // The end of the UTF-8 name: equal only if the decoded name ends here too.
        if (!decoded.value_if()->has_value())
        {
          return equal_result::success(position == name.size());
        }

        const auto encoded = encode_utf16((*decoded.value_if())->value);

        if (!encoded.has_value())
        {
          return equal_result::failure(*encoded.error_if());
        }

        // One character may be two UTF-16 units (a surrogate pair); compare each.
        // MISRA rule: RULE-9-5-1 cpp/misra/legacy-for-statements-should-be-simple
        // MISRA justification: The loop is simple: one counter declared in the init-statement, compared with a
        // bound that the body does not modify, and changed only in the increment expression. The counter is
        // std::size_t or std::ptrdiff_t, which are integer types; the tool does not resolve the typedef.
        // codeql::misra_deviation_next_line(DEV-017.25)
        for (std::size_t index{}; index < encoded.value_if()->size; ++index)
        {
          if (position >= name.size())
          {
            return equal_result::success(false);
          }

          const auto unit = name.unit_at(position);

          if (!unit.has_value())
          {
            return equal_result::failure(*unit.error_if());
          }

          if (static_cast<std::uint32_t>(*unit.value_if()) !=
              static_cast<std::uint32_t>(encoded.value_if()->units[index]))
          {
            return equal_result::success(false);
          }

          // MISRA rule: RULE-8-20-1 cpp/misra/unsigned-operation-with-constant-operands-wraps
          // MISRA justification: position indexes a byte of the spelling or input that was just read, so it is
          // below the size and the increment reaches at most the size; it cannot wrap std::size_t.
          // codeql::misra_deviation_next_line(DEV-004.148)
          ++position;
        }
      }
    }

    /**
     * @brief Check that a caller's member name is valid UTF-8.
     * @par Requirements
     * P030; J5-033; J5-039; #124.
     * @par ID SWU-VALUE-150
     */
    result<void> validate_utf8_name(std::string_view utf8) noexcept
    {
      cursor source{input_view{utf8.data(), utf8.size()}};

      while (true)
      {
        const auto decoded = decode_utf8(source);

        if (!decoded.has_value())
        {
          return result<void>::failure(*decoded.error_if());
        }

        // End of the name: every sequence decoded.
        if (!decoded.value_if()->has_value())
        {
          return result<void>::success();
        }
      }
    }
  } // namespace detail
} // namespace adaptive_json5
