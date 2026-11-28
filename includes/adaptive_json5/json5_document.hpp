// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 Razvan-Stefan Roman
#ifndef ADAPTIVE_JSON5_JSON5_DOCUMENT_HPP_
#define ADAPTIVE_JSON5_JSON5_DOCUMENT_HPP_

#include "adaptive_json5/input.hpp"
#include "adaptive_json5/json5_value.hpp"
#include "adaptive_json5/memory/document_storage_owner.hpp"
#include "adaptive_json5/options.hpp"
#include "adaptive_json5/parser.hpp"
#include "adaptive_json5/result.hpp"
#include "adaptive_json5/value/document.hpp"
#include "adaptive_json5/value/retained_source.hpp"
#include "adaptive_json5/value/string_warning.hpp"

#include <cstddef>
#include <string_view>

namespace adaptive_json5
{
  namespace detail
  {
    struct json5_document_access;
  } // namespace detail

  /**
   * @brief Own parsed values and their storage control block.
   * @par Requirements
   * P037; J5-026; J5-040; J5-041; J5-046; J5-051; J5-101.
   * @note Caller-buffer parsing uses no heap.
   * The caller buffer must remain alive and exclusively reserved until this
   * document is destroyed. Moving transfers ownership without moving the buffer.
   * Borrowed views follow document's existing move and lifetime rules.
   * Thread safety: several threads may read one const document concurrently through
   * root() and json5_value, except as_double() / as_float() without a scratch argument
   * for numbers that need scratch (see json5_value). Moving or destroying the document
   * must not overlap with any other access.
   */
  class [[nodiscard]] json5_document
  {
    private:
      // Storage must be destroyed after every allocation belonging to m_parsed.
      detail::document_storage_owner m_storage;
      parsed_document m_parsed;

      /**
       * @brief Adopt parsed data and the storage supporting it.
       * @par Requirements
       * J5-040; J5-051.
       * @note parsed must have been allocated through storage's accounting.
       * @par ID SWU-MEMORY-033
       */
      json5_document(detail::document_storage_owner&& storage, parsed_document&& parsed) noexcept;

      friend struct detail::json5_document_access;

    public:
      /**
       * @brief Parse one complete document using a caller-owned buffer.
       * @par Requirements
       * P037; J5-026; J5-040; J5-046; J5-047; J5-051; J5-101.
       * @param input Borrowed input, unchanged throughout the call.
       * @param buffer Writable storage exclusively reserved for this document.
       * @param buffer_size Number of writable bytes in buffer.
       * @param options Syntax, policies and limits.
       * @return An owning document or an explicit failure.
       * @note Input and buffer must not overlap.
       * Failure releases this call's allocations and destroys its control block;
       * buffer contents are unspecified, but the buffer may be reused.
       * Source retention follows options without modification.
       * Physical exhaustion reports allocation_failure; configured limits report
       * resource_limit. Control-block overhead consumes buffer capacity but is
       * excluded from the requested-byte accounting ceiling.
       * @par ID SWU-MEMORY-034
       */
      [[nodiscard]] static result<json5_document> parse(input_view input, void* buffer, std::size_t buffer_size,
                                                        const parse_options& options = {}) noexcept;

      /**
       * @brief Transfer parsed data and ownership, leaving other empty.
       * @par Requirements
       * J5-040; J5-051.
       * @note Storage accounting retains its original address.
       * @par ID SWU-MEMORY-038
       */
      json5_document(json5_document&& other) noexcept;

      /**
       * @brief Release parsed allocations before destroying their storage.
       * @par Requirements
       * J5-040; J5-051.
       * @par ID SWU-MEMORY-039
       */
      ~json5_document() noexcept;

      /**
       * @brief Prevent copying exclusive document ownership.
       * @par Requirements
       * J5-040.
       */
      json5_document(const json5_document&) = delete;

      /**
       * @brief Prevent copy assignment of exclusive ownership.
       * @par Requirements
       * J5-040.
       */
      json5_document& operator=(const json5_document&) = delete;

      /**
       * @brief Prevent replacing live storage before its allocations are released.
       * @par Requirements
       * J5-040; J5-051.
       */
      json5_document& operator=(json5_document&&) = delete;

      /**
       * @brief Start navigating at the root value.
       * @par Requirements
       * J5-026; J5-028; J5-040.
       * @return The root, or a value holding the error of document::root(), for example
       * after this document was moved from.
       * @note The returned value borrows this document and must not outlive it or a move.
       * @par ID SWU-MEMORY-035
       */
      [[nodiscard]] json5_value root() const noexcept;

      /**
       * @brief Report how many warnings the parse retained.
       * @par Requirements
       * J5-017; J5-041.
       * @return The warning count; zero after this document was moved from.
       * @note Warnings are raw U+2028/U+2029 in JSON5 strings (JSON5 specification
       * section 5.2) and Unicode escapes that decode to an unpaired surrogate, in either syntax
       * mode; they never make a valid document fail.
       * @par ID SWU-MEMORY-036
       */
      [[nodiscard]] std::size_t warning_count() const noexcept;

