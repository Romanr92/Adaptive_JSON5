# Tool confidence evaluation

| Item | Value |
| --- | --- |
| Work product | Software tool criteria evaluation (ISO 26262-8, clause 11) |
| Issue | [#138](https://github.com/Romanr92/Adaptive_JSON5/issues/138) |
| Status | Draft, not reviewed |
| Scope | Tools used to build, generate, check and package the parser library `AdaptiveJSON5::parser` |

## 1. Method

Each tool is rated with the two questions from ISO 26262-8, clause 11:

- **Tool impact (TI):** could a malfunction of the tool put a bug into the library,
  or fail to detect one? If not, TI1; if yes, TI2.
- **Tool error detection (TD):** if the tool did malfunction, how confident are we
  that it would be noticed or prevented? TD1 is high confidence, TD3 is low.

Together these give the **tool confidence level (TCL)**. A tool with TI1, or with
TI2 and TD1, gets **TCL1**, which needs no tool qualification. TCL2 and TCL3 would
need qualification methods from ISO 26262-8.

Note that a tool that only *checks* the code, such as a test framework, still counts
as TI2, because a malfunction could **fail to detect** a bug. Such tools reach TCL1
only through high error detection (TD1).

## 2. Evaluation

| Tool | Version | Used for | TI | Reason | TD | Reason | TCL |
| --- | --- | --- | --- | --- | --- | --- | --- |
| GCC (`g++-13` on Linux x86-64 and ARM64, MinGW-w64 GCC on Windows) | As installed by CI | Compiling the library and the tests | TI2 | A compiler fault can put a bug into the compiled code. | TD1 for the tested configurations | All unit, validation, sanitizer and fuzz runs execute the code exactly as this compiler built it, so a miscompilation on a tested path shows up as a test failure. The second compiler (V8) adds diversity. See section 3. | TCL1 |
| Clang (V8) | As installed by CI | Second compiler; libFuzzer and sanitizers | TI2 | As for GCC. | TD1 | As for GCC, and the two compilers check each other. | TCL1 |
| Integrator's compiler and build options | Chosen by the integrator | Building the library for the target | — | — | — | **Not evaluated here.** The integrator evaluates their own compiler, options and target (see section 3). | Integrator |
| `tools/generate_unicode_tables.py` | Repository version | Generating the production header `core/includes/unicode/unicode_tables.hpp` from the pinned Unicode data | TI2 | It writes production code; a wrong table would misclassify characters. | TD1 | `core/tests/unicode/unicode_tables_tests.cpp` checks the generated tables against the Unicode data. The required `tools` job (#130) regenerates the header on every PR and fails on any byte difference. | TCL1 |
| `tools/generate_schema_unicode_tables.py` | Repository version | Generating the production header `core/includes/schema/unicode_properties.hpp` (general category, script, joining type, IDNA, bidi, combining class, decompositions, compositions, UTS #46 mapping) from the pinned Unicode and IDNA data for the optional schema component | TI2 | It writes production code; a wrong table would accept or reject `format` values such as `idn-hostname` wrongly. | TD1 | `tools/tests/test_generate_schema_unicode_tables.py` checks the derived IDNA property against the IANA 12.0.0 table for every code point, the RFC 5892 exceptions and, where the Python runtime has Unicode 17.0.0 data, the bidi, combining, decomposition and composition tables. `core/tests/schema/unicode_idna_tests.cpp` checks the header from C++. The required `tools` job (#130) regenerates the header on every PR and fails on any byte difference. | TCL1 |
| `tools/generate_power_of_five_table.py` | Repository version | Generating the production source `core/src/value/power_of_five_table.cpp` (651 128-bit powers of five for the Eisel-Lemire conversion, J5-037) | TI2 | It writes production code; a wrong entry would round some decimal numbers to the wrong floating-point value. | TD1 | `J5_037_PowerOfFiveTable.MatchesDefinitionForEveryEntry` (`core/tests/value/fast_conversion_support_tests.cpp`) recomputes every entry independently with exact integer arithmetic, and `HoldsHandCheckedAnchors` checks hand-verified values. The required `tools` job (#130) regenerates the file on every PR and fails on any byte difference. With `ADAPTIVE_JSON5_EISEL_LEMIRE=OFF` the table is not used; that configuration has its own unit leg (#158). | TCL1 |
| clang-format | 18.1.8 | Formatting production and test source | TI2 | It rewrites source files. | TD1 | It changes layout only. Every change is visible in the pull-request diff and is followed by a full build and test run. | TCL1 |
| CMake (and Ninja) | 3.25 or later | Configuring and building | TI2 | A wrong option or source list could build something different from what was reviewed. | TD1 | The tests run on what CMake built; `build_configuration_tests` checks the build settings. | TCL1 |
| `tools/package_release.py` | Repository version | Building the release archives | TI2 | A wrong file or setting could end up in a release. | Not yet TD1 | The script checks itself that the static archive is present and that the installed public headers match the supported list. `tools/tests/test_package_release.py` checks **release-tag validation** (which tag forms are accepted), that the exact tag reaches the CMake configuration and must match it (#129), and the `SHA256SUMS` format (#131); it does not check the contents of a finished package. Since #131, `tools/tests/test_import_release.py` (`test_release_header_inventory_matches_a_real_install`) checks the header list against a real install, and every release is attested with its SBOM. A check of a finished package's build settings is **still missing**, and the script itself is not run on pull requests; no issue tracks this yet. | TCL1 once that evidence exists |
| `tools/traceability.py` | Repository version | Checking the requirements registry and reporting requirement → design → code → tests → result and the traceability badges (#163) | TI2 | It writes no production code, but a fault could report a requirement as mapped or its tests as passing when they are not, so a gap could go unnoticed. | TD1 proposed, owner to confirm | Its output is informative and never changes a requirement's status: Implemented and Verified are set by the owner from named units, executed results and reviews (see [traceability](../traceability.md)). It reads the same JUnit results as the test jobs, which fail on their own when a test fails. A skipped, missing or failing test, a missing configuration or a failed run is shown as a gap or `unknown`, never as passing. `tools/tests/test_traceability.py` covers the metric rules and malformed, stale and missing inputs. | TCL1 proposed (Draft, owner decision pending) |
| GoogleTest | 1.17.0 (pinned commit) | Running the unit and validation tests | TI2 | It could report a pass for a failing test, or not run tests at all, so a bug would go undetected. | TD1 | The `gtest-self-check` workflow (#142) builds `tests/self_check`, with one passing case and two cases meant to fail (`EXPECT_EQ` and `ASSERT_EQ`), in both exception modes, and fails unless GoogleTest, its JUnit XML and CTest all report exactly those two as failed and the run exits non-zero (`tools/gtest_self_check.py`). Every `ctest` call in CI uses `--no-tests=error`, so tests that silently do not run also fail. Independent checks back it up (section 2.1). | TCL1 |
| gcov and gcovr | gcov from the GCC used; gcovr 8.6 | Measuring coverage | TI2 | A wrong report could hide untested code. | TD1 | The coverage job first runs `tools/coverage_self_check.py` (#143; also its own `coverage-self-check` workflow): GCC 14 with the coverage flags plus `-fcondition-coverage` and gcovr 8.6 (version checked) must report the hand-derived coverage of `tests/coverage_self_check/reference.cpp` exactly — lines 12/15, functions 3/4, branches 4/6, MC/DC conditions 4/6, each decision and each line not run — or the job stops before the real report. | TCL1 |
| AddressSanitizer, UndefinedBehaviorSanitizer, libFuzzer (V4 and V5) | From the compiler used | Detecting memory errors and undefined behaviour | TI2 | They could miss an error. | TD1 | They are extra detection on top of the unit tests, not the only one. | TCL1 |
| clang-tidy | 23.1.6 (official LLVM release, the same archive and SHA-256 as clang-format; the build uses the CI Clang 18 of #141); checks in `.clang-tidy` | Static analysis: CERT C++, bugprone and selected C++ Core Guidelines checks (V9) | TI2 | It could miss a defect. | TD1 | Extra detection on top of the tests, reviews and the other checks, not the only one. The `clang-tidy` workflow blocks findings not in `tools/clang-tidy-baseline.json` (`tools/static_analysis_gate.py`, #146); the baseline is empty (every finding was fixed or suppressed with a CT record in the deviation register) and records the version it was taken with; a version change is reported. | TCL1 |
| CodeQL, with the standard C/C++ security queries and the MISRA C++:2023 query pack | CodeQL CLI 2.27.6 (bundled with `github/codeql-action@v4`, recorded from the run on `main`, 2026-11-29); `codeql/cpp-queries` 1.10.2; `codeql/misra-cpp-coding-standards` **pinned to 2.63.0** (`.github/codeql/misra.yml`) | Static analysis and the MISRA scan (V9) | TI2 | They could miss a defect or a coding-standard violation. | TD1 | Extra detection on top of the other checks. The `misra-cpp` job fails on any result that is not justified in the source (`tools/static_analysis_gate.py`, #146). The CLI version is fixed by the pinned `codeql-action` commit (#131) and changes only with a reviewed Dependabot update. Whether the pack covers MISRA C++:2023 TC1:2026 is part of the pending TC1 assessment (coding style guide). | TCL1 |

**Result:** all tools are proposed at **TCL1**; for `tools/package_release.py` this
depends on the missing package-content evidence (section 5). The compiler used by the integrator is
the integrator's responsibility.

### 2.1 Why a missed bug would still be noticed

A self-check only proves that a verification tool works in a known case. It does not
prove that the tests would catch a real bug. That part of the TD1 argument rests on
further checks, which must be read with their **shared dependencies** in mind:

- **They share GoogleTest.** The validation tests (V2) are GoogleTest cases over the
  third-party fixtures (`tests/validation/conformance_tests.cpp`), and the sanitizer
  (V4) and Clang (V8) jobs rebuild and run the same GoogleTest suites. A fault in
  GoogleTest itself, or a wrong expected value in a shared test, can therefore affect
  V1, V2, V4 and V8 together. These jobs are independent of each other only in the
  compiler, build and runtime checking they add, not in the test framework or the
  test oracles.
- **What does not depend on GoogleTest:**
  - the fuzz harness (V5), a standalone libFuzzer program whose oracle is "no crash,
    hang or memory error", not a GoogleTest assertion;
  - the sanitizer runtime reports in V4, which flag memory errors and undefined
    behaviour whether or not any test assertion checks for them;
  - the coverage measurement (V6, V7), which the compiler records;
  - the GoogleTest self-check (#142), which targets a framework fault directly.

So a framework fault is caught mainly by the self-check, and a missed bug mainly by
the fuzz harness and the sanitizer reports. A wrong expected value in a shared test is
**not** caught by the GoogleTest-based jobs; it relies on review of the test against
its requirement. No method can promise that every bug is caught.

### 2.2 Idea, not planned: mutation testing

Mutation testing would measure directly how good the tests are at catching bugs. A
mutation tool plants small deliberate bugs in the compiled code, for example turning
`<` into `<=`, runs the existing GoogleTest suite against each change, and reports
every change that no test noticed. GoogleTest has no such feature itself; it would only
run the tests. Options for C++ are **Mull** (built on Clang, so it would fit the Clang
job in #141) and **Dextool** (from Saab). It would run weekly or before a release
because it is slow. This is recorded as an idea only; it is not planned.

## 3. Compilers

A compiler can put a bug into code that is correct in the source. For this project,
the argument works like this:

- **For the configurations tested here**, every test runs on the code exactly as the
  compiler built it. A miscompilation on a tested path therefore shows up as a test
  failure. That is why the compilers get TD1, but only for the configurations,
  compiler versions and options that CI actually runs. Today all test jobs build
  `Debug` while release packages are `Release`; #130 closes that gap.
- **For the integrator's build**, the library is compiled again with the integrator's
  own compiler, options and target. The confidence evaluation for that compiler is the
  integrator's job. It is passed on as an obligation in the Safety Manual, and the
  shared-toolchain risk is recorded as DFA-03 in the
  [software safety analysis](software-safety-analysis.md).
- **Compiler diversity:** building and testing with a second compiler, Clang, on every
  pull request (V8 in the [verification strategy](verification-strategy.md)) makes it
  unlikely that a fault in a single compiler goes unnoticed.

## 4. "Reflections on Trusting Trust"

While evaluating the compiler, the owner raised the question of a hidden compiler
attack that goes back to Bell Labs. This section records that discussion and its
outcome.

### 4.1 The story

- **The idea is older than Thompson's lecture.** A U.S. Air Force security evaluation
  of Multics in the 1970s, by Paul Karger and Roger Schell, had already pointed out
  that a trap door could be put into a compiler and keep itself alive when the
  compiler is recompiled. Thompson credited this source.
- **Ken Thompson made it famous.** Thompson and Dennis Ritchie received the 1983 ACM
  Turing Award for Unix. Thompson's award lecture, *Reflections on Trusting Trust*,
  was published in *Communications of the ACM* in August 1984.
- **He described a compiler that cheats in two ways.** When it compiles the Unix
  `login` program, it secretly adds a back door that accepts a password known to the
  attacker. When it compiles a new version of the compiler itself, it secretly adds
  both tricks to the new compiler. After that, the malicious code can be removed from
  the compiler's source, and every future compiler built from clean source still
  carries it. Reading the source code, even of the compiler, shows nothing.
- **He actually built it.** It was not only a thought experiment. Thompson put it into
  the C compiler at Bell Labs. According to later accounts by Ritchie and Thompson,
  it was installed on a machine of another Bell Labs group as a test. The back door
  did appear in that machine's `login` program, and the group did not find it. It
  lasted several months, until someone replaced a compiler component with a copy from
  another system.
- **It was never distributed.** Thompson said the modified compiler was never
  distributed, and Ritchie stated that no such thing was ever included in any
  distributed version of Unix.

### 4.2 What this means for GCC

- **GCC does not come from Thompson's compiler.** GCC was written separately by
  Richard Stallman for the GNU project and first released in 1987. It has its own
  source lineage.
- **There is no known trusting-trust attack in GCC.** David A. Wheeler developed a
  countermeasure called **diverse double-compiling (DDC)**: compile the compiler's
  source with a second, independent compiler, use the result to compile the source
  again, and compare it bit for bit with the original compiler binary. He published
  it in 2005 (ACSAC) and, in his 2009 PhD dissertation at George Mason University,
  demonstrated it on GCC. The check confirmed that the GCC binary he tested
  corresponded to its source code.
- **The risk still exists in principle.** That check covers the version Wheeler
  tested, not every GCC binary anyone downloads today. The general lesson stands: a
  single toolchain should not be trusted blindly, and this applies to any tool or
  binary dependency, not only to compilers.

### 4.3 What the project does about it

- **A second compiler blocks every pull request.** The library is built and tested
  with Clang as well as GCC (V8), in #141. Clang and GCC
  have independent code bases, so a compromised or faulty compiler would have to
  produce a library that passes the same tests as the other compiler's build to go
  unnoticed. This is not a full DDC of the compiler itself, but it is cheap and
  directly protects the library.
- **The integrator's toolchain** remains the integrator's responsibility (section 3,
  DFA-03).
- **Cybersecurity:** a deliberately compromised toolchain is an attack, not only a
  random tool fault, so the topic is passed on to the ISO/SAE 21434 cybersecurity work
  in #139.

### 4.4 Sources

- Ken Thompson, "Reflections on Trusting Trust", *Communications of the ACM* 27(8),
  August 1984, pp. 761–763.
- David A. Wheeler, *Fully Countering Trusting Trust through Diverse
  Double-Compiling*, PhD dissertation, George Mason University, 2009:
  <https://dwheeler.com/trusting-trust/>, also arXiv:1004.5534.
- Dennis Ritchie's account in the Usenet group net.unix-wizards, November 1985, and
  the "back door" entry in the Jargon File, which records Thompson's confirmation that
  the modified compiler was never distributed.

## 5. Open items

- The CI self-checks that the TD1 arguments for GoogleTest (#142) and gcov/gcovr
  (#143) rely on are in place, and so is the Release test job (#130).
- Add evidence that a finished release package has the right build settings, and run
  the packaging script on pull requests. Until then, `tools/package_release.py` does
  not reach TD1. The header inventory and checksum format are already checked (#131).
