// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 Razvan-Stefan Roman
#include "adaptive_json5/diagnostic_format.hpp"

#include "adaptive_json5/access_error_reason.hpp"
#include "adaptive_json5/error.hpp"
#include "adaptive_json5/input.hpp"
#include "adaptive_json5/resource_limit_reason.hpp"
#include "adaptive_json5/result.hpp"
#include "adaptive_json5/security_reason.hpp"
#include "adaptive_json5/syntax_error_reason.hpp"
#include "adaptive_json5/text_position.hpp"
#include "adaptive_json5/value/numeric_conversion_reason.hpp"
#include "adaptive_json5/value/string_warning.hpp"

#include <array>
#include <cstddef>
#include <limits>
#include <optional>
#include <string_view>

namespace adaptive_json5
{
  namespace
  {
    /**
     * @brief Append message pieces to caller storage while counting the untruncated length.
     * @par Requirements
     * J5-045; issue #96.
     * @note Writes at most capacity - 1 characters and reserves the last byte for NUL.
     * Keeps counting after the buffer is full so callers learn the required size.
     * Performs no allocation and never writes outside buffer.
     */
    // MISRA rule: RULE-15-0-1 cpp/misra/improperly-provided-special-member-functions-audit
    // MISRA justification: Audit result only: the class declares no special members of the listed kind, so the
    // compiler provides them implicitly and consistently (rule of zero). CodeQL cannot analyse them because
    // implicit members that are never odr-used are not in its database.
    // codeql::misra_deviation_next_line(DEV-020.26)
    class message_writer
    {
      private:
        char* m_buffer;
        std::size_t m_capacity;
        std::size_t m_length{};

        /**
         * @brief Start an empty message in caller storage.
         * @par Requirements
         * Issue #96.
         * @param buffer Caller storage, or nullptr when capacity is 0.
         * @param capacity Size of buffer in bytes, including the NUL.
         * @par ID SWU-DIAGNOSTICS-001
         */
        message_writer(char* buffer, std::size_t capacity) noexcept : m_buffer{buffer}, m_capacity{capacity} {}

      public:
        /**
         * @brief Create a writer, rejecting storage it could not write safely.
         * @par Requirements
         * J5-045; issue #96.
         * @param buffer Caller storage, or nullptr when capacity is 0.
         * @param capacity Size of buffer in bytes, including the NUL.
         * @return The writer, or wrong_type_or_access (invalid_argument) for a null buffer with nonzero capacity.
         * @note A null buffer with zero capacity is a valid size query.
         * @par ID SWU-DIAGNOSTICS-002
         */
        // MISRA rule: RULE-6-5-2 cpp/misra/internal-linkage-specified-appropriately
        // MISRA justification: Here static declares a static member function of a class in the anonymous
        // namespace; it is not a namespace-scope static, so it does not duplicate the anonymous namespace's
        // internal linkage.
        // codeql::misra_deviation_next_line(DEV-011.01)
        [[nodiscard]] static result<message_writer> create(char* buffer, std::size_t capacity) noexcept
        {
          if ((buffer == nullptr) && (capacity != 0U))
          {
            return result<message_writer>::failure(error::access_failure(access_error_reason::invalid_argument));
          }

          return result<message_writer>::success(message_writer{buffer, capacity});
        }

        /**
         * @brief Append text, copying only what still fits before the reserved NUL byte.
         * @par Requirements
         * Issue #96.
         * @param text Characters to append; contains no input bytes.
         * @par ID SWU-DIAGNOSTICS-003
         */
        void append(std::string_view text) noexcept
        {
          for (const char character : text)
          {
            // The last byte stays free for the terminator, so stop copying one byte early.
            if ((m_capacity != 0U) && (m_length < (m_capacity - 1U)))
            {
              m_buffer[m_length] = character;
            }

            // MISRA rule: RULE-8-20-1 cpp/misra/unsigned-operation-with-constant-operands-wraps
            // MISRA justification: m_length counts the bytes of one diagnostic message, built from fixed texts
            // and a few numbers, so it stays far below SIZE_MAX.
            // codeql::misra_deviation_next_line(DEV-004.71)
            ++m_length;
          }
        }

