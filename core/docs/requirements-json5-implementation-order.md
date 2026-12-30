# Full JSON5 parser requirements in implementation order

Copyright 2026 Razvan-Stefan Roman. Project additions are Apache-2.0.
Specification-derived explanations retain the source notices linked below.

Status: **Documented implementation baseline; no user review required.**
Specification checked 2026-10-12. P001–P040 have compiled implementation and
host-unit evidence; P041 review and claim status are in [conformance](../../docs/conformance.md).
This is the sequential core-parser checklist. IDs P001–P066 are local project
identifiers, not numbers issued by the JSON5 authors. Each prerequisite has a
smaller number: implement in ascending order; no step requires a later one.
Acceptance at an early step is a unit-level component check, not a finished-parser
claim. Containers' mutual recursion is deliberately implemented together in P033.
AI agents can change build setup, documentation and unit tests, not production
code; production C++ remains reserved for the developer.

## Official sources and authority

- [JSON5 Data Interchange Format 1.0.0, March 2018](https://spec.json5.org/):
  §§2–9 language semantics/grammar; §10 parser acceptance and permitted limits;
  §A normative versus informative text. Its examples are informative.
- [ECMAScript 5.1, June 2011](https://262.ecma-international.org/5.1/):
  only lexical productions referenced by JSON5, notably §§6,7.2–7.4,7.6,7.8.3–7.8.4.
  This does not make JSON5 an executable JavaScript evaluator.

The specification defines behavior, not a C++ implementation order, API, UTF-8
transport, allocator, error type or build system. The order below is this project's
engineering choice. **JSON5** basis means a language rule; **Project** means an
additional contract. A SHOULD warning and permitted duplicate/limit choices are
marked explicitly. JSON5 permits extensions, but this project rejects unsupported
syntax. Strict JSON mode, schema, editor, consumer profiles and the example CLI
are separate requirements in [the complete project requirements](../../docs/requirements.md).
They are not prerequisites for this core JSON5 implementation sequence.

Existing J5 IDs are retained for issues/traceability; cross-links below do not
import their old dependency ordering. Read those IDs for additional obligations,
not as future prerequisites for an early P-step. The P dependency column governs
this implementation sequence. [Machine-readable checklist](requirements-json5-implementation-order.json)
contains the same entries for dependency checks.

P001–P066 contracts and prerequisite order are unchanged. Foundation
P002/P003/P004 has merged component evidence; broader J5 contracts stay Draft.

## Delivery scope and issue tracking

This section replaces the former roadmap and issue-consolidation plan.

Full schema P043–P055, minimal testing CLI P056–P059 and full advanced memory
accounting are in the selected delivery scope; optional consumer build flags do
not remove them. Editor P060–P066 and consumer #70/#71 remain tracked in the
backlog. Romanr92 writes production C++ and public headers. AI agents can change
build setup, documentation and unit tests, not production code; they must not
patch production C++ to make tests pass.
No separate per-issue documentation report is required. Keep essential public
API, ownership, limits/accounting, provenance, deviations and usage contracts.
Required PR checks are the `unit-tests` job, both validation-test jobs and the
formatting job; the `examples` job is non-blocking.

GitHub anchors group consecutive steps, at most three active issues per
subsystem. Each step's `Tracking:` line names its issue. Grouping does not make
every internal step ready at once; follow the P prerequisites in order.

| Subsystem | Issues and steps |
| --- | --- |
| Foundation (closed) | #1 P001, #2 P002, #3 P003, #4 P004 |
| Unicode/source | #5 P005–P008 |
| Lexer | #9 P009–P012, #22 P022–P024, #25 P025–P028 |
| Strings | #13 P013–P017, #18 P018–P021 |
| Values/parser | #29 P029–P032, #33 P033–P036, #38 P037 (M1), #80 P038–P041 (M2), #81 P042 (M3) |
| Schema | #44 P043–P046, #48 P047–P051, #53 P052–P055 |
| CLI | #57 P056–P059 |
| Editor | #61 P060–P062, #64 P063–P064, #66 P065–P066 |

Completion anchors:

- [#68](https://github.com/Romanr92/Adaptive_JSON5/issues/68) — C++17 library target and installed public headers: J5-001, J5-002, J5-007, J5-091, J5-092, J5-093.
- [#69](https://github.com/Romanr92/Adaptive_JSON5/issues/69) — full advanced memory accounting and pure-memory/concurrent/embedded runtime: J5-040–J5-042, J5-045–J5-052, J5-063, J5-065, J5-066, J5-068, J5-098, J5-101. It needs complete accounting and failure recovery across parser, exact operations, diagnostics, schema and bounded CLI readers, so a parser-only release cannot close it. #3 covers only the primitive foundation.
- [#70](https://github.com/Romanr92/Adaptive_JSON5/issues/70) and [#71](https://github.com/Romanr92/Adaptive_JSON5/issues/71) — the optional consumer example J5-083–J5-090 is withdrawn and moved to AdaptivePi (Romanr92/adaptive-pi#17 and Romanr92/adaptive-pi#18, #220); the IDs stay as Obsolete.
- [#72](https://github.com/Romanr92/Adaptive_JSON5/issues/72) — essential API, limits, provenance and truthful release evidence: J5-008, J5-099, J5-100.

Administrative closures of consolidated child issues used `not_planned` with a
redirect; they are not implementation evidence. Before closing or redirecting an
issue, re-read its assignment, comments, branch/PR and timeline. Historical issue
numbers can refer to different scopes; the snapshots
[before consolidation](archive/requirements-issue-backlog-before-consolidation-2026-10-13.json) and
[before the P sequence](archive/requirements-issue-backlog-before-p-sequence.json) are retained unchanged
in [`archive/`](archive/README.md).

## Numbered implementation requirements

### P001 — Independent C++17 build

Tracking: [#1](https://github.com/Romanr92/Adaptive_JSON5/issues/1) (original step issue #1).

Provide the library component and GoogleTest units as separate native C++17 targets; no OS or host-tool dependency enters the core.

- Prerequisites: None.
- Basis: Project.
- Unit acceptance: Compile the configuration units; keep production implementation reserved for the developer.
- Existing contracts: J5-001, J5-002, J5-091, J5-101.

### P002 — Non-throwing result foundation

Tracking: [#2](https://github.com/Romanr92/Adaptive_JSON5/issues/2) (original step issue #2).

Define success/error alternatives with stable minimal error code and byte offset; returning any failure shall not require allocation or throw.

Implementation: developer-authored `error.hpp` and `result.hpp`. Local unit
evidence: 40 result cases passed on Windows/GCC with exceptions OFF/ON and RTTI
OFF on 2026-10-13. This component
evidence does not complete the broader J5 contracts or establish a remote matrix.

- Prerequisites: P001.
- Basis: Project.
- Unit acceptance: Unit-test minimal result construction in exceptions OFF; no parser needed.
- Existing contracts: J5-003, J5-043, J5-045.

### P003 — Fallible storage and accounting

Implemented in merged PR #75: checked-size arithmetic, caller storage callbacks
and move-only owned blocks. Thirty-nine storage cases passed.
Broader parser integration and embedded
runtime requirements remain pending.

Tracking: [#3](https://github.com/Romanr92/Adaptive_JSON5/issues/3).

Provide caller-supplied fallible storage, checked size arithmetic, ownership and cleanup primitives before implementing growing parser structures.

Implementation: developer-authored `checked_size.hpp`, `storage.hpp` and `owned_block.hpp`.
Local unit evidence: 39 storage cases passed on Windows/GCC with exceptions OFF and ON and RTTI OFF on 2026-10-13. This component evidence does not complete broader J5-040, J5-046, J5-051 and J5-101 contracts or establish a remote matrix.

- Prerequisites: P002.
- Basis: Project.
- Unit acceptance: Fail each primitive allocation and verify explicit outcomes and balanced release.
- Existing contracts: J5-040, J5-046, J5-051, J5-101.

### P004 — Explicit input cursor

Tracking: [#4](https://github.com/Romanr92/Adaptive_JSON5/issues/4) (original step issue #4).

Consume immutable bytes with explicit length and end position; bound every read and preserve original byte locations.

Implementation: developer-authored `cursor.hpp`.
Local unit evidence: 8 cursor cases (6 boundary/read, 1 span, 1 location) passed on Windows/GCC with exceptions OFF and ON and RTTI OFF on 2026-10-13. This component evidence does not complete full parser input acceptance or establish a remote matrix.

- Prerequisites: P002.
- Basis: Project.
- Unit acceptance: Empty, embedded-zero and truncated buffers; no terminating NUL assumption.
- Existing contracts: J5-004, J5-041, J5-044.

### P005 — Unicode source decoding

Tracking: [#5](https://github.com/Romanr92/Adaptive_JSON5/issues/5) (original step issue #5).

Decode the project UTF-8 transport to source characters without replacement; retain byte-to-source mapping.

- Prerequisites: P004.
- Basis: Project transport; JSON5 §9.1.
- Unit acceptance: Malformed, overlong, surrogate-encoded and out-of-range UTF-8; supplementary characters.
- Existing contracts: J5-009.

### P006 — Character classification

Tracking: [#5](https://github.com/Romanr92/Adaptive_JSON5/issues/5) (original step issue #6).

Establish documented Unicode data for source classification used by whitespace and IdentifierName; classification has no locale dependency.

- Prerequisites: P005.
- Basis: JSON5 §§1,9; ES5 §§6,7.6; Project version policy.
- Unit acceptance: Category boundaries, non-ASCII and non-BMP handling; document supported Unicode version.
- Existing contracts: J5-006, J5-019, J5-052.

### P007 — Line terminators

Tracking: [#5](https://github.com/Romanr92/Adaptive_JSON5/issues/5) (original step issue #7).

Recognize LF, CR, CRLF, U+2028 and U+2029 as line terminator sequences; keep CRLF as one sequence for location/continuation purposes.

- Prerequisites: P005.
- Basis: JSON5 §§5.1,7–9; ES5 §7.3.
- Unit acceptance: Each sequence and EOF after CR; assert source spans.
- Existing contracts: J5-011, J5-017, J5-044.

### P008 — Whitespace

Tracking: [#5](https://github.com/Romanr92/Adaptive_JSON5/issues/5) (original step issue #8).

Skip HT, VT, FF, SP, NBSP, BOM and other Unicode Zs whitespace, together with line terminators, between tokens.

- Prerequisites: P006, P007.
- Basis: JSON5 §§8,9.1.
- Unit acceptance: Each admitted space before/after tokens; BOM both leading and between tokens.
- Existing contracts: J5-011, J5-025.

### P009 — Line comments

Tracking: [#9](https://github.com/Romanr92/Adaptive_JSON5/issues/9) (original step issue #9).

Skip // comments until a line terminator or EOF; comments are trivia rather than values.

- Prerequisites: P007.
- Basis: JSON5 §§7,9.1.
- Unit acceptance: All terminators, empty comment and EOF comment; validate non-ASCII source.
- Existing contracts: J5-012.

### P010 — Block comments

Tracking: [#9](https://github.com/Romanr92/Adaptive_JSON5/issues/9) (original step issue #10).

Skip /* comments through the first */; do not nest comments, and report unterminated comments.

- Prerequisites: P005.
- Basis: JSON5 §§7,9.1.
- Unit acceptance: First closer, embedded opener and EOF at every suffix position.
- Existing contracts: J5-012.

### P011 — Trivia composition

Tracking: [#9](https://github.com/Romanr92/Adaptive_JSON5/issues/9) (original step issue #11).

Permit any sequence of admitted spaces, line terminators and comments before/after tokens, without joining split tokens.

- Prerequisites: P008, P009, P010.
- Basis: JSON5 §§7–9.
- Unit acceptance: Mixed trivia; comments between tokens; 1/*x*/2 remains two tokens.
- Existing contracts: J5-012, J5-024.

### P012 — Punctuation tokens

Tracking: [#9](https://github.com/Romanr92/Adaptive_JSON5/issues/9) (original step issue #12).

Recognize exactly the structural punctuators { } [ ] : , outside strings/comments.

- Prerequisites: P004, P011.
- Basis: JSON5 §9.1.
- Unit acceptance: Every punctuator, adjacent punctuators and original spans.
- Existing contracts: J5-013.

### P013 — String storage

Tracking: [#13](https://github.com/Romanr92/Adaptive_JSON5/issues/13) (original step issue #13).

Provide owned length-aware decoded-unit storage, preserving UTF-16 escape units including lone surrogates; define allocation-failure behavior.

- Prerequisites: P003, P005.
- Basis: Project representation; JSON5 §5.1.
- Unit acceptance: Empty, NUL, supplementary scalar and unpaired unit round-trips without UTF-8 substitution.
- Existing contracts: J5-018, J5-029, J5-040.

### P014 — Quoted string boundaries

Tracking: [#13](https://github.com/Romanr92/Adaptive_JSON5/issues/13) (original step issue #14).

Recognize single/double-quoted strings with matching closing delimiters; allow the other quote and ordinary source characters, rejecting raw CR/LF and unterminated strings.

- Prerequisites: P007, P013.
- Basis: JSON5 §§5,9.1.
- Unit acceptance: Both delimiters, opposite quote, raw tab/control characters, raw CR/LF and EOF.
- Existing contracts: J5-014.

### P015 — Simple character escapes

Tracking: [#13](https://github.com/Romanr92/Adaptive_JSON5/issues/13) (original step issue #15).

Decode escaped quotes, reverse solidus, b/f/n/r/t/v and zero; zero is valid only when not followed by a decimal digit.

- Prerequisites: P014.
- Basis: JSON5 §5.1.
- Unit acceptance: Each decoded unit; accept zero at quote/EOF boundary only where the complete string is valid; reject zero followed by any digit.
- Existing contracts: J5-015, J5-016.

### P016 — Hexadecimal string escapes

Tracking: [#13](https://github.com/Romanr92/Adaptive_JSON5/issues/13) (original step issue #16).

Decode x followed by exactly two hexadecimal digits, in either hex-letter case; reject incomplete or nonhex escapes.

- Prerequisites: P014.
- Basis: JSON5 §5.1.
- Unit acceptance: Lower/upper hex letters, boundary bytes and every truncation.
- Existing contracts: J5-016.

### P017 — Unicode string escapes

Tracking: [#13](https://github.com/Romanr92/Adaptive_JSON5/issues/13) (original step issue #17).

Decode u followed by exactly four hexadecimal digits; preserve individual units and support escaped surrogate pairs.

- Prerequisites: P013, P014.
- Basis: JSON5 §5.1.
- Unit acceptance: BMP, paired/lone/reversed surrogate units and malformed/truncated hex.
- Existing contracts: J5-015, J5-018.

### P018 — Non-escape characters

Tracking: [#18](https://github.com/Romanr92/Adaptive_JSON5/issues/18) (original step issue #18).

For permitted characters without a special escape production, omit the reverse solidus and retain the character; reject escaped digits 1–9.

- Prerequisites: P015, P016, P017.
- Basis: JSON5 §5.1; ES5 §7.8.4.
- Unit acceptance: a/e/slash/space yield those characters; 8/9 fail; x/u cannot fall back after malformed escape.
- Existing contracts: J5-016.

### P019 — String line continuations

Tracking: [#18](https://github.com/Romanr92/Adaptive_JSON5/issues/18) (original step issue #19).

Remove the reverse solidus and the following complete line terminator sequence from the decoded string.

- Prerequisites: P007, P014.
- Basis: JSON5 §5.1.
- Unit acceptance: LF, CR, CRLF, U+2028/U+2029 join unchanged surrounding text.
- Existing contracts: J5-017.

### P020 — Raw separator warnings

Tracking: [#18](https://github.com/Romanr92/Adaptive_JSON5/issues/18) (original step issue #20).

Accept unescaped U+2028/U+2029 in strings and produce a warning without changing successful parsing.

- Prerequisites: P002, P014.
- Basis: JSON5 §5.2 SHOULD; Project adopts warning.
- Unit acceptance: Both raw separators, escaped equivalents, original warning spans and successful value.
- Existing contracts: J5-017.

### P021 — Complete string lexer

Tracking: [#18](https://github.com/Romanr92/Adaptive_JSON5/issues/18) (original step issue #21).

Compose all string alternatives, validate delimiters and input consumption, and report lexical failures atomically.

- Prerequisites: P015, P016, P017, P018, P019, P020.
- Basis: JSON5 §§5,9.1.
- Unit acceptance: Combine escapes/continuations; truncation at each byte; no partial successful string.
- Existing contracts: J5-014, J5-015, J5-016, J5-017, J5-018.

### P022 — IdentifierName tokens

Tracking: [#22](https://github.com/Romanr92/Adaptive_JSON5/issues/22) (original step issue #22).

Recognize ES5 IdentifierName, including $, _, admitted Unicode starts/parts, ZWNJ/ZWJ continuation and reserved-word names.

- Prerequisites: P006.
- Basis: JSON5 §§3,9.1; ES5 §7.6.
- Unit acceptance: Category representatives, digit-first rejection and reserved-word tokens.
- Existing contracts: J5-019.

### P023 — Identifier Unicode escapes

Tracking: [#22](https://github.com/Romanr92/Adaptive_JSON5/issues/22) (original step issue #23).

Decode identifier uXXXX escapes before checking start/part legality and member-name equality.

- Prerequisites: P017, P022.
- Basis: JSON5 §9.1; ES5 §7.6.
- Unit acceptance: Escaped valid names, illegal escaped start/part and equal decoded names.
- Existing contracts: J5-020, J5-033.

### P024 — Null and boolean classification

Tracking: [#22](https://github.com/Romanr92/Adaptive_JSON5/issues/22) (original step issue #24).

Classify lowercase null, true and false as value literals; preserve their admissibility as object IdentifierName tokens.

- Prerequisites: P022, P023.
- Basis: JSON5 §§2,9.1.
- Unit acceptance: Exact spellings versus case/suffix variants; key-versus-value context classified without parsing containers.
- Existing contracts: J5-023.

### P025 — Decimal numeric tokens

Tracking: [#25](https://github.com/Romanr92/Adaptive_JSON5/issues/25) (original step issue #25).

Recognize decimal integer, fraction and exponent alternatives, including leading/trailing decimal points and optional leading sign; reject illegal leading zeros and missing exponent digits.

- Prerequisites: P004.
- Basis: JSON5 §§6,9.1; ES5 §7.8.3.
- Unit acceptance: 0/-0/+1/.5/5./5.e2/1E-2; reject 01, ., 1e and doubled signs.
- Existing contracts: J5-021, J5-022.

### P026 — Hexadecimal numeric tokens

Tracking: [#25](https://github.com/Romanr92/Adaptive_JSON5/issues/25) (original step issue #26).

Recognize signed or unsigned 0x/0X with one or more hexadecimal digits; reject incomplete prefix and invalid suffix.

- Prerequisites: P025.
- Basis: JSON5 §6.
- Unit acceptance: Both prefixes/cases/signs; 0x, 0x1z and hex fractions fail.
- Existing contracts: J5-022.

### P027 — Non-finite numeric tokens

Tracking: [#25](https://github.com/Romanr92/Adaptive_JSON5/issues/25) (original step issue #27).

Recognize Infinity and NaN with permitted leading signs and exact case.

- Prerequisites: P025.
- Basis: JSON5 §6.
- Unit acceptance: Infinity/+Infinity/-Infinity and NaN/+NaN/-NaN; lowercase and suffix variants fail.
- Existing contracts: J5-022.

### P028 — Token completion

Tracking: [#25](https://github.com/Romanr92/Adaptive_JSON5/issues/25) (original step issue #28).

Reject illegal suffixes and unsupported octal/binary/separator forms; never silently discard bytes or split invalid numeric/identifier spellings into accepted prefixes.

- Prerequisites: P012, P021, P023, P024, P025, P026, P027.
- Basis: JSON5 §9; Project no extensions.
- Unit acceptance: truex, 1foo, 0x1z, 0b1, 1_0 and split-token trivia; valid punctuation boundaries.
- Existing contracts: J5-024, J5-027.

### P029 — Owned numeric representation

Tracking: [#29](https://github.com/Romanr92/Adaptive_JSON5/issues/29) (original step issue #29).

Retain exact numeric spellings and represent signed decimal/hex and non-finite values without unintended floating-point rounding.

- Prerequisites: P003, P025, P026, P027.
- Basis: Project; JSON5 §10 permits numeric limits.
- Unit acceptance: Integers beyond 2^53, huge exponents, negative zero and failure-safe owned storage.
- Existing contracts: J5-034, J5-038, J5-040.

### P030 — Owned value/container model

Tracking: [#29](https://github.com/Romanr92/Adaptive_JSON5/issues/29) (original step issue #30).

Provide distinct null/boolean/string/number/array/object alternatives, ordered array elements and observable ordered duplicate object members.

- Prerequisites: P003, P013, P029.
- Basis: JSON5 §§1–4; Project object/ownership choices.
- Unit acceptance: Construct/inspect/move each variant before recursive parsing exists; explicit wrong-type results.
- Existing contracts: J5-028, J5-030, J5-031, J5-039, J5-040.

Local index-identity evidence for #128 / ADR 0007 (2026-11-16): the Windows/GCC
`debug-unit-tests` and `debug-unit-tests-exceptions` presets each passed all
2,663 GoogleTest cases with RTTI OFF (exceptions OFF and ON respectively).
The new public identity cases are in `tests/value/access_boundary_tests.cpp`;
internal move/reuse/growth, allocation rollback and token-budget cases are in
`core/tests/value/value_storage_tests.cpp`; attachment ownership-before-cycle
validation is in `core/tests/value/attachment_validation_tests.cpp`.
The `validation-tests` preset also passed all 921 pinned-fixture GoogleTest
cases with exceptions OFF and RTTI OFF. Clang-format 18 and `git diff --check`
passed for the changed files. Exact named units are inventoried separately in
`docs/traceability.md`. These are local executed results for Commit A, not remote CI, embedded-device,
safety/security approval or verification of the separate compact-private-link
change (Commit B). Requirement statuses are unchanged.

Compact-link follow-up for #128 (2026-11-16): tested production revision
`77c544cdf95d808c983ffff996dd9fadbc8c19f0` (including `4e78361`) plus test-only
migration of relationship and attachment fault injection to private `record_link`
positions. Initial builds failed on stale tagged-index assignments in those tests;
no production code was changed. Windows MinGW GCC Debug passed 2,663/2,663
GoogleTest cases in each exception mode (OFF/ON), RTTI OFF. The validation preset
passed 921/921 cases, exceptions OFF and RTTI OFF. Clang-format 18.1.8 passed all
269 C++ files; `git diff --check` passed. Existing malformed-chain, damaged-link,
attachment atomicity, cycle and foreign-index cases ran in those suites.

GitHub inspection found no associated PR and zero check runs for this revision.
Linux x86-64, ARM64 and remote Windows results therefore remain unconfirmed.
Sanitizer/fuzz, Clang and static-analysis workflows remain planned in #132,
#141 and #146 and absent from this checkout; coverage CI is also planned.
These local results do not establish all required merge gates, independent
safety/security review or device verification. Requirement statuses are unchanged;
#128 must not be closed solely on this evidence.

### P031 — Resource guards

Tracking: [#29](https://github.com/Romanr92/Adaptive_JSON5/issues/29) (original step issue #31).

Validate limits and account for depth, nodes, members, strings, numeric spelling/exponents, bytes and work before parser growth; cleanup remains bounded.

- Prerequisites: P002, P003, P030.
- Basis: Project; JSON5 §10 MAY limits.
- Unit acceptance: Below/equal/above bounds and deterministic allocation/work exhaustion without recursive parser dependency.
- Existing contracts: J5-047, J5-048, J5-049.

### P032 — Primitive value dispatcher

Tracking: [#29](https://github.com/Romanr92/Adaptive_JSON5/issues/29) (original step issue #32).

Convert completed string, number, null and boolean tokens into owned values; reject other identifiers in value position.

- Prerequisites: P021, P024, P028, P029, P030, P031.
- Basis: JSON5 §§2,9.2.
- Unit acceptance: Each primitive root, unknown identifiers and allocation failure; containers still explicitly unsupported at this stage.
- Existing contracts: J5-023, J5-028.

### P033 — Recursive container engine

Tracking: [#33](https://github.com/Romanr92/Adaptive_JSON5/issues/33) (original step issue #33).

Implement bounded value-dispatch frames for arrays and objects together, with empty containers, nesting and punctuation expectations.

- Prerequisites: P012, P030, P031, P032.
- Basis: JSON5 §§3,4,9.2.
- Unit acceptance: Empty arrays/objects and mixed nesting; allocate/check frames before descent; this step intentionally resolves mutual recursion together.
- Existing contracts: J5-013, J5-027, J5-048.

### P034 — Array element grammar

Tracking: [#33](https://github.com/Romanr92/Adaptive_JSON5/issues/33) (original step issue #34).

Complete array element/separator states, heterogeneous ordered elements and one optional trailing comma; reject holes and misplaced separators.

- Prerequisites: P033.
- Basis: JSON5 §§4,9.2.
- Unit acceptance: [], mixed values, nested values, [1,]; reject [,], [1,,2] and missing commas.
- Existing contracts: J5-013, J5-030.

### P035 — Object member grammar

Tracking: [#33](https://github.com/Romanr92/Adaptive_JSON5/issues/33) (original step issue #35).

Complete quoted/identifier name, colon, value and separator states; permit one trailing comma and retain decoded names and every member.

- Prerequisites: P021, P023, P024, P033.
- Basis: JSON5 §§3,9.2.
- Unit acceptance: Empty/nested objects, reserved-word/escaped keys and mixed values; reject missing name/colon/value/comma and doubled commas.
- Existing contracts: J5-013, J5-019, J5-020, J5-031.

### P036 — Duplicate-name policy

Tracking: [#33](https://github.com/Romanr92/Adaptive_JSON5/issues/33) (original step issue #37).

Keep all decoded duplicate members by default; optional rejection reports both occurrences. Compare exact decoded names without normalization/case folding.

- Prerequisites: P035.
- Basis: Project; JSON5 §3 allows implementation choices.
- Unit acceptance: Quoted/bare/escaped collisions, distinct case and normalization forms, nested object independence.
- Existing contracts: J5-032, J5-033.

### P037 — Complete document entry point

Tracking: [#38](https://github.com/Romanr92/Adaptive_JSON5/issues/38) (original step issue #38).

Accept one root value of any supported type surrounded by trivia; reject empty/trivia-only input, extra roots and trailing nontrivia.

- Prerequisites: P011, P032, P034, P035, P036.
- Basis: JSON5 §§2,9.2,10.
- Unit acceptance: Every root type, trailing EOF comment, {} {} and junk; atomic errors and reusable context.
- Existing contracts: J5-026, J5-051.

### P038 — Checked numeric operations

Tracking: [#80](https://github.com/Romanr92/Adaptive_JSON5/issues/80) (original step issue #39).

Provide non-throwing signed/unsigned/floating conversion and exact comparison under documented policies without boolean coercion, rounding/wrapping or locale dependence.

- Prerequisites: P029, P030, P037.
- Basis: Project.
- Unit acceptance: All destination bounds, nonintegral values, huge exponent, nonfinite and mathematical/lexical integer distinctions.
- Existing contracts: J5-035, J5-036, J5-037, J5-038, J5-052.

### P039 — Owned document and diagnostics

Tracking: [#80](https://github.com/Romanr92/Adaptive_JSON5/issues/80) (original step issue #40).

Expose stable byte spans, warning/error locations and documented views; destruction/moves and input-buffer destruction do not invalidate owned data.

- Prerequisites: P020, P030, P037.
- Basis: Project.
- Unit acceptance: Overwrite input, move/destroy documents, CRLF/non-BMP offsets, failure injection and minimal error fallback.
- Existing contracts: J5-040, J5-041, J5-043, J5-044, J5-045.

### P040 — Whole-grammar unit evidence

Tracking: [#80](https://github.com/Romanr92/Adaptive_JSON5/issues/80) (original step issue #41).

Map every JSON5 lexical/syntactic production and referenced ES5 alternative to named GoogleTest positive, negative, boundary and truncation cases; exercise resource failures with exceptions OFF.

- Prerequisites: P001, P002, P003, P004, P005, P006, P007, P008, P009, P010, P011, P012, P013, P014, P015, P016, P017, P018, P019, P020, P021, P022, P023, P024, P025, P026, P027, P028, P029, P030, P031, P032, P033, P034, P035, P036, P037, P038, P039.
- Basis: Project acceptance of JSON5 §10.
- Unit acceptance: No skipped grammar branches; fresh explicit unit evidence for accepted/rejected input and decoded content.
- Existing contracts: J5-027, J5-094, J5-095, J5-097, J5-098, J5-099.

### P041 — Full-support claim

Tracking: [#80](https://github.com/Romanr92/Adaptive_JSON5/issues/80) (original step issue #42).

Document language/Unicode versions, permitted limits and all deviations before claiming full JSON5 1.0.0 parsing support.

- Prerequisites: P040.
- Basis: JSON5 §§10,A; Project release evidence.
- Unit acceptance: Review production-to-unit matrix, all preceding contracts and actual native results.
- Existing contracts: J5-008, J5-027, J5-100.

Surrogate advisory decision (2026-10-25): option (b) adds
`unpaired_surrogate_escape` in both modes while retaining the exact decoded
UTF-16 units and checked UTF-8 export failures. Tests cover warning spans/order,
quoted member names, pairs across JSON5 continuations, diagnostic boundaries,
allocation-failure cleanup/retry and suppression of callbacks for failed strings.
Local Windows GCC 15.2.0/CMake 4.0.1 execution of the changes committed as
`803dca3`: 2145/2145 unit tests
and 850/850 pinned-fixture validation tests passed in each exception mode, RTTI
OFF; 70/70 affected cases passed again after an assertion-safety adjustment.
clang-format 18.1.8 passed all 213 C++ files. See the
[support statement](../../docs/conformance.md) for the decision and execution evidence.
The P041 follow-up records the parser-scoped technical review in the support
statement, adds explicit outcomes for all 35 pinned i_ fixtures and tests
concurrent independent contexts/documents. All required PR checks passed at
`66a425a`; developer review/merge remain pending. Requirement rows remain Draft;
future schema/editor/device acceptance is not inferred from parser evidence.
Local P041 follow-up results (2026-10-25, Windows GCC 15.2.0, CMake 4.0.1):
2147/2147 units and 921/921 validation cases passed with exceptions OFF and ON,
RTTI OFF; clang-format 18.1.8 passed all 214 C++ files. These changes were
subsequently committed as `66a425a`. CI at that commit: Linux x86-64/aarch64
GCC 13.3.0 each passed 2146 units with one locale skip per exception mode;
Windows MinGW GCC 16.2.0 passed all 2147 units per mode, including locale;
Linux validation passed 921/921 per mode; formatting passed. Exact run/job links
and the acceptance-focused PR #100 review are in [conformance](../../docs/conformance.md).

## Grammar coverage review

P007–P012 cover source/trivia/punctuators. P013–P021 cover both string character
productions, every escape branch and continuations. P022–P024 cover identifiers
and literal classification. P025–P029 cover numeric alternatives and boundaries.
P032–P037 cover JSON5Text, JSON5Value, objects/member lists/member names and
arrays/element lists. P040 verifies the full production matrix before P041.

Checked UTF-8 export must reject lone surrogate units while parsing preserves
admitted escaped units. Ordinary raw control characters inside JSON5 strings
must not inherit strict JSON's stronger restrictions. Raw U+2028/U+2029 remain
valid. Escaped digits, legacy octal, binary literals, numeric separators, array
elisions, semicolons and executable expressions are not JSON5 extensions here.

The official specification's permission to limit number range/string content is
not a reason to silently claim this project's stronger exact-number/surrogate
contracts implemented. Full support is always described with explicit limits.

## Source licensing

This is an implementation-oriented explanation of the cited standards, not a
modified official standard. The JSON5 specification is MIT-licensed; retain
[its notice](../../LICENSES/JSON5-Specification-MIT.txt). The referenced ES5
implementation explanations retain [Ecma's document notice](../../LICENSES/ECMA-262-5.1-Document.txt).
The project license does not replace either source's permissions.

User approval is not a prerequisite for these documented requirements. Implement
specification-derived behavior as cited; preserve MUST/SHOULD/MAY distinctions.
Project additions remain explicitly identified and are authorized by the current
user scope. Baseline status is not evidence of implementation or passing tests.

## Optional schema, CLI and VS Code implementation sequence

P001–P041 remain the independent JSON5 core. P042–P055 add strict JSON and the
optional Draft-07 validator; P056–P059 add CLI/example tools; P060–P066 add the
VS Code extension. No step requires a larger-numbered step. These are documented
baseline requirements and need no user review. Source behavior is governed by
[Draft-07 Core](https://json-schema.org/draft-07/draft-handrews-json-schema-01),
[Draft-07 Validation](https://json-schema.org/draft-07/draft-handrews-json-schema-validation-01)
and [VS Code's extension API](https://code.visualstudio.com/api/language-extensions/language-server-extension-guide).
CLI commands, component architecture and ordering are project choices. Existing
J5 contracts contain detailed semantic acceptance and authority links. No upstream
schema, test corpus or extension code is copied by this documentation change.

Schema compilation is staged deliberately: component shape/reference units first,
complete evaluation next, then public meta-schema-checked compilation. This avoids
requiring a finished validator to implement its first building blocks.
The schema component remains independently selected within library configuration;
these requirements do not introduce additional top-level build switches.
Handwritten consumer validation remains a supported alternative to choosing the
schema component; it is consumer-specific code, not another generic schema engine.

### P042 — Strict JSON syntax mode

Tracking: [#81](https://github.com/Romanr92/Adaptive_JSON5/issues/81) (original step issue #43; split from #38).

Add explicit strict JSON mode for schema documents: quoted keys/double-quoted strings, JSON escapes/numbers/whitespace, no comments/trailing commas/non-finite forms; reject BOM by default with documented optional leading-BOM handling.

- Prerequisites: P041.
- Existing contracts: J5-005, J5-010, J5-015, J5-021, J5-025.
- Unit acceptance: Paired JSON/JSON5 fixtures, all JSON grammar branches and mode-specific rejection.

Implementation: the strict branches were delivered with P007–P040 (trivia, strings,
escapes, identifiers, numbers, container close and leading-BOM handling). A P042
source review found no missing production behavior; the developer accepted three
edge decisions: signed `Infinity`/`NaN` fail at the sign (offset 0); JSON5
ignores `strict_bom`; a skipped BOM followed only by whitespace fails as empty
input at the end of input. `tests/api/strict_json_tests.cpp` adds the `P042`
strict accept matrix, every JSON escape, JSON-only and signed non-finite
rejections, raw control characters, those BOM decisions, a strict
allocation-failure sweep and an inclusive input limit (J5-047). Strict truncation and
mode pairs remain the P040 `J5_094_DocumentTruncation` and `J5_027_ModePair` cases.
Local P042 results (2026-10-25, Windows GCC 15.2.0, CMake 4.0.1, not yet
committed): 2192/2192 units and 921/921 validation cases passed with exceptions
OFF and ON, RTTI OFF; clang-format 18.1.8 passed all 215 C++ files. CI and
developer review/merge are pending. Requirement rows remain Draft.

### P043 — Independent schema component and outcomes

Tracking: [#44](https://github.com/Romanr92/Adaptive_JSON5/issues/44) (original step issue #44).

Define an optional Draft-07 schema target/API with owned compilation/evaluation state, explicit non-throwing outcomes and bounded work storage. Parser-only consumers acquire no schema dependency. Declare instance-domain handling for duplicate names, non-finite values and unpaired surrogates.

- Prerequisites: P042.
- Existing contracts: J5-053, J5-063, J5-065, J5-066, J5-068.
- Unit acceptance: API/storage units and unsupported-instance versus invalid-instance/error categories; no complete validator assumed yet.

Implementation: the separate `adaptive_json5_schema` target (`AdaptiveJSON5::schema`,
`ADAPTIVE_JSON5_BUILD_SCHEMA`, OFF by default; own package component) holds the
P043 building blocks of ADR 0006 decisions 1–3, 5–7: public headers
`adaptive_json5/schema.hpp` and `schema/` (`schema_dialect`, allocation-free
`schema_error` with code/phase table and sub-reasons, `validation_budget`,
`schema_compile_limits`, `validation_options` with fail-fast/collect-all and the
cancellation callback) and internal `schema_work` (step cap and per-step
cancellation poll) and `check_instance_domain` (iterative pre-pass rejecting
duplicate decoded names, NaN/Infinity and unpaired surrogates in document order,
explicit stack in caller work storage). The parser umbrella header stays
parser-only. Compile, validate, `compiled_schema` and `validation_report` follow
with P044–P046 and P052. Units: `core/tests/schema/` (`P043_SchemaWork`,
`P043_InstanceDomain*`) and `tests/schema/` (`P043_SchemaError`,
`P043_SchemaDialect`, `P043_SchemaBudget`, `P043_ParserOnly`, per-header
compilation); CI adds schema ON to the unit-test matrix. Finding: in
`preserve_all` mode the stored member-name source span of an escaped quoted name
has the wrong length (`"\u0061"` reports length 3, not 8; offsets are right);
the P043 decoded-name case checks only the offset until the parser is fixed.
Local P043 results (2026-11-22, Windows GCC 15.2.0, Ninja, RTTI OFF, not yet
committed): schema ON 2826/2826 units with exceptions OFF and ON; schema OFF
3708/3708 (units and validation cases); clang-format 18.1.8 passed the changed
C++ files. CI and developer review/merge are pending. Requirement rows remain Draft.

### P044 — Schema locations and offline reference registry

Tracking: [#44](https://github.com/Romanr92/Adaptive_JSON5/issues/44) (original step issue #45).

Implement URI base identities, pointer escaping and caller-registered local/external resources; no implicit network/filesystem resolution. Compile owned reference graphs with unresolved-reference errors.

- Prerequisites: P043.
- Existing contracts: J5-055, J5-064, J5-066, J5-067.
- Unit acceptance: Nested $id, relative/absolute references, fragment and ~0/~1 pointers, input/registry destruction.

Implementation: `schema_registry` (fixed capacity, strict JSON with
`reject_duplicates`, `invalid_registration` and schema-text domain errors, default
base URI `adaptive-json5:/root.json`), an internal RFC 3986 section 5 resolver and
RFC 6901 token decoding, and `compile_schema()`/`compiled_schema`: a flat node
graph in result storage, scratch storage released on return, `$id` scopes and
plain names, `$ref` siblings (including `$id`) ignored, every `$ref` resolved to a
node index, pure `$ref` cycles rejected, `max_schema_nodes`/`max_compile_steps`,
the Draft-07 dialect check and unknown-keyword counts. All Draft-07 subschema
keywords are compiled so pointers into them resolve; standard annotations are not
copied yet (P053). Units: `core/tests/schema/uri_pointer_tests.cpp`
(`P044_UriResolution`, `P044_UriNormalization`, `P044_JsonPointer`),
`schema_compiler_tests.cpp` (`P044_References`, `P044_CompileErrors`,
`P044_CompileDialect`, `P044_CompileLimits`, `P044_CompileGraph`) and
`tests/schema/schema_registry_tests.cpp` (`P044_Registration`).

### P045 — Exact schema equality

Tracking: [#44](https://github.com/Romanr92/Adaptive_JSON5/issues/44) (original step issue #46).

Provide type-aware deep equality using exact numeric equivalence, ordered arrays and order-independent unique-name objects.

- Prerequisites: P043.
- Existing contracts: J5-059, J5-061.
- Unit acceptance: Equivalent decimal/hex/exponent values; bool versus number; nested/reordered containers.

Implementation: internal `values_equal()` with an explicit stack in scratch
storage, exact `compare_numbers()`, ordered arrays and order-free objects matched
by decoded name; `max_equality_steps` per visited pair and `max_work_steps` per
name comparison. Used by `const`, `enum` and `uniqueItems` from P047. Units:
`core/tests/schema/value_equality_tests.cpp` (`P045_ExactEquality`,
`P045_EqualityBudget`).

### P046 — Bounded schema evaluation engine

Tracking: [#44](https://github.com/Romanr92/Adaptive_JSON5/issues/44) (original step issue #47).

Evaluate boolean schemas and object schemas with per-type applicability; track branches/references/budgets and recursion progress. Apply Draft-07 $ref behavior, including ignored assertion siblings, without nonprogressing loops.

- Prerequisites: P044, P045.
- Existing contracts: J5-053, J5-056, J5-063, J5-065.
- Unit acceptance: True/false schemas, recursive instance progress, cyclic references, cleanup/cancellation and minimal errors.

Implementation: `validate()` and `validation_report`. The instance pre-pass runs
first; an explicit frame stack in work storage (bounded by `max_depth`) evaluates
boolean schemas, `$ref` (siblings ignored), allOf, anyOf, oneOf, not,
if/then/else, properties and items. A repeated (schema node, instance value) pair
on the active `$ref` chain returns `nonprogressing_reference`. Failures inside
anyOf/oneOf/not/if branches are not diagnostics; the combinator reports one.
Fail-fast keeps one diagnostic; collect-all keeps `max_errors` and sets
`truncated()`. Operational failures win and return no report. Diagnostics are
fixed-size records in `report_storage`; `format_schema_location()` and
`format_instance_location()` write the RFC 6901 schema and instance pointers.
Moved-from compiled schemas and reports are empty. Units:
`tests/schema/validate_tests.cpp` (`P046_Applicators`, `P046_Diagnostics`,
`P046_InstanceLocation`, `P046_Outcomes`, `P046_Budgets` including concurrent
validations, `P046_MovedFrom`), `core/tests/schema/schema_edge_tests.cpp` (edge and
failure cases: `P043_EdgeCases`, `P044_EdgeCases`, `P045_EdgeCases`, `P046_EdgeCases`)
and `tests/schema/pure_evaluation_tests.cpp`
(`P046_PureEvaluation`: no global heap use, J5-067). The schema is ON by
default in every test, validation and fuzz build (OFF for release packages); the
schema fuzzer is `tests/fuzz/schema_fuzzer.cpp` with seeds in `tests/fuzz/schema_seeds/`;
MISRA deviations of the schema are in `docs/schema-deviation-register.md`; no schema
function exceeds the complexity limits.

Local results (2026-11-22, Windows GCC 15.2.0, Ninja, RTTI OFF, not yet in CI): schema ON 2982/2982 units with exceptions OFF and ON; schema OFF 3708/3708 with exceptions OFF and ON; 921/921 validation cases; Clang (LLVM, MinGW target) schema ON 2982/2982 with exceptions OFF; clang-format 18.1.8 passed the changed C++ files; `tools/traceability.py` reports no problems and no unmapped tests. Requirement status (2026-11-22, at Romanr92's request): J5-050, J5-052, J5-055, J5-056, J5-063, J5-066, J5-067, J5-068 and J5-091 Implemented; J5-053, J5-054, J5-059, J5-061, J5-062, J5-064 and J5-065 Accepted; J5-057, J5-058, J5-060, J5-069 and J5-096 remain Draft.

### P047 — Type and equality assertions

Tracking: [#48](https://github.com/Romanr92/Adaptive_JSON5/issues/48) (original step issue #48).

Implement type, enum and const, including type unions and mathematical integer semantics independent of token spelling.

- Prerequisites: P045, P046.
- Existing contracts: J5-057, J5-059, J5-061.
- Unit acceptance: Positive/negative/nonapplicable-type cases and exact numeric parity.

Implementation: `type` (single names and unions, `integer` decided by mathematical value
through the parser's number analysis), `enum` and `const`. Compilation copies the values
into an owned value document in the compiled schema (ADR 0006, #48 section); validation
compares them with the P045 exact equality. Assertion keywords run in an evaluator phase
before the applicators; each failed keyword is its own diagnostic
(`core/src/schema/assertions.cpp`, `core/src/schema/schema_values.cpp`). Units:
`tests/schema/type_value_tests.cpp` (`P047_Type`, `P047_TypeShape`, `P047_EnumConst`,
`P047_EnumConstShape`).

### P048 — Numeric assertions

Tracking: [#48](https://github.com/Romanr92/Adaptive_JSON5/issues/48) (original step issue #49).

Implement multipleOf, minimum, maximum, exclusiveMinimum and exclusiveMaximum without floating rounding.

- Prerequisites: P047.
- Existing contracts: J5-057, J5-059.
- Unit acceptance: Exact fractional divisibility, huge numbers, every inclusive/exclusive bound.

Implementation: `minimum`, `maximum`, `exclusiveMinimum` and `exclusiveMaximum` with the
exact `compare_numbers()`; `multipleOf` scales both numbers to a common power of ten and
takes an exact big-integer remainder (`core/src/schema/exact_number.cpp`); work beyond the
parser's default work limit returns `resource_limit`. Units: `tests/schema/numeric_tests.cpp`
(`P048_Bounds`, `P048_MultipleOf`, `P048_NumericShape`).

### P049 — String assertions and regex budget

Tracking: [#48](https://github.com/Romanr92/Adaptive_JSON5/issues/48) (original step issue #50).

Implement minLength/maxLength in Unicode characters and pattern with the documented compatible regex behavior; reject unsupported conversion/domain and enforce regex work limits.

- Prerequisites: P046.
- Existing contracts: J5-057, J5-060, J5-065.
- Unit acceptance: Supplementary characters, unpaired-unit policy, unanchored patterns, malformed patterns and budget exhaustion.

Implementation: `minLength`/`maxLength` count code points. `pattern` uses the owner-chosen
own ECMA-262 compiler and Pike VM on code points (`core/src/schema/regex.cpp`, ADR 0006
#48 section), bounded by the new `validation_budget::max_regex_steps`; unsupported
features return `unsupported_pattern`, malformed patterns `invalid_pattern`. Units:
`tests/schema/string_pattern_tests.cpp` (`P049_Length`, `P049_LengthShape`, `P049_Pattern`,
`P049_PatternErrors`).

### P050 — Array assertions

Tracking: [#48](https://github.com/Romanr92/Adaptive_JSON5/issues/48) (original step issue #51).

Implement items (schema/tuple), additionalItems, minItems, maxItems, uniqueItems and contains.

- Prerequisites: P045, P046.
- Existing contracts: J5-057, J5-061.
- Unit acceptance: Empty/tuple arrays, nested schemas, deep exact uniqueness and matching/nonmatching contains cases.

Implementation: `minItems`, `maxItems`, `uniqueItems` (pairwise exact equality, charged
to `max_equality_steps`), `additionalItems` after an `items` tuple and `contains` (one
diagnostic). Units: `tests/schema/array_tests.cpp` (`P050_Arrays`, `P050_ArrayShape`).

### P051 — Object assertions

Tracking: [#48](https://github.com/Romanr92/Adaptive_JSON5/issues/48) (original step issue #52).

Implement minProperties, maxProperties, required, properties, patternProperties, additionalProperties, dependencies (property/schema) and propertyNames.

- Prerequisites: P046, P049.
- Existing contracts: J5-057.
- Unit acceptance: Missing fields, overlapping patterns, dynamic names, dependent schemas, unknown fields and type applicability.

Implementation: `minProperties`, `maxProperties`, `required`, `properties`,
`patternProperties` (one compiled regex per key), `additionalProperties`, `dependencies`
in array and schema form, and `propertyNames` (member names validated as strings; one
diagnostic per object). Units: `tests/schema/object_tests.cpp` (`P051_Objects`,
`P051_ObjectShape`).

Local P047–P051 results (2026-11-23, Windows GCC 15.2.0, Ninja, RTTI OFF): 462/462 schema
units with exceptions OFF and ON; clang-format 18.1.8 clean; no function above the
complexity limits. CI and developer review/merge are pending.

### P052 — Logical and conditional assertions

Tracking: [#53](https://github.com/Romanr92/Adaptive_JSON5/issues/53) (original step issue #53).

Implement allOf, anyOf, oneOf, not and if/then/else, accounting for all work and distinguishing operational failure from assertion mismatch.

- Prerequisites: P047, P048, P049, P050, P051.
- Existing contracts: J5-057, J5-065.
- Unit acceptance: Zero/one/multiple matching branches, nested conditions and failures during branch evaluation.

Implementation: no evaluator change was needed; P046 already charges every branch and
treats budget, cancellation and storage failures inside branches as operational errors.
Units: `tests/schema/logic_tests.cpp` (`P052_Logic`, `P052_Diagnostics`, `P052_Failures`).

### P053 — Annotations and extension handling

Tracking: [#53](https://github.com/Romanr92/Adaptive_JSON5/issues/53) (original step issue #54).

Expose title/description/default/examples/readOnly/writeOnly and unknown-keyword metadata with valid-branch annotation semantics; never insert defaults or mutate instances. Baseline format/contentEncoding/contentMediaType remain annotations; optional assertions require explicit supported capabilities.

- Prerequisites: P052.
- Existing contracts: J5-058, J5-062, J5-069.
- Unit acceptance: No mutation, failed/not-branch annotation suppression, unknown schema keywords versus unknown instance properties.

Implementation (owner decisions 2026-11-24, ADR 0006 #53 section): opt-in
`validation_options::collect_annotations`; `schema_annotation` records from passing
subschemas only, values through `annotation_values()`; unknown keywords are annotations.
`compile_options::assert_format` asserts a documented `format` subset
(`format_assertion_supported()`); `assert_content` returns `unsupported_option`. Units:
`tests/schema/annotation_tests.cpp`, `tests/schema/format_tests.cpp`.

### P054 — Public schema compilation and diagnostics

Tracking: [#53](https://github.com/Romanr92/Adaptive_JSON5/issues/53) (original step issue #55).

Complete strict-JSON boolean/object schema compilation with the Draft-07 meta-schema, keyword shape/pattern checks and dialect errors. Return instance/schema pointers, keyword and available source spans; support bounded fail-fast/collect-all.

- Prerequisites: P044, P052, P053.
- Existing contracts: J5-054, J5-063, J5-064.
- Unit acceptance: Bootstrap shape checks are component units before this step; final public compiler validates the meta-schema with the completed engine and separates every failure class.

Implementation: the Draft-07 meta-schema is embedded (BSD-3-Clause option, provenance in
`docs/dependencies.md`) and every registered resource is validated against it after the
dialect and built-in checks. Empty `enum` and empty `items` arrays are therefore invalid
schemas. Units: `tests/schema/meta_schema_tests.cpp`, `P054_EmbeddedMetaSchema`.

### P055 — Schema conformance and packaging

Tracking: [#53](https://github.com/Romanr92/Adaptive_JSON5/issues/53) (original step issue #56).

Run pinned required Draft-07 unit fixtures with offline registered resources, exact-number/Unicode/failure regressions and owned concurrent work contexts. Document dependencies, capabilities and exported schema targets.

- Prerequisites: P054.
- Existing contracts: J5-053, J5-065, J5-066, J5-067, J5-068, J5-069, J5-096.
- Unit acceptance: Required keyword/reference matrix, exceptions-OFF units, provenance and parser-only independence.

Implementation: JSON-Schema-Test-Suite release 1.041 (draft7 and remotes) is pinned under
`tests/fixtures/third_party` and run by `tests/validation/schema_conformance_tests.cpp` in
the informative `schema-conformance` workflow; selections, counts and the one recorded
deviation are in the fixture README. Capabilities: [schema/README.md](../../schema/README.md);
packaging: [release packages](../../docs/release-packages.md).

Local P052–P055 results (2026-11-24, Windows GCC 15.2.0, Ninja, RTTI OFF): 3596/3596 units
with schema ON in both exception modes, 3708/3708 with schema OFF; Draft-07 suite 747
required and 568 optional tests pass; MISRA C++:2023 0 open findings (deviations in
`docs/schema-deviation-register.md`); coverage line 96.8%, function 99.7%, branch 90.2%;
clang-format clean; no function above the complexity limits. CI and developer review/merge
are pending.

### P056 — CLI dispatch and bounded readers

Tracking: [#57](https://github.com/Romanr92/Adaptive_JSON5/issues/57) (original step issue #57).

Prepare optional host command dispatch for file/stdin syntax selection and configured limits; read via injectable bounded I/O interfaces. Define generic validation commands without consumer-specific fields.

- Prerequisites: P042.
- Existing contracts: J5-070.
- Unit acceptance: Argument and fake I/O units; file errors, unsupported flags and input budget handling; schema flags initially report unavailable.

Implementation: `adaptive_json5_examples` under `cli/` ([ADR 0009](adr-0009-cli-tool.md)):
allocation-free argument parsing, injectable `input_source`/`output_sink` seams and storage
callbacks, bounded file and standard-input reads, and `--schema` reported as unavailable in
builds without the schema component. Units: `cli/test/cli_dispatch_tests.cpp`
(`P056_Arguments`, `P056_Dispatch`).

### P057 — CLI validation and diagnostic protocol

Tracking: [#57](https://github.com/Romanr92/Adaptive_JSON5/issues/57) (original step issue #58).

Connect parser and optional compiled-schema validation; provide readable and versioned strict-JSON diagnostics/capabilities. Exit 0 valid, 1 input/assertion/profile invalid, 2 configuration/I/O/operational failure. Encode surrogate/non-finite data safely.

- Prerequisites: P055, P056.
- Existing contracts: J5-070, J5-071.
- Unit acceptance: Dispatch/result mapping units, strict-JSON output round-trip, missing schema component and OOM fallback.

Implementation: `validate` with optional Draft-07 schema validation, readable text and the
versioned strict-JSON diagnostic and capability formats with `$utf16` and
`$bytes` tags (`$number` is reserved), the J5-070 exit mapping and an out-of-memory fallback that is always strict
JSON. Units: `cli/test/cli_diagnostics_tests.cpp` (`P057_Outcomes`, `P057_Diagnostics`).

### P058 — File-driven example executable

Tracking: [#57](https://github.com/Romanr92/Adaptive_JSON5/issues/57) (original step issue #59).

Implement optional adaptive_json5_examples against examples/manifest.json with run/inspect/validate commands, matched expectations and requirement-specific observations; unsupported capabilities never count as passing. Preserve the distinct direct-validation and demonstration-run exit contracts documented in examples/README.md.

- Prerequisites: P057.
- Existing contracts: J5-070, J5-071, J5-094.
- Unit acceptance: Injected readers/reporters, valid/intentional-invalid examples and mismatch/resource outcomes; no e2e CI gate.

Implementation: `inspect` (ordered values, positions, raw spellings, checked conversions,
warnings) and `run` over `examples/manifest.json` format_version 2 with structured checks,
per-case and per-requirement results and the demonstration exit contract. Units:
`cli/test/cli_run_tests.cpp` (`P058_Run`, `P058_RunReport`, `P058_Pointers`,
`P058_Inspect`).

### P059 — Host-tool packaging

Tracking: [#57](https://github.com/Romanr92/Adaptive_JSON5/issues/57) (original step issue #60).

Expose the example executable behind ADAPTIVE_JSON5_BUILD_EXECUTABLE; install/version it independently, documenting library/executable/test presets. Parser and embedded consumers require no CLI/editor runtime.

- Prerequisites: P058.
- Existing contracts: J5-002, J5-007, J5-070, J5-092, J5-093.
- Unit acceptance: CMake target/options review, documented usage and unit capability/version output.

Implementation: independent tool version (`ADAPTIVE_JSON5_CLI_VERSION`), `version` and
`capabilities` reporting, install component `cli`, presets `cli` and `cli-no-schema`, and
smoke tests of the real executable (`cli/test/smoke_cases.json`, `ctest --preset cli`,
informative `cli` workflow, `tools/cli_smoke.py` for local runs). Units:
`cli/test/cli_package_tests.cpp` (`P059_Version`).

### P060 — VS Code extension package

Tracking: [#61](https://github.com/Romanr92/Adaptive_JSON5/issues/61) (original step issue #61).

Prepare a separate extension package with JSON5 language identity/file associations, pinned dependencies, native backend selection and supported versions; do not make it a library dependency.

- Prerequisites: P057.
- Existing contracts: J5-072.
- Unit acceptance: Package/contribution configuration units; reproducible packaging instructions, no new host-test CI gate.

### P061 — Editor grammar and position mapping

Tracking: [#61](https://github.com/Romanr92/Adaptive_JSON5/issues/61) (original step issue #62).

Use grammar fixtures and runtime diagnostics consistently; map original byte spans to documented editor positions, including astral Unicode, combining marks, CRLF and continuations.

- Prerequisites: P060.
- Existing contracts: J5-074, J5-075.
- Unit acceptance: Tokenization and range-adapter units with shared parser fixtures.

### P062 — Versioned live documents and provisional recovery

Tracking: [#61](https://github.com/Romanr92/Adaptive_JSON5/issues/61) (original step issue #63).

Support unsaved document versions, cancellation and stale-result suppression; provide explicitly provisional recovery for completion/hover without accepting incomplete runtime documents.

- Prerequisites: P061.
- Existing contracts: J5-076, J5-077.
- Unit acceptance: Rapid edits/reopen/cancellation and incomplete token/container unit cases.

### P063 — Offline workspace schema associations

Tracking: [#64](https://github.com/Romanr92/Adaptive_JSON5/issues/64) (original step issue #64).

Associate file patterns with repository-local schemas per workspace root, without inserting $schema in instances. Resolve registered resources offline; remote access requires explicit configuration.

- Prerequisites: P055, P062.
- Existing contracts: J5-073, J5-081.
- Unit acceptance: Two roots, relative references, changed associations and fake network that fails if called.

### P064 — Schema completions

Tracking: [#64](https://github.com/Romanr92/Adaptive_JSON5/issues/64) (original step issue #65).

Suggest applicable property names and enum/const/default/example values, required-field hints and quoting-aware insertion, avoiding normal duplicate properties.

- Prerequisites: P053, P063.
- Existing contracts: J5-078.
- Unit acceptance: Nested/referenced/conditional/union schemas and incomplete-input insertion units.

### P065 — Hover and runtime-parity diagnostics

Tracking: [#66](https://github.com/Romanr92/Adaptive_JSON5/issues/66) (original step issue #66).

Show applicable descriptions/types/constraints and agree with runtime exact-number/assertion semantics; expose duplicate, Unicode, root and lexical numeric profile rules separately from generic grammar.

- Prerequisites: P057, P064.
- Existing contracts: J5-079, J5-080.
- Unit acceptance: Hover metadata and parser/schema/profile parity units including mathematical versus lexical integer policies.

### P066 — Editor release evidence

Tracking: [#66](https://github.com/Romanr92/Adaptive_JSON5/issues/66) (original step issue #67).

Document extension/backend versions and executed tokenization/live-document/range/completion/hover/parity units. Distinguish unit evidence from unexecuted VS Code host acceptance; do not claim unsupported features.

- Prerequisites: P065.
- Existing contracts: J5-082, J5-100.
- Unit acceptance: Complete editor-feature-to-unit mapping and unit/format checks only.
