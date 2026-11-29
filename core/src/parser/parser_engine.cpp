// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 Razvan-Stefan Roman
#include "parser/parser_engine.hpp"

#include "adaptive_json5/access_error_reason.hpp"
#include "adaptive_json5/error.hpp"
#include "adaptive_json5/input.hpp"
#include "adaptive_json5/memory/accounted_storage.hpp"
#include "adaptive_json5/memory/owned_block.hpp"
#include "adaptive_json5/options.hpp"
#include "adaptive_json5/resource_limit_reason.hpp"
#include "adaptive_json5/result.hpp"
#include "adaptive_json5/syntax_error_reason.hpp"
#include "adaptive_json5/value/document.hpp"
#include "adaptive_json5/value/string_warning.hpp"
#include "adaptive_json5/value/value_index.hpp"
#include "adaptive_json5/value/warning_list.hpp"
#include "common/checked_size.hpp"
#include "input/cursor.hpp"
#include "lexer/member_name_lexer.hpp"
#include "lexer/punctuation.hpp"
#include "lexer/scalar_lexer.hpp"
#include "lexer/scalar_token.hpp"
#include "lexer/string/string_checks.hpp"
#include "lexer/string/string_token.hpp"
#include "memory/resource_budget.hpp"
#include "memory/work_budget.hpp"
#include "parser/parser_attachment.hpp"
#include "parser/parser_container_close.hpp"
#include "parser/parser_container_open.hpp"
#include "parser/parser_dispatch.hpp"
#include "parser/parser_duplicate.hpp"
#include "parser/parser_frame.hpp"
#include "parser/parser_stack.hpp"
#include "parser/parser_work.hpp"
#include "parser/primitive_parser.hpp"
#include "value/document_access.hpp"

#include <cstddef>
#include <optional>
#include <utility>
#include <variant>

namespace adaptive_json5
{
  namespace detail
  {
    namespace
    {
      constexpr std::size_t c_byte_order_mark_bytes = 3;

      /**
       * @brief Report whether input begins with the UTF-8 encoding of U+FEFF.
       * @par Requirements
       * P040; J5-025.
       * @param input Borrowed original input.
       * @return True when the first three bytes are EF BB BF.
       * @note Compares unsigned byte values, because char may be signed.
       * @par ID SWU-PARSER-009
       * @note Compares std::byte values, because char may be signed.
       */
      [[nodiscard]] bool starts_with_byte_order_mark(input_view input) noexcept
      {
        if (input.size < c_byte_order_mark_bytes)
        {
          return false;
        }

        // MISRA rule: RULE-8-2-5 cpp/misra/reinterpret-cast-shall-not-be-used
        // MISRA justification: Compare the BOM as raw bytes so char signedness does not affect the result.
        // The preceding guard ensures that all three bytes can be read.
        // codeql::misra_deviation_next_line(DEV-003.05)
        const auto* bytes = reinterpret_cast<const std::byte*>(input.data);

        return (bytes[0] == static_cast<std::byte>(0xEFU)) && (bytes[1] == static_cast<std::byte>(0xBBU)) &&
               (bytes[2] == static_cast<std::byte>(0xBFU));
      }
    } // namespace

    /**
     * @brief Recognize a scalar within the remaining work budget and account for its decoded string bytes.
     * @par Requirements
     * P033; P034; P035; J5-013; J5-027; J5-028; J5-048.
     * @par ID SWU-PARSER-055
     */
    status_result parser_engine::read_scalar_value() noexcept
    {
      const auto& limits = m_options.limits;

      // The budget owns the aggregate counter, so it alone derives the next string's limit.
      const std::size_t string_limit = m_resources.string_unit_allowance();

      const auto started = begin_limited_scan(m_input, m_source.offset(), m_work);

      if (!started.has_value())
      {
        return status_result::failure(*started.error_if());
      }

      limited_scan scan = *started.value_if();

      // A string reserves its units, diagnostics and warning slots through the sink and records its
      // warnings while it is decoded, so it is never re-scanned (ADR 0003, decision 10, D).
      m_string_reserved = false;
      m_warning_record_failed = false;
      const string_warning_sink sink{this, &reserve_string, &record_warning};

      // Temporary identifier decoding is separate from retained string content.
      auto recognized = consume_scalar(scan.source, m_options.syntax, m_storage, string_limit, m_input.size,
                                       limits.max_exponent_digits, &sink, value_string_checks(m_options));

      if (!recognized.has_value())
      {
        // A failure at the cut may only mean the budget hid the rest of the token.
        return status_result::failure(limited_scan_error(scan, *recognized.error_if()));
      }

      // Charge before the no-match check, so an exhausted budget reports resource_limit.
      const auto recognition = finish_limited_scan(scan, scan.source.offset(), m_work);

      if (!recognition.has_value())
      {
        return status_result::failure(*recognition.error_if());
      }

      auto& recognized_token = *recognized.value_if();

      if (!recognized_token.has_value())
      {
        return status_result::failure(error::syntax_at(m_source.offset(), syntax_error_reason::unexpected_character));
      }

      auto& token = *recognized_token;

      std::size_t string_length = 0;

      // Capture metadata before construction transfers the token's string.
      if (const auto* string = std::get_if<string_token>(&token); string != nullptr)
      {
        string_length = string->byte_length;
      }

      // Every string reached the sink's reserve hook; anything else here means the lexer skipped it.
      const bool has_string_bytes = string_length != 0U;
      if ((has_string_bytes && !m_string_reserved) || (!has_string_bytes && m_string_reserved))
      {
        return status_result::failure(error::internal_fault());
      }

      // Exactly the counted warnings were reserved, so a failed append means the two walks disagree.
      if (m_warning_record_failed)
      {
        return status_result::failure(error::internal_fault());
      }

      // The lexer walked the string twice, counting then decoding, so its bytes are charged again.
      const auto decoded_charged = m_work.charge(string_length);

      if (!decoded_charged.has_value())
      {
        return status_result::failure(*decoded_charged.error_if());
      }

      // MISRA rule: RULE-8-20-1 cpp/misra/unsigned-operation-with-constant-operands-wraps
      // MISRA justification: A cursor only moves forward, so the later offset is never below the earlier offset
      // it started from, and the difference is the number of bytes consumed.
      // codeql::misra_deviation_next_line(DEV-004.46)
      const source_span span{m_source.offset(), scan.source.offset() - m_source.offset()};
      return append_scanned_scalar(token, span);
    }