        /**
         * @brief Append an unsigned number in decimal without locale or allocation.
         * @par Requirements
         * Issue #96.
         * @param value Number to print, e.g. a line or column.
         * @par ID SWU-DIAGNOSTICS-004
         */
        void append_number(std::size_t value) noexcept
        {
          // Enough room for the largest std::size_t in decimal (20 digits for 64 bits).
          constexpr std::size_t c_max_digits = std::numeric_limits<std::size_t>::digits10 + 1U;
          std::array<char, c_max_digits> digits{};
          std::size_t start = c_max_digits;

          // Produce digits from the right, so the loop needs no reversal step.
          do
          {
            // MISRA rule: RULE-8-20-1 cpp/misra/unsigned-operation-with-constant-operands-wraps
            // MISRA justification: c_max_digits has room for every digit of a std::size_t, so start stays above
            // zero until the last digit is written.
            // codeql::misra_deviation_next_line(DEV-004.70)
            --start;
            // MISRA rule: RULE-7-0-3 cpp/misra/no-character-numerical-value
            // MISRA justification: Converts an already validated digit or hexadecimal letter to its value, or a
            // value 0-9 back to its digit. The C++ standard guarantees '0'-'9' are contiguous. The parser
            // compares UTF-8 input bytes with character literals, so it relies on an ASCII-compatible execution
            // character set, where these characters are contiguous ranges.
            // codeql::misra_deviation_next_line(DEV-015.26)
            digits[start] = static_cast<char>('0' + (value % 10U));
            value /= 10U;
          } while (value != 0U);

          // MISRA rule: RULE-8-20-1 cpp/misra/unsigned-operation-with-constant-operands-wraps
          // MISRA justification: start is at most c_max_digits, so the difference is the number of digits
          // written.
          // codeql::misra_deviation_next_line(DEV-004.69)
          append(std::string_view{&digits[start], c_max_digits - start});
        }

        /**
         * @brief Terminate the stored text and report the full message length.
         * @par Requirements
         * Issue #96.
         * @return Untruncated length excluding the NUL.
         * @note Writes the NUL after the last stored character whenever capacity is nonzero.
         * @par ID SWU-DIAGNOSTICS-005
         */
        std::size_t finish() noexcept
        {
          if (m_capacity != 0U)
          {
            // Truncated text ends at the reserved byte; complete text ends right after itself.
            // MISRA rule: RULE-8-20-1 cpp/misra/unsigned-operation-with-constant-operands-wraps
            // MISRA justification: The enclosing check guarantees m_capacity != 0, so subtracting one cannot
            // wrap.
            // codeql::misra_deviation_next_line(DEV-004.68)
            m_buffer[(m_length < m_capacity) ? m_length : (m_capacity - 1U)] = '\0';
          }

          return m_length;
        }
    };

    /**
     * @brief Give the fixed text for an error category.
     * @par Requirements
     * J5-043; issue #96.
     * @param code Error category.
     * @return Static English text; "unknown error" for a value outside the enumeration.
     * @note No default label, so -Wswitch reports a newly added category without text.
     * @par ID SWU-DIAGNOSTICS-006
     */
    std::string_view describe(error_code code) noexcept
    {
      switch (code)
      {
      case error_code::syntax:
        return "syntax error";
      case error_code::encoding:
        return "invalid UTF-8";
      case error_code::duplicate_policy:
        return "duplicate member name";
      case error_code::wrong_type_or_access:
        return "wrong type or invalid access";
      case error_code::numeric_conversion:
        return "number cannot be converted";
      case error_code::resource_limit:
        return "resource limit exceeded";
      case error_code::allocation_failure:
        return "allocation failure";
      case error_code::internal_error:
        return "internal error";
      case error_code::security_policy:
        return "rejected by secure mode";
      }

      // A value outside the enumeration still gets text instead of undefined behavior.
      return "unknown error";
    }

