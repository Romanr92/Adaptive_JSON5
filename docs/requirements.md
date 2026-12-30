# Public API requirements

Status: parser, schema and CLI requirements are **Implemented**, except the review
contracts J5-007 and J5-100 and the validation CLI J5-070 (**Accepted**). Editor requirements (J5-072–J5-082) are
**Draft**, and the consumer-example requirements J5-083–J5-090 are **Obsolete** (moved
to AdaptivePi). The status of each row is recorded in [traceability](traceability.md).
P041 claim status is recorded in [conformance](conformance.md). The editor remains a
later delivery step.
Implementation and passing tests do not promote these requirement rows to Verified.

This backlog is adapted from the user-supplied standalone parser proposal dated
2026-10-11. The user's subsequent scope decisions take precedence: a generic
C++17 library for compatible C++ projects, native development without WSL, and
GoogleTest unit tests and formatting as the initial automated quality checks (later owner decisions added validation tests, sanitizers, fuzzing, coverage, a second compiler, static analysis and tool checks; see `AGENTS.md` and the [verification strategy](ISO26262-safety/verification-strategy.md)). The user also requires OS-agnostic embedded usability after compilation into the consuming project, and allows AI agents to change build setup, documentation and unit tests, not production code. See
[scope decision](adr/0001-project-scope.md). AdaptivePi is an optional example,
not a dependency or release authority. The existing Apache-2.0 license is retained.

The functional baseline includes full JSON5 1.0, selectable strict JSON, owned
values, exact numbers, explicit recoverable errors, controlled resource use,
an optional independently buildable Draft-07 validator, CLI and VS Code support.
The parser is developed independently here. A compatible schema/editor component
may be integrated with recorded provenance. A serializer, comment-preserving
formatter, streaming API, C ABI and other schema dialects are outside this baseline.
Source formatting is a development check; it is not a JSON5 formatting product.

The original [proposal Markdown](../core/docs/requirements-proposal-json5-parser-repository.md) is preserved as historical Draft input. These adapted requirements and later user instructions define current scope. Stable J5 IDs preserve proposal traceability; J5-101 records the later embedded requirement. All rows are Draft unless
[traceability](traceability.md) marks them Implemented (owner-agreed wording, whole
contract implemented, named units passing; not Verified); issue ownership
and executed unit tests are recorded there. Planned
checks below are acceptance intentions, not passing evidence. Review a contract
before declaring it implemented; verification requires executed, named unit tests.
The proposal's broader integration/fuzz/sanitizer/benchmark/target/editor-host
acceptance is superseded by the user's unit-test/format scope. Package builds are
development capabilities, not additional integration-test gates.

## Specifications

Language and schema specifications govern syntax and semantics. Project choices
govern C++ ownership, limits, defaults, policies and error reporting.

The specifications govern their respective languages; the requirement rows
define additional library behavior and verification. This file is not a substitute
for reading the referenced grammar while implementing it.

