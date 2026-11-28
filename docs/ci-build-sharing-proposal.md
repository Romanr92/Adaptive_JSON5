# Proposal: compile each test configuration once in CI

Status: **Proposed** (2026-11-28). Not adopted; the owner decides whether and when to do it.
Nothing in the current CI depends on this document.

## Summary

Today several pull-request jobs compile exactly the same unit and validation tests with
the same compiler and flags, then each runs a part of them. On one pull request the unit
tests are compiled **23 times** and the validation tests **14 times**. This proposal
compiles each distinct configuration **once**, keeps the result as a workflow artifact,
and lets the other jobs download it and only run tests. Every check that exists today
keeps its name, its configuration and its tests; only the duplicate compilations go away.

Expected effect: unit-test compilations 23 → 17, validation-test compilations 14 → 6,
about 40 to 50 runner-minutes less per pull request, fewer queued jobs and faster results.

## 1. Current state

Measured on the CI run of PR #188 (2026-11-28), before the draft7 suite was sharded. All
jobs build Debug, C++17, RTTI OFF.

| # | Check (job name) | Workflow | Compiler | Exceptions | Schema | Compiles | Runs | Time |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 1 | `unit-tests`, parser-only steps | unit-tests | GCC 13 | OFF, ON | OFF | units ×2 | units | 392 s for the whole job |
| 2 | `unit-tests`, schema steps | unit-tests | GCC 13 | OFF, ON | ON | units ×2 | units | 204 s of the 392 s |
| 3 | `GCC units (linux-aarch64)` | unit-tests | GCC 13, ARM64 | OFF, ON | OFF, ON | units ×4 | units | 374 s |
| 4 | `GCC units (windows-mingw)` | unit-tests | MinGW GCC | OFF, ON | OFF, ON | units ×4 | units | — |
| 5 | `compiler-tests (g++-13 / clang++-18, OFF / ON)` | compiler-diversity | GCC 13, Clang 18 | OFF, ON | ON | units + validation + library ×4 | everything | 314–413 s (Clang) |
| 6 | `test evidence (g++-13 / clang++-18, OFF / ON)` | requirements-traceability | same as 5 | same as 5 | ON | **identical to 5** ×4 | everything, JUnit kept | 330–573 s |
| 7 | `Official JSON & JSON5 Validation Tests (OFF / ON)` | validation-tests | GCC 13 | OFF, ON | ON (default) | validation ×2 | validation without draft7 | 32–55 s |
| 8 | `JSON Schema Draft-07 Test Suite (OFF / ON)` | schema-conformance | GCC 13 | OFF, ON | ON | draft7 runner ×2 | draft7 suite | 232–397 s |
| 9 | `sanitizers (OFF / ON)` | sanitizers | Clang 18 + ASan/UBSan | OFF, ON | ON | units + validation ×2 | everything | 364–489 s |
| 10 | `Unit test coverage report (GCC)` | unit-test-coverage | GCC 14 + coverage | OFF | ON | units ×1 | units + gcovr | 493 s |
| 11 | `fuzz (OFF / ON)` | fuzz | Clang 18 libFuzzer | OFF, ON | ON | fuzz targets | fuzzing | 656–660 s |
| 12 | `MISRA C++ 2023 (Clang)` | misra-cpp | Clang 18 under CodeQL | OFF | ON | library + CLI | CodeQL | 266 s |
| 13 | `CLI smoke tests`, `examples` | cli, examples | GCC 13 | OFF | ON/OFF | library + CLI / examples | smoke and example runs | 13–35 s |
| 14 | `formatting`, `complexity report`, `Requirements traceability report` | — | — | — | — | nothing | scripts | 17–30 s |

The duplicates:

- **6 = 5.** `test evidence` builds and runs exactly the `compiler-tests` configurations;
  only its JUnit files are used, by the traceability report.
- **2 ⊂ 5.** The schema-enabled `unit-tests` steps are the GCC 13 `compiler-tests` builds
  without validation.
- **7 ⊂ 5 and 8 ⊂ 5.** The validation and draft7 jobs compile the validation tests again
  with GCC 13; the GCC 13 `compiler-tests` builds contain the same executables.

Not duplicates, because their compilation differs on purpose: 1 (no schema code, J5-068),
3 and 4 (other CPU and OS), 9 (sanitizer instrumentation), 10 (coverage instrumentation,
GCC 14), 11 (libFuzzer), 12 (CodeQL must observe every compile), 13 (other targets).