    /**
     * @brief Give the fixed text for a syntax error reason.
     * @par Requirements
     * J5-043; J5-044; issue #96.
     * @param reason Specific grammar violation.
     * @return Static English text; "syntax error" for a value outside the enumeration.
     * @par ID SWU-DIAGNOSTICS-007
     */
    std::string_view describe(syntax_error_reason reason) noexcept
    {
      // MISRA rule: RULE-15-0-1 cpp/misra/improperly-provided-special-member-functions-audit
      // MISRA justification: Audit result only: the class declares no special members of the listed kind, so the
      // compiler provides them implicitly and consistently (rule of zero). CodeQL cannot analyse them because
      // implicit members that are never odr-used are not in its database.
      // codeql::misra_deviation_next_line(DEV-020.59)
      struct description
      {
          syntax_error_reason reason;
          std::string_view text;
      };
      // MISRA rule: RULE-4-1-2 cpp/misra/redeclaration-of-static-constexpr-data-member
      // MISRA justification: messages is a function-local static constexpr variable, not a static data member,
      // and it is declared only once.
      // codeql::misra_deviation_next_line(DEV-009.03)
      static constexpr std::array<description, 20U> messages{
        {{syntax_error_reason::unexpected_end, "unexpected end of input"},
         {syntax_error_reason::unexpected_character, "unexpected character"},
         {syntax_error_reason::unexpected_comma, "unexpected comma"},
         {syntax_error_reason::unexpected_colon, "unexpected colon"},
         {syntax_error_reason::unexpected_closing_bracket, "unexpected closing bracket"},
         {syntax_error_reason::missing_colon, "missing colon"},
         {syntax_error_reason::missing_comma, "missing comma"},
         {syntax_error_reason::missing_value, "missing value"},
         {syntax_error_reason::expected_member_name, "expected member name"},
         {syntax_error_reason::unterminated_string, "unterminated string"},
         {syntax_error_reason::unterminated_comment, "unterminated comment"},
         {syntax_error_reason::line_terminator_in_string, "line terminator in string"},
         {syntax_error_reason::control_character_in_string, "control character in string"},
         {syntax_error_reason::invalid_escape, "invalid escape sequence"},
         {syntax_error_reason::invalid_number, "invalid number"},
         {syntax_error_reason::invalid_identifier, "invalid identifier"},
         {syntax_error_reason::unknown_literal, "unknown literal"},
         {syntax_error_reason::not_allowed_in_strict_json, "not allowed in strict JSON"},
         {syntax_error_reason::empty_input, "empty input"},
         {syntax_error_reason::trailing_content, "unexpected content after value"}}};
      for (const auto& message : messages)
      {
        if (reason == message.reason)
        {
          return message.text;
        }
      }
      return "syntax error";
    }

    /**
     * @brief Give the fixed text for a numeric conversion reason.
     * @par Requirements
     * J5-035; J5-043; issue #96.
     * @param reason Why the conversion failed.
     * @return Static English text; "number cannot be converted" for a value outside the enumeration.
     * @par ID SWU-DIAGNOSTICS-008
     */
    std::string_view describe(numeric_conversion_reason reason) noexcept
    {
      switch (reason)
      {
      case numeric_conversion_reason::non_integral:
        return "number is not an integer";
      case numeric_conversion_reason::out_of_range:
        return "number is out of range";
      case numeric_conversion_reason::non_finite:
        return "number is not finite";
      case numeric_conversion_reason::underflow:
        return "number underflows to zero";
      case numeric_conversion_reason::unsupported_destination:
        return "unsupported numeric destination";
      }

      return "number cannot be converted";
    }

    /**
     * @brief Give the fixed text for a string warning.
     * @par Requirements
     * J5-017; issue #96.
     * @param code Warning category.
     * @return Static English text; "string warning" for a value outside the enumeration.
     * @par ID SWU-DIAGNOSTICS-009
     */
    std::string_view describe(string_warning_code code) noexcept
    {
      switch (code)
      {
      case string_warning_code::raw_line_separator:
        return "raw U+2028 line separator in string";
      case string_warning_code::raw_paragraph_separator:
        return "raw U+2029 paragraph separator in string";
      case string_warning_code::unpaired_surrogate_escape:
        return "unpaired surrogate escape";
      }

      return "string warning";
    }

