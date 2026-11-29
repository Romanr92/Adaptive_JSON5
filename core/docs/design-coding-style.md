# C++ coding style

This guide records the user's coding conventions for Adaptive_JSON5. The
`m_` member naming rule is an explicit user decision dated 2026-10-13. The
standards and conditional real-time/isolation guidance below
record the user's additional decision dated 2026-10-16. Mechanical formatting
is defined by the tracked [.clang-format](../../.clang-format).

Apply this style to production guidance, illustrative snippets and test C++.
Agents still follow [AGENTS.md](../../AGENTS.md): production implementation and
public headers belong to the human developer.

## Coding standards and applicability

For file placement and header/source separation, follow
[ADR 0002](adr-0002-public-private-source-layout.md). New guidance uses the agreed
public `includes/`, private `core/includes/` and topic-based source/test layout;
internal units use `core/tests/`, while public-interface/library units use
top-level `tests/`. Production changes follow the normal human-owned
workflow.

For new implementation guidance, use declaration headers plus out-of-line
definitions in the corresponding `core/src/<topic>/*.cpp` files. Keep ordinary
implementation bodies and implementation-only includes out of consumer headers.
Teach a matching header/source pair when needed; complete-file examples do not
justify collapsing a module into a header. Templates, required compile-time
definitions and documented small inline operations are the appropriate exceptions.

Follow **MISRA C++:2023** and the **SEI CERT C++ Coding Standard** when designing,
writing, explaining and reviewing C++ in this repository. MISRA C++:2023 is the
selected C++17 coding baseline; use the published CERT C++ 2016 edition with
its official errata as the reproducible CERT reference. Consult the official
online CERT material for clarifications, identifying the revision/access date
when relying on evolving guidance.

