# Safety Manual for integrators

| Item | Value |
| --- | --- |
| Work product | Safety manual and assumptions of use for a SEooC (ISO 26262-10, clause 9) |
| Library | Adaptive_JSON5, parser library `AdaptiveJSON5::parser` |
| Issue | [#138](https://github.com/Romanr92/Adaptive_JSON5/issues/138) |
| Status | Draft, not reviewed and **not independently confirmed** (see C-4.3) |

> **⚠️ Developed by one developer with AI support. No independent confirmation review or
> assessment has been done.** ASIL B(D) is a design target, not an achieved level. An AI
> review is not an independent review. Before relying on this library, have it reviewed
> by a qualified human in your own project (see C-4.3 and the
> [development setup and its limits](safety-plan.md#development-setup-and-its-limits)).

This manual is for teams that want to use Adaptive_JSON5 in a safety-related
function. It can be read on its own: every item below is one short line that you
tick off for your project. Each line links to where the item is explained in detail.

**No compliance, certification or "verified" status is claimed.** The library is
developed with ISO 26262 in mind, as a Safety Element out of Context (SEooC). Your
project decides whether it can rely on it.

## How to use this checklist

1. Go through every item and decide for your project: **met**, **not met**, or
   **not applicable** (with a reason).
2. Any item that is **not met** means you cannot rely on the library's safety argument
   for that point. You need your own analysis or measure instead.
3. Keep the filled-in checklist with your own safety case.

---

## 1. Scope

- [ ] **C-1.1** Only the parser library `AdaptiveJSON5::parser` is in safety scope, at
  **ASIL B(D)** as one part of an ASIL D decomposition.
  → [SEooC assumptions, scope](seooc-assumptions.md#scope-of-these-assumptions)
- [ ] **C-1.2** The hosted add-on `AdaptiveJSON5::hosted` is **QM only** and is not used
  in your safety-related build (`ADAPTIVE_JSON5_BUILD_HOSTED=OFF`).
  → [A-05](seooc-assumptions.md#a-05-memory-no-heap-and-which-library-is-which)
- [ ] **C-1.3** You do not rely on a serializer. Serialization is not covered yet.
  → [SEooC assumptions, scope](seooc-assumptions.md#scope-of-these-assumptions)
- [ ] **C-1.4** Your HARA and technical safety concept confirm that ASIL B(D) for this
  library fits your item.
  → [Safety plan, tailoring](safety-plan.md#2-tailoring)

## 2. Assumptions of use

- [ ] **C-2.1 Platform.** Your target, compiler and build settings match a configuration
  you have verified, and you have checked stack use and execution time against your
  budget.
  → [A-01](seooc-assumptions.md#a-01-target-platforms)
- [ ] **C-2.1a Character set.** Your compiler uses an ASCII-compatible execution
  character set (the default for GCC, Clang and MSVC; not EBCDIC).
  → [A-10](seooc-assumptions.md#a-10-the-compiler-uses-an-ascii-compatible-execution-character-set)
- [ ] **C-2.2 Threads. ⚠️ BRING YOUR OWN MUTEX!** Each document, its buffer and every
  value, view or iterator from it is used by only one thread or task at a time. If
  anything is shared, **you** protect all access with your own mutex, not just single calls.
  → [A-02](seooc-assumptions.md#a-02-concurrency-one-thread-per-document)
- [ ] **C-2.3 Untrusted input.** You treat a successful parse as "syntactically valid",
  not as "correct data".
  → [A-03](seooc-assumptions.md#a-03-all-input-is-untrusted)
- [ ] **C-2.4 Limits.** You chose every value in `resource_limits` for your use case and
  did not rely on the defaults.
  → [A-04](seooc-assumptions.md#a-04-the-integrator-sets-the-resource-limits)
- [ ] **C-2.5 No heap.** You link only `AdaptiveJSON5::parser`, and any memory functions
  you supply (`storage_callbacks`) use storage reserved in advance, never the heap.
  → [A-05](seooc-assumptions.md#a-05-memory-no-heap-and-which-library-is-which)
- [ ] **C-2.6 Results.** You check every result the library returns, and on any error you
  reject the whole document and use your own safe reaction.
  → [A-06](seooc-assumptions.md#a-06-every-result-is-checked-and-any-error-rejects-the-whole-document)
- [ ] **C-2.7 Hardware and interference.** Your hardware and safety mechanisms handle
  random hardware faults, and you provide freedom from interference (memory
  protection, partitions, timing supervision) where other software runs alongside.
  → [A-07](seooc-assumptions.md#a-07-hardware-faults-and-freedom-from-interference)
- [ ] **C-2.8 Decomposition.** You provide the second, independent ASIL B(D) part:
  end-to-end protection on every message plus plausibility checks on the values you
  use. That part does not use this library or code shared with it.
  → [A-08](seooc-assumptions.md#a-08-decomposition-the-integrator-provides-an-independent-e2e-check)

## 3. Obligations from the safety analysis

- [ ] **C-3.1** The input stays unchanged while it is being parsed.
  → [FMEA IN-04](software-safety-analysis.md#input)
- [ ] **C-3.2** If staying in your fallback for a long time is dangerous for your
  function, you handle it, for example with a timeout into a safe state.
  → [FMEA LX-03](software-safety-analysis.md#lexer-and-unicode-handling)
- [ ] **C-3.3** You never modify a parsed document. The document mutators
  (`make_*`, `append_*`, `set_source_span`, `set_root` and similar) are not part of the
  public API (ADR 0007); do not reach them through the internal `detail` facilities or
  private headers.
  → [FMEA VM-06](software-safety-analysis.md#value-model-and-conversions)
- [ ] **C-3.4** You never use a moved-from document.
  → [FMEA AP-02](software-safety-analysis.md#public-api)
- [ ] **C-3.5** A document's buffer stays alive and reserved until the document is
  destroyed.
  → [FMEA AP-03](software-safety-analysis.md#public-api)
- [ ] **C-3.6** Every document has its own buffer, and the input does not overlap it.
  → [DFA-01](software-safety-analysis.md#2-dependent-failure-analysis)
- [ ] **C-3.7** You size `max_diagnostics` so that expected warnings do not make valid
  input fail.
  → [FMEA DG-03](software-safety-analysis.md#diagnostics)
- [ ] **C-3.8** You release accounted memory only through `owned_block`, never by calling
  the `accounted_storage` callbacks yourself, and you check `faulted()` after releasing a
  document. If it is true, you discard that accounting object and its documents.
  → [A-09](seooc-assumptions.md#a-09-accounted-memory-is-released-only-through-its-owners),
  [FMEA ME-03](software-safety-analysis.md#memory)
- [ ] **C-3.9** You treat `internal_error` as a library fault, never as bad input: you
  reject the document and do not retry with the same objects.
  → [FMEA PA-02, DG-01](software-safety-analysis.md#parser)

## 4. Your own work

- [ ] **C-4.1 Compiler and tools.** You evaluate confidence in your own compiler, build
  options and toolchain. The library's evaluation covers only the configurations
  tested in its own CI.
  → [Tool confidence, compilers](tool-confidence.md#3-compilers), [DFA-03](software-safety-analysis.md#2-dependent-failure-analysis)
- [ ] **C-4.2 Target testing.** You run the library's tests, or your own, on your target
  with your compiler and options. The library's evidence comes from host machines only.
  → [Verification strategy, out of scope](verification-strategy.md#5-out-of-scope)
- [ ] **C-4.3 Independent reviewer. For now, you provide one.** The library's safety
  documents have not been independently confirmed. Until that changes, you do the
  confirmation reviews in your own project before relying on them.
  → [Safety plan, roles](safety-plan.md#1-roles)
- [ ] **C-4.4 Release.** You use a tagged release, and the safety documents of that same
  tag.
  → [Safety plan, change management](safety-plan.md#configuration-and-change-management)

## 5. Known limits and open issues

At the time of writing, these are known and tracked. Check their state for the
release you use.

| Topic | Effect for you | Tracked in |
| --- | --- | --- |
| The plain `as_double()` / `as_float()` still use document storage for numbers that need scratch (LOG-02; LOG-01 and LOG-11 fixed in #124) | Concurrent reads of one document are not safe without `as_double(scratch)` / `as_float(scratch)`; C-2.2 applies | By design: ADR 0005 decision 5 |
| `at(i)` loops are quadratic in array size | Long run times when every element is read with `at(i)`; use `children()` | By design; `children()` added in #154 |
| ARC-03 supported mutation surface removed; internal facilities remain unsupported | C-3.3 still applies. The checks run in the required CI on every change; independent review is outstanding, as for every safety document (C-4.3) | #128; ADR 0007 |
| A wrong release size among several outstanding blocks is detected only when it exceeds what the other blocks can hold (ME-03, after #125) | The byte counter can be too low by the difference; C-3.8 applies | A-09 |
| Stack use is measured on the host compiler only | Worst-case stack per public entry point is recorded for the Linux x86-64 release compiler, without your storage callbacks; check it with your compiler and options (C-2.1, C-4.2) | [Embedded integration](../embedded.md#stack-usage), #136 |
| Parser branches that no unit can reach are justified, not covered | Each such branch has a written reason in `tools/coverage-justifications.json`; the coverage job, a required check since 2026-12-30, fails on any other uncovered parser branch | [Verification strategy, section 3.1](verification-strategy.md#31-what-is-required), #220 |

The known anomalies of each release, with workarounds, are listed in
[`CHANGELOG.md`](../../CHANGELOG.md). Sanitizer, fuzz and Clang checks (#132, #141),
listed here as missing in earlier versions of this manual, now run on every pull
request as merge requirements.

## 6. Where to find everything

All safety documents are in [`docs/ISO26262-safety/`](.) in the repository, at the tag
of your release: the [safety plan](safety-plan.md), [SEooC assumptions](seooc-assumptions.md),
[software safety requirements](../requirements.md#k-software-safety-requirements-iso-26262),
[software safety analysis](software-safety-analysis.md), [coding guidelines](coding-guidelines.md),
[verification strategy](verification-strategy.md), [tool confidence](tool-confidence.md)
and [traceability](traceability.md). This manual is checked against them in every
milestone safety review.