## 2. Why

- **Feedback time.** The free plan runs at most 20 jobs at the same time. A pull request
  starts about 35 jobs, so some wait for a runner before they start. Fewer and shorter
  jobs mean less waiting.
- **Less work for the same evidence.** About 40 to 50 runner-minutes per pull request are
  spent compiling code that another job already compiled.
- **One binary per configuration.** Every check of a configuration tests the same
  executables, so a result cannot differ because of two separate builds.
- **Cost.** The repository is public, and GitHub does not charge public repositories for
  standard hosted runners. The change does not save money today; it would if the
  repository became private (minutes are billed then, Windows at a higher rate).

## 3. Goals and non-goals

Goals:

- Compile each distinct configuration once per pull request.
- Keep every check name, so branch protection does not change.
- Keep every configuration, compiler, flag and test that runs today.
- Keep the JUnit evidence for the traceability report.

Non-goals:

- No fewer configurations, platforms or tests.
- No change to the instrumented builds (sanitizers, coverage, fuzz) or to MISRA.
- No cached objects between pull requests (see ccache under alternatives).

## 4. Proposed design

### 4.1 One test workflow

The `unit-tests`, `compiler-diversity`, `validation-tests`, `schema-conformance` and
`requirements-traceability` workflows become one workflow (for example `tests.yml`). A
required check is matched by its **job name**, so every job keeps its current `name:`.
The instrumented and special workflows (sanitizers, coverage, fuzz, MISRA, CLI,
examples, formatting, complexity) stay as they are.

### 4.2 Jobs

```
compiler-tests (g++-13, OFF)  ─┐  build units + validation + library, run everything,
compiler-tests (g++-13, ON)   ─┤  upload the build as an artifact and results.xml
compiler-tests (clang++-18, OFF)
compiler-tests (clang++-18, ON)
        │
        ├── unit-tests                         builds parser-only OFF/ON itself (unique),
        │                                      downloads the g++-13 builds, runs their units
        ├── Official JSON & JSON5 Validation Tests (OFF / ON)   download g++-13, run validation
        ├── JSON Schema Draft-07 Test Suite (OFF / ON)          download g++-13, run draft7
        └── Requirements traceability report   downloads the four results.xml files
```

`GCC units (linux-aarch64)` and `GCC units (windows-mingw)` stay unchanged in the same
workflow.

| Check | Uses the build of | Runs |
| --- | --- | --- |
| `compiler-tests (…)` ×4 | itself | `ctest` (everything) |
| `unit-tests` | its own parser-only builds; g++-13 OFF and ON | `ctest` on the parser-only builds; `ctest -LE "validation_tests\|schema_validation_tests"` on the g++-13 builds |
| `Official JSON & JSON5 Validation Tests (OFF/ON)` | g++-13 OFF / ON | `ctest -L validation_tests` |
| `JSON Schema Draft-07 Test Suite (OFF/ON)` | g++-13 OFF / ON | `ctest -L schema_validation_tests` |
| `Requirements traceability report` | the four `compiler-tests` JUnit files | `tools/traceability.py` |

The `test evidence` jobs are removed: their configurations are exactly `compiler-tests`.

The validation and draft7 jobs already build with GCC 13 and the schema component ON
(the default when validation tests are enabled), the same configuration as the g++-13
`compiler-tests` builds, so they test the same code as today.

### 4.3 Moving a build between jobs

- **Pack with tar, not the bare directory.** `actions/upload-artifact` does not keep file
  permissions, so executables would lose their execute bit. The build job runs
  `tar --zstd -cf build.tar.zst build/<config>` without object files (`*.o`) and uploads
  the archive; the test job downloads it and unpacks it in the same place.
- **What the archive holds:** test executables, `CTestTestfile.cmake` files, the
  GoogleTest discovery files (`*_tests.cmake`, `*_include.cmake`), `CMakeCache.txt`,
  `compile_commands.json` and the compiler-version record.
- **Same paths.** CTest files and the fixture paths compiled into the test executables
  are absolute. GitHub-hosted Ubuntu runners use the same workspace path in every job,
  and the test job checks out the same commit, so the paths stay valid.
- **Same commit.** The build job writes `git rev-parse HEAD` into the archive; the test
  job fails if its checkout differs.
- **Integrity.** The build job also records the SHA-256 of the archive; the test job
  checks it before unpacking. Retention is 1 day: the archive is only for this run.