    /**
     * @brief Charge construction work, append the scalar and publish its source span and cursor.
     * @par Requirements
     * P033; P034; P035; J5-013; J5-027; J5-028; J5-048.
     * @par ID SWU-PARSER-056
     */
    status_result parser_engine::append_scanned_scalar(scalar_token& token, source_span span) noexcept
    {
      const auto construction_units =
        checked_add(span.byte_length, c_record_construction_work, resource_limit_reason::work);

      if (!construction_units.has_value())
      {
        return status_result::failure(*construction_units.error_if());
      }

      // Admit numeric copying and record construction before building the value.
      const auto construction = m_work.charge(*construction_units.value_if());

      if (!construction.has_value())
      {
        return status_result::failure(*construction.error_if());
      }

      const auto created = append_primitive_token(m_document, std::move(token), m_input, m_options, m_storage);

      if (!created.has_value())
      {
        return status_result::failure(*created.error_if());
      }

      const auto recorded =
        detail::document_access::set_source_span(m_document, *created.value_if(), span, m_input.size);

      if (!recorded.has_value())
      {
        return status_result::failure(*recorded.error_if());
      }

      const auto accepted = accept_completed_value(*created.value_if());

      if (!accepted.has_value())
      {
        return status_result::failure(*accepted.error_if());
      }

      // Move the long-lived cursor; copying scan.source would keep its shortened view.
      m_source.advance(span.byte_length);

      return status_result::success();
    }

    /**
     * @brief Enter and open a container, restoring the value reservation if construction fails.
     * @par Requirements
     * P033; P034; P035; J5-013; J5-027; J5-028; J5-048.
     * @par ID SWU-PARSER-057
     */
    status_result parser_engine::open_value_container(bool member) noexcept
    {
      const auto entered = m_resources.enter_container();

      if (!entered.has_value())
      {
        // No record was created, so undo the value/member reservation.
        const auto released = m_resources.release_value(member);

        if (!released.has_value())
        {
          return status_result::failure(*released.error_if());
        }

        return status_result::failure(*entered.error_if());
      }

      cursor candidate = m_source;

      // The byte check above guarantees a recognized opening token; a missing one means that
      // invariant broke.
      const auto opening = consume_punctuation(candidate);

      if (!opening.has_value())
      {
        return status_result::failure(error::internal_fault());
      }

      const auto opened = open_container(m_document, m_frames, *opening, m_work);

      if (!opened.has_value())
      {
        // open container already removed any provisional frame.
        const auto depth_released = m_resources.leave_container();
        const auto value_released = m_resources.release_value(member);

        if (!depth_released.has_value())
        {
          return status_result::failure(*depth_released.error_if());
        }

        if (!value_released.has_value())
        {
          return status_result::failure(*value_released.error_if());
        }

        return status_result::failure(*opened.error_if());
      }

      // The new container remains detached until finish_container().
      m_source = candidate;
      return status_result::success();
    }

    /**
     * @brief Start a container or construct and accept a scalar value.
     * @par Requirements
     * P033; P034; P035; J5-013; J5-027; J5-028; J5-048.
     * @note Reserve node/member resources before construction and depth
     * before growing container frames.
     * Scalar decoding uses the remaining aggregate string allowance.
     * Failure preserves the source cursor but may change private state;
     * the failed engine must be abandoned.
     * Failed container opening releases its matching reservations.
     * Successful work charges are not refunded.
     * @par ID SWU-PARSER-010
     */
    // MISRA rule: RULE-6-9-1 cpp/misra/type-aliases-declaration
    // MISRA justification: The declaration and the definition use the same alias (status_result for
    // result<void>, or the same callback alias). There is only one alias declaration; the tool compares the
    // alias across translation units and reports it as different.
    // codeql::misra_deviation_next_line(DEV-013.12)
    status_result parser_engine::read_value() noexcept
    {
      return walk_value<building_policy>();
    }

    /**
     * @brief Apply name policies and store the pending name before advancing the input cursor.
     * @par Requirements
     * P033; P035; P036; J5-032; J5-033; J5-049; J5-017; J5-019; J5-020; J5-048.
     * @par ID SWU-PARSER-058
     */
    status_result parser_engine::accept_scanned_name(parser_frame& frame, member_name_token& name,
                                                     std::size_t end) noexcept
    {
      // Exactly the counted warnings were reserved, so a failed append means the two walks disagree.
      if (m_warning_record_failed)
      {
        return status_result::failure(error::internal_fault());
      }

      // Quoted and identifier names are both walked twice, counting then decoding.
      const auto decode_charge = m_work.charge(name.byte_length);

      if (!decode_charge.has_value())
      {
        return status_result::failure(*decode_charge.error_if());
      }

      // Reject decoded collisions before committing the name, cursor or retained metadata.
      if (m_options.duplicate_names == duplicate_name_policy::reject_duplicates)
      {
        const source_span repeated_span{name.byte_offset, name.byte_length};

        const auto unique = reject_duplicate_name(m_document, frame.container, name.value, repeated_span, m_work);

        if (!unique.has_value())
        {
          return status_result::failure(*unique.error_if());
        }
      }

      // Quoted names reserved their units in the sink; identifier names never reach it.
      if (!m_string_reserved)
      {
        const auto reserved = m_resources.reserve_string_units(0, name.value.size());

        if (!reserved.has_value())
        {
          return status_result::failure(*reserved.error_if());
        }
      }

      // P035: own the decoded name until its scalar or nested container value is attached.
      // Construct the optional's value directly: decoded_string cannot be assigned
      static_cast<void>(frame.pending_name.emplace(std::move(name.value)));
      frame.name_offset = name.byte_offset;
      frame.name_length = name.byte_length;
      frame.state = parser_state::object_colon;

      // Move the long-lived cursor; copying scan.source would keep its shortened view.
      // MISRA rule: RULE-8-20-1 cpp/misra/unsigned-operation-with-constant-operands-wraps
      // MISRA justification: A cursor only moves forward, so the later offset is never below the earlier offset
      // it started from, and the difference is the number of bytes consumed.
      // codeql::misra_deviation_next_line(DEV-004.45)
      m_source.advance(end - m_source.offset());

      return status_result::success();
    }

