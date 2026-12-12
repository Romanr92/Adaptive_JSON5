# Changelog

Release notes for every tagged release of Adaptive_JSON5, newest first. Each entry is
also the text of the GitHub release. Write new entries from the
[template](#release-notes-template) as part of the
[release checklist](docs/release-packages.md#release-checklist).

Known anomalies list what is known to be wrong or limited in that release and how
to work around it. They come from the known-limits tables of the
[safety manual](docs/ISO26262-safety/safety-manual.md#5-known-limits-and-open-issues)
and the
[cybersecurity manual](docs/ISO21434-cybersecurity/cybersecurity-manual.md). Check
the entry of the release you use.

## 0.2.2 — 2026-12-11

The first release with signed build provenance, SPDX SBOMs and checksums for every
package, and the first with packages since 0.1.0. There are no public API changes since
0.2.1. Two parser call sites now report a broken internal invariant as `internal_error`
instead of assuming it holds; no reachable behavior changes.

### Changes

- **Release and supply chain (#131):** fixed packaging (0.2.0 and 0.2.1 have no packages,
  because every package build failed a header-list check). Each archive has a signed
  build provenance attestation, an attested SPDX SBOM, `SHA256SUMS` inside the package
  and the exact toolchain versions. All CI actions are pinned to full commit SHAs, runner
  images are fixed, Python tools are hash-pinned, and Dependabot updates the actions.
- **Static analysis (#146):** clang-tidy 23.1.6 and CodeQL (security queries and the MISRA
  C++:2023 pack 2.63.0) block every new finding. All 131 existing clang-tidy findings are
  fixed or suppressed with a recorded reason (CT-001 to CT-004 in the
  [deviation register](docs/ISO26262-safety/deviation-register.md)).
- **Verification (#130, #158, #142, #143):** unit tests also run in a Release build with
  the packaging flags and with `ADAPTIVE_JSON5_EISEL_LEMIRE=OFF`. A new required `tools`
  job runs the tool tests and regenerates the generated tables byte for byte. Self-checks
  show that GoogleTest reports a failing test and that gcovr reports known coverage
  exactly. Merge checks also run on every push to `main` and weekly.
- **Coding standard (#137):** editions recorded (MISRA C++:2023 first edition), RAII
  rationale, three documented fail-fast exceptions, and the `pop()` result is checked.
- **Repository (#133):** SPDX license headers on every source file, LF line endings, and
  GoogleTest no longer changes a parent project's cache.

### Supported platforms and packages

| Platform | Archive |
| --- | --- |
| Linux x86-64, GCC 13 | `AdaptiveJSON5-0.2.2-linux-x86_64-gcc.tar.gz` |
| Linux aarch64, GCC 13 | `AdaptiveJSON5-0.2.2-linux-aarch64-gcc.tar.gz` |
| Windows x86-64, MinGW-w64 GCC (UCRT, not MSVC) | `AdaptiveJSON5-0.2.2-windows-x86_64-mingw-gcc.tar.gz` |
| AdaptivePi aarch64, Yocto 5.0.20 SDK | `AdaptiveJSON5-0.2.2-adaptivepi-aarch64-yocto5.0.20-sdk0.2.0-gcc.tar.gz` |

Each archive holds the static parser library, the public headers, a CMake package
(`find_package(AdaptiveJSON5 0.2.2 EXACT CONFIG REQUIRED)`), the README, the licenses and
`SHA256SUMS`. The hosted and schema components are not packaged; build them from source.

### Evidence

- CI: every required check passed on the release commit `5b6a0d3`.
- Evidence scope: host CI only. Debug and Release (Release on Linux x86-64), exceptions
  OFF and ON, RTTI OFF; see [conformance](docs/conformance.md#evidence-scope-per-release).
  One manual consumer smoke run of the AdaptivePi package on QEMU AArch64 is
  [recorded](docs/evidence/2026-12-12-adaptivepi-qemu-aarch64-smoke.md); there is no
  other target execution.
- Attestations: verify each archive as described in
  [release packages](docs/release-packages.md#verifying-a-release-package).

### Known anomalies

- **LOG-02, concurrent number reads.** The plain `json5_value::as_double()` and
  `as_float()` take temporary memory from the document's own storage for numbers that
  need scratch. Calling them at the same time from several threads on one document is a
  data race. Numbers that need no scratch, navigation and all other reads are safe.
  Workaround: give each thread its own scratch provider and call `as_double(scratch)` /
  `as_float(scratch)`, or read a document from one thread only (C-2.2). This is the
  documented design of [ADR 0005](docs/adr/0005-allocation-free-number-reads.md).
- **`at(i)` costs O(i).** `at(index)` walks from the first element, so reading every
  element of an array with an `at(i)` loop takes quadratic time, also for an
  attacker-sized array. Workaround: visit elements with `children()`, which is linear
  (#154).
- **ME-03, byte counter after a wrong release size.** `accounted_storage` keeps only
  totals. A release with the wrong size, among several outstanding blocks, is detected
  only when it is larger than the other blocks can hold, so the byte counter can be too
  low by the difference. This needs misuse: memory released directly instead of through
  its `owned_block`. Workaround: release accounted memory only through `owned_block`
  and check `faulted()` (assumption A-09, C-3.8).
- **C-3.3, internal mutation facilities.** Parsed documents are read-only. The internal
  document builder behind `detail::document_access` in the private headers is not a
  supported API (ADR 0007); never use it to modify a parsed document.

Fixed since 0.2.0, in 0.2.1 (#124): **LOG-01**, repeated `as_double()` reads used up a
caller buffer, and **LOG-11**, `member()` lookups were quadratic.

## 0.2.1 — 2026-11-28

No packages: every package build failed a header-list check (fixed in 0.2.2, #131).
Build from the `0.2.1` tag instead.

### Changes

- **Breaking:** `error` has accessors (`code()`, `byte_offset()`, …) instead of public
  fields; `export_utf8` takes `std::byte*` instead of `unsigned char*`; before 1.0, CMake
  accepts only the exact version (`find_package(AdaptiveJSON5 0.2.1 CONFIG)`).
- **New:** `as_float`, caller-scratch overloads, `value_view::find_member`, linear
  `children()` iteration, `limit_reason()`, `access_reason()`, `error_code::internal_error`,
  the storage fault state on `json5_document`, and opt-in secure mode.
- Allocation-free number reads and linear member lookup (#124, fixes LOG-01 and LOG-11).
- Document mutators moved out of the public API (#128, ADR 0007).
- The optional JSON Schema Draft-07 component (P043–P055) and the minimal testing CLI
  (P056–P059).
- First ISO 26262 safety and ISO/SAE 21434 cybersecurity baselines; GCC and Clang CI,
  sanitizers and fuzzing.

### Known anomalies

LOG-02, `at(i)`, ME-03 and C-3.3 as listed for 0.2.2.

## 0.2.0 — 2026-11-05

No packages: every package build failed (fixed in 0.2.2, #131). Build from the `0.2.0`
tag instead.

### Changes

Numeric operations and diagnostics (P038–P041), strict JSON mode (P042), readable parse
errors with line and column, the one-call hosted parse with owned default storage, the
simple API (ADR 0004) and the README quick start.

### Known anomalies

- **LOG-01:** repeated `as_double()` reads use up a caller buffer, so later reads of
  valid numbers fail. Fixed in 0.2.1 (#124).
- **LOG-02:** concurrent `as_double()` reads of one document are a data race. Use one
  thread per document.
- **LOG-11:** `member()` lookups are quadratic in the number of members. Fixed in 0.2.1
  (#124).

## 0.1.0 — 2026-10-19

Milestone 1. Packages with `.sha256` files and build manifests, without attestations or
SBOMs.

## Release notes template

Copy this block for a new release, fill in every section, and paste the same text into
the GitHub release. Write "none" rather than leaving a section out.

```markdown
## X.Y.Z — YYYY-MM-DD

One or two sentences: what this release is for, and whether the public API changed.

### Changes

- **Breaking:** … (or "none")
- **New:** …
- **Fixed:** … (issue numbers)

### Supported platforms and packages

| Platform | Archive |
| --- | --- |
| … | `AdaptiveJSON5-X.Y.Z-<profile>.tar.gz` |

### Evidence

- CI: required checks on the release commit `<sha>`.
- Evidence scope: the row for X.Y.Z in docs/conformance.md#evidence-scope-per-release.
- Attestations: `gh attestation verify <archive> --repo Romanr92/Adaptive_JSON5`, as in
  docs/release-packages.md#verifying-a-release-package.

### Known anomalies

- **ID, short title.** What goes wrong, when, and the workaround. Take every open row
  from the known-limits tables of the safety and cybersecurity manuals.
- Fixed since the previous release: …
```
