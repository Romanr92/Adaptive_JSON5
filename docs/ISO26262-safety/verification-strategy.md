# Verification strategy

| Item | Value |
| --- | --- |
| Work product | Software verification strategy, including structural coverage (ISO 26262-6, clauses 9 and 10; ISO 26262-8, clause 9) |
| Issue | [#138](https://github.com/Romanr92/Adaptive_JSON5/issues/138); implementation in [#132](https://github.com/Romanr92/Adaptive_JSON5/issues/132) and #141 (Clang) |
| Status | Draft, not reviewed. The owner decided the methods below on 2026-11-07; most of the new checks are not implemented yet. |
| Scope | Parser library `AdaptiveJSON5::parser`. The hosted add-on is QM. |

This document says how the library's safety requirements are verified: which
methods are used, which of them block a pull request, and what evidence each one
produces. It does not claim that any requirement is verified yet.

## 1. Owner decision on the scope of automated checks

Until now the project allowed only unit tests, validation tests and formatting as
automated checks, and explicitly excluded fuzz, sanitizer and coverage checks. For a
parser of untrusted input developed at ASIL B(D), those are exactly the evidence an
assessor expects, so on 2026-11-07 the owner changed the scope:

- **Sanitizer runs, fuzzing, branch coverage and a second compiler (Clang) are now
  allowed, and they block pull requests** as described below.
- On 2026-11-08, for the cybersecurity work, the owner also allowed **static
  analysis** (V9 below).
- Integration, end-to-end and benchmark checks are still out of scope unless the owner
  decides otherwise.
- The checks are build and CI work, so AI agents may set them up (see `AGENTS.md`).

## 2. Verification methods

| # | Method | What it shows | Runs on | Blocks a PR? | Status |
| --- | --- | --- | --- | --- | --- |
| V1 | GoogleTest unit tests, exceptions OFF and ON, RTTI OFF; on Linux x86-64 also in `Release` with the packaging flags (#130) and with `ADAPTIVE_JSON5_EISEL_LEMIRE=OFF` (#158) | Each part behaves as specified, including errors and limit boundaries | Every PR, push to `main` and weekly; Linux x86-64 and ARM64, Windows MinGW | Yes | In place |
| V2 | Validation tests over pinned third-party fixtures (JSONTestSuite, json5-tests) | The grammar accepts and rejects what the specifications say | Every PR | Yes | In place |
| V2a | Optional schema component: pinned JSON-Schema-Test-Suite draft7 (`schema-conformance` workflow, QM, outside the ASIL scope) | The schema component gives the official Draft-07 verdicts | Every PR | **Yes**, both jobs (owner decision 2026-11-28, #187) | Added in #53 |
| V3 | Formatting check (clang-format 23.1.6) and SPDX header check | Code layout follows the style guide; every source file names its license | Every PR | Yes | In place |
| V4 | **Sanitizer runs:** the existing unit and validation tests rebuilt with AddressSanitizer and UndefinedBehaviorSanitizer (Clang also `local-bounds`), libstdc++ assertions (`_GLIBCXX_ASSERTIONS`: bounds-checked `std::array`, `std::string_view` and `std::vector` indexing, including overruns inside one object) and `std::vector` capacity annotations; at run time ASan also detects use after return, out-of-bounds string-function reads and static-initialization-order errors | No out-of-bounds access, use after free or undefined behaviour on any tested path (SSR-01, SSR-08) | Every PR | **Yes**, like the unit tests | In place (#132, `sanitizers` workflow) |
| V5 | **Fuzzing:** a libFuzzer harness that feeds random and mutated input through parsing, value access, conversions and error formatting | No crash, hang or memory error on input nobody thought of (SSR-01, SSR-02, SSR-08) | Every PR for a fixed time (about 5 to 10 minutes); a longer run weekly | **Yes**, but only when it finds a crash, timeout or out-of-memory | In place (#132, `fuzz` workflow) |
| V6 | **Branch coverage**, measured with GCC, gcov and gcovr | Every branch in the parser library was taken both ways by the tests | Every PR | **Yes** (required check since 2026-12-30, #220) | In place: the `unit-test-coverage` workflow runs `tools/coverage.py --fail-under 90 --parser-branches` with GCC 14 and gcovr 8.6 on every PR, which fails below 90 % overall line, function or branch coverage and on any parser branch that is neither covered nor justified with an Approved entry (#220) |
| V7 | **MC/DC**, measured with GCC 14 and gcovr | Each condition in a decision was shown to change the outcome on its own | Every PR | No, reported as extra evidence | Planned |
| V8 | **Second compiler:** build and run all unit and validation tests with Clang | Results do not depend on one compiler; guards against a single faulty or compromised compiler (see [tool confidence](tool-confidence.md)) | Every PR | **Yes** | In place (#141, `compiler-diversity` workflow; required check) |
| V9 | **Static analysis:** clang-tidy (including CERT C++ checks) and CodeQL with its security queries and the MISRA C++:2023 query pack | Code patterns that lead to defects or vulnerabilities, and coding-standard violations | Every PR | **Yes**, for new findings; existing findings are tracked as a backlog | In place (#146): CodeQL security queries and the MISRA C++:2023 pack (pinned 2.63.0) in `misra-cpp`, which fails on any result not justified in the source; clang-tidy 23.1.6 in the `clang-tidy` workflow, which fails on findings not in `tools/clang-tidy-baseline.json` (empty: every existing finding was fixed or suppressed with a CT record). Both run on every PR, push to `main` and weekly. |
| V10 | **Requirements traceability report** (`tools/traceability.py`) over the [registry](../requirements-registry.json) and JUnit results from the four V8 configurations, in its own `requirements-traceability` workflow | Which requirements are mapped to existing code and declared tests, and whose mapped tests all passed in the four V8 configurations; stale links and gaps. A report of evidence, not a verification method of its own and not Verified status | Every PR and push to `main` | No, informative | Implemented in #163 |
| V11 | **Tool checks** (`tools` workflow): all Python units under `tools/tests` (packaging, import, coverage version check, parent-project probe, analyzers) and a byte-for-byte regeneration of the three generated tables | The tools that build, package or generate production code behave as specified (see [tool confidence](tool-confidence.md)) | Every PR, push to `main` and weekly | **Yes** (owner decision 2026-11-28, #130) | In place |
| V12 | **GoogleTest self-check** (`gtest-self-check` workflow, `tools/gtest_self_check.py`): a test-only executable whose two deliberate cases must be reported as failed, run directly and through CTest, exceptions OFF and ON | The test framework and the CI wiring report a failing test as failed (TD1 for GoogleTest in the [tool confidence](tool-confidence.md) evaluation) | Every PR, push to `main` and weekly | Once added to the required checks of `main` | In place (#142) |
| V13 | **gcov/gcovr self-check** (`tools/coverage_self_check.py`, first step of the coverage job and its own `coverage-self-check` workflow): GCC 14 and gcovr 8.6 report a reference file with hand-derived line, function, branch and MC/DC condition coverage | The coverage chain behind V6 and V7 reports known coverage exactly (TD1 for gcov and gcovr in the [tool confidence](tool-confidence.md) evaluation) | Every PR, push to `main` and weekly | Once added to the required checks of `main`; inside the coverage job it already stops the report | In place (#143) |

A proposal to compile each test configuration once and share the build between these checks is described in [CI build sharing](../ci-build-sharing-proposal.md) (Proposed, not adopted).

Unit tests are the main method. V4 to V8 run the **same** tests or the same code in
different ways, so a defect has several independent chances to show up.

## 3. Structural coverage

### 3.1 What is required

ISO 26262-6 recommends structural coverage at the unit level according to the ASIL.
For ASIL B, branch coverage is highly recommended. MC/DC is highly recommended
only at ASIL D. The library is developed at ASIL B(D), so:

- **Branch coverage** is the required measure. The target is **full branch coverage**
  of the parser library, reached in M4 (#220): every parser branch is covered by a unit
  or has an Approved justification. By the owner's decision of 2026-12-30 the coverage
  job is a required check. It fails on a parser branch that is neither covered nor
  justified, and below 90 % line, function or branch coverage of the whole report
  (`--fail-under 90`).
- **MC/DC** is measured and reported, but does not block. It is extra evidence that
  strengthens the argument, especially for integrators who reuse the library in an
  ASIL D context without decomposition.
- **Justification of uncovered code** (#220, M4): every parser branch that no unit can
  reach has a written reason in `tools/coverage-justifications.json`, keyed by file,
  source line text, occurrence and gcovr branch index, with the number of template copies
  of the line that leave the branch uncovered, so a copy that loses coverage fails. `tools/coverage.py
  --parser-branches` fails on an uncovered parser branch without an entry, on an entry
  that is still Proposed, and on a stale or duplicate entry. Only the owner sets an entry
  to Approved. A reachable branch gets a unit test, never an entry.

The review run at 0.2.0 measured 95.7 % lines, 98.5 % functions and 90.0 % branches.

### 3.2 How coverage is measured

The tools split the work like this:

- **GoogleTest only runs the tests.** It does not measure coverage.
- **The compiler measures.** Building with `--coverage` makes GCC add counters to the
  compiled code. Running the tests fills the counters, and **gcov** reads them.
- **gcovr** (version 8.6) collects the gcov data and produces the line, branch and
  condition reports. `tools/coverage.py` checks the installed version and stops with
  an error on any other release; the coverage workflow installs exactly that version
  (#158, checked by `tools/tests/test_coverage.py`).
- **MC/DC** comes from the same chain. GCC 14 added the option `-fcondition-coverage`,
  which records masking MC/DC, and gcovr reports it as condition coverage. The
  current CI uses GCC 13, so the coverage job needs GCC 14 or later. The unit tests
  themselves do not change.

## 4. Evidence per release

For each release, the following is recorded with the release tag:

- the CI results of V1 to V8 for the release commit;
- the coverage reports (branch, and MC/DC as information);
- which configurations the evidence covers: compilers, build types (Debug or
  Release), exception modes, and that the tests ran on host machines only, not on a
  target device.

Evidence covers only the configurations that were actually tested. The release
packages are built as `Release`; since #130 the `unit-tests` workflow also runs the
units in a `Release` build with the packaging flags, in both exception modes, so the
shipped configuration is tested. Releases 0.2.0 and 0.2.1 predate that leg and have
`Debug` evidence only. The configurations of each release are recorded in the
[evidence scope table](../conformance.md#evidence-scope-per-release).

## 5. Out of scope

- **Target testing.** Tests run on host machines. Running the library on the
  integrator's target hardware, with the integrator's compiler and options, is the
  integrator's job.
- **Integration testing** with the integrator's software, including the E2E check
  required by A-08, is the integrator's job.

## Issue #128 local verification evidence (2026-11-16)

[P030](../../core/docs/requirements-json5-implementation-order.md#p030--owned-valuecontainer-model)
records the exact tested production revision, test-only migration, configurations
and results: 2,663 host units in each exception mode, 921 validation cases and
formatting of 269 C++ files. This covers tagged-index rejection and the compact
private-link/cycle-check follow-up; it is local Windows evidence only.

The affected contracts are SSR-01/CSR-01 (robust access), SSR-02/CSR-02
(token allocation and budget), SSR-03/CSR-03 (explicit access failures and the
mutation boundary), SSR-08/CSR-05 (bounds), and SSR-05 (caller storage without
shared identity counters). A-05/A-09 storage ownership and A-06 error handling
remain integrator obligations; no safety or cybersecurity assumption is relaxed.
Foreign-index detection applies only during valid handle lifetimes, including
moves; it does not detect every stale handle after token reuse. Private links
remain bounds-checked and damaged links report invariant failures.

No PR/check runs were available for the tested production commit. Planned V4,
V5, V8 and V9 checks and independent reviews remain outstanding; this evidence
does not promote any SSR/CSR or safety/cybersecurity case to verified/approved.

> **Later status (#156):** V4, V5, V8 and V9 have since been implemented (#132, #141,
> #146) and run as required checks on every change, so these units now run under them.
> Independent review is still outstanding.

## Issue #141 compiler-diversity evidence

The [compiler-diversity PR run](https://github.com/Romanr92/Adaptive_JSON5/actions/runs/43890049540)
for commit `af6c27ed70046a8d2f9755c3227eede28320ca35` passed the GCC 13 and
Clang 18 matrix on Ubuntu 24.04, including units and validation in both exception
modes with RTTI OFF. Compiler versions, configuration and test results are
uploaded as workflow artifacts. This is host CI evidence, not target evidence
or approval of any Draft SSR/CSR.

Required-check activation on `main` and the one-time deliberate-failure check
remain outstanding. Release evidence must retain the compiler-version and test
artifacts for the release commit beyond their Actions retention period.