    /**
     * @brief Decode and retain the innermost object's next member name.
     * @par Requirements
     * P033; P035; P036; J5-032; J5-033; J5-049; J5-017; J5-019; J5-020; J5-048.
     * @note Limits lexical growth to the remaining decoded-unit allowance.
     * Success retains the name and selects object_colon.
     * Retains only the first warning descriptor and counts all warnings.
     * Failure preserves the source cursor and pending name.
     * Earlier budget reservations are not rolled back after later failure;
     * the failed engine must be abandoned.
     * Under reject_duplicates, checks completed members of the same object
     * before committing the name or cursor.
     * Duplicate failures retain both original name-token spans.
     * Preserve-all bypasses duplicate scanning.
     * @par ID SWU-PARSER-011
     */
    // MISRA rule: RULE-6-9-1 cpp/misra/type-aliases-declaration
    // MISRA justification: The declaration and the definition use the same alias (status_result for
    // result<void>, or the same callback alias). There is only one alias declaration; the tool compares the
    // alias across translation units and reports it as different.
    // codeql::misra_deviation_next_line(DEV-013.11)
    status_result parser_engine::read_name() noexcept
    {
      auto* frame = m_frames.top();

      if ((frame == nullptr) || ((frame->state != parser_state::object_first_name_or_end) &&
                                 (frame->state != parser_state::object_name_after_comma)))
      {
        return status_result::failure(error::internal_fault());
      }

      if (frame->pending_name.has_value())
      {
        return status_result::failure(error::internal_fault());
      }

      // The lexer must stop growth before either string limit is exceeded.
      const std::size_t max_units = m_resources.string_unit_allowance();

      const auto started = begin_limited_scan(m_input, m_source.offset(), m_work);

      if (!started.has_value())
      {
        return status_result::failure(*started.error_if());
      }

      limited_scan scan = *started.value_if();

      // A quoted name reserves and records its warnings through the sink while it is decoded (decision 10, D).
      m_string_reserved = false;
      m_warning_record_failed = false;
      const string_warning_sink sink{this, &reserve_string, &record_warning};

      auto recognized =
        consume_member_name(scan.source, m_options.syntax, m_storage, max_units, &sink, name_string_checks(m_options));

      if (!recognized.has_value())
      {
        // A failure at the cut may only mean the budget hid the rest of the name.
        return status_result::failure(limited_scan_error(scan, *recognized.error_if()));
      }

      // Charge before the no-match check, so an exhausted budget reports resource_limit.
      const auto charged = finish_limited_scan(scan, scan.source.offset(), m_work);

      if (!charged.has_value())
      {
        return status_result::failure(*charged.error_if());
      }

      auto& recognized_name = *recognized.value_if();

      if (!recognized_name.has_value())
      {
        return status_result::failure(error::syntax_at(m_source.offset(), syntax_error_reason::expected_member_name));
      }

      auto& name = *recognized_name;

      return accept_scanned_name(*frame, name, scan.source.offset());
    }

    /**
     * @brief Consume a dispatched colon or comma and update its frame.
     * @par Requirements
     * P033; P034; P035; J5-013; J5-027.
     * @note Validates action, state and punctuation before mutation.
     * Success consumes exactly one byte.
     * Failure preserves the cursor and frame.
     * Dispatch work is charged by run().
     * @par ID SWU-PARSER-012
     */
    // MISRA rule: RULE-6-9-1 cpp/misra/type-aliases-declaration
    // MISRA justification: The declaration and the definition use the same alias (status_result for
    // result<void>, or the same callback alias). There is only one alias declaration; the tool compares the
    // alias across translation units and reports it as different.
    // codeql::misra_deviation_next_line(DEV-013.10)
    status_result parser_engine::consume_separator(parser_action action) noexcept
    {
      auto* frame = m_frames.top();

      if (frame == nullptr)
      {
        return status_result::failure(error::internal_fault());
      }

      const bool expects_name = (action == parser_action::consume_colon);
      const bool has_name = frame->pending_name.has_value();

      // Exactly one of the two must hold: a colon needs a pending name, other actions need none.
      if (expects_name ? (!has_name) : has_name)
      {
        return status_result::failure(error::internal_fault());
      }
      return advance_separator(frame->state, action);
    }

    /**
     * @brief Close the innermost container and accept its completed value.
     * @par Requirements
     * P033; P034; P035; J5-013; J5-027; J5-048.
     * @note Successful closure records the span and removes the frame.
     * Releases depth before accepting the completed value.
     * Failure requires abandoning this engine; earlier internal mutations
     * are not rolled back after a later attachment failure.
     * The source cursor is committed only after all steps succeed.
     * @par ID SWU-PARSER-013
     */
    // MISRA rule: RULE-6-9-1 cpp/misra/type-aliases-declaration
    // MISRA justification: The declaration and the definition use the same alias (status_result for
    // result<void>, or the same callback alias). There is only one alias declaration; the tool compares the
    // alias across translation units and reports it as different.
    // codeql::misra_deviation_next_line(DEV-013.09)
    status_result parser_engine::finish_container() noexcept
    {
      // Keep the closing byte unconsumed until completion succeeds.
      cursor candidate = m_source;
      const auto closing = consume_punctuation(candidate);

      if (!closing.has_value() ||
          ((closing->kind != punctuation_kind::right_bracket) && (closing->kind != punctuation_kind::right_brace)))
      {
        return status_result::failure(error::syntax_at(m_source.offset(), syntax_error_reason::unexpected_character));
      }

      const auto completed = close_container(m_document, m_frames, *closing, m_options.syntax, m_input.size, m_work);

      if (!completed.has_value())
      {
        return status_result::failure(*completed.error_if());
      }

      // The closed container no longer consumes an open nesting level.
      const auto release = m_resources.leave_container();

      if (!release.has_value())
      {
        return status_result::failure(*release.error_if());
      }

      // close_container removed the child frame; completion reacquires its parent.
      const auto accepted = accept_completed_value(*completed.value_if());

      if (!accepted.has_value())
      {
        return status_result::failure(*accepted.error_if());
      }

      m_source = candidate;
      return status_result::success();
    }

    /**
     * @brief Attach a completed value or record the completed root.
     * @par Requirements
     * P033; P034; P035; J5-013; J5-027.
     * @note Reuse attach_parsed_value when a parent frame exists.
     * Otherwise record m_root without publishing the document yet.
     * @par ID SWU-PARSER-014
     */
    // MISRA rule: RULE-6-9-1 cpp/misra/type-aliases-declaration
    // MISRA justification: The declaration and the definition use the same alias (status_result for
    // result<void>, or the same callback alias). There is only one alias declaration; the tool compares the
    // alias across translation units and reports it as different.
    // codeql::misra_deviation_next_line(DEV-013.08)
    status_result parser_engine::accept_completed_value(value_index completed) noexcept
    {
      if (!completed.is_set() || m_root.is_set())
      {
        return status_result::failure(error::internal_fault());
      }

      // Reacquire the parent after any stack growth or completed-container pop.
      auto* parent = m_frames.top();

      if (parent != nullptr)
      {
        return attach_parsed_value(m_document, *parent, completed, m_work, m_input.size);
      }

      // Root publication waits until run() finishes successfully.
      m_root = completed;

      return status_result::success();
    }