    /**
     * @brief Give the fixed text for the limit that would have been exceeded.
     * @par Requirements
     * J5-043; J5-047; J5-048; J5-049; issue #125.
     * @param reason Limit named by the error.
     * @return Static English text naming the resource_limits field; "resource limit exceeded"
     * for a value outside the enumeration.
     * @note No default label, so -Wswitch reports a newly added reason without text.
     * @par ID SWU-DIAGNOSTICS-016
     */
    std::string_view describe(resource_limit_reason reason) noexcept
    {
      switch (reason)
      {
      case resource_limit_reason::input:
        return "input exceeds max_input_bytes";
      case resource_limit_reason::depth:
        return "nesting exceeds max_depth";
      case resource_limit_reason::nodes:
        return "values exceed max_nodes";
      case resource_limit_reason::members:
        return "members exceed max_members";
      case resource_limit_reason::string:
        return "string exceeds max_string_units";
      case resource_limit_reason::total_string:
        return "strings exceed max_total_string_units";
      case resource_limit_reason::number_bytes:
        return "number exceeds max_number_bytes";
      case resource_limit_reason::exponent_digits:
        return "exponent exceeds max_exponent_digits";
      case resource_limit_reason::owned_bytes:
        return "memory exceeds max_owned_bytes";
      case resource_limit_reason::diagnostics:
        return "warnings exceed max_diagnostics";
      case resource_limit_reason::work:
        return "work exceeds max_work_units";
      case resource_limit_reason::output_capacity:
        return "output buffer too small";
      case resource_limit_reason::conversion_size:
        return "number too long to convert";
      }

      return "resource limit exceeded";
    }

    /**
     * @brief Give the fixed text for a rejected access or argument.
     * @par Requirements
     * J5-031; J5-039; J5-043; issue #125.
     * @param reason Why the access or argument was rejected.
     * @return Static English text; "wrong type or invalid access" for a value outside the
     * enumeration.
     * @note No default label, so -Wswitch reports a newly added reason without text.
     * @par ID SWU-DIAGNOSTICS-017
     */
    std::string_view describe(access_error_reason reason) noexcept
    {
      switch (reason)
      {
      case access_error_reason::wrong_type:
        return "wrong value type";
      case access_error_reason::absent_member:
        return "member not found";
      case access_error_reason::duplicate_member:
        return "member name is duplicated";
      case access_error_reason::index_out_of_range:
        return "index out of range";
      case access_error_reason::invalid_argument:
        return "invalid argument";
      case access_error_reason::foreign_index:
        return "index belongs to another document";
      }

      return "wrong type or invalid access";
    }

    /**
     * @brief Give the fixed text for a secure-mode rejection.
     * @par Requirements
     * CSR-07; J5-043; issue #145.
     * @param reason Which secure-mode option rejected the input.
     * @return Static English text; "rejected by secure mode" for a value outside the enumeration.
     * @note No default label, so -Wswitch reports a newly added reason without text.
     * @par ID SWU-DIAGNOSTICS-018
     */
    std::string_view describe(security_reason reason) noexcept
    {
      switch (reason)
      {
      case security_reason::zero_byte:
        return "zero byte in string or member name";
      case security_reason::name_control_character:
        return "control character in member name";
      case security_reason::unpaired_surrogate:
        return "unpaired surrogate escape";
      }

      return "rejected by secure mode";
    }

    /**
     * @brief Choose the most specific text available for an error.
     * @par Requirements
     * J5-043; issue #96; issue #125.
     * @param failure Error to describe.
     * @return The syntax, numeric, limit, access or security reason text when present, otherwise the
     * category text.
     * @note Each reason accessor answers only for its own category, so at most one applies.
     * @par ID SWU-DIAGNOSTICS-010
     */
    std::string_view describe(const error& failure) noexcept
    {
      if (const auto reason = failure.syntax_reason(); reason.has_value())
      {
        return describe(*reason);
      }
      if (const auto reason = failure.numeric_reason(); reason.has_value())
      {
        return describe(*reason);
      }
      if (const auto reason = failure.limit_reason(); reason.has_value())
      {
        return describe(*reason);
      }
      if (const auto reason = failure.access_reason(); reason.has_value())
      {
        return describe(*reason);
      }
      if (const auto reason = failure.security_reason(); reason.has_value())
      {
        return describe(*reason);
      }

      return describe(failure.code());
    }

