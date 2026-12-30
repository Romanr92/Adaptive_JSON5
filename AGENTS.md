# AI agent guidelines

## Source of truth

Read `README.md`, `docs/requirements.md`, `docs/traceability.md` and the relevant
ADR/skill before requirement, design or unit-test work. Use active J5 contracts,
their status, dependencies and documented deviations. The proposal in
`core/docs/requirements-proposal-json5-parser-repository.md` is preserved Draft source material; later user
instructions and the adapted requirements supersede conflicting proposal text.
Do not silently change a requirement or invent implementation evidence.

## Authorized work and constraints

AI agents can change build setup, documentation and unit tests, not production
code. This covers CMake, GoogleTest units, documentation, requirements and
repository/issue organization. **Do not create or modify production C++
implementation or public C++ headers.** Production code is written by Romanr92.

Test-only C++ under top-level `tests/`, `core/tests/` and, for the host CLI, `cli/test/`
(owner decision 2026-11-25, #57) is permitted. Internal
component units belong in `core/tests/`; public-header/API and whole-library
behavior units using only public interfaces belong in top-level `tests/`.
Both remain GoogleTest unit tests under the existing quality scope. Do not
disguise production logic as test helpers or generated code to bypass the
restriction, and never include `core/tests/` in production source lists.

- Prepare or edit CMake, GoogleTest units, formatting, documentation, requirements,
  ADRs, repository skills and the authorized issue backlog.
- When asked to implement or fix production C++, explain the approach and guide
  the developer. Test failures do not authorize an agent to fix production files.
- Design the core as a generic C++17 library for compatible hosted projects and
  embedded devices after compilation into a compatible project. The core is
  OS-agnostic; MICROSAR is only an example, not a required vendor port. Read `docs/embedded.md` and J5-101 for runtime/storage boundaries.
- Do not require WSL, AdaptivePi, an OS service, SDK, Node.js, VS Code or host test
  dependencies in the parser. Schema, CLI, editor and examples remain optional.
- The automated quality checks are unit tests, validation tests, formatting and,
  by the owner's decision of 2026-11-07 for the ISO 26262 work (#138), sanitizer
  runs, fuzzing, branch coverage and a second compiler (Clang). See
  `docs/ISO26262-safety/verification-strategy.md`. Validation tests are GoogleTest
  cases over the pinned third-party fixtures in `tests/validation`, built only by
  `ADAPTIVE_JSON5_BUILD_VALIDATION_TESTS` and run as a separate pull-request gate.
  Sanitizer runs rebuild the existing tests with AddressSanitizer and
  UndefinedBehaviorSanitizer. Fuzzing runs a test-only libFuzzer harness under
  `tests/` for a fixed time on every pull request and blocks only on a crash,
  timeout or out-of-memory, with a longer weekly run. Branch coverage is measured
  on every pull request, and by the owner's decision of 2026-12-30 (#220) the coverage
  job is a merge requirement: it fails below 90% line, function or branch coverage of the
  whole library; MC/DC is measured with GCC 14 and reported without blocking. For #220,
  `tools/coverage.py --parser-branches` fails on any uncovered parser branch that has no
  Approved entry in `tools/coverage-justifications.json`. Add a unit for a reachable
  branch; propose an entry (status Proposed) only for an unreachable one, with its
  reason. Only the owner sets Approved; never add or approve an entry to make the
  check pass. By the
  owner's decision of 2026-11-08 for the ISO/SAE 21434 work (#139), static analysis
  is also allowed: clang-tidy and CodeQL, including the MISRA C++:2023 query pack,
  blocking new findings (#146). These are build, CI and test-code work, so agents may
  implement them. Do not add integration, end-to-end or benchmark gates unless the
  user changes this scope. As a user-approved exception, the non-blocking `examples`
  workflow builds the programs in `examples/` and checks their output; it is not a
  merge requirement. Likewise, the informative `requirements-traceability` workflow (#163) checks
  `docs/requirements-registry.json` and reports requirement → code → tests → result;
  it is not a merge requirement. Edit the registry, not the generated tables in
  `docs/traceability.md`, and run `python tools/traceability.py --write-docs`.
  Also user-approved (#136, 2026-12-12), the informative `stack-usage` workflow measures
  the worst-case stack per public entry point (`tools/stack_usage.py`) on every pull request
  and publishes it as README badges after each merge; it is not a merge requirement.
  Also user-approved (#127), the informative `complexity-report` workflow lists
  production functions above the complexity limits of
  `core/docs/design-coding-style.md`; it is not a merge requirement.
  Also user-approved (#53, 2026-11-24), the `schema-conformance` workflow runs the
  pinned official JSON-Schema-Test-Suite (draft7) against the optional schema component
  on every pull request; by the owner's decision of 2026-11-28 (#187) both of its jobs
  (exceptions OFF and ON, the whole suite) are a merge requirement. The validation-test
  job excludes its `schema_validation_tests` label, and its cases run in eight GoogleTest
  shards (`adaptive_json5_add_sharded_unit`) instead of one process each.
  Also user-approved (#57, 2026-11-26), the informative `cli` workflow builds
  `adaptive_json5_examples` and runs it on known example files (`ctest -L cli_smoke`),
  comparing exit codes and output with `cli/test/expected`; it is not a merge requirement
  until the owner makes it one, and the `examples` workflow excludes its label.
  By the owner's decision of 2026-11-28 (#130), the `tools` workflow is a merge requirement:
  it runs all Python units under `tools/tests` (packaging, import, parent-project probe,
  analyzers) and regenerates the three generated tables byte for byte. The `unit-tests`
  workflow also runs a `Release` leg with the packaging flags. The merge-check workflows
  also run on push to `main` and weekly.
  Agreed with the owner for #142 (tool confidence TD1), the `gtest-self-check` workflow
  builds `tests/self_check`, whose two cases are **meant to fail**, and passes only when
  GoogleTest and CTest report them as failed (`tools/gtest_self_check.py`). The option
  `ADAPTIVE_JSON5_BUILD_GTEST_SELF_CHECK` stays OFF in every other build; never "fix"
  those cases or add them to a normal suite.
  Likewise for #143, `tools/coverage_self_check.py` checks that GCC 14 and gcovr 8.6 report
  the hand-derived coverage of `tests/coverage_self_check/reference.cpp` exactly, as the
  first step of the coverage job and in its own `coverage-self-check` workflow. That file
  is never built by CMake or counted in the library's coverage; when it changes, derive
  the expected values again by hand instead of copying them from a report.
  For #146, the `clang-tidy` workflow and the end of the `misra-cpp` workflow run
  `tools/static_analysis_gate.py`: CodeQL fails on any result not justified in the source,
  clang-tidy on any finding not in `tools/clang-tidy-baseline.json`. Never add findings to
  that baseline to make a check pass; a new finding is fixed by Romanr92 or justified as a
  deviation for the owner's approval. Shrinking the baseline after fixes is allowed.
- Run applicable GoogleTest units with exceptions OFF and RTTI OFF. Pull requests
  must pass all host unit-test jobs (Debug and Release), validation-test jobs, the
  schema-conformance jobs, formatting, the `tools` job, the sanitizer and fuzz jobs, the
  Clang job, the static-analysis jobs and the coverage job before merging into main.
- Preserve Apache-2.0 and the notices/immutable versions of incorporated material.
- Keep requirement review, implementation, test existence and executed results
  distinct. The initial build-setting units do not verify a parser or embedded runtime.

## Repository skills

Follow [ADR 0002: source layout](core/docs/adr-0002-public-private-source-layout.md)
for all new work and guidance: `includes/` contains supported public headers,
`core/includes/` contains private headers, and `.cpp` files under `core/src/` hold
substantial non-template implementations. Group files by topic. Internal units
live in `core/tests/`; public-interface/library units stay in top-level `tests/`
without private include access.
Guidance must follow the compiled architecture: read the corresponding header,
implementation and CMake source list; present declaration/source pairs when a
change needs both. Do not present substantial ordinary implementations as
header-only code for convenience. Templates and required compile-time definitions
remain legitimate header definitions. See the requirement guidance skill for
translation units, linking and dependency boundaries.
Public headers must not depend on the private include tree. The legacy
`include/adaptive_json5/` tree has been migrated; do not recreate it or a parallel
header-only implementation. Future production moves/splits follow the normal
restriction above.

For explanations, design guidance or review of a requirement, use
`.agents/skills/guide-requirement/SKILL.md`. For GoogleTest edits, use
`.agents/skills/write-unit-tests/SKILL.md`. Both are adapted from AdaptivePi (see
`NOTICE`); AdaptivePi's release approval, `ara::*` APIs, deployment and platform
policies do not apply here.

Use the adapted requirements and implementation sequence. Automated quality checks are
listed above. Keep generic/embedded parser dependencies separate
from optional schema, CLI, editor and consumer examples. Preserve Apache-2.0 and
record incorporated material's provenance. Do not mark planned functionality
implemented or verified without actual evidence.

The non-throwing error contract is mandatory: all library failures use explicit
result/error values in every supported compiler exception mode. Do not introduce
throwing error APIs or hidden exception-dependent recovery.

GoogleTest is acquired and built through CMake FetchContent for host unit tests
only. Keep the immutable revision and offline source override; tests-disabled
consumer builds must not acquire or link the host test framework.

For core parser work, follow the implementation sequence described in
[requirements](docs/requirements.md) (P001–P066, the official-specification order).

The P001–P066 parser and optional-component checklist is the documented baseline
and requires no user review or approval before implementation work. Follow official
source semantics and marked project additions. Record implementation and unit
evidence separately; AI agents still do not change production code.

## Safety and security impact in pull requests

The library is developed as an ISO 26262 Safety Element out of Context and as an
ISO/SAE 21434 component out of context; see `docs/ISO26262-safety/` and
`docs/ISO21434-cybersecurity/`. Whenever an agent creates or updates a pull request, it
must fill in the **Safety and security impact** section of
`.github/pull_request_template.md`, even when the change is documentation or tests only.
Check the change against the software safety requirements (SSR) in `docs/requirements.md`
section K, the cybersecurity requirements (CSR) in section L, the assumptions in
`docs/ISO26262-safety/seooc-assumptions.md` and those in
`docs/ISO21434-cybersecurity/cybersecurity-assumptions.md`. Either tick "does not
affect", or tick "does affect" and name each affected SSR, CSR or assumption ID and how
it is affected. Never leave the section empty or remove it. If the impact is unclear,
say so in the section and ask the owner instead of guessing. Answering the check is
not a safety or security approval; the owner decides.

## Current delivery and issue workflow

Follow [the delivery scope and issue tracking](core/docs/requirements-json5-implementation-order.md#delivery-scope-and-issue-tracking): retain full
schema P043–P055, minimal complete testing CLI P056–P059 and full advanced memory
accounting. Independently optional build flags do not remove those features from
this selected delivery scope. Editor/consumer acceptance remains in the backlog.
Reuse existing anchors, at most three active issues per subsystem. Verify current
assignment, comments, branch/PR and timeline activity before administrative closures;
redirect consolidated children and never imply implementation completion.

Romanr92 writes all production C++ and public headers. AI agents can change build
setup, documentation and unit tests, not production code. No separate per-issue documentation report, design narrative or
generic Documentation checkbox is required. Preserve essential public API,
ownership, errors, limits/defaults/accounting, cancellation, concurrency, provenance,
known deviations and brief usage contracts. Keep named tests and actual execution
results distinct from implementation and Draft/Verified status.