    /**
     * @brief Sink reserve hook: reserve units, diagnostics and warning slots for one string.
     * @par Requirements
     * P039; J5-017; J5-041; J5-046; J5-047.
     * @param context The engine.
     * @param units Decoded units of the string.
     * @param warning_count Warnings the decode walk will record.
     * @return Success, or an explicit diagnostic-limit, unit-limit or storage failure.
     * @par ID SWU-PARSER-015
     */
    // MISRA rule: RULE-6-9-1 cpp/misra/type-aliases-declaration
    // MISRA justification: The declaration and the definition use the same alias (status_result for
    // result<void>, or the same callback alias). There is only one alias declaration; the tool compares the
    // alias across translation units and reports it as different.
    // codeql::misra_deviation_next_line(DEV-013.07)
    status_result parser_engine::reserve_string(void* context, std::size_t units, std::size_t warning_count) noexcept
    {
      // MISRA rule: RULE-8-2-6 cpp/misra/int-to-pointer-cast-prohibited
      // MISRA justification: The string warning sink registers the current parser_engine as its context.
      // Restore that type to charge the reservation to the current parse.
      // codeql::misra_deviation_next_line(DEV-002.12)
      auto& self = *static_cast<parser_engine*>(context);

      const auto reserved_units = self.m_resources.reserve_string_units(0, units);

      if (!reserved_units.has_value())
      {
        return status_result::failure(*reserved_units.error_if());
      }

      // Every retained warning is a diagnostic entry, not only the first one.
      // MISRA rule: RULE-9-5-1 cpp/misra/legacy-for-statements-should-be-simple
      // MISRA justification: The loop is simple: one counter declared in the init-statement, compared with a
      // bound that the body does not modify, and changed only in the increment expression. The counter is
      // std::size_t or std::ptrdiff_t, which are integer types; the tool does not resolve the typedef.
      // codeql::misra_deviation_next_line(DEV-017.11)
      for (std::size_t index{}; index < warning_count; ++index)
      {
        const auto diagnostic = self.m_resources.reserve_diagnostic();

        if (!diagnostic.has_value())
        {
          return status_result::failure(*diagnostic.error_if());
        }
      }

      if (warning_count != 0)
      {
        const auto slots = self.m_warnings.reserve(warning_count);

        if (!slots.has_value())
        {
          return status_result::failure(*slots.error_if());
        }
      }

      self.m_string_reserved = true;
      return status_result::success();
    }

    /**
     * @brief Sink record hook: append one warning into a reserved warning-table slot.
     * @par Requirements
     * P039; J5-017; J5-041.
     * @param context The engine.
     * @param warning Warning found by the decode walk, in source order.
     * @note The hook type cannot return a failure, so one is recorded for the caller to report.
     * @par ID SWU-PARSER-016
     */
    void parser_engine::record_warning(void* context, const string_warning& warning) noexcept
    {
      // MISRA rule: RULE-8-2-6 cpp/misra/int-to-pointer-cast-prohibited
      // MISRA justification: The string warning sink registers the current parser_engine as its context.
      // Restore that type to record the warning in the current parse's reserved storage.
      // codeql::misra_deviation_next_line(DEV-002.13)
      auto& self = *static_cast<parser_engine*>(context);

      if (!self.m_warnings.append_reserved(warning).has_value())
      {
        self.m_warning_record_failed = true;
      }
    }

    /**
     * @brief Complete a parse failure with the location the engine knows.
     * @par Requirements
     * J5-043; J5-044; J5-047; issue #125.
     * @param failure Failure returned by parse().
     * @return The failure from locate_limit() at the current cursor offset.
     * @note A failed step neither advances the cursor nor changes the budget, so the cursor
     * is at the start of the failing token and the string allowance is the one the lexer saw.
     * @par ID SWU-PARSER-048
     */
    error parser_engine::located_failure(const error& failure) const noexcept
    {
      // A failed step does not change the budget, so this is the allowance the lexer saw.
      const bool total_binding = m_resources.string_unit_allowance() < m_options.limits.max_string_units;
      return detail::locate_limit(failure, m_source.offset(), total_binding);
    }

    /**
     * @brief Address the nesting-kind bits for the current pre-pass.
     * @par Requirements
     * P033; J5-046; J5-048.
     * @par ID SWU-PARSER-017
     */
    std::byte* parser_engine::nesting_kinds() noexcept
    {
      // MISRA rule: RULE-8-2-6 cpp/misra/int-to-pointer-cast-prohibited
      // MISRA justification: The overflow block stores the same byte-packed flags as the inline array.
      // Use a byte view when the overflow block is present.
      // codeql::misra_deviation_next_line(DEV-002.14)
      return (m_extra_kinds.data() != nullptr) ? static_cast<std::byte*>(m_extra_kinds.data()) : m_inline_kinds.data();
    }

    /**
     * @brief Measure the scalar and reserve its resources before completing the counting transition.
     * @par Requirements
     * P033; P034; P035; J5-013; J5-017; J5-027; J5-046; J5-047; J5-048; issue #125.
     * @par ID SWU-PARSER-059
     */
    status_result parser_engine::count_scalar_value() noexcept
    {
      const auto& limits = m_options.limits;
      const std::size_t string_limit = m_resources.string_unit_allowance();

      const auto started = begin_limited_scan(m_input, m_source.offset(), m_work);

      if (!started.has_value())
      {
        return status_result::failure(*started.error_if());
      }

      limited_scan scan = *started.value_if();

      const auto measured =
        measure_scalar(scan.source, m_options.syntax, string_limit, m_input.size, limits.max_exponent_digits,
                       m_resources.diagnostic_allowance(), value_string_checks(m_options));

      if (!measured.has_value())
      {
        // A failure at the cut may only mean the budget hid the rest of the token.
        return status_result::failure(limited_scan_error(scan, *measured.error_if()));
      }

      // Charge before the no-match check, so an exhausted budget reports resource_limit.
      const auto recognition = finish_limited_scan(scan, scan.source.offset(), m_work);

      if (!recognition.has_value())
      {
        return status_result::failure(*recognition.error_if());
      }

      if (!measured.value_if()->has_value())
      {
        return status_result::failure(error::syntax_at(m_source.offset(), syntax_error_reason::unexpected_character));
      }

      const scalar_measure& value = **measured.value_if();

      const auto reserved = reserve_measured_scalar(value);
      if (!reserved.has_value())
      {
        return status_result::failure(*reserved.error_if());
      }
      const auto completed = count_completed_value();

      if (!completed.has_value())
      {
        return status_result::failure(*completed.error_if());
      }

      // Move the long-lived cursor; copying scan.source would keep its shortened view.
      // MISRA rule: RULE-8-20-1 cpp/misra/unsigned-operation-with-constant-operands-wraps
      // MISRA justification: A cursor only moves forward, so the later offset is never below the earlier offset
      // it started from, and the difference is the number of bytes consumed.
      // codeql::misra_deviation_next_line(DEV-004.43)
      m_source.advance(scan.source.offset() - m_source.offset());

      return status_result::success();
    }

    /**
     * @brief Reserve decoded string units and diagnostics or enforce the number spelling limit.
     * @par Requirements
     * P033; P034; P035; J5-013; J5-017; J5-027; J5-046; J5-047; J5-048; issue #125.
     * @par ID SWU-PARSER-060
     */
    status_result parser_engine::reserve_measured_scalar(const scalar_measure& value) noexcept
    {
      if (const auto* string = std::get_if<string_measure>(&value); string != nullptr)
      {
        const auto reserved_string = m_resources.reserve_string_units(0, string->units);

        if (!reserved_string.has_value())
        {
          return status_result::failure(*reserved_string.error_if());
        }

        // The walk recorded the first warning that no longer fits, so report exactly that one.
        if (string->excess_warning.has_value())
        {
          return status_result::failure(
            error::limit_at(string->excess_warning->byte_offset, resource_limit_reason::diagnostics));
        }

        // The build pass retains every warning as one diagnostic entry, so count them now.
        // MISRA rule: RULE-9-5-1 cpp/misra/legacy-for-statements-should-be-simple
        // MISRA justification: The loop is simple: one counter declared in the init-statement, compared with a
        // bound that the body does not modify, and changed only in the increment expression. The counter is
        // std::size_t or std::ptrdiff_t, which are integer types; the tool does not resolve the typedef.
        // codeql::misra_deviation_next_line(DEV-017.10)
        for (std::size_t index{}; index < string->warning_count; ++index)
        {
          const auto diagnostic = m_resources.reserve_diagnostic();

          if (!diagnostic.has_value())
          {
            return status_result::failure(*diagnostic.error_if());
          }
        }
      }
      else if (const auto* number = std::get_if<number_token>(&value); number != nullptr)
      {
        // Same check and location as owned_number::copy_spelling in the build pass.
        if (number->byte_length > m_options.limits.max_number_bytes)
        {
          return status_result::failure(error::limit_at(number->byte_offset, resource_limit_reason::number_bytes));
        }
      }
      else
      {
        // Literal tokens own no extra storage to account for.
      }
      return status_result::success();
    }