- [MISRA C++:2023, official publication](https://misra.org.uk/product/misra-cpp2023/).
- [SEI CERT C++ Coding Standard and published edition/errata](https://cmu-sei.github.io/secure-coding-standards/sei-cert-cpp-coding-standard/).

### Editions and other standards

| Standard | Edition used | Status in this project |
| --- | --- | --- |
| MISRA C++:2023 | First edition, October 2023 (the edition this project's rules, deviations and review are based on; recorded 2026-11-29) | Adopted baseline. **Technical Corrigendum 1 (TC1:2026)** is published; MISRA states that it corrects the text and adds no new guidelines. It is **not adopted yet**: the TC1 assessment below is pending. |
| SEI CERT C++ Coding Standard | 2016 edition with its official errata | Adopted. The online wiki is consulted for clarifications only, with its access date. |
| AUTOSAR C++14 Coding Guidelines | R19-03, its last release | **Supplementary reference, not adopted.** It covers C++14 only, and MISRA C++:2023 incorporates most of it for C++17. It may be consulted where MISRA is silent; it is not a compliance target. |
| BARR-C:2018 Embedded C Coding Standard | 2018 | **Supplementary reference, not adopted.** It is a C standard; its layout rules are tailored as below and its other rules are covered by MISRA C++:2023 and CERT C++. |

**Pending MISRA C++:2023 TC1 assessment** (owner, before TC1 is adopted):

1. Confirm the edition and revision of the licensed PDF; TC1:2026 is available to existing
   purchasers through their MISRA account.
2. Review MISRA's change summary for TC1 and decide whether any correction affects the code,
   the [deviation register](../../docs/ISO26262-safety/deviation-register.md) or a rule
   interpretation used here.
3. Check the analyzer separately: the `misra-cpp` workflow uses the CodeQL pack
   `codeql/misra-cpp-coding-standards` **without a pinned version** (`.github/codeql/misra.yml`),
   so the exact pack version is not recorded today. Pin it, record its version and its
   documented TC1 coverage. A successful analysis does not show that the pack supports TC1.

Until then the baseline stays the first edition; TC1 is not marked adopted only because it is
the latest version.

BARR-C:2018 tailoring (where this project differs, and why):

| BARR-C:2018 | This project | Reason |
| --- | --- | --- |
| Lines of at most 80 characters | At most 120 (`.clang-format` `ColumnLimit: 120`) | Long qualified C++ names and `noexcept`/`[[nodiscard]]` declarations; `clang-format` enforces the limit. |
| Indent by 4 spaces | 2 spaces (`IndentWidth: 2`) | Repository style, applied by `clang-format`. |
| C99 | C++17 | The library is a C++17 library (J5-001). |
| No type inference (C has no `auto`) | `auto` allowed where the type is obvious from the right-hand side, for example `const auto parsed = parse(...)` with a `result<T>` | Keeps `result<T>` handling readable; the declared type is still checked by the compiler. |

Apply the relevant rules to production C++, public headers, illustrative examples
and test code. Identify host-only GoogleTest facilities and incorporated code
separately when assessing applicability; their use is not evidence that they
conform to the production coding baseline. Preserve upstream notices and versions.

Review the actual standard text before citing rule numbers or asserting that
a construct satisfies a particular rule. MISRA's licensed text is not reproduced
here. If a rule cannot be checked from an available authoritative source, record
that review as pending rather than inventing a rule interpretation or compliance
evidence. For necessary deviations, record the applicable rule/edition, affected
scope, technical reason and compensating measures in the relevant review or ADR.
Resolve conflicts explicitly against the repository's active contracts, including
C++17 portability and explicit non-throwing result/error APIs in every compiler
exception mode; do not silently weaken either the standard or a project contract.

Adoption is a coding obligation, not a claim that existing code has completed a
MISRA/CERT compliance assessment. Existing implementation requires review before
any such claim. The automated checks that support it, including static analysis
with CodeQL and the MISRA C++:2023 query pack (#146), are listed in `AGENTS.md` and
`docs/ISO26262-safety/verification-strategy.md`; adopting the standards does not by
itself add a certification.

## Function size and complexity

ISO 26262-6 Table 1 asks for low complexity (required at ASIL A to D, see
`docs/ISO26262-safety/seooc-assumptions.md`) but sets no number, and MISRA
C++:2023 has no complexity rule. This project's limits (#127, review finding
STD-07) apply to production functions in `core/src/`, `core/includes/` and
`includes/`:

| Metric | Limit | Measured as |
| --- | --- | --- |
| Cyclomatic complexity | at most 15 | lizard `CCN` |
| Function length | at most 60 lines | lizard `NLOC`: code lines without comments or blank lines |

The complexity limit is above the common HIS value of 10 on purpose. Grammar
dispatch and the parser state machine are written as flat `switch` statements,
which add one path per case without adding nesting or hidden state; splitting
them only to reach 10 would scatter one decision over several functions. The
length limit counts code lines only, because the MISRA justification comments
required next to deviations would otherwise decide a function's length.

Split a function above a limit along its natural phases. When a split would make
the code harder to follow, record the function, its measured values and the
reason in the table below; review the entry with the change. The
`complexity-report` workflow lists functions above the limits on every pull
request. It is informative and does not block merging.

| Function | CCN | NLOC | Reason for the exception |
| --- | --- | --- | --- |
| none yet | | | |

## Conditions and compiler warnings

Use natural operand order, such as `count == 0`, `pointer != nullptr` and
`mode == syntax_mode::strict_json`. Yoda notation is no longer required, following
the user's revised decision dated 2026-10-16. Keep boolean conditions direct:
use `has_value()` or `!has_value()` rather than comparisons with boolean literals.
Preserve short-circuit safety by checking an optional or pointer before
dereferencing it. Avoid assignments inside conditions; compute the value first
and then test it.

Treat compiler warnings as errors for all configured project C++ targets,
including unit tests. GCC, Clang and AppleClang use `-Wall -Wextra -Wpedantic
-Wconversion -Wsign-conversion -Wshadow -Wold-style-cast -Wswitch-enum
-Wparentheses -Werror` (#126). `-Wswitch-enum` requires every enumerator to be
listed in a switch over an enumeration, even when a `default` label exists.
MSVC-compatible builds use `/W4 /WX /w14706`, explicitly enabling assignment-in-
condition warning C4706 at level 1. These diagnostics supplement source review;
they do not detect every accidental assignment or establish MISRA/CERT compliance.

The shared `adaptive_json5_configure_target()` CMake function applies these
options privately to project targets. New project C++ targets must use it.
The policy does not modify parent-project flags or exported consumer options.
The pinned host GoogleTest targets also receive the helper in the dependency
setup with its `THIRD_PARTY` option, which keeps the language, exception, RTTI
and sanitizer settings but not the project warning set; this does not establish
dependency standards compliance. It also applies when compiler exceptions are
enabled. The automated checks are listed in `AGENTS.md`.

## Control flow and error handling

These project conventions apply together with MISRA C++:2023 and CERT C++. They are user
decisions dated 2026-11-06 and describe how the existing code is written.

**Return early on failure.** Check each fallible call immediately. If it failed, return
its error at once, unchanged, and continue with the success path at the outer level. Do not
nest the success path inside `if (ok)` blocks, and do not collect a status variable to return
from a single exit point.

```cpp
status_result parser_stack::push(parser_frame&& frame, work_budget& work) noexcept
{
  // Precondition: reject before charging or allocating anything.
  if (m_size >= m_max_frames)
  {
    return status_result::failure(error::without_location(error_code::resource_limit));
  }

  const auto charged = work.charge(1);

  if (!charged.has_value())
  {
    return status_result::failure(*charged.error_if());
  }

  // ... the success path continues here, unindented ...
  return status_result::success();
}
```

Multiple `return` statements are therefore intended. They are safe because every resource is
held by an RAII owner (`owned_block`, `document_storage_owner` and similar), whose destructor
releases it on every early return; no path has to
remember a manual clean-up. This is the rationale for not following the "one entry and one
exit point" method of ISO 26262-6 Table 6, item 1a. MISRA C++:2008 required a single point
of exit; MISRA C++:2023 is the selected baseline. This choice has not yet been checked
against the licensed 2023 text: if that review finds a conflicting rule, record a deviation
as described above rather than changing this convention silently.

The other conventions:

- **Errors are values.** Every fallible operation returns `result<T>` or `status_result`, is
  `noexcept` and `[[nodiscard]]`. Never throw, never use exceptions for control flow, and never
  ignore a returned result.
- **Propagate the first error unchanged.** Pass the callee's `error` on as it is, so its code
  and location survive. Add a location only where the caller knows it and the callee did not.
- **Validate before changing state.** Run every check that can fail before the first
  visible change: work on a copy (for example a candidate `cursor`) and publish it, move
  ownership or update counters only after everything has succeeded. A failed operation leaves
  its inputs and the object as they were.
- **Charge before work.** Reserve limits, work units and memory before the loop, copy or
  allocation they pay for, not afterwards.
- **Check arithmetic before doing it.** Use `checked_add` and `checked_multiply`, or compare in
  subtraction form (`additional > limit - current`) so that the check itself cannot overflow.
- **No recursion and no hidden allocation.** Iterate with explicit, bounded state. All memory
  comes from the caller's storage callbacks; never use the global heap outside the optional
  hosted library. The hosted library (`AdaptiveJSON5::hosted`) is outside the safety scope
  (QM only, `docs/ISO26262-safety/seooc-assumptions.md`): a safety-related build has
  `ADAPTIVE_JSON5_BUILD_HOSTED=OFF` and links only `AdaptiveJSON5::parser`, so its heap use
  needs no MISRA deviation. The MISRA scan does not analyse it.
- **Braces on every branch,** even a single statement, and one condition per early return where
  that keeps the reason clear.
- **Declare `const` wherever possible,** including local results and computed sizes.
- **List private members first.** In a class, the `private:` section comes before `public:`.

**Documented exceptions.** Three parser designs qualify these rules on purpose (#137, status
Proposed until the owner approves them in review). Each is narrow; new code follows the rules
and does not use these as a precedent.

1. *Propagate the first error unchanged* — **a caller may replace a callee's error when the
   caller's own limit caused it.** Under a work budget the lexer sees the input only up to the
   cut, so a token that runs across the cut can look like a syntax or UTF-8 error although the
   input may be valid. `limited_scan_error()` (`core/src/parser/parser_work.cpp`, SWU-PARSER-042)
   reports `resource_limit` (work) instead, but only for `syntax` and `encoding` errors within
   `c_cut_margin_bytes` of the cut; every other error passes unchanged. Passing the lexer's error
   on would report valid documents as invalid whenever the budget is hit. Decided in #125
   (J5-049); the J5-049 units pin the behaviour.
2. *Validate before changing state* — **an object that is discarded after a failure need not be
   restored.** The parser engine is single use: after any failure it returns no document and is
   not reused, so its counters and reservations are not rolled back; the failed state is discarded
   as a whole and its owned storage is released by destructors (ADR 0003, decision 9;
   `core/includes/parser/parser_engine.hpp`). The rule still applies to every object the caller
   keeps using, such as the caller's storage and the inputs.
3. *Charge before work* — **or bound the work by the remaining budget.** A token's length is not
   known before it is scanned. `begin_limited_scan()` limits the scan to a view no longer than the
   remaining work budget, and `finish_limited_scan()` charges the scanned length afterwards,
   before the no-match check, so the scan never does more work than the budget allows and an
   exhausted budget still reports `resource_limit` (`core/src/parser/parser_engine.cpp`, #125).

The fourth review finding, the discarded `parser_stack::pop()` result, was fixed instead:
both call sites check it and return `internal_error` (#137; DEV-014 withdrawn).

## Real-time profiles and freedom from interference

Where a consuming real-time environment requires it, follow **IEEE Std
1003.13-2003**, selecting and documenting the applicable **PSE51 (Minimal
Realtime System)** or **PSE52 (Realtime Controller System)** profile. Treat these
as platform integration constraints, not C++ syntax rules or a requirement to
add POSIX calls to the parser. Record the consumer's exact profile, platform
implementation/version and any restrictions or deviations before claiming
profile compatibility. See [The Open Group's POSIX profile information](https://posix.opengroup.org/index.html)
and [PSE52 conformance statement](https://posix.opengroup.org/docs/PX52.html).

The core remains OS-agnostic under [J5-101](../../docs/embedded.md): it must also remain
usable without POSIX or an operating system. Any required POSIX adaptation lives
at the consuming project's boundary. Host unit results do not establish PSE51/
PSE52 conformance or a worst-case execution-time guarantee.

Apply **freedom from interference** when the consuming system's safety or
mixed-criticality requirements demand isolation. Identify the protected components
and possible interference through memory, execution time, shared resources and
communication. Define ownership and buffer boundaries, separate caller storage
and budgets where required, avoid uncontrolled shared mutable state, and specify
callback/concurrency contracts and failure containment. Keep resource exhaustion
in one context from corrupting another context or its results.

Document which guarantees the library supplies and which require the consuming
system's scheduler, memory protection, resource partitioning or other platform
mechanisms. Record applicable assumptions and actual evidence in the relevant
integration contract; this library alone cannot establish system-level freedom
from interference or safety certification. This guidance adds no OS dependency
or device/integration-test gate to the repository.

## Naming

| Element | Convention | Example |
| --- | --- | --- |
| Class data members | Prefix with `m_`; no trailing underscore | `m_error`, `m_byte_offset` |
| Namespaces | Lowercase snake_case | `adaptive_json5` |
| Types | Lowercase snake_case | `error_code`, `status_result` |
| Functions and parameters | Lowercase snake_case | `has_value`, `byte_offset` |
| Public aggregate struct fields | Current style uses snake_case without a member prefix | `byte_offset`, `byte_length` |
| Enum values | Lowercase snake_case | `allocation_failure` |
| Header guards | Public: `ADAPTIVE_JSON5_` followed by the uppercase path below `includes/adaptive_json5/`; private: `ADAPTIVE_JSON5_INTERNAL_` followed by the path below `core/includes/`; punctuation replaced by underscores, trailing underscore. The umbrella header uses `ADAPTIVE_JSON5_HPP_` | `ADAPTIVE_JSON5_MEMORY_STORAGE_HPP_`, `ADAPTIVE_JSON5_INTERNAL_PARSER_PARSER_STACK_HPP_` |

The new member rule replaces names such as `error_` with `m_error`. Do not use
`m_error_`. The project prefix keeps installed guards from colliding with a
consumer's own macros such as `INPUT_HPP_` (#126); guards keep the trailing
underscore. The prohibition on trailing underscores applies
to class data members, not header guards.

The `m_` rule does not prescribe camelCase for the remainder of the name;
preserve the current snake_case convention. It does not rename function
parameters. Since issue #125, `error` keeps its data in private members
(`m_code`, `m_byte_offset`, …) and exposes them through accessors such as
`code()` and `limit_reason()`. Revisit these conventions only when the user
requests a change. GoogleTest suite/test
names retain the requirement conventions in the unit-test skill.

## Fundamental types

Use the standard library's type names everywhere (production code, tests and
examples), so a value's width doesn't depend on the compiler or target:

| Instead of | Use |
| --- | --- |
| `int`, `short`, `long`, `long long` | `std::int16_t`, `std::int32_t`, `std::int64_t` |
| `unsigned int`, `unsigned short`, `unsigned long` | `std::uint16_t`, `std::uint32_t`, `std::uint64_t` |
| `size_t`, `ptrdiff_t`, `uint32_t` (unqualified) | `std::size_t`, `std::ptrdiff_t`, `std::uint32_t` |
| `unsigned char` for raw memory or octets | `std::byte` |
| `char16_t` (UTF-16 code unit) | `std::uint16_t` |
| `char32_t` (Unicode code point) | `std::uint32_t` |

Raw memory (storage blocks, allocation callbacks) is `std::byte`, which may
alias any object. Text is `char`: caller buffers for UTF-8 output (`as_string()`,
`name()`, `export_utf8()`) and string literals. Never convert a pointer between
the two: MISRA C++:2023 forbids `reinterpret_cast` (Rule 8.2.5) and casts from
`void*` (Rule 8.2.6). Produce a UTF-8 byte's `char` by lookup in a table of
character literals, not by converting an integer to `char` (Rule 7.0.3). Do not
use `memcpy`; write and read bytes explicitly. `std::byte` supports comparison and bitwise
operators but no arithmetic; where a byte's value is computed with,
`static_cast` it to or from a `std::uint*_t` type. Convert a `char` value
through `std::uint8_t` first
(`static_cast<std::byte>(static_cast<std::uint8_t>(c))`): casting a negative
`char` straight to `std::byte` is undefined in C++17.

The only fundamental types used under their own names are `bool`, `char`,
`float` and `double`, because C++17 has no `std::` names for them
(`std::float32_t` and `std::float64_t` arrive in C++23). Character constants for
code units and code points are hex values with the character in a comment, for
example `0x0AU // '\n'`. Test code may still spell expected UTF-16 text with
`u"..."` literals and convert it with `adaptive_json5_test::utf16()`.

`std::uint16_t` promotes to signed `int`, so compare, shift or widen a code unit
through an explicit `static_cast<std::uint32_t>(unit)`, as MISRA C++:2023 requires.
See
[ADR 0008](../../docs/adr/0008-fundamental-types.md).

Keep a fundamental type only where the C++ standard requires exactly that type,
and say so in a comment at that place. Current cases: `int main()`
([basic.start.main]), the `int` exponent of `std::ldexp`, the `int` precision of
`printf`'s `%.*s`, and `__cplusplus`, which is a `long` literal. Print
fixed-width integers with the `<cinttypes>` macros (`"%" PRId64`), not by
casting to `long long`.

## Layout and formatting

Use clang-format **23.1.6** with the tracked `.clang-format` as the authority for
mechanical formatting. Its current rules include:

- LLVM-based formatting with two-space indentation and continuation indentation.
- Allman braces: opening braces appear on their own lines.
- Indented namespace contents, access labels and class contents.
- A 120-column limit.
- Pointer/reference markers attached to the type: `const error*`, `error&`.
- Template declarations broken onto their own lines.
- No single-line `if` statements; only empty functions may remain on one line.
- Regrouped, case-sensitive sorted includes and indented preprocessor directives.

Keep standard includes such as `<cstddef>` and project includes such as
`"error.hpp"`; use only the headers required by the declaration. Close namespaces
with a descriptive comment. Terminate class and struct definitions with `};`.

Place the `private:` section, including data members, before the `public:` section.

Illustrative class layout:

```cpp
class status_result
{
  private:
    std::optional<error> m_error;

  public:
    constexpr bool has_value() const noexcept
    {
      return !m_error.has_value();
    }
};
```

This example shows formatting and naming only; it is not the completed P002 API.

## Formatting workflow

Zed's project settings format C/C++ buffers on save using clang-format and the
repository style. See [.zed/README.md](../../.zed/README.md) for setup.

Check repository formatting with:

```sh
python tools/format.py --check
```

clang-format changes layout; it does not enforce or rename `m_` members. Apply
the naming rule while writing and reviewing code. No additional automated
quality gate is introduced.

For test comments, requirement delimiters, Arrange/Act/Expect sections and
traceability, follow the
[write-unit-tests skill](../../.agents/skills/write-unit-tests/SKILL.md).

## Code documentation

The user requires the following comment convention from 2026-10-13 onward.
Document public types and functions, and meaningful internal declarations,
with Doxygen-style blocks. Use `@brief` for the purpose, `@par Requirements`
for the applicable P-step and J5 IDs, and `@note` for relevant behavior such as
ownership, lifetime, allocation, state or non-throwing guarantees. Add `@param`
and `@return` when they clarify the contract. Link only requirements the
declaration actually supports; comments are not evidence of full implementation
or verification.

```cpp
/**
 * @brief Non-throwing success/error result without a success payload.
 * @par Requirements
 * P002; J5-003; J5-045.
 * @note Failure information is stored inline without allocation.
 * error_if() returns nullptr on success. Otherwise, its pointer refers
 * to error storage owned by this result.
 */
```

Every function also carries a unique software unit ID in its Doxygen block, on a
single `@par ID SWU-<MODULE>-<number>` line, for example `@par ID SWU-PARSER-012`.
When a function is declared in a header and defined in a `.cpp` file, both blocks
carry the same ID. A new function takes the next free ID of its module from the
[software unit ID registry](software-unit-ids.md), and the registry gets a new row
marked **used**. When a function is deleted, its registry row is marked **deleted**;
an ID is never reused. Deleted and defaulted special members get no ID. The IDs
connect functions to the [safety traceability](../../docs/traceability.md#safety-traceability-iso-26262).

```cpp
/**
 * @brief Non-throwing success/error result without a success payload.
 * @par Requirements
 * P002; J5-003; J5-045.
 * @par ID SWU-API-013
 */
```

For obscure or non-obvious code, place a `//` comment immediately above the
relevant line or block explaining why that approach is necessary. Explain the
constraint or reasoning, rather than paraphrasing the operation. Keep ordinary,
self-explanatory statements free of redundant comments.

```cpp
// Check the active alternative before dereferencing; success has no error.
return m_error ? &*m_error : nullptr;
```

Apply this convention to illustrative examples and all C++ work.
GoogleTest test declarations retain the unit-test skill's prescribed purpose
and Arrange/Act/Expect block comments rather than receiving duplicate blocks.