      /**
       * @brief Read one retained warning, in source order.
       * @par Requirements
       * J5-017; J5-041.
       * @param index Zero-based position, below warning_count().
       * @return The warning, or wrong_type_or_access (index_out_of_range) when index is out of range.
       * @par ID SWU-MEMORY-037
       */
      [[nodiscard]] result<string_warning> warning(std::size_t index) const noexcept;

      /**
       * @brief Borrow the parsed values through the advanced document API.
       * @par Requirements
       * J5-028; J5-040.
       * @par ID SWU-MEMORY-040
       */
      [[nodiscard]] const document& values() const noexcept;

      /**
       * @brief Borrow the retained source copy.
       * @par Requirements
       * J5-041.
       * @return The copy, empty unless parse_options requested source retention.
       * @par ID SWU-MEMORY-041
       */
      [[nodiscard]] const retained_source& source() const noexcept;

      /**
       * @brief Report outstanding requested allocation bytes.
       * @par Requirements
       * J5-046; J5-047.
       * @note Returns zero after ownership has been moved away.
       * @par ID SWU-MEMORY-042
       */
      [[nodiscard]] std::size_t current_bytes() const noexcept;

      /**
       * @brief Release every parsed allocation now, keeping the storage accounting alive.
       * @par Requirements
       * J5-040; J5-046; J5-051; SSR-02; SSR-08.
       * @note Afterwards the document behaves as moved-from: root() fails, warning_count()
       * and current_bytes() are 0 and source() is empty. Safe to call more than once and on
       * a moved-from document. Destruction afterwards only destroys the control block.
       * Use with storage_faulted() to check A-09 / safety manual C-3.8.
       * Must not overlap with any other access to this document.
       * @par ID SWU-MEMORY-080
       */
      void release() noexcept;

      /**
       * @brief Report whether the storage accounting refused a release (FMEA ME-03).
       * @par Requirements
       * J5-046; SSR-02; SSR-08.
       * @return accounted_storage::faulted(); false after ownership was moved away.
       * @note Call release() first so the document's own releases are included. When true,
       * discard the document's buffer and treat it as a library fault (A-06, A-09).
       * @par ID SWU-MEMORY-081
       */
      [[nodiscard]] bool storage_faulted() const noexcept;

      /**
       * @brief Report the highest outstanding requested allocation byte count.
       * @par Requirements
       * J5-046; J5-047.
       * @note Returns zero after ownership has been moved away.
       * @par ID SWU-MEMORY-043
       */
      [[nodiscard]] std::size_t peak_bytes() const noexcept;
  };

  /**
   * @brief Describe an error as "line: L, column: C: message" in a caller buffer.
   * @par Requirements
   * J5-043; J5-044.
   * @param failure Error returned by a library operation.
   * @param input The input the error's offsets refer to.
   * @param buffer Destination; receives NUL-terminated text when capacity is nonzero.
   * @param capacity Bytes in buffer, including room for the NUL.
   * @return A view of the text written (without the NUL), truncated when the buffer is too
   * small; wrong_type_or_access (invalid_argument) for a null buffer with nonzero capacity or an offset
   * beyond input.
   * @note Allocates nothing. Unlocated errors give only the message. Use format_error() for
   * the untruncated length.
   * @par ID SWU-MEMORY-044
   */
  [[nodiscard]] result<std::string_view> describe(const error& failure, input_view input, char* buffer,
                                                  std::size_t capacity) noexcept;

  /**
   * @brief Describe a warning as "line: L, column: C: warning: message" in a caller buffer.
   * @par Requirements
   * J5-017; J5-044.
   * @param warning Warning read from json5_document::warning().
   * @param input The input the document was parsed from.
   * @param buffer Destination; receives NUL-terminated text when capacity is nonzero.
   * @param capacity Bytes in buffer, including room for the NUL.
   * @return A view of the text written, truncated when the buffer is too small, or the
   * errors of format_warning().
   * @note Allocates nothing.
   * @par ID SWU-MEMORY-045
   */
  [[nodiscard]] result<std::string_view> describe(const string_warning& warning, input_view input, char* buffer,
                                                  std::size_t capacity) noexcept;

  /**
   * @brief Describe an error into a character array, deducing its size.
   * @par Requirements
   * J5-043; J5-044.
   * @note Same as describe(failure, input, buffer, N).
   * @par ID SWU-API-008
   */
  template <std::size_t N>
  [[nodiscard]] result<std::string_view> describe(const error& failure, input_view input, char (&buffer)[N]) noexcept
  {
    return describe(failure, input, buffer, N);
  }

  /**
   * @brief Describe a warning into a character array, deducing its size.
   * @par Requirements
   * J5-017; J5-044.
   * @note Same as describe(warning, input, buffer, N).
   * @par ID SWU-API-009
   */
  template <std::size_t N>
  [[nodiscard]] result<std::string_view> describe(const string_warning& warning, input_view input,
                                                  char (&buffer)[N]) noexcept
  {
    return describe(warning, input, buffer, N);
  }
} // namespace adaptive_json5

#endif /* ADAPTIVE_JSON5_JSON5_DOCUMENT_HPP_ */