    /**
     * @brief Reserve a nesting level and record its container kind in the counting stack.
     * @par Requirements
     * P033; P034; P035; J5-013; J5-017; J5-027; J5-046; J5-047; J5-048; issue #125.
     * @par ID SWU-PARSER-061
     */
    status_result parser_engine::count_open_container(char opening) noexcept
    {
      const auto entered = m_resources.enter_container();

      if (!entered.has_value())
      {
        return status_result::failure(*entered.error_if());
      }

      // enter_container() succeeded, so m_count_depth is below max_depth and the bit exists.
      // MISRA rule: RULE-7-0-3 cpp/misra/no-character-numerical-value
      // MISRA justification: Tests whether the byte equals one specific character. An equality comparison
      // between two character operands does not use the numeric value; the tool reports the implicit
      // promotion of both operands to int. The parser compares UTF-8 input bytes with character literals, so
      // it relies on an ASCII-compatible execution character set, where these characters are contiguous
      // ranges.
      // codeql::misra_deviation_next_line(DEV-015.09)
      const bool object = (opening == '{');
      const std::size_t byte = m_count_depth / c_bits_per_byte;
      const std::byte mask = static_cast<std::byte>(1U) << (m_count_depth % c_bits_per_byte);
      std::byte* kinds = nesting_kinds();

      kinds[byte] = object ? (kinds[byte] | mask) : (kinds[byte] & ~mask);

      // MISRA rule: RULE-8-20-1 cpp/misra/unsigned-operation-with-constant-operands-wraps
      // MISRA justification: The nesting depth was checked against max_depth before this frame was counted,
      // so m_count_depth stays at most max_depth.
      // codeql::misra_deviation_next_line(DEV-004.44)
      ++m_count_depth;
      m_count_top.state = object ? parser_state::object_first_name_or_end : parser_state::array_first_or_end;
      m_source.advance(1);

      return status_result::success();
    }

    /**
     * @brief Count one value without building it: reserve its resources and validate it.
     * @par Requirements
     * P033; P034; P035; J5-013; J5-017; J5-027; J5-046; J5-047; J5-048; issue #125.
     * @note Mirrors read_value step by step so both report the same errors.
     * Too many warnings report resource_limit (diagnostics) at the first warning that does not fit.
     * @par ID SWU-PARSER-018
     */
    // MISRA rule: RULE-6-9-1 cpp/misra/type-aliases-declaration
    // MISRA justification: The declaration and the definition use the same alias (status_result for
    // result<void>, or the same callback alias). There is only one alias declaration; the tool compares the
    // alias across translation units and reports it as different.
    // codeql::misra_deviation_next_line(DEV-013.06)
    status_result parser_engine::count_value() noexcept
    {
      return walk_value<counting_policy>();
    }

    /**
     * @brief Count one member name without decoding it.
     * @par Requirements
     * P033; P035; J5-017; J5-019; J5-020; J5-046; J5-047; issue #125.
     * @note Mirrors read_name except for the duplicate check (ADR 0003, decision 7, C1).
     * Too many warnings report resource_limit (diagnostics) at the first warning that does not fit.
     * @par ID SWU-PARSER-019
     */
    // MISRA rule: RULE-6-9-1 cpp/misra/type-aliases-declaration
    // MISRA justification: The declaration and the definition use the same alias (status_result for
    // result<void>, or the same callback alias). There is only one alias declaration; the tool compares the
    // alias across translation units and reports it as different.
    // codeql::misra_deviation_next_line(DEV-013.05)
    status_result parser_engine::count_name() noexcept
    {
      if ((m_count_depth == 0) || ((m_count_top.state != parser_state::object_first_name_or_end) &&
                                   (m_count_top.state != parser_state::object_name_after_comma)))
      {
        return status_result::failure(error::internal_fault());
      }

      const std::size_t max_units = m_resources.string_unit_allowance();

      const auto started = begin_limited_scan(m_input, m_source.offset(), m_work);

      if (!started.has_value())
      {
        return status_result::failure(*started.error_if());
      }

      limited_scan scan = *started.value_if();
      const auto measured = measure_member_name(scan.source, m_options.syntax, max_units,
                                                m_resources.diagnostic_allowance(), name_string_checks(m_options));

      if (!measured.has_value())
      {
        // A failure at the cut may only mean the budget hid the rest of the name.
        return status_result::failure(limited_scan_error(scan, *measured.error_if()));
      }

      // Charge before the no-match check, so an exhausted budget reports resource_limit.
      const auto charged = finish_limited_scan(scan, scan.source.offset(), m_work);

      if (!charged.has_value())
      {
        return status_result::failure(*charged.error_if());
      }

      if (!measured.value_if()->has_value())
      {
        return status_result::failure(error::syntax_at(m_source.offset(), syntax_error_reason::expected_member_name));
      }

      const member_name_measure& name = **measured.value_if();

      const auto reserved = m_resources.reserve_string_units(0, name.units);

      if (!reserved.has_value())
      {
        return status_result::failure(*reserved.error_if());
      }

      // The walk recorded the first warning that no longer fits, so report exactly that one.
      if (name.excess_warning.has_value())
      {
        return status_result::failure(
          error::limit_at(name.excess_warning->byte_offset, resource_limit_reason::diagnostics));
      }

      // MISRA rule: RULE-9-5-1 cpp/misra/legacy-for-statements-should-be-simple
      // MISRA justification: The loop is simple: one counter declared in the init-statement, compared with a
      // bound that the body does not modify, and changed only in the increment expression. The counter is
      // std::size_t or std::ptrdiff_t, which are integer types; the tool does not resolve the typedef.
      // codeql::misra_deviation_next_line(DEV-017.09)
      for (std::size_t index{}; index < name.warning_count; ++index)
      {
        const auto diagnostic = m_resources.reserve_diagnostic();

        if (!diagnostic.has_value())
        {
          return status_result::failure(*diagnostic.error_if());
        }
      }

      m_count_top.state = parser_state::object_colon;

      // Move the long-lived cursor; copying scan.source would keep its shortened view.
      // MISRA rule: RULE-8-20-1 cpp/misra/unsigned-operation-with-constant-operands-wraps
      // MISRA justification: A cursor only moves forward, so the later offset is never below the earlier offset
      // it started from, and the difference is the number of bytes consumed.
      // codeql::misra_deviation_next_line(DEV-004.42)
      m_source.advance(scan.source.offset() - m_source.offset());

      return status_result::success();
    }