    /**
     * @brief Append "line: L, column: C" for one located position.
     * @par Requirements
     * J5-044; issue #96.
     * @param writer Message being assembled.
     * @param position 1-based line and column from locate().
     * @par ID SWU-DIAGNOSTICS-011
     */
    void append_position(message_writer& writer, text_position position) noexcept
    {
      writer.append("line: ");
      writer.append_number(position.line);
      writer.append(", column: ");
      writer.append_number(position.column);
    }
  } // namespace

  /**
   * @brief Assemble the error line from caller-located positions.
   * @par Requirements
   * J5-043; J5-044; J5-045; issue #96.
   * @note Validates storage once through message_writer::create; every later step cannot fail.
   * @par ID SWU-DIAGNOSTICS-012
   */
  result<std::size_t> format_error_at(const error& failure, text_position primary,
                                      std::optional<text_position> first_duplicate, char* buffer,
                                      std::size_t capacity) noexcept
  {
    auto created = message_writer::create(buffer, capacity);

    if (!created.has_value())
    {
      return result<std::size_t>::failure(*created.error_if());
    }

    message_writer& writer = *created.value_if();

    // Unlocated errors such as allocation failures have no meaningful position to print.
    if (failure.has_byte_offset())
    {
      append_position(writer, primary);
      writer.append(": ");
    }

    writer.append(describe(failure));

    // Name the earlier occurrence too, so the reader sees both places that clash.
    if (failure.duplicate_names().has_value() && first_duplicate.has_value())
    {
      writer.append(" (first at ");
      append_position(writer, *first_duplicate);
      writer.append(")");
    }

    return result<std::size_t>::success(writer.finish());
  }

  /**
   * @brief Locate the error's positions in input, then format through format_error_at.
   * @par Requirements
   * J5-043; J5-044; J5-045; issue #96.
   * @note Routing through format_error_at guarantees both forms produce identical text.
   * @par ID SWU-DIAGNOSTICS-013
   */
  result<std::size_t> format_error(const error& failure, input_view input, char* buffer, std::size_t capacity) noexcept
  {
    // Without a location there is nothing to scan; the position argument is ignored.
    if (!failure.has_byte_offset())
    {
      return format_error_at(failure, text_position{}, std::nullopt, buffer, capacity);
    }

    const auto primary = locate(input, failure.byte_offset());

    if (!primary.has_value())
    {
      return result<std::size_t>::failure(*primary.error_if());
    }

    std::optional<text_position> first_duplicate{};

    const auto duplicates = failure.duplicate_names();

    if (duplicates.has_value())
    {
      const auto first = locate(input, duplicates->first.byte_offset);

      if (!first.has_value())
      {
        return result<std::size_t>::failure(*first.error_if());
      }

      first_duplicate = *first.value_if();
    }

    return format_error_at(failure, *primary.value_if(), first_duplicate, buffer, capacity);
  }

  /**
   * @brief Assemble the warning line from a caller-located position.
   * @par Requirements
   * J5-017; J5-044; issue #96.
   * @par ID SWU-DIAGNOSTICS-014
   */
  result<std::size_t> format_warning_at(const string_warning& warning, text_position position, char* buffer,
                                        std::size_t capacity) noexcept
  {
    auto created = message_writer::create(buffer, capacity);

    if (!created.has_value())
    {
      return result<std::size_t>::failure(*created.error_if());
    }

    message_writer& writer = *created.value_if();

    append_position(writer, position);
    writer.append(": warning: ");
    writer.append(describe(warning.code));

    return result<std::size_t>::success(writer.finish());
  }

  /**
   * @brief Locate the warning in input, then format through format_warning_at.
   * @par Requirements
   * J5-017; J5-044; issue #96.
   * @par ID SWU-DIAGNOSTICS-015
   */
  result<std::size_t> format_warning(const string_warning& warning, input_view input, char* buffer,
                                     std::size_t capacity) noexcept
  {
    const auto position = locate(input, warning.byte_offset);

    if (!position.has_value())
    {
      return result<std::size_t>::failure(*position.error_if());
    }

    return format_warning_at(warning, *position.value_if(), buffer, capacity);
  }
} // namespace adaptive_json5