| Code | Source and relevant scope |
| --- | --- |
| J5 | [JSON5 Data Interchange Format 1.0.0, March 2018](https://spec.json5.org/), especially §§2–10 and §5.1. |
| J5-R | [Official JSON5 reference implementation and feature summary](https://github.com/json5/json5/blob/main/README.md); supporting tests, not authority over the specification. |
| JSON | [RFC 8259, December 2017](https://www.rfc-editor.org/rfc/rfc8259), §§2–9, including parser and Unicode considerations. |
| ECMA-JSON | [ECMA-404, second edition, December 2017](https://ecma-international.org/wp-content/uploads/ECMA-404_2nd_edition_december_2017.pdf), JSON syntax. |
| ES5 | [ECMAScript 5.1, June 2011](https://262.ecma-international.org/5.1/), §§6, 7.6 and 7.8.3–7.8.4, only as referenced by JSON5. |
| UTF8 | [RFC 3629](https://www.rfc-editor.org/rfc/rfc3629), §§3–4, UTF-8 encoding. |
| SC | [JSON Schema Draft-07 Core](https://json-schema.org/draft-07/draft-handrews-json-schema-01), schema identifiers, references and evaluation. |
| SV | [JSON Schema Draft-07 Validation](https://json-schema.org/draft-07/draft-handrews-json-schema-validation-01), assertion and annotation vocabulary. |
| SM | [Official Draft-07 meta-schema](https://json-schema.org/draft-07/schema). |
| PTR | [RFC 6901](https://www.rfc-editor.org/rfc/rfc6901), JSON Pointer. |
| URI | [RFC 3986](https://www.rfc-editor.org/rfc/rfc3986.html), especially §5, URI-reference resolution used by SC. |
| VS | [VS Code language-extension documentation](https://code.visualstudio.com/api/language-extensions/language-server-extension-guide) and [JSON schema integration](https://code.visualstudio.com/docs/languages/json). |
| ST | [JSON Schema Test Suite](https://github.com/json-schema-org/JSON-Schema-Test-Suite), especially `tests/draft7/` and its documented optional tests. |
| P | Standalone project design proposal or user-requested capability, not a language-standard mandate. |

## A. Library and build foundations

| ID / title | Requirement | Planned unit verification / documentation | Dependencies | Basis |
| --- | --- | --- | --- | --- |
| J5-001 — Standalone C++ library | The library shall expose a documented, portable C++17 API, compile without compiler language extensions on native Windows and Linux using GCC (MinGW-w64 on Windows), and have no dependency on AdaptivePi, WSL, application frameworks or a particular repository layout. | Compile and run the public-header unit suite on Linux/GCC and Windows/MinGW-w64 GCC; review production dependencies. | None | P |
| J5-002 — Build components | CMake 3.25 shall be sufficient to configure separate parser, schema and host-tool targets; tests/editor tooling shall be optional and excluded from a minimal library build. | Configure parser-only and separately enabled schema/tool targets; compile their unit suites. Tests/editor dependencies shall be absent from the minimal library configuration. | J5-001 | P |
| J5-003 — Exception-independent API | Library errors shall be returned as explicit result/error values and shall never be communicated by throwing exceptions in any supported build. The standalone core shall compile with exceptions disabled by default; enabling compiler exception support shall not change library success/error semantics. Invalid syntax, conversion/access failures, allocation failure and exhausted limits shall not throw, abort or assert. | GoogleTest cases shall check equivalent explicit outcomes with compiler exceptions OFF and ON, including invalid input, wrong access/conversion, allocation exhaustion and limits. Add compile-time non-throwing API checks where the reviewed declarations guarantee noexcept; unsupported callback/runtime paths must not be represented as recoverable. | J5-001 | P; P |
| J5-004 — Input boundary | Parsing shall accept an explicit byte buffer and length, shall not require a terminating NUL, and shall not mutate caller input. | Parse exact-length and read-only buffers, including embedded zero bytes; compare input before/after and test truncations. | J5-001, J5-003 | P |
| J5-005 — Syntax selection | Callers shall explicitly select JSON5 or strict JSON syntax; JSON5 shall be the documented default, and additional nonstandard syntax shall be disabled. | Inspect default options and run the same mode-discriminating fixtures under both explicit modes and the default. | J5-003, J5-004 | P; J5; JSON |
| J5-006 — Unicode data baseline | Releases shall identify the Unicode property-data version and reproducibly generate or vendor its tables; identifier handling shall retain ES5's Unicode 3.0 minimum and document later-version additions. | Check table provenance, regeneration and representative historical/new property memberships without using locale-dependent character classification. | J5-001 | ES5 §7.6; P |
| J5-007 — License and provenance | The repository shall retain its existing Apache-2.0 license for original code. Incorporated source, Unicode data and test fixtures shall retain applicable notices, versions and compatible license terms; upstream licenses shall not be silently replaced. | Review LICENSE, dependency/fixture inventories and distributed notices when incorporating material. | None | P; user licensing constraint |
| J5-008 — Public contracts | Public documentation shall specify syntax defaults, value lifetimes, numeric conversions, duplicate handling, error categories, resource limits and thread-safety before claiming a supported release. | Documentation/API review against the corresponding later requirement rows; retain unresolved items as Draft rather than claiming completion. | J5-001, J5-003, J5-005 | P |

## B. Encoding, tokens and complete grammar

| ID / title | Requirement | Planned unit verification / documentation | Dependencies | Basis |
| --- | --- | --- | --- | --- |
| J5-009 — UTF-8 source | Both syntax modes shall validate every input byte, including comments and trailing trivia, against UTF8; malformed sequences shall produce an encoding error without replacement decoding. | Exercise overlong encodings, encoded surrogates, invalid leading/continuation bytes, truncated sequences and values beyond U+10FFFF at different positions. | J5-004, J5-005 | UTF8 §§3–4; P |
| J5-010 — JSON whitespace | Strict JSON mode shall use only the whitespace admitted by JSON/ECMA-JSON. | Test each allowed character and reject extra Unicode spaces outside strings in strict mode. | J5-005, J5-009 | JSON §2; ECMA-JSON |
| J5-011 — JSON5 whitespace | JSON5 mode shall implement J5 §8 with the documented Unicode data. | Test its named spaces, BOM as whitespace, Unicode Zs characters and boundaries adjacent to every token class. | J5-005, J5-006, J5-009 | J5 §8 |
| J5-012 — Comments | JSON5 mode shall implement J5 §7 comment placement/termination; strict JSON shall reject comments. | Include end-of-file line comments, all line endings, unterminated block comments, delimiters inside quoted strings and attempted nesting. | J5-005, J5-009, J5-011 | J5 §7; J5-R |
| J5-013 — Structural tokens | Both modes shall implement their object/array punctuation and separators, including the JSON5-only single trailing comma. | Token/structure fixtures for empty and nested containers; reject holes, doubled commas, missing separators and misplaced colons. | J5-010, J5-011, J5-012 | ECMA-JSON; J5-R |
| J5-014 — Quoted strings | Quoted strings shall follow the selected grammar's delimiter and unescaped-character rules. | Test delimiter collisions, raw CR/LF, raw tab/control bytes, unterminated strings and escaped quotes in each mode; do not apply JSON's control-character restriction indiscriminately to JSON5. | J5-005, J5-009 | JSON §7; J5 §5 |
| J5-015 — JSON escapes | The decoder shall implement JSON's permitted escapes and four-hex-digit Unicode escapes without accepting malformed or truncated forms. | Check decoded content and error locations for every escape form, invalid hex digits and end-of-buffer truncations. | J5-014 | JSON §7; ECMA-JSON |
| J5-016 — JSON5 escapes | JSON5 decoding shall implement J5 §5.1, including its additional escapes and non-escape-character behavior, without C-specific reinterpretations. | Include `\x41`, `\v`, `\0`, `\a`, `\e`, backslash-space, `\01`, `\8`, malformed `\x`/`\u` and exact decoded lengths. In particular `\a`/`\e` must yield letters. | J5-014, J5-015 | J5 §5.1; ES5 §7.8.4 |
| J5-017 — Continuations and separators | JSON5 shall decode line continuations according to J5 §5.1 and expose a warning for raw U+2028/U+2029 in strings; warnings shall not turn valid parsing into failure, except that more warnings than `max_diagnostics` (J5-047) shall fail with `resource_limit` (reason `diagnostics`) located at the first warning that does not fit (issue #125, decision D5). | Check LF, CR, CRLF, U+2028/U+2029 continuations for unchanged joined content; test raw separators, warning spans and strict-mode distinctions. | J5-014, J5-016 | J5 §§5.1–5.2; P warning |
| J5-018 — Surrogate fidelity | String decoding shall preserve escaped UTF-16 units losslessly, including unpaired units admitted by the grammar, and combine valid pairs consistently when converting to Unicode scalars; it shall never silently substitute or drop units. | Compare raw non-BMP characters with paired escapes; preserve lone high/low units and test pair order. Verify representation separately from checked UTF-8 conversion. | J5-009, J5-015, J5-016 | JSON §8.2; ES5 §§6, 7.8.4; P representation |
| J5-019 — Unquoted member names | JSON5 unquoted names shall follow the referenced IdentifierName grammar, including reserved-word names; strict JSON shall require quoted names. | Category-based name fixtures for start/continuation positions, `$`, `_`, non-ASCII letters, combining marks and ZWNJ/ZWJ; reject digit-first names and unrelated punctuation. | J5-005, J5-006, J5-009 | ES5 §7.6; J5-R |
| J5-020 — Escaped identifiers | JSON5 identifier escapes shall be decoded before positional validity and equality checks. | Test valid escaped letters and escaped illegal starts/continuations; compare quoted, bare and escaped spellings of the same decoded name. | J5-015, J5-019 | ES5 §7.6 |
| J5-021 — JSON numbers | Strict JSON shall accept exactly the numeric productions of JSON/ECMA-JSON, without requiring their value to fit a binary floating-point type during tokenization. | Accept integer/fraction/exponent tokens; reject leading plus, leading zeros, missing fraction/exponent digits, hex and non-finite literals. | J5-005, J5-010 | JSON §6; ECMA-JSON; P raw-token behavior |
| J5-022 — JSON5 numbers | JSON5 shall recognize all numeric forms admitted by J5 §6, with standard spelling/case and token boundaries. | Cover signed decimal/hex, leading/trailing decimal points, exponents, NaN and Infinity; reject octal/binary literals, separators, malformed signs, incomplete hex and wrong case. | J5-005, J5-011, J5-021 | J5 §6; J5-R |
| J5-023 — Primitive literals | Both modes shall implement the primitive literal productions of their specification without case folding or treating unknown identifiers as string values. | Test lowercase literals, lookalikes, case variants and an unquoted name in value position. | J5-005, J5-019, J5-021, J5-022 | JSON §3; J5 §§2, 9 |
| J5-024 — Token boundaries | Lexing shall enforce complete token boundaries and shall not obtain a valid token by silently discarding a suffix or splitting an invalid spelling. | Test `truex`, `1foo`, `0x1z`, incomplete escapes, and comments/spaces inserted inside rather than between tokens. | J5-012, J5-015, J5-020, J5-021, J5-022, J5-023 | ES5 lexical context; P strictness |
| J5-025 — BOM policy | JSON5 shall treat a UTF-8 BOM according to its whitespace grammar; strict JSON shall reject a leading BOM by default and permit ignoring exactly one leading BOM through a documented option. | Compare leading and interior BOMs under both modes/options; distinguish actual BOM bytes from the same character inside a string. | J5-005, J5-009, J5-010, J5-011 | J5 §8; JSON §8.1; P default |
| J5-026 — Complete input | Parsing shall consume exactly one root value, of any admitted type, followed only by permitted trivia; empty input and additional values/tokens shall fail. | Root primitives/containers, whitespace-only and comment-only input, trailing comments, `{} {}` and junk after a valid prefix. | J5-012, J5-013, J5-014, J5-021, J5-022, J5-023, J5-024, J5-025 | JSON §§2–3; J5 §§2, 9; P strict consumption |
| J5-027 — Language completeness | The finished reader shall implement the entire J5 grammar in JSON5 mode and the entire JSON/ECMA-JSON grammar in strict mode within documented resource limits, with a production-to-test coverage matrix. | Map every grammar production to deterministic lexer/parser unit tests, including Unicode, malformed/truncated input and paired syntax-mode cases; unresolved grammar gaps block full-support claims. | J5-009–026 | J5 §§9–10; JSON §9; ECMA-JSON |

## C. Values, ownership and numeric operations

| ID / title | Requirement | Planned unit verification / documentation | Dependencies | Basis |
| --- | --- | --- | --- | --- |
| J5-028 — Value types | Parsed values shall distinguish null, boolean, string, number, array and object without coercion; numeric subcategories shall not lose their original spelling or exact value. | Inspect each type, reject boolean-to-number conversion, and distinguish absent members from explicit null. | J5-003, J5-027 | P |
| J5-029 — Length-aware strings | String/name APIs shall expose length, preserve empty content/embedded NUL internally and provide checked UTF-8 export that fails on unpaired surrogate units rather than substituting text; no parsed content shall depend on C-string termination. | Empty/NUL strings and names, raw JSON5 controls and suffixes after NUL; compare units and exported bytes, including valid pairs and failed unpaired-unit conversion. | J5-003, J5-004, J5-018, J5-028 | P |
| J5-030 — Ordered arrays | Array iteration and indexing shall preserve source element order, including empty arrays and repeated values. | Inspect nested arrays and arguments containing empty strings, whitespace, quotes and metacharacters. | J5-028, J5-029 | P |
| J5-031 — Observable object members | The owned object representation shall preserve every source member and expose source order, including repeated names, before any consumer policy is applied. | Enumerate duplicate and nonduplicate objects; demonstrate that convenience lookup cannot silently erase or conceal duplicates. | J5-028, J5-029 | P |
| J5-032 — Duplicate policy | Callers shall select preserve-all or reject-duplicates per object; preserve-all shall be the generic default and reject-duplicates shall report both occurrences before returning any successful document. | Bare/quoted/escaped collisions at root and nested levels; equal names in separate objects; compare decoded units rather than hash alone. | J5-020, J5-031 | P |
| J5-033 — Name equality | Key equality shall use exact decoded content without normalization or case folding; any hashing shall confirm equality rather than trusting a hash match. | Compare equivalent escapes, different case, canonically equivalent but differently encoded sequences, and injected hash collisions where applicable. | J5-020, J5-029, J5-031 | ES5 §7.6; P |
| J5-034 — Exact number storage | Numbers shall retain owned original token text and enough information for exact finite-value checks; eager conversion to double shall not determine acceptance or bounded integer results. | Preserve spellings around 2^53, signed/unsigned 64-bit limits, very long integers/fractions, huge exponents and overflowing hex tokens. | J5-021, J5-022, J5-028 | P |
| J5-035 — Checked integer conversion | Signed/unsigned integer conversion shall return explicit wrong-type, non-integral or out-of-range outcomes without rounding, wrapping or accepting booleans/non-finite values. | Destination min/max and adjacent values; `0x10000000000000001`; exact fractional/exponent values close to bounds; zero and negative unsigned inputs. | J5-003, J5-028, J5-034 | P |
| J5-036 — Value and spelling queries | The API shall distinguish mathematical integrality from lexical form, exposing exact-integral checking and original spelling independently. | Compare `1`, `1.0`, `1e0`, `0x1`, `+1`, `1e-1`, extremely close fractions and huge exponents without converting through floating point. | J5-034, J5-035 | P |
| J5-037 — Floating conversion | Floating-point conversion shall be explicit and locale-independent, with documented rounding, overflow and underflow outcomes; it shall not alter the stored token or exact representation. | Representative rounding boundaries, overflow, subnormal/underflow values and repeated conversions under different locales. | J5-003, J5-034, J5-036 | P |
| J5-038 — Special numbers | JSON5 values shall distinguish explicit non-finite tokens from finite tokens that overflow a requested conversion, and retain the sign/spelling of negative zero. | Inspect `-0`, `-0.0`, signed hex zero, signed Infinity/NaN and a large finite exponent; verify that strict mode still rejects non-finite tokens. | J5-022, J5-034, J5-037 | P; J5 numeric context |
| J5-039 — Checked access | Type conversion, lookup and indexing APIs shall document and explicitly report wrong type, absent member, ambiguous preserved duplicate and out-of-range index without ordinary-input termination. | Exercise invalid accesses through the supported API in both exception modes, including preserved duplicate-name lookup. | J5-003, J5-028, J5-030, J5-031, J5-032 | P |
| J5-040 — Document lifetime | A successful document shall own all value/name/number data independently of caller input; moves/destruction and any views shall have documented lifetimes with no references to temporary parse buffers. | Destroy/overwrite input, move the document, then inspect contents; verify documented view invalidation and leak-free destruction. | J5-028–039 | P |
| J5-041 — Source spans | Parsed values, member names and relevant tokens shall retain source byte ranges for diagnostics and editor mapping; source text retained for tooling shall have explicit ownership and a configurable cost. | Verify spans around comments, escapes, repeated members, CRLF and multibyte characters, including moved documents and input destruction. | J5-027, J5-040 | P |
| J5-042 — Pure memory parsing | The core parse/value API shall perform no filesystem, process-control, environment expansion or network operations. | Use in-memory fixtures without filesystem/controller dependencies; inspect production imports and instrument external-operation boundaries. | J5-004, J5-040 | P |

## D. Failures, resources and concurrency

| ID / title | Requirement | Planned unit verification / documentation | Dependencies | Basis |
| --- | --- | --- | --- | --- |
| J5-043 — Structured errors | Public errors shall distinguish syntax, encoding, duplicate-policy violation, wrong type/access, numeric conversion, configured resource limit, allocation failure and internal error (a violated library invariant); a resource limit shall name the exceeded limit and a wrong type/access failure its access reason (issue #125); schema/tool layers shall add their own categories without disguising operational failures as invalid input. | Compare stable error codes for representative failures and ensure callers need not parse human-readable text. | J5-003, J5-032, J5-035, J5-039 | P |
| J5-044 — Diagnostic locations | Input diagnostics shall carry an original zero-based byte offset plus a documented line/column convention and relevant source range; end-of-input failures shall use a valid end offset. | Exact locations for LF/CR/CRLF and Unicode separators, multibyte characters, invalid UTF-8, both duplicate occurrences and truncated input. | J5-009, J5-041, J5-043 | P |
| J5-045 — Failure-safe reporting | An allocation/resource failure shall be reportable without a further successful allocation; a minimal stable code/location shall remain available if rich text or path construction cannot be completed. | Exhaust the allocator while constructing the document and error details; verify a valid minimal result without a second failure or termination. | J5-003, J5-043, J5-044 | P |
| J5-046 — Fallible allocation | All library-controlled fallible allocation, including owned results and schema evaluation, shall use a recoverable mechanism in both exception modes; unsupported throwing/abort-on-OOM dependency paths shall not be advertised as recoverable. | Inject failures at each allocation point, audit containers/dependencies and show how result storage and allocator lifetimes are handled without `bad_alloc` in the default build. | J5-003, J5-040, J5-045 | P |
| J5-047 — Configurable limits | Options shall bound input bytes, nesting, node/member counts, decoded string units, numeric token/exponent lengths, owned allocation bytes and diagnostic count; defaults and accounting rules shall be documented and validated before processing. | Each limit at below/equal/above boundary, invalid option combinations and checked arithmetic overflow; do not silently truncate input or values. | J5-008, J5-034, J5-043, J5-046 | P; J5/JSON permit implementation limits |
| J5-048 — Bounded traversal | Parsing, conversion, comparison, cleanup and later schema traversal shall check configured budgets before exhausting stack or work storage, including error cleanup of deeply nested partially built data. | Deep valid/invalid structures at the depth boundary, failed construction/destruction, huge exponents and adversarial duplicate sets; inspect recursion and size arithmetic. | J5-035, J5-040, J5-046, J5-047 | P |
| J5-049 — Work budgets | Long-running validation/conversion and tooling requests shall support documented cancellation or deterministic work budgets; budget exhaustion shall be distinguishable from syntax/schema rejection. | Cancel at multiple work boundaries and limit pathological comparisons/reference chains/regex work; verify bounded cleanup and stable error results. | J5-043, J5-047, J5-048 | P; editor responsiveness |
| J5-050 — Concurrency | Separate parser contexts/documents shall be usable concurrently without shared mutable global state; immutable compiled schemas shall document safe concurrent validation with separate work contexts. | Run concurrent independent success/failure unit cases repeatedly with separate contexts; document unsupported mutable-context sharing. | J5-040, J5-046 | P |
| J5-051 — Atomic results and reuse | A failed operation shall publish no successful partial document/configuration, release temporary resources and leave reusable contexts in a documented valid state. | Alternate valid/malformed/resource-failing inputs in one context; track allocations and inspect success/error alternatives. | J5-003, J5-040, J5-043, J5-046, J5-048 | P |
| J5-052 — Deterministic semantics | Parsing and validation shall not depend on process locale, time, inherited environment or hidden global options; the same input/options/version shall produce equivalent values and stable primary error categories. | Repeat under changed locales/environment and concurrent contexts; verify that numeric parsing still uses the grammar's decimal separator. | J5-006, J5-037, J5-042, J5-050 | P |

## E. Optional JSON Schema component

| ID / title | Requirement | Planned unit verification / documentation | Dependencies | Basis |
| --- | --- | --- | --- | --- |
| J5-053 — Schema dialect | The schema component shall implement Draft-07 required validation/reference behavior, expose its dialect explicitly and reject unsupported dialect requests rather than interpreting another draft as Draft-07. | Full required-keyword coverage review, dialect-selection cases and the official Draft-07 suite; distinguish optional capabilities. | J5-027, J5-028, J5-043 | SC; SV; SM; P dialect choice |
| J5-054 — Schema compilation | Schema compilation shall accept strict-JSON boolean/object schemas, check them against the Draft-07 meta-schema and return distinct schema-compilation errors for invalid keyword shapes/patterns. | True/false schemas, invalid roots, wrong keyword types, malformed patterns and the locally available meta-schema; no live download. | J5-005, J5-040, J5-046, J5-053 | SC; SM; P |
| J5-055 — Identifiers and references | Schema compilation shall resolve Draft-07 identifiers, URI scopes and references using an explicit caller-provided registry/resolver, including local fragments, JSON Pointers and registered external schemas. | Nested `$id`, relative/absolute references, pointer escapes, fragments and unresolved references; registry fixtures replace network retrieval. | J5-043, J5-054 | SC §8; PTR; URI §5; P resolver boundary |
| J5-056 — Reference semantics | Evaluation shall follow Draft-07 `$ref` sibling semantics and support recursive schemas that make progress through the instance, while detecting nonprogressing cycles/budget exhaustion without hanging. | Ignored assertion siblings, recursive lists/trees, reference-only cycles and reused instance/schema pairs; confirm cycle/resource errors are not fabricated invalid-instance results. | J5-048, J5-049, J5-055 | SC §8.3; P cycle reporting |
| J5-057 — Assertion coverage | Every required assertion listed in the keyword matrix below shall implement SV's semantics, including nested application, interactions and nonapplicable instance types. | Dedicated positive/negative/boundary checks per keyword and interaction, plus required Draft-07 suite tests; silently skipped assertions fail acceptance. | J5-028, J5-053, J5-054, J5-056 | SV §§6, 9 |
| J5-058 — Annotations and defaults | Standard annotations shall remain available to tooling without changing instance values; `default` and `examples` shall not insert missing fields or convert invalid data during validation. | Validate before/after instance equality; inspect metadata through valid references/branches and ensure annotations from inapplicable branches do not become misleading active defaults. | J5-053, J5-056, J5-057 | SC annotation context; SV §§8, 10; P tooling |
| J5-059 — Exact numeric validation | Numeric schema assertions and equality shall use exact finite mathematical values, with integer determined by value rather than spelling; explicit NaN/Infinity shall be rejected as non-JSON schema instances before assertions. | `1`/`1.0`/`1e0`/`0x1`, `1e-1`, huge integers, close fractions, exact decimal `multipleOf`, negative zero and non-finite JSON5 values. | J5-034–038, J5-053, J5-057 | SV numeric semantics; P JSON5-instance boundary |
| J5-060 — String and pattern semantics | Schema string length shall count Unicode characters rather than UTF-8 bytes; pattern/property-name matching shall use a documented Draft-07-compatible regex dialect and explicitly report invalid/unsupported patterns. | Astral/combining characters, decoded escapes and NUL; anchored/unanchored patterns, invalid regex and required interoperable regex fixtures. Reject unsupported Unicode instances explicitly, without replacement decoding. | J5-018, J5-029, J5-043, J5-049, J5-057 | SV string/regex semantics; P implementation contract |
| J5-061 — Structural equality | `const`, `enum` and `uniqueItems` shall use type-aware deep equality with exact numeric equivalence, order-sensitive arrays and order-independent uniquely named objects. | Reordered objects, reordered arrays, nested values, booleans versus numbers and equivalent numeric spellings; reject duplicate-member instances at the schema boundary. | J5-028, J5-030–036, J5-057, J5-059 | SV equality context; P duplicate-instance policy |
| J5-062 — Extension keywords | Unrecognized schema keywords shall follow Draft-07 extension handling; they shall not be confused with unknown instance properties. Tooling may warn about likely misspellings without inventing a validation assertion. | Unknown annotation/custom keywords, misspelled known keywords and `additionalProperties:false` in the same schema; verify their different effects. | J5-053, J5-054, J5-057, J5-058 | SC keyword context; P tooling warning |
| J5-063 — Validation outcomes | The API shall distinguish valid instance, schema assertion failure, invalid schema, unresolved reference, unsupported instance/dialect and operational failure, with a documented fail-fast or bounded collect-all option. | Separate each outcome, diagnostic-count boundaries and an assertion failure followed by allocation/cancellation failure; no ambiguous bool-only result. | J5-043, J5-045, J5-049, J5-054–062 | P |
| J5-064 — Schema diagnostics | Assertion diagnostics shall identify the instance pointer, schema location/reference URI and failed keyword, with original source spans when available; pointer escaping shall follow PTR. | Nested arrays and property names containing `/`, `~`, empty names and Unicode; externally referenced schema failures and source-byte mapping. | J5-041, J5-044, J5-055, J5-063 | PTR; P |
| J5-065 — Evaluation budgets | Schema work shall account for references, branches, deep equality, regex and collected errors against explicit evaluation budgets; pathological input/schema pairs shall return operational errors and release work storage. | Branch-heavy schemas, repeated references, expensive patterns, deep `uniqueItems`, cancellation and failure injection; record which regex mechanism enforces its budget. | J5-046–049, J5-056, J5-060, J5-061, J5-063 | P |
| J5-066 — Compiled-schema lifetime | Compiled schemas shall own their data and resolved reference graph independently of temporary schema input/registry buffers, and support repeated validation with separate bounded work contexts. | Destroy input/registry temporaries, move/reuse the compiled schema and run concurrent validations; document any explicitly retained resolver lifetime. | J5-040, J5-046, J5-050, J5-055, J5-065 | P |
| J5-067 — Pure evaluation | Validating a compiled schema against a parsed document shall perform no network, filesystem, application launch or environment-expansion operations; any external schema loading shall occur through the explicit compilation/resolution boundary. | Validate using instrumentation/fakes proving no external calls, including reference-bearing schemas and failure paths. | J5-042, J5-055, J5-066 | P |
| J5-068 — Component independence | Parser-only builds shall omit schema-engine dependencies; schema-enabled builds shall identify all transitive dependencies and preserve the parser's supported compiler/exception/resource contracts. | Build parser-only and schema unit suites with independently selected components; document transitive dependencies/licenses and exercise allocation failures in an integrated engine. | J5-001–003, J5-007, J5-046, J5-053 | P |
| J5-069 — Optional assertions | Baseline `format`, `contentEncoding` and `contentMediaType` shall be annotations; requested assertion modes shall either implement a documented supported set with checks or return unsupported-option errors. | Confirm annotations do not fail normal validation; test capability reporting and every optional assertion advertised, including disabled mode. | J5-053, J5-058, J5-063, J5-068 | SV §§7–8; P baseline option |

## F. Optional host tools and VS Code

| ID / title | Requirement | Planned unit verification / documentation | Dependencies | Basis |
| --- | --- | --- | --- | --- |
| J5-070 — Validation CLI | A host CLI shall validate file/stdin input using an explicit syntax mode and optional schema and limits; exit 0 shall mean valid, 1 invalid input or failed assertion, and 2 configuration/I/O/operational failure. | Unit-test command dispatch, input readers and exit-code mapping through injected file/stdin interfaces for valid, malformed, invalid-schema, I/O, unsupported-option, limit and cancellation outcomes. | J5-043, J5-047, J5-051, J5-063, J5-067 | P |
| J5-071 — Machine diagnostics | Host tools shall provide a versioned strict-JSON diagnostic/capability format as well as readable messages; arbitrary input content shall be escaped safely and no caller shall need to scrape prose. | Parse machine output with strict JSON; test Unicode/control characters, schema pointers, warning severity, version/capability fields and minimal OOM reporting. | J5-044, J5-045, J5-064, J5-070 | P |
| J5-072 — Editor packaging | VS Code support shall ship as a reproducibly packaged extension or documented compatible setup, with an explicit language ID, supported VS Code versions and native installation instructions. Editor dependencies shall not be required by C++ consumers. | Unit-test contributed language/file associations and package configuration; document native installation without changing unrelated associations. | J5-002, J5-007, J5-070 | P; VS |
| J5-073 — External schema association | Editor support shall associate workspace file patterns with repository-local schemas without requiring `$schema` inside instance documents; multiple workspace roots shall resolve their own relative associations. | Unit-test two workspace roots with independent schema associations, local reference resolution and absence of inserted instance metadata. | J5-055, J5-072 | P; VS |
| J5-074 — Grammar agreement | Editor tokenization/highlighting and complete-document syntax diagnostics shall support the full selected grammar, including its Unicode names/whitespace, escapes, continuations and numeric forms, without treating valid syntax as invalid. | Run shared grammar fixtures through editor tokenization/diagnostic adapters as unit tests, including every escape, continuation, Unicode and mode-specific case. | J5-027, J5-071, J5-072 | P; J5/JSON syntax baseline |
| J5-075 — Location mapping | Editor ranges shall correctly map original byte offsets to the editor protocol's documented character-position encoding, including UTF-16 positions where used. | Place errors before/after astral characters, combining marks, CRLF and continued strings; verify selected ranges and end-of-buffer locations. | J5-041, J5-044, J5-071, J5-072 | P; VS |
| J5-076 — Live document versions | Diagnostics/completions shall reflect the current unsaved document version; cancelled or outdated requests shall not replace results for newer text. | Unit-test rapid edits, reopen, schema changes, cancellation and out-of-order responses with fake document versions; outdated results shall not be applied. | J5-049, J5-072, J5-075 | P; VS |
| J5-077 — Incomplete-input assistance | Completion and hover shall remain usable while input is incomplete or malformed; any recovered editor tree shall be marked as provisional and shall never be a successful runtime parse/validation result. | Unit-test completion/hover inside incomplete objects, arrays, strings and escapes; the runtime unit cases shall reject the same unfinished input. | J5-026, J5-039, J5-074, J5-076 | P |
| J5-078 — Schema completion | Completion shall suggest applicable field names and schema-provided enum/const/example/default values, identify required fields and avoid ordinary duplicate-property insertion while respecting document quoting/style. | Unit-test root/nested/referenced schemas, existing properties, type unions, conditionals and incomplete input; assert inserted suggestions are valid in their context. | J5-055, J5-057, J5-058, J5-073, J5-077 | P; VS |
| J5-079 — Hover and schema diagnostics | Hover shall show relevant schema descriptions/types/constraints; editor schema diagnostics shall agree with the runtime validator's mathematical-number and assertion semantics for supported instances. | Unit-test hover metadata and editor/runtime result parity for exact numbers, unknown fields and conditional failures through deterministic adapters. | J5-059–064, J5-073–078 | P; VS |
| J5-080 — Consumer-policy diagnostics | Editor profile settings shall expose duplicate, Unicode-instance, root-shape and numeric-spelling restrictions separately from generic JSON5 syntax; prohibited manifest duplicates shall be errors rather than merely ignored or overwritten. | Generic versus manifest profiles on the same input; decoded-key duplicates, non-finite numbers and schema-valid values rejected only by an explicit lexical policy. | J5-032, J5-036, J5-063, J5-074, J5-079 | P |
| J5-081 — Offline operation | Local-schema completion/validation shall work without network access; any optional remote loading shall require an explicit user configuration and use the same reference identity rules as runtime schema resolution. | Unit-test local/registered reference resolution with a network interface that fails if called; test that remote loading requires explicit configuration. | J5-055, J5-067, J5-073, J5-079 | P |
| J5-082 — Editor unit coverage | A release claiming editor features shall have deterministic unit coverage of its tokenization configuration, live document adapters, diagnostics, completion, hover, position mapping and runtime parity. Unit coverage shall not be described as executed VS Code host or Remote SSH acceptance. | Record provider/adapter unit results and shared fixture mappings with extension/backend versions; document any host behavior that remains unverified. | J5-072–081 | P |

## G. Optional consumer example

**Withdrawn.** J5-083–J5-090 described an AdaptivePi manifest profile. That work moved
to AdaptivePi (Romanr92/adaptive-pi#17 and Romanr92/adaptive-pi#18); this repository will not implement it. The rows stay so that the
IDs are not reused; their status is Obsolete. See [consumer example scope](consumer-example.md).
Consumer-specific rules remain outside the parser.

| ID / title | Requirement | Planned unit verification / documentation | Dependencies | Basis |
| --- | --- | --- | --- | --- |
| J5-083 — Manifest profile boundary | Withdrawn, moved to AdaptivePi. Former text: An AdaptivePi example profile shall select JSON5, object root and duplicate rejection, then apply the external schema/value rules; its generic syntax parser shall remain independent of application fields and filesystem layout. | Apply the profile to valid JSON5 primitives and duplicate objects: generic parsing succeeds where allowed, while the profile reports its separate rejection. | J5-026, J5-032, J5-042, J5-063 | P |
| J5-084 — Versioned schema artifact | Withdrawn, moved to AdaptivePi. Former text: The example shall provide a strict-JSON Draft-07 schema for manifest version 1 with descriptions/examples and a documented local editor association; release notes shall identify the AdaptivePi contract revision it models. | Unit-test a local strict-JSON Draft-07 example schema against the meta-schema and valid/invalid example values; test schema-association configuration. | J5-054, J5-058, J5-073, J5-078, J5-083 | P |
| J5-085 — Field and policy coverage | Withdrawn, moved to AdaptivePi. Former text: That schema/profile shall cover every current field/type/value rule in the manifest contract snapshot below, without adding parser-specific metadata as an application field. | Reuse one valid example and individually invalid fixtures for each missing field, wrong type, null, unknown field, pattern, numeric bound and conditional policy. | J5-057, J5-059–061, J5-084 | P |
| J5-086 — Unknown versus dynamic names | Withdrawn, moved to AdaptivePi. Former text: Example schema objects with fixed fields shall reject additional properties, while `environment` shall permit dynamic names matching its name rule and enforce string values. | Unknown root/restart members fail; valid arbitrary environment names succeed; invalid names/types fail after decoding. | J5-020, J5-057, J5-085 | P clarification proposal |
| J5-087 — Numeric-policy configuration | Withdrawn, moved to AdaptivePi. Former text: the profile shall expose mathematical-integral and lexical-integer policies without rounding and document its selected default. Any AdaptivePi-specific default must be reconciled with that consumer before being advertised as compatible. | Configure both policies on integral exponent/fraction/hex/plus spellings; booleans, true fractions and non-finite values always fail manifest integer fields. | J5-035, J5-036, J5-059, J5-085 | P |
| J5-088 — String and path boundaries | Withdrawn, moved to AdaptivePi. Former text: The profile shall reject manifest NUL and invalid Unicode-to-UTF-8 conversion without changing otherwise valid string bytes; path syntax checks shall not claim filesystem existence, permissions or symlink containment. | Empty/special arguments, escaped/raw NUL, unpaired surrogate units and lexical traversal fixtures; document the separate filesystem checks required in AdaptivePi. | J5-018, J5-029, J5-040, J5-060, J5-067, J5-085 | P Unicode policy |
| J5-089 — Defaults and arguments | Withdrawn, moved to AdaptivePi. Former text: Integration guidance shall preserve ordered configured arguments including empty strings, leave derived `argv[0]` to AdaptivePi, and distinguish runtime optional-field defaults from schema annotations. | Map a fixture with empty arguments/environment and omitted service-unit field to an owned consumer model; verify that parser/schema data is not silently mutated. | J5-029, J5-030, J5-040, J5-058, J5-085 | P |
| J5-090 — Result/error mapping | Withdrawn, moved to AdaptivePi. Former text: show how parser/schema/profile outcomes map to consumer-owned result categories through an adapter without requiring `ara::core` or another application framework. Unsupported example schema version shall remain distinct from field failure. | Unit-test a fake independent consumer adapter for syntax, encoding, duplicate, version, field, conversion and resource failures. | J5-003, J5-043, J5-051, J5-063, J5-083–089 | P adapter boundary |

## H. Portability and reusable packages

| ID / title | Requirement | Planned unit verification / documentation | Dependencies | Basis |
| --- | --- | --- | --- | --- |
| J5-091 — Native portability | The production parser and optional schema component shall support compatible C++17 projects on native Windows and Linux using GCC (MinGW-w64 on Windows). Platform assumptions and supported compiler versions shall be documented; no WSL, Yocto SDK, Node.js, VS Code or host tooling shall be required by the core library. | Compile and run the same public API unit suite on Windows/MinGW-w64 GCC and Linux/GCC in both exception modes; document additional compiler/platform support only when verified. | J5-001–003, J5-068 | P |
| J5-092 — Reusable package | Both parser-only and schema-enabled packages shall support namespaced exported CMake targets, `add_subdirectory` and installed `find_package` use; integration shall not alter parent compiler flags, enable tests unexpectedly or download dependencies implicitly. | Provide parser-only and schema-enabled package configuration, namespaced exports and standalone source/install usage examples. Compile unit targets against the public interface; review parent-option isolation and offline dependency behavior. | J5-001, J5-002, J5-007, J5-068, J5-091 | P |
| J5-093 — Versioned consumption | Release artifacts shall identify immutable source/dependency versions and compatible build options. C++ consumers shall be able to pin a release or commit, with documented ABI-impacting exception/allocator options. | Unit-test exposed version/configuration information; document pinned source/package usage and compatible options. | J5-007, J5-008, J5-091, J5-092 | P |

## Draft-07 keyword coverage matrix

This table specifies the coverage obligation in J5-053/057/058/069. Refer to SC/SV
for semantics; do not implement a keyword by its name alone. The meta-schema's
URI and its local copy must be recorded with the release.

| Area | Required coverage |
| --- | --- |
| Core/reference | Boolean and object schemas; `$schema`, `$id`, `$ref`; local/registered references and `definitions`. |
| Types and values | `type` including type arrays and value-based `integer`; `enum`, `const`. |
| Numbers | `multipleOf`, `minimum`, `maximum`, `exclusiveMinimum`, `exclusiveMaximum`. |
| Strings | `minLength`, `maxLength`, `pattern`. |
| Arrays | Schema/tuple `items`, `additionalItems`, `minItems`, `maxItems`, `uniqueItems`, `contains`. |
| Objects | `properties`, `patternProperties`, `additionalProperties`, `required`, `propertyNames`, `minProperties`, `maxProperties`, property/schema `dependencies`. |
| Composition/conditions | `allOf`, `anyOf`, `oneOf`, `not`, `if`, `then`, `else`. |
| Metadata | `title`, `description`, `default`, `examples`, `readOnly`, `writeOnly`, `$comment`; retain standard metadata for tooling without mutating instances. |
| Optional assertion vocabulary | `format`, `contentEncoding`, `contentMediaType`: annotation handling required; assertion capability follows J5-069. |

Unknown keywords remain governed by Draft-07 extension rules. Keywords from later
drafts, such as `unevaluatedProperties`, are not silently implemented with a
different dialect's semantics. JSON5 non-finite numbers have no interoperable JSON
Schema value; rejecting them here does not make their syntax invalid to the parser.
Likewise, losslessly parsed unpaired surrogate units may be explicitly outside the
schema component's documented Unicode instance domain and must never be silently
replaced to obtain a passing result.

## J. OS-agnostic embedded integration

| ID / title | Requirement | Planned unit verification / documentation | Dependencies | Basis |
| --- | --- | --- | --- | --- |
| J5-101 — OS-agnostic embedded integration | The core C++17 reader/value/conversion library shall be OS-agnostic and usable on embedded devices after compilation into a compatible consuming project. It shall require no POSIX/Windows services, files, processes, sockets, environment, locale, clocks, OS threads, exception/RTTI runtime or implicit global heap. Library-owned allocation shall support caller-supplied fallible storage and explicit budgets. Document the required C/C++ runtime subset, static initialization, stack/work needs, byte-order/alignment/data-model assumptions and target limitations. Host GoogleTest, optional schema-engine dependencies, CLI and editor shall not enter the embedded parser target. MICROSAR is an example only; no dedicated vendor port, SDK or workflow is required. | Host GoogleTest units shall exercise caller-storage exhaustion/cleanup, deterministic no-OS seams, no-exception/no-RTTI configurations and data-model boundaries as production APIs are implemented. Provide generic caller-owned CMake toolchain guidance and document actual compiler/runtime support. Host units do not establish device execution, universal compiler support or certification. | J5-001–003, J5-040, J5-042, J5-045–049, J5-052 | Explicit user requirement and clarification; P |

For core parser work, follow the [official-specification implementation sequence](../core/docs/requirements-json5-implementation-order.md).
P001–P066 are ordered so all prerequisites come earlier; existing J5 IDs remain
unchanged for issue and requirement traceability. Optional schema/editor/CLI work
does not block this core parser sequence.

The sequential baseline now includes optional schema P042–P055, CLI/example
P056–P059 and VS Code P060–P066. Core parser P001–P041 remains independent.

Internal quality contracts J5-094–100 and regression intentions are in
[core requirements](../core/docs/requirements-quality.md). IDs and Draft status are unchanged.

## K. Software safety requirements (ISO 26262)

These are the library's software safety requirements (SSR) for its development as a
Safety Element out of Context at **ASIL B(D)**. They follow from the
[SEooC assumptions](ISO26262-safety/seooc-assumptions.md) and are managed under the
[safety plan](ISO26262-safety/safety-plan.md) (issue #138). They currently cover the
parser library `AdaptiveJSON5::parser` only; the hosted add-on is QM, and the planned
serializer is not covered yet.

All rows are Draft. The related J5 rows show where the behaviour is already
specified; they do not mean that an SSR is implemented or verified. Verification
evidence is recorded only after named unit tests have been executed. Assigning an
ASIL to each J5 row is a later task in #138.

| ID / title | Requirement | ASIL | Related J5 rows | Related assumptions | Status |
| --- | --- | --- | --- | --- | --- |
| SSR-01 — Robust input handling | The library shall handle any byte sequence of any length, as input and through every access to a parsed document, without crashing, hanging or undefined behaviour. | B(D) | J5-004, J5-026, J5-045, J5-097 | A-03 | Draft |
| SSR-02 — Limit enforcement | The library shall enforce every configured resource limit and never go past one. Limits are inclusive: using exactly a limit is allowed. An operation that would exceed a limit shall stop before exceeding it and return an explicit resource-limit error. | B(D) | J5-047, J5-048, J5-049 | A-04 | Draft |
| SSR-03 — Explicit failures | The library shall report every failure as an explicit error value. A wrong or incomplete result shall never be reported as success. | B(D) | J5-003, J5-043, J5-045, J5-051 | A-06 | Draft |
| SSR-04 — Determinism | For the same input, the same options, equivalent storage conditions (for a caller buffer, the same usable capacity; for storage callbacks, the same sequence of allocation outcomes), the same library version and the same target and build configuration, the library shall always give the same result, including the same values, errors and warnings. | B(D) | J5-052 | — | Draft |
| SSR-05 — No heap and no shared mutable state | The parser library shall not use the heap, and shall have no mutable global, static or thread-local state, so that independent documents cannot affect each other. | B(D) | J5-042, J5-046, J5-050, J5-101 | A-02, A-05 | Draft |
| SSR-06 — Value correctness | Parsed strings, member names and numbers shall match the input exactly. A conversion such as `as_int64()`, `as_uint64()` or `as_double()` shall either return the exact value, or the value under the documented rounding rule, or an explicit error. It shall never return a silently cut-off or wrongly rounded value. | B(D) | J5-029, J5-033, J5-034, J5-035, J5-037 | A-06 | Draft |
| SSR-07 — Bounded stack | The library's stack use shall have a known upper limit that depends only on the configured limits, so that it can be checked against the stack size of a small controller. | B(D) | J5-048, J5-101 (see #136) | A-01 | Draft |
| SSR-08 — Memory bounds | The library shall never read outside the supplied input, and shall never write outside the memory it was given by the integrator. | B(D) | J5-004, J5-040, J5-046 | A-03, A-05, A-09 | Draft |

## L. Cybersecurity requirements (ISO/SAE 21434)

These are the library's cybersecurity requirements (CSR) for its development as a
component out of context towards **CAL 4**. They follow from the
[cybersecurity assumptions](ISO21434-cybersecurity/cybersecurity-assumptions.md) and the
[TARA](ISO21434-cybersecurity/tara.md), and are managed under the
[cybersecurity plan](ISO21434-cybersecurity/cybersecurity-plan.md) (issue #139). They
cover the parser library `AdaptiveJSON5::parser` only.

Several CSRs are the same promise as a software safety requirement in section K. They
are written out in full here, so this section can be read on its own, and each says which
SSR it shares. A shared CSR is **implemented and verified through its SSR**: the same
code and the same tests serve both, and any change to one is a change to the other.

All rows are Draft. The related J5 rows show where the behaviour is already specified;
they do not mean that a CSR is implemented or verified.

| ID / title | Requirement | Threats | Shared with | Related J5 rows | Status |
| --- | --- | --- | --- | --- | --- |
| CSR-01 — Robust input handling | The library shall handle any byte sequence of any length, as input and through every access to a parsed document, without crashing, hanging or undefined behaviour, whatever an attacker sends. | T-01, T-03 | **Also a safety requirement: handled and verified through [SSR-01](#k-software-safety-requirements-iso-26262)** | J5-004, J5-026, J5-045, J5-097 | Draft |
| CSR-02 — Limit enforcement | The library shall enforce every configured resource limit and never go past one. Limits are inclusive: using exactly a limit is allowed. An operation that would exceed a limit shall stop before exceeding it and return an explicit resource-limit error, so that crafted input cannot exhaust memory or time. | T-03 | **Also a safety requirement: handled and verified through [SSR-02](#k-software-safety-requirements-iso-26262)** | J5-047, J5-048, J5-049 | Draft |
| CSR-03 — Explicit failures | The library shall report every failure as an explicit error value. A wrong or incomplete result shall never be reported as success, so that tampered or truncated input cannot pass as valid. | T-02 | **Also a safety requirement: handled and verified through [SSR-03](#k-software-safety-requirements-iso-26262)** | J5-003, J5-043, J5-045, J5-051 | Draft |
| CSR-04 — Value correctness | Parsed strings, member names and numbers shall match the input exactly. A conversion such as `as_int64()`, `as_uint64()` or `as_double()` shall either return the exact value, or the value under the documented rounding rule, or an explicit error. It shall never return a silently cut-off or wrongly rounded value. | T-02 | **Also a safety requirement: handled and verified through [SSR-06](#k-software-safety-requirements-iso-26262)** | J5-029, J5-033, J5-034, J5-035, J5-037 | Draft |
| CSR-05 — Memory bounds | The library shall never read outside the supplied input, and shall never write outside the memory it was given by the integrator, so that no input can corrupt memory or take control. | T-01 | **Also a safety requirement: handled and verified through [SSR-08](#k-software-safety-requirements-iso-26262)** | J5-004, J5-040, J5-046 | Draft |
| CSR-06 — No interpretation of content | The library shall never execute, evaluate or otherwise interpret the content of string values or member names. It shall return them exactly, including any control characters and zero bytes, together with their exact length. | T-06 | Cybersecurity only | J5-029, J5-033 | Draft |
| CSR-07 — Secure mode | The library shall offer an opt-in secure mode, off by default, that rejects duplicate member names, zero bytes in strings and member names, control characters in member names and unpaired surrogates, each with an explicit error and its position. Each of these rejections shall also be individually switchable. | T-02, T-06 | Cybersecurity only | J5-032 | Draft, implemented in #145 |
| CSR-08 — No memory contents in diagnostics | Errors and warnings shall carry only codes, positions and ranges in the input, never contents of memory outside the input. A copy of the input shall be kept only when the integrator enables it (`retain_copy`). | T-04 | Cybersecurity only | J5-043, J5-044 | Draft |