    /**
     * @brief Consume a dispatched colon or comma in the pre-pass.
     * @par Requirements
     * P033; P034; P035; J5-013; J5-027.
     * @par ID SWU-PARSER-020
     */
    // MISRA rule: RULE-6-9-1 cpp/misra/type-aliases-declaration
    // MISRA justification: The declaration and the definition use the same alias (status_result for
    // result<void>, or the same callback alias). There is only one alias declaration; the tool compares the
    // alias across translation units and reports it as different.
    // codeql::misra_deviation_next_line(DEV-013.04)
    status_result parser_engine::count_separator(parser_action action) noexcept
    {
      if (m_count_depth == 0)
      {
        return status_result::failure(error::internal_fault());
      }

      return advance_separator(m_count_top.state, action);
    }

    /**
     * @brief Close the innermost container in the pre-pass.
     * @par Requirements
     * P033; P034; P035; J5-013; J5-027; J5-048.
     * @par ID SWU-PARSER-021
     */
    // MISRA rule: RULE-6-9-1 cpp/misra/type-aliases-declaration
    // MISRA justification: The declaration and the definition use the same alias (status_result for
    // result<void>, or the same callback alias). There is only one alias declaration; the tool compares the
    // alias across translation units and reports it as different.
    // codeql::misra_deviation_next_line(DEV-013.03)
    status_result parser_engine::count_close() noexcept
    {
      cursor candidate = m_source;
      const auto closing = consume_punctuation(candidate);

      if (!closing.has_value() ||
          ((closing->kind != punctuation_kind::right_bracket) && (closing->kind != punctuation_kind::right_brace)))
      {
        return status_result::failure(error::syntax_at(m_source.offset(), syntax_error_reason::unexpected_character));
      }

      if (m_count_depth == 0)
      {
        return status_result::failure(error::internal_fault());
      }

      const auto closable = check_container_close(m_count_top.state, *closing, m_options.syntax);

      if (!closable.has_value())
      {
        return status_result::failure(*closable.error_if());
      }

      const auto release = m_resources.leave_container();

      if (!release.has_value())
      {
        return status_result::failure(*release.error_if());
      }

      // MISRA rule: RULE-8-20-1 cpp/misra/unsigned-operation-with-constant-operands-wraps
      // MISRA justification: Closing a container requires an open one, so m_count_depth is at least one here.
      // codeql::misra_deviation_next_line(DEV-004.41)
      --m_count_depth;

      if (m_count_depth != 0)
      {
        // The parent was expecting a value when this container opened, so only its kind is needed.
        // MISRA rule: RULE-8-20-1 cpp/misra/unsigned-operation-with-constant-operands-wraps
        // MISRA justification: This path runs only inside an open container, so m_count_depth is at least one.
        // codeql::misra_deviation_next_line(DEV-004.40)
        const std::size_t parent = m_count_depth - 1;
        const bool object = ((nesting_kinds()[parent / c_bits_per_byte] >> (parent % c_bits_per_byte)) &
                             static_cast<std::byte>(1U)) != static_cast<std::byte>(0U);

        m_count_top.state = object ? parser_state::object_value : parser_state::array_first_or_end;
      }

      const auto completed = count_completed_value();

      if (!completed.has_value())
      {
        return status_result::failure(*completed.error_if());
      }

      m_source = candidate;
      return status_result::success();
    }

    /**
     * @brief Record a completed value in the pre-pass: finish the root or advance the parent.
     * @par Requirements
     * P033; P034; P035; J5-013.
     * @par ID SWU-PARSER-022
     */
    // MISRA rule: RULE-6-9-1 cpp/misra/type-aliases-declaration
    // MISRA justification: The declaration and the definition use the same alias (status_result for
    // result<void>, or the same callback alias). There is only one alias declaration; the tool compares the
    // alias across translation units and reports it as different.
    // codeql::misra_deviation_next_line(DEV-013.02)
    status_result parser_engine::count_completed_value() noexcept
    {
      if (m_count_depth == 0)
      {
        m_count_root_done = true;
        return status_result::success();
      }

      // Same transitions as attach_parsed_value after a successful attachment.
      switch (m_count_top.state)
      {
      case parser_state::array_first_or_end:
      case parser_state::array_value_after_comma:
        m_count_top.state = parser_state::array_comma_or_end;
        return status_result::success();

      case parser_state::object_value:
        m_count_top.state = parser_state::object_comma_or_end;
        return status_result::success();

      case parser_state::array_comma_or_end:
      case parser_state::object_first_name_or_end:
      case parser_state::object_name_after_comma:
      case parser_state::object_colon:
      case parser_state::object_comma_or_end:
      default:
        return status_result::failure(error::internal_fault());
      }
    }

    struct parser_engine::counting_policy
    {
        static constexpr bool builds_tree = false;
        static constexpr auto value = &parser_engine::count_value;
        static constexpr auto name = &parser_engine::count_name;
        static constexpr auto separator = &parser_engine::count_separator;
        static constexpr auto close = &parser_engine::count_close;

        /**
         * @brief Report whether this pass has completed its root value.
         * @par Requirements
         * P033; P037; J5-026; J5-046; J5-047; J5-048; J5-049.
         * @par ID SWU-PARSER-062
         */
        static bool complete(const parser_engine& engine) noexcept
        {
          return engine.m_count_root_done;
        }

        /**
         * @brief Return this pass's innermost open frame, or null at the root.
         * @par Requirements
         * P033; P037; J5-026; J5-046; J5-047; J5-048; J5-049.
         * @par ID SWU-PARSER-063
         */
        static const parser_frame* top(parser_engine& engine) noexcept
        {
          return (engine.m_count_depth == 0) ? nullptr : &engine.m_count_top;
        }
    };

    struct parser_engine::building_policy
    {
        static constexpr bool builds_tree = true;
        static constexpr auto value = &parser_engine::read_value;
        static constexpr auto name = &parser_engine::read_name;
        static constexpr auto separator = &parser_engine::consume_separator;
        static constexpr auto close = &parser_engine::finish_container;

        /**
         * @brief Report whether this pass has completed its root value.
         * @par Requirements
         * P033; P037; J5-026; J5-046; J5-047; J5-048; J5-049.
         * @par ID SWU-PARSER-064
         */
        static bool complete(const parser_engine& engine) noexcept
        {
          return engine.m_root.is_set();
        }

        /**
         * @brief Return this pass's innermost open frame, or null at the root.
         * @par Requirements
         * P033; P037; J5-026; J5-046; J5-047; J5-048; J5-049.
         * @par ID SWU-PARSER-065
         */
        static const parser_frame* top(parser_engine& engine) noexcept
        {
          return engine.m_frames.top();
        }
    };

