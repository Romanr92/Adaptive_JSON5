# MISRA C++:2023 baseline findings: fix order and log

| Item | Value |
| --- | --- |
| Issue | [#166](https://github.com/Romanr92/Adaptive_JSON5/issues/166) Fix baseline MISRA C++:2023 findings |
| Related | [#146](https://github.com/Romanr92/Adaptive_JSON5/issues/146) static analysis gate; [#137](https://github.com/Romanr92/Adaptive_JSON5/issues/137) deviation register; [coding guidelines](coding-guidelines.md) |
| Baseline report | `misra-cpp` workflow artifact `misra-report-html`, CodeQL 2.27.5, `codeql/misra-cpp-coding-standards`, Clang 18 |
| Baseline totals | 869 results: 823 in project code, 46 in CMake-generated files; badge: critical 0, high 7, medium 0, low 0, unrated 862 |

This page orders the baseline findings **by rule**, from most to least severe, and records
each rule as it is fixed. Production C++ and public headers are changed by Romanr92; this
page, the workflow and the deviation register are documentation and CI work. A rule is
**Fixed** when a later `misra-cpp` run reports zero occurrences, including justified
ones. The separate **Justified findings** page records occurrences matched by a
[source deviation comment](deviation-register.md#how-deviations-are-handled).

## How the order was chosen

1. The only result with a security severity (CodeQL `cpp/suspicious-add-sizeof`, 8.8).
2. MISRA **required** rules whose violation is undefined behaviour or a use-after-move.
3. Required rules about memory, pointer casts and the non-throwing error contract.
4. Required rules about conversions and types.
5. Required rules about structure and API shape.
6. MISRA **advisory** rules; undecidable ones first, because they can reveal real defects.

Within a tier, rules that can break a safety requirement (SSR-02, SSR-08) come first, then
by number of findings. Counts below are project code only.

## Step 0: tooling findings (not project code)

46 results came from `build/misra/CMakeFiles/*/CompilerIdCXX/CMakeCXXCompilerId.cpp`,
CMake's compiler-detection source, which was compiled while CodeQL was tracing. The
`misra-cpp` workflow now configures CMake **before** `codeql-action/init`, so that file is
no longer traced.

| MISRA rule | CodeQL query | Generated-file results | Status |
| --- | --- | ---: | --- |
| 19.1.3 | `cpp/misra/identifiers-used-in-the-controlling-expression-of` | 11 | Fixed: no generated-file results |
| 6.0.3 | `cpp/misra/global-namespace-declarations` | 6 | Fixed: no generated-file results |
| 6.5.1 | `cpp/misra/external-linkage-not-declared-in-header-file-misra` | 5 | Fixed: no generated-file results |
| 19.0.2 | `cpp/misra/function-like-macros-defined` | 3 | Fixed: no generated-file results |
| 5.10.1 | `cpp/misra/poorly-formed-identifier` | 2 | Fixed: no generated-file results |
| 6.9.2 | `cpp/misra/avoid-standard-integer-type-names` | 1 | Fixed: no generated-file results |
| 19.3.1 | `cpp/misra/and-preprocessor-operators-should-not-be-used` | 1 | Fixed: no generated-file results |
| 6.7.2 | `cpp/misra/global-variable-used` | 6 (also has project findings below) | Fixed: no generated-file results |
| 7.0.3 | `cpp/misra/no-character-numerical-value` | 9 (also has project findings below) | Fixed: no generated-file results |
| 11.3.1 | `cpp/misra/variable-declared-array-type` | 2 (also has project findings below) | Fixed: no generated-file results |

## Fix order

### 1. Security, high severity

| # | MISRA rule | Rule | CodeQL query | Obligation | Findings | Files | Why here | Status |
| ---: | --- | --- | --- | --- | ---: | ---: | --- | --- |
| 1 | CWE-468 | Suspicious add with sizeof | `cpp/suspicious-add-sizeof` | security high (8.8) | 7 | 5 | Only high-severity result. `std::byte*` plus `sizeof(T)` is a correct byte offset, but each site must be confirmed and made explicit so the query stays clean. | Fixed |

### 2. Required: undefined behaviour and moved-from objects

| # | MISRA rule | Rule | CodeQL query | Obligation | Findings | Files | Why here | Status |
| ---: | --- | --- | --- | --- | ---: | ---: | --- | --- |
| 2 | 4.1.3 | No signed integer overflow | `cpp/misra/signed-integer-overflow` | required, undecidable | 35 | 2 | Undefined behaviour; can break SSR-08 memory bounds. | Deviated (parser 31, schema 7) |
| 3 | 8.7.1 | Valid pointer/index arguments to `<cstring>` functions | `cpp/misra/pointer-argument-to-cstring-function-is-invalid` | required, undecidable | 1 | 1 | Out-of-bounds read or write if wrong (SSR-08). | Deviated (parser 1, schema 2, cli 1) |
| 4 | 28.6.3 | No use of a potentially moved-from object | `cpp/misra/object-used-while-in-potentially-moved-from-state` | required | 55 | 13 | Use-after-move; touches ownership (J5-040, J5-051). | Deviated (parser 53, schema 29, cli 3) |

### 3. Required: memory, pointers and the non-throwing contract

| # | MISRA rule | Rule | CodeQL query | Obligation | Findings | Files | Why here | Status |
| ---: | --- | --- | --- | --- | ---: | ---: | --- | --- |
| 5 | 8.2.6 | No integral or `void*` to object pointer cast | `cpp/misra/int-to-pointer-cast-prohibited` | required | 26 | 13 | Pointer provenance and alignment in arenas and storage. | Deviated (parser 26, schema 19, cli 1) |
| 6 | 8.2.5 | No `reinterpret_cast` | `cpp/misra/reinterpret-cast-shall-not-be-used` | required | 5 | 3 | Same storage code as 8.2.6; fix together or record a deviation. | Deviated (parser 4) |
| 7 | 21.6.3 | No advanced memory management (placement new etc.) | `cpp/misra/advanced-memory-management-used` | required | 7 | 3 | Placement construction in caller buffers is by design; likely a deviation (#137). | Deviated (parser 7, schema 3) |
| 8 | 24.5.2 | No `memcpy`/`memmove`/`memset` | `cpp/misra/no-memory-functions-from-c-string` | required | 7 | 5 | Raw memory copies; replace or deviate. | Deviated (parser 7, schema 4, cli 2) |
| 9 | 18.4.1 | Exception-unfriendly functions are `noexcept` | `cpp/misra/exception-unfriendly-function-must-be-noexcept` | required | 13 | 11 | Non-throwing error contract. | Deviated (parser 13, schema 4) |

### 4. Required: conversions and types

| # | MISRA rule | Rule | CodeQL query | Obligation | Findings | Files | Why here | Status |
| ---: | --- | --- | --- | --- | ---: | ---: | --- | --- |
| 10 | 7.0.5 | Promotions must not change signedness | `cpp/misra/no-signedness-change-from-promotion` | required | 9 | 1 | Silent sign changes in big-number arithmetic. | Deviated (schema 24) |
| 11 | 7.0.4 | Appropriate operands for bitwise and shift operators | `cpp/misra/inappropriate-bitwise-or-shift-operands` | required | 4 | 1 | Shift and mask correctness in float conversion. | Fixed |
| 12 | 7.0.6 | Appropriate numeric assignments | `cpp/misra/numeric-assignment-type-mismatch` | required | 13 | 5 | Narrowing or sign-changing assignments. | Deviated (schema 20, cli 13) |
| 13 | 7.0.1 | No conversion from `bool` | `cpp/misra/no-conversion-from-bool` | required | 1 | 1 | Single site. | Fixed |
| 14 | 7.0.3 | Do not use the numerical value of a character | `cpp/misra/no-character-numerical-value` | required | 135 | 25 | Largest required rule; lexer/number code relies on character arithmetic. Needs one consistent pattern or a deviation. | Deviated (parser 132, schema 84, cli 5) |
| 15 | 5.13.4 | Unsigned literals have a `U` suffix | `cpp/misra/unsigned-integer-literals-not-appropriately-suffixed` | required | 24 | 15 | Mechanical. | Deviated (parser 26, schema 55, cli 27) |
| 16 | 8.2.2 | No C-style or functional casts | `cpp/misra/no-c-style-or-functional-casts` | required | 18 | 4 | Mechanical: use `static_cast`. | Fixed |
| 17 | 10.2.1 | Enumerations have an explicit underlying type | `cpp/misra/enumeration-not-defined-with-an-explicit-underlying-type` | required | 15 | 13 | Mechanical; public headers affected (ABI check). | Fixed |
| 18 | 10.2.3 | No numeric use of unscoped enum without fixed type | `cpp/misra/unscoped-enum-without-fixed-underlying-type-used` | required | 2 | 1 | Fixed together with 10.2.1. | Deviated (parser 2) |
| 19 | 6.9.1 | Same type aliases in all declarations | `cpp/misra/type-aliases-declaration` | required | 41 | 9 | Header and source declarations must match. | Deviated (parser 43) |

### 5. Required: structure and API

| # | MISRA rule | Rule | CodeQL query | Obligation | Findings | Files | Why here | Status |
| ---: | --- | --- | --- | --- | ---: | ---: | --- | --- |
| 20 | 0.1.2 | Use the value returned by a function | `cpp/misra/unused-return-value-misra-cpp` | required | 15 | 12 | Ignored results can hide failures (non-throwing error contract). | Fixed |
| 21 | 9.4.1 | `if ... else if` ends with `else` | `cpp/misra/if-else-if-end-condition` | required | 8 | 8 | Mechanical. | Fixed |
| 22 | 9.4.2 | Appropriate `switch` structure | `cpp/misra/appropriate-structure-of-switch-statement` | required | 7 | 4 | Parser dispatch. | Fixed |
| 23 | 15.0.1 | Special member functions provided appropriately | `cpp/misra/improperly-provided-special-member-functions` | required | 3 | 3 | Public value types. | Deviated (parser 3, schema 2) |
| 24 | 15.0.1 (audit) | Special member functions (audit query) | `cpp/misra/improperly-provided-special-member-functions-audit` | required, audit | 55 | 42 | Review each; many may be accepted as-is. | Deviated (parser 58, schema 40, cli 16) |
| 25 | 0.2.2 | No unused named parameters | `cpp/misra/unused-parameter-misra-cpp` | required | 2 | 2 | Mechanical. | Fixed |
| 26 | 6.7.2 | No global variables | `cpp/misra/global-variable-used` | required | 1 | 1 | One project site (`power_of_five_table.cpp`); the rest were CMake files. | Fixed |

### 6. Advisory

| # | MISRA rule | Rule | CodeQL query | Obligation | Findings | Files | Why here | Status |
| ---: | --- | --- | --- | --- | ---: | ---: | --- | --- |
| 27 | 0.0.2 | Controlling expressions are not invariant | `cpp/misra/invariant-condition` | advisory, undecidable | 15 | 3 | May reveal dead code or wrong limits. | Deviated (parser 15) |
| 28 | 0.1.1 | No unnecessary writes to locals | `cpp/misra/unnecessary-write-to-local-object` | advisory, undecidable | 24 | 8 | May reveal logic errors. | Deviated (parser 21, schema 3) |
| 29 | 11.6.1 | All variables are initialized | `cpp/misra/uninitialized-variable` | advisory | 3 | 3 | Cheap and safety-relevant. | Fixed |
| 30 | 8.0.1 | Parentheses clarify precedence | `cpp/misra/missing-precedence-clarifying-parenthesis` | advisory | 11 | 7 | Mechanical. | Fixed |
| 31 | 8.2.7 | No pointer to integral cast | `cpp/misra/no-pointer-to-integral-cast` | advisory | 3 | 2 | Alignment checks; likely a deviation. | Deviated (parser 3) |
| 32 | 8.20.1 | Unsigned constant operations do not wrap | `cpp/misra/unsigned-operation-with-constant-operands-wraps` | advisory | 187 | 39 | Largest count; mostly intended modular arithmetic. Fix or deviate per file. | Deviated (parser 164, schema 281, cli 47) |
| 33 | 9.5.1 | Legacy `for` statements are simple | `cpp/misra/legacy-for-statements-should-be-simple` | advisory | 32 | 16 | Loop shape. | Deviated (parser 26, schema 23) |
| 34 | 11.3.1 | No variables of array type | `cpp/misra/variable-declared-array-type` | advisory | 11 | 6 | Unicode tables; `std::array` or deviation. | Fixed |
| 35 | 0.2.1 | Limited-visibility variables are used | `cpp/misra/unused-limited-visibility-variable` | advisory | 13 | 7 | Header constants in the lexer. | Deviated (parser 13, cli 1) |
| 36 | 15.0.2 | Copy/move members have the proper signature | `cpp/misra/invalid-signature-for-special-member-function` | advisory | 7 | 6 | Owner types. | Deviated (parser 7, schema 4) |
| 37 | 6.8.4 | Members returning references to `*this` are ref-qualified | `cpp/misra/member-functions-refqualified` | advisory | 2 | 1 | `json5_document` accessors. | Deviated (parser 2, schema 2) |
| 38 | 10.1.1 | Pointer/reference parameters are `const` where possible | `cpp/misra/pointer-or-ref-param-not-const` | advisory | 2 | 2 | Mechanical. | Deviated (parser 2) |
| 39 | 4.1.2 | No deprecated implicit copy constructor | `cpp/misra/implicit-declaration-of-copy-constructor` | advisory | 2 | 2 | Declare explicitly. | Deviated (parser 2) |
| 40 | 4.1.2 | No redeclaration of `static constexpr` members | `cpp/misra/redeclaration-of-static-constexpr-data-member` | advisory | 1 | 1 | Single site. | Deviated (parser 2, schema 13, cli 8) |
| 41 | 6.5.2 | Internal linkage specified appropriately | `cpp/misra/internal-linkage-specified-appropriately` | advisory | 1 | 1 | Single site. | Deviated (parser 1) |

Status values: **Open**, **In progress**, **Fixed** (zero findings in a named run),
**Justified** (every remaining result carries a source deviation comment, so the CodeQL
gate passes; the counts per component follow in brackets), **Deviated** (every remaining
result's deviation entry is Approved in the [register](deviation-register.md)),
**False positive** (reason recorded below).

The owner approved every Proposed entry of the [register](deviation-register.md) and DEV-203.27
of the [CLI register](../cli-deviation-register.md) on 2026-12-30 (#220); the schema register
was already accepted. So every justified rule is now **Deviated**. The counts include the schema component and the testing CLI,
which were added after the baseline, so they can be larger than the baseline findings.

## Current status

Statuses above are taken from the `misra-cpp` run [52632428706](https://github.com/Romanr92/Adaptive_JSON5/actions/runs/52632428706) on `main` at `cc1d9b3` (CodeQL
2.27.7, 2026-12-29). That run reports 1424 results in project code, all justified in the
source, and none in generated files. 13 baseline rules have no results left; the other 28
are justified.

Queries without a baseline row, from code added after the baseline (all justified in the
same run):

| CodeQL query | Results | Status |
| --- | --- | --- |
| `cpp/misra/cstdio-functions-shall-not-be-used` | cli 6 | Deviated |
| `cpp/misra/cstdio-types-shall-not-be-used` | cli 3 | Deviated |
| `cpp/misra/dynamic-memory-managed-manually` | cli 2 | Deviated |
| `cpp/misra/dynamic-memory-should-not-be-used` | cli 2 | Deviated |
| `cpp/misra/function-pointer-conversion-context` | schema 1 | Deviated |
| `cpp/misra/implicit-declaration-of-copy-constructor-audit` | schema 1 | Deviated |
| `cpp/misra/missing-catch-all-exception-handler-in-main` | cli 1 | Deviated |
| `cpp/misra/out-of-range-enum-cast-critical-unspecified-behavior` | cli 1 | Deviated |

## Fixed findings log

Add one row per rule when its status changes. Name the commit or pull request and the
`misra-cpp` run that shows zero findings. Do not mark a rule fixed without that run.

| # | MISRA rule | Findings before | Findings after | Change (commit / PR) | Verified by run | Notes |
| ---: | --- | ---: | ---: | --- | --- | --- |
| 0 | Generated files (7 rules) | 46 | 0 | `misra-cpp.yml`: configure before CodeQL init | [52632428706](https://github.com/Romanr92/Adaptive_JSON5/actions/runs/52632428706) | No results in generated files |
| — | `cpp/suspicious-add-sizeof` | see the fix order | 0 | #166 fixes | [52632428706](https://github.com/Romanr92/Adaptive_JSON5/actions/runs/52632428706) | Zero results, justified or not |
| — | `cpp/misra/inappropriate-bitwise-or-shift-operands` | see the fix order | 0 | #166 fixes | [52632428706](https://github.com/Romanr92/Adaptive_JSON5/actions/runs/52632428706) | Zero results, justified or not |
| — | `cpp/misra/no-conversion-from-bool` | see the fix order | 0 | #166 fixes | [52632428706](https://github.com/Romanr92/Adaptive_JSON5/actions/runs/52632428706) | Zero results, justified or not |
| — | `cpp/misra/no-c-style-or-functional-casts` | see the fix order | 0 | #166 fixes | [52632428706](https://github.com/Romanr92/Adaptive_JSON5/actions/runs/52632428706) | Zero results, justified or not |
| — | `cpp/misra/enumeration-not-defined-with-an-explicit-underlying-type` | see the fix order | 0 | #166 fixes | [52632428706](https://github.com/Romanr92/Adaptive_JSON5/actions/runs/52632428706) | Zero results, justified or not |
| — | `cpp/misra/unused-return-value-misra-cpp` | see the fix order | 0 | #166 fixes | [52632428706](https://github.com/Romanr92/Adaptive_JSON5/actions/runs/52632428706) | Zero results, justified or not |
| — | `cpp/misra/if-else-if-end-condition` | see the fix order | 0 | #166 fixes | [52632428706](https://github.com/Romanr92/Adaptive_JSON5/actions/runs/52632428706) | Zero results, justified or not |
| — | `cpp/misra/appropriate-structure-of-switch-statement` | see the fix order | 0 | #166 fixes | [52632428706](https://github.com/Romanr92/Adaptive_JSON5/actions/runs/52632428706) | Zero results, justified or not |
| — | `cpp/misra/unused-parameter-misra-cpp` | see the fix order | 0 | #166 fixes | [52632428706](https://github.com/Romanr92/Adaptive_JSON5/actions/runs/52632428706) | Zero results, justified or not |
| — | `cpp/misra/global-variable-used` | see the fix order | 0 | #166 fixes | [52632428706](https://github.com/Romanr92/Adaptive_JSON5/actions/runs/52632428706) | Zero results, justified or not |
| — | `cpp/misra/uninitialized-variable` | see the fix order | 0 | #166 fixes | [52632428706](https://github.com/Romanr92/Adaptive_JSON5/actions/runs/52632428706) | Zero results, justified or not |
| — | `cpp/misra/missing-precedence-clarifying-parenthesis` | see the fix order | 0 | #166 fixes | [52632428706](https://github.com/Romanr92/Adaptive_JSON5/actions/runs/52632428706) | Zero results, justified or not |
| — | `cpp/misra/variable-declared-array-type` | see the fix order | 0 | #166 fixes | [52632428706](https://github.com/Romanr92/Adaptive_JSON5/actions/runs/52632428706) | Zero results, justified or not |