- **Same runtime.** Test jobs run on the same image (`ubuntu-24.04`) and install what the
  tests need at run time: the `de_DE.UTF-8` locale (J5-052) and the compiler runtime
  packages (`g++-13` or `clang-18`).

### 4.4 A failed build must fail its checks

GitHub reports a job that is skipped because a job it `needs` failed as **skipped**, and
a skipped required check does not block a merge. So every dependent job runs with
`if: ${{ !cancelled() }}` and its first step fails when the build it needs did not
succeed:

```yaml
- if: needs.compiler-tests.result != 'success'
  run: |
    echo "The build this check tests did not succeed." >&2
    exit 1
```

`compiler-tests` uploads its archive before it runs the tests. A test failure there then
does not hide the other checks, which still run their own subsets and report their own
results.

## 5. Expected effect

| | Today | After |
| --- | --- | --- |
| Unit-test compilations | 23 | 17 (parser-only 2, GCC 2, Clang 2, ARM64 4, MinGW 4, sanitizers 2, coverage 1) |
| Validation-test compilations | 14 | 6 (GCC 2, Clang 2, sanitizers 2) |
| Jobs that compile tests | 18 | 10 |
| Runner-minutes per pull request | baseline | about 40 to 50 fewer (estimate; mostly the four `test evidence` jobs, about 31 minutes, and the schema steps of `unit-tests`) |
| Time to the last result | baseline | about the same or shorter: the dependent jobs start after `compiler-tests` has built (about 2 minutes) and then only run tests, and fewer jobs wait for a runner |

The draft7 suite now runs in 8 GoogleTest shards (`adaptive_json5_add_sharded_unit`), so the
times measured above for that suite are already lower; the estimate covers compilation.

## 6. Risks and mitigations

| Risk | Mitigation |
| --- | --- |
| A failed build shows as skipped and passes branch protection | Dependent jobs always run and fail explicitly (section 4.4) |
| Executables lose their execute bit in the artifact | tar archive (section 4.3) |
| Test job checks out another commit | Recorded SHA compared before the tests run |
| The archive is changed or corrupt | SHA-256 checked before unpacking |
| Archive size (Debug executables with debug information, roughly 0.5 to 1.5 GB per configuration before compression) | No object files, zstd compression, 1-day retention; measure on the first run |
| Runner image differs between the build and the test job | Same `runs-on` label; compiler version recorded and shown; a mismatch only matters for the runtime libraries the tests load |
| A dependent check waits for a slow build | `compiler-tests` is already among the faster test jobs; the dependent jobs no longer compile |
| Simpler standalone workflows become one larger workflow | One file with clear job sections; check names unchanged |

## 7. Evidence and documentation that change

- **AGENTS.md:**
  - Validation, draft7 and traceability remain separate checks, but share builds.
  - The note that the traceability workflow stands alone (#163) changes.
- **Verification strategy:**
  - V8 (second compiler) and V10 (traceability) take their builds and JUnit from the
    shared `compiler-tests` jobs.
  - V1, V2 and V2a state which build each check tests.
- **Tool confidence:** artifact transfer is checked by SHA and commit; the compiler and
  flags are unchanged.
- **Branch protection:** unchanged, because the job names are kept.

## 8. Rollout

1. Add the new workflow next to the current ones with different job names (for example
   a `next-` prefix), so both run on the same pull requests.
2. Compare, for each check:
   - the number of tests CTest runs (`ctest -N` per label);
   - the test names in the JUnit files;
   - the results.

   They must match today's checks.
3. Measure archive size, transfer time, runner-minutes and time to the last result on a
   few pull requests.
4. Rename the new jobs to the current check names and remove the old workflows in the
   same pull request, then confirm that branch protection still lists every check as
   passing.
5. Update the documents in section 7.

## 9. Alternatives considered

- **ccache.** Unchanged files are not recompiled between runs, which saves 40 to 70% of
  compile time on a typical push. Not chosen as the main change:
  - test evidence would come from partly cached objects rather than a clean build;
  - it does not remove the duplicate jobs.

  It could be added later for the non-evidence builds.
- **One job per configuration that runs every suite.** Fewer jobs, but the separate
  required checks (validation, draft7) would disappear, which changes the gates.
- **Fewer configurations.** Rejected: it removes tested functionality.
- **Self-hosted runners with a shared disk.** No artifact transfer, but a runner to
  maintain and secure, which is a larger change than the benefit.

## 10. Decision needed

- Whether to adopt the proposal, and when.
- Whether to add ccache for the non-evidence builds afterwards.