    /**
     * @brief Reserve a value and select the container or scalar action for the current pass.
     * @par Requirements
     * P033; P034; P035; J5-013; J5-027; J5-048.
     * @par ID SWU-PARSER-072
     */
    template <typename Policy>
    status_result parser_engine::walk_value() noexcept
    {
      if (Policy::complete(*this))
      {
        return status_result::failure(error::internal_fault());
      }

      bool member = false;

      // Inspect the parent only before any operation that can grow frames.
      const auto* parent = Policy::top(*this);
      if (parent != nullptr)
      {
        member = (parent->state == parser_state::object_value);
        if ((!member) && (parent->state != parser_state::array_first_or_end) &&
            (parent->state != parser_state::array_value_after_comma))
        {
          return status_result::failure(error::internal_fault());
        }
        // The policy is fixed per instantiation, so decide at compile time.
        if constexpr (Policy::builds_tree)
        {
          if (member != parent->pending_name.has_value())
          {
            return status_result::failure(error::internal_fault());
          }
        }
      }

      const auto current = m_source.peek();

      if (!current.has_value())
      {
        // Without an open container no root value was started, so the document itself is empty.
        return status_result::failure(error::syntax_at(m_source.offset(), (parent == nullptr)
                                                                            ? syntax_error_reason::empty_input
                                                                            : syntax_error_reason::unexpected_end));
      }

      const auto reserved_value = m_resources.reserve_value(member);

      if (!reserved_value.has_value())
      {
        return status_result::failure(*reserved_value.error_if());
      }

      // MISRA rule: RULE-7-0-3 cpp/misra/no-character-numerical-value
      // MISRA justification: Tests whether the byte equals one specific character. An equality comparison
      // between two character operands does not use the numeric value; the tool reports the implicit promotion
      // of both operands to int. The parser compares UTF-8 input bytes with character literals, so it relies on
      // an ASCII-compatible execution character set, where these characters are contiguous ranges.
      // codeql::misra_deviation_next_line(DEV-015.11)
      if ((*current == '[') || (*current == '{'))
      {
        if constexpr (Policy::builds_tree)
        {
          return open_value_container(member);
        }
        else
        {
          return count_open_container(*current);
        }
      }

      if constexpr (Policy::builds_tree)
      {
        return read_scalar_value();
      }
      else
      {
        return count_scalar_value();
      }
    }

    /**
     * @brief Validate a colon or comma and advance the common grammar state and cursor together.
     * @par Requirements
     * P033; P034; P035; J5-013; J5-027; J5-048.
     * @par ID SWU-PARSER-073
     */
    status_result parser_engine::advance_separator(parser_state& state, parser_action action) noexcept
    {
      // MISRA rule: RULE-0-1-1 cpp/misra/unnecessary-write-to-local-object
      // MISRA justification: Initialized at the declaration so that no path can read an indeterminate value;
      // every path assigns the real value before use. For constants and results, the value is read later in the
      // same function or template instantiation, which the tool does not track.
      // codeql::misra_deviation_next_line(DEV-007.20)
      parser_state next_state = state;
      punctuation_kind expected = punctuation_kind::comma;

      if ((action == parser_action::consume_colon) && (state == parser_state::object_colon))
      {
        expected = punctuation_kind::colon;
        next_state = parser_state::object_value;
      }
      else if ((action == parser_action::consume_comma) && (state == parser_state::array_comma_or_end))
      {
        next_state = parser_state::array_value_after_comma;
      }
      else if ((action == parser_action::consume_comma) && (state == parser_state::object_comma_or_end))
      {
        next_state = parser_state::object_name_after_comma;
      }
      else
      {
        return status_result::failure(error::internal_fault());
      }

      cursor candidate = m_source;
      const auto punctuation = consume_punctuation(candidate);

      if ((!punctuation.has_value()) || (punctuation->kind != expected))
      {
        return status_result::failure(error::syntax_at(m_source.offset(), syntax_error_reason::unexpected_character));
      }

      state = next_state;
      m_source = candidate;

      return status_result::success();
    }

    /**
     * @brief Dispatch a selected grammar action to the counting or building policy.
     * @par Requirements
     * P033; P037; J5-026; J5-046; J5-047; J5-048; J5-049.
     * @par ID SWU-PARSER-066
     */
    template <typename Policy>
    status_result parser_engine::apply_action(parser_action action) noexcept
    {
      switch (action)
      {
      case parser_action::read_value:
        return (this->*Policy::value)();
      case parser_action::read_name:
        return (this->*Policy::name)();
      case parser_action::consume_colon:
      case parser_action::consume_comma:
        return (this->*Policy::separator)(action);
      case parser_action::close_container:
        return (this->*Policy::close)();
      default:
        return status_result::failure(error::internal_fault());
      }
    }

    /**
     * @brief Charge each dispatch, skip trivia and advance the selected pass until its root is complete.
     * @par Requirements
     * P033; P037; J5-026; J5-046; J5-047; J5-048; J5-049.
     * @par ID SWU-PARSER-067
     */
    template <typename Policy>
    status_result parser_engine::walk_document() noexcept
    {
      while (!Policy::complete(*this))
      {
        const auto charged = m_work.charge(1);
        if (!charged.has_value())
        {
          return charged;
        }
        const auto trivia = skip_trivia_within_budget(m_source, m_input, m_options.syntax, m_work);
        if (!trivia.has_value())
        {
          return trivia;
        }
        const parser_frame* frame = Policy::top(*this);
        parser_action action = parser_action::read_value;
        if (frame != nullptr)
        {
          const auto selected = next_container_action(*frame, m_source.peek(), m_source.offset(), m_options.syntax);
          if (!selected.has_value())
          {
            return status_result::failure(*selected.error_if());
          }
          action = *selected.value_if();
        }
        const auto step = apply_action<Policy>(action);
        if (!step.has_value())
        {
          return step;
        }
      }
      return status_result::success();
    }

    /**
     * @brief Consume trailing trivia and require end of input when parsing a complete document.
     * @par Requirements
     * P033; P037; J5-026; J5-046; J5-047; J5-048; J5-049.
     * @par ID SWU-PARSER-068
     */
    status_result parser_engine::finish_input(bool complete) noexcept
    {
      if (complete)
      {
        const auto trivia = skip_trivia_within_budget(m_source, m_input, m_options.syntax, m_work);

        if (!trivia.has_value())
        {
          return status_result::failure(*trivia.error_if());
        }

        if (!m_source.is_at_end())
        {
          return status_result::failure(error::syntax_at(m_source.offset(), syntax_error_reason::trailing_content));
        }
      }
      return status_result::success();
    }

    /**
     * @brief Run the counting pre-pass over the whole document.
     * @par Requirements
     * P033; P037; J5-026; J5-046; J5-047; J5-048; J5-049.
     * @param complete True to also require complete input consumption.
     * @return Success with the counts held in m_resources, or the first error.
     * @par ID SWU-PARSER-023
     */
    // MISRA rule: RULE-6-9-1 cpp/misra/type-aliases-declaration
    // MISRA justification: The declaration and the definition use the same alias (status_result for
    // result<void>, or the same callback alias). There is only one alias declaration; the tool compares the
    // alias across translation units and reports it as different.
    // codeql::misra_deviation_next_line(DEV-013.01)
    status_result parser_engine::count_document(bool complete) noexcept
    {
      // Deeper configurations need more bits than the inline array holds (ADR 0003, decision 7, D1).
      if (m_options.limits.max_depth > c_inline_nesting_bits)
      {
        // MISRA rule: RULE-8-20-1 cpp/misra/unsigned-operation-with-constant-operands-wraps
        // MISRA justification: Dividing by c_bits_per_byte leaves room below SIZE_MAX, so adding one cannot
        // wrap.
        // codeql::misra_deviation_next_line(DEV-004.39)
        const std::size_t bytes = (m_options.limits.max_depth / c_bits_per_byte) + 1;
        auto allocation = allocate_block(m_storage, bytes, alignof(std::byte));

        if (!allocation.has_value())
        {
          return status_result::failure(*allocation.error_if());
        }

        // MISRA rule: RULE-28-6-3 cpp/misra/object-used-while-in-potentially-moved-from-state
        // MISRA justification: The object is moved exactly once in this expression and is not read again
        // afterwards; the reported accesses are the operand expressions that form this same move (for example
        // value_if() on a result that still holds its value).
        // codeql::misra_deviation_next_line(DEV-024.02)
        m_extra_kinds = std::move(*allocation.value_if());
      }

      auto counted = walk_document<counting_policy>();
      if (counted.has_value())
      {
        counted = finish_input(complete);
      }
      // The bits are only needed while counting, so the build pass never holds them.
      m_extra_kinds = owned_block{};

      return counted;
    }

    /**
     * @brief Prepare private state without allocating parser storage.
     * @par Requirements
     * P033; J5-040; J5-047; J5-048.
     * @note accounting and its upstream provider must outlive returned data.
     * Input must remain alive and unchanged throughout run().
     * @par ID SWU-PARSER-024
     */
    parser_engine::parser_engine(input_view input, const parse_options& options, accounted_storage& accounting) noexcept
        : m_input(input), m_options(options), m_storage(accounting.callbacks()),
          m_owned_byte_limit(accounting.byte_limit()), m_source(input),
          m_document(detail::document_access::create(m_storage, options.limits.max_nodes)), m_resources(options.limits),
          m_work(options.limits.max_work_units), m_frames(m_storage, options.limits.max_depth),
          m_warnings(m_storage, options.limits.max_diagnostics, options.warning_storage)
    {
    }

    /**
     * @brief Count, reserve exactly, then build one root value.
     * @par Requirements
     * P033; P037; J5-013; J5-026; J5-040; J5-046; J5-048; J5-049.
     * @param complete True to require complete input consumption.
     * @note Syntax and limit failures occur in the pre-pass, before any record or frame
     * allocation (ADR 0003, decision 7).
     * @par ID SWU-PARSER-025
     */
    result<parsed_value_tree> parser_engine::parse(bool complete) noexcept
    {
      using tree_result = result<parsed_value_tree>;

      if ((m_input.data == nullptr) && (m_input.size != 0))
      {
        return tree_result::failure(error::access_failure(access_error_reason::invalid_argument));
      }

      // All parser allocations must use the configured byte ceiling.
      if (m_owned_byte_limit != m_options.limits.max_owned_bytes)
      {
        return tree_result::failure(error::access_failure(access_error_reason::invalid_argument));
      }

      const auto input_checked = m_resources.check_input(m_input.size);

      if (!input_checked.has_value())
      {
        return tree_result::failure(*input_checked.error_if());
      }

      // Skip at most one leading mark, and only in strict mode by request; JSON5 treats it as whitespace.
      if ((m_options.syntax == syntax_mode::strict_json) && (m_options.strict_bom == strict_bom_policy::skip_one) &&
          starts_with_byte_order_mark(m_input))
      {
        m_source.advance(c_byte_order_mark_bytes);
      }

      // Both passes start after any skipped mark.
      const cursor start = m_source;

      const auto counted = count_document(complete);

      if (!counted.has_value())
      {
        return tree_result::failure(*counted.error_if());
      }

      const std::size_t records = m_resources.reserved_nodes();
      const std::size_t frames = m_resources.peak_depth();

      // The build pass reserves every resource again, so it starts from an unused budget.
      m_resources = resource_budget{m_options.limits};
      m_source = start;

      // One allocation each, at exactly the counted sizes; neither container grows afterwards.
      const auto records_reserved = document_access::reserve_records_exact(m_document, records);

      if (!records_reserved.has_value())
      {
        return tree_result::failure(*records_reserved.error_if());
      }

      const auto frames_reserved = m_frames.reserve_exact(frames);

      if (!frames_reserved.has_value())
      {
        return tree_result::failure(*frames_reserved.error_if());
      }

      const auto built = walk_document<building_policy>();
      if (!built.has_value())
      {
        return tree_result::failure(*built.error_if());
      }

      // Establish the root only after the entire value was completed.
      const auto rooted = detail::document_access::set_root(m_document, m_root);

      if (!rooted.has_value())
      {
        return tree_result::failure(*rooted.error_if());
      }

      const auto finished = finish_input(complete);
      if (!finished.has_value())
      {
        return tree_result::failure(*finished.error_if());
      }

      return tree_result::success(parsed_value_tree{std::move(m_document), m_source.offset(), std::move(m_warnings)});
    }

    /**
     * @brief Construct one root value and return its consumed prefix.
     * @par Requirements
     * P033; P034; P035; J5-013; J5-027; J5-040; J5-048.
     * @note Invoke once on a fresh engine.
     * This internal operation does not validate trailing input.
     * Every failure requires abandoning this engine instance.
     * Limit failures without a location are reported at the failing token (located_failure()).
     * @par ID SWU-PARSER-026
     */
    result<parsed_value_tree> parser_engine::run() noexcept
    {
      auto parsed = parse(false);

      if (!parsed.has_value())
      {
        return result<parsed_value_tree>::failure(located_failure(*parsed.error_if()));
      }

      return parsed;
    }

    /**
     * @brief Construct one root and require complete input consumption.
     * @par Requirements
     * P037; J5-026; J5-049; J5-051.
     * @note Invoke once on a fresh engine instead of run().
     * Admits trailing trivia according to the selected syntax mode.
     * Success sets consumed_bytes to the complete input size.
     * Failure returns no tree; discard this engine instance.
     * Limit failures without a location are reported at the failing token (located_failure()).
     * @par ID SWU-PARSER-027
     */
    result<parsed_value_tree> parser_engine::run_complete() noexcept
    {
      auto parsed = parse(true);

      if (!parsed.has_value())
      {
        return result<parsed_value_tree>::failure(located_failure(*parsed.error_if()));
      }

      return parsed;
    }
  } // namespace detail
} // namespace adaptive_json5
