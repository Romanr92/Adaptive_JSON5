# Native development and GoogleTest

Use CMake 3.25+ and a compatible C++17 compiler. Windows: Visual Studio Build
Tools with the C++ workload/SDK. Linux: GCC or Clang. macOS: Xcode Command Line
Tools. Ninja is optional. No WSL or consumer SDK is needed for host development.

## Test dependency

CMake FetchContent downloads and builds GoogleTest 1.17.0 at immutable revision
`52eb8108c5bdec04579160ae17225d66034bd723` into each build directory's
`_deps/googletest-src` when host tests
are enabled. The first configuration requires Git and network access; subsequent
configurations reuse the checkout without checking for updates.
Separate build directories keep compiler profiles from modifying one shared
dependency checkout during concurrent configuration.

For offline work, supply an existing 1.17.0 checkout through
`-DADAPTIVE_JSON5_GOOGLETEST_SOURCE_DIR=path/to/googletest`. Relative paths are
resolved from the root source directory. Tests-disabled builds neither acquire
nor build GoogleTest. GoogleTest is not installed with the library.
`tools/gtest/` is an optional, git-ignored place for such a checkout: the Zed tasks
(`tools/zed_task.py`) pass it as the override when it exists. The build never
downloads into the source tree.

As a subproject, the GoogleTest settings (`BUILD_GMOCK`, `INSTALL_GTEST`,
`gtest_force_shared_crt` and `FETCHCONTENT_UPDATES_DISCONNECTED_GOOGLETEST`) are normal
variables in this project's directory scope: the parent project's cache and its other
FetchContent dependencies are not changed. `tools/tests/test_dependency_scope.py`
checks this with a parent-project probe.

## Unit commands

```sh
cmake --preset debug-unit-tests
cmake --build --preset debug-unit-tests
ctest --preset debug-unit-tests
```

The initial three GoogleTest cases check C++17, exception and RTTI build settings.
The separate `adaptive_json5_result_unit_tests` executable supplies 40 P002
result/error cases under the `result_units` CTest label. The storage executable
supplies 39 cases under `storage_units`, and `adaptive_json5_api_unit_tests`
supplies 16 input/options/cursor cases under `api_configuration_units`.
CTest discovers individual GoogleTest cases, including parameterized cases,
and reports the available case total for the selected build. See verification
notes for current executed totals. Use `-L "^result_units$"` to select
the result group, or `-R` to match individual case names.
These do not establish parser semantics.
Add requirement-backed units as the human developer implements
the production API. The adapted
[write-unit-tests skill](../../.agents/skills/write-unit-tests/SKILL.md) explains
traceability, parameterization and Arrange/Act/Expect comments.

| Option | Default | Purpose |
| --- | --- | --- |
| `ADAPTIVE_JSON5_BUILD_TESTS` | ON at root; OFF as subproject | Host GoogleTest units |
| `ADAPTIVE_JSON5_BUILD_VALIDATION_TESTS` | OFF | Host GoogleTest validation tests over pinned third-party fixtures |
| `ADAPTIVE_JSON5_JSON5_TESTS_SOURCE_DIR`, `ADAPTIVE_JSON5_JSONTESTSUITE_SOURCE_DIR` | Empty | Offline fixture overrides; otherwise the committed copies, else a pinned SHA256-checked download |
| `ADAPTIVE_JSON5_ENABLE_EXCEPTIONS` | OFF | Exception mode for selected project targets |
| `ADAPTIVE_JSON5_ENABLE_RTTI` | OFF | RTTI mode for selected project targets |
| `ADAPTIVE_JSON5_GOOGLETEST_SOURCE_DIR` | Empty | Offline source override; otherwise CMake FetchContent |

C++17 and compiler options apply to selected targets. Parent flags are not
overwritten. Compiled production and unit targets use the explicit C++17 baseline and
reviewed exception/runtime policy; a passing build does not prove language completeness.

All project C++ targets, including unit-test executables, treat compiler warnings
as errors through `adaptive_json5_configure_target()`: `-Wparentheses -Werror`
for GCC/Clang/AppleClang, and `/W4 /WX /w14706` for MSVC-compatible builds.
The flags are private to the configured targets; host GoogleTest targets also
receive the helper through `cmake/Dependencies.cmake`. They do not alter
parent-project flags or exported consumer options. Both exception presets use
the same warning policy. See [coding guidelines](design-coding-style.md).

## VS Code

The tracked `.vscode/` setup is adapted from AdaptivePi. Install the recommended
extensions, open this repository folder and select the `debug-unit-tests` CMake preset and
your native compiler. CMake Tools supplies IntelliSense and the executable path.
Tasks provide configure, build and unit tests, plus
formatting check/fix. Formatting on save uses `clang-format` on PATH; install
version 18 and override `clang-format.executable` in your user settings if needed.

Select `adaptive_json5_unit_tests` as the CMake launch target before debugging.
Use the Windows configuration for MSVC, or the Linux/macOS configuration with
GDB/LLDB installed. Choose the matching `debug-unit-tests` build preset in CMake Tools. For a
single case, add `--gtest_filter=SuiteName.TestName` to the launch arguments.
Build tasks configure through CMake, including the host-only GoogleTest fetch.
Keep personal toolchain paths in user settings or `CMakeUserPresets.json`.

## Formatting commands

Use Python 3.9+ and exactly clang-format 23.1.6 on PATH (`tools/format.py`
rejects other versions):

- Windows: `scoop install llvm@23.1.6`.
- Linux: the official release archive `LLVM-23.1.6-Linux-X64.tar.zst` from
  <https://github.com/llvm/llvm-project/releases/tag/llvmorg-23.1.6>, checked against
  the SHA-256 pinned in `.github/workflows/formatting.yml`, which CI also uses.

```sh
python tools/format.py --check
python tools/format.py --fix
```

Use `--clang-format path/to/executable` if needed. Substitute `python3` on systems
using that command. The helper excludes generated, build and third-party files.

## Optional local coverage report

For a manually requested GCC/gcovr report, use Python 3.10+, CMake, Ninja and
GCC with its matching `gcov` on PATH:

```sh
python -m pip install gcovr==8.6
python tools/coverage.py
```

If gcovr is installed in a virtual environment, run the helper with that
environment's Python. For example, the local verification environment on Windows
can be reused with `build/coverage-tools/Scripts/python.exe tools/coverage.py`.

Open `build/coverage/report/index.html` for annotated source reports. The helper
uses a separate Debug build, runs the existing host units with exceptions and
RTTI OFF, and clears only that build's old runtime counters before execution.
Reports include common C/C++ source, header, inline/template and module files
(`.c`, `.cc`, `.cp`, `.cpp`, `.cxx`, `.c++`, `.h`, `.hh`, `.hp`, `.hpp`, `.hxx`,
`.h++`, `.inl`, `.inc`, `.ipp`, `.tpp`, `.tcc`, `.txx`, `.ixx`, `.cppm`, `.cxxm`,
`.ccm`, `.c++m`), including uppercase variants, under the public `includes/`,
private `core/includes/` and compiled implementation `core/src/` trees only.
Both `tests/` and `core/tests/` are excluded from report source entries, while
both groups of units execute against the instrumented compiled core. Entries
are requested even for files without instrumentation data. Build/output,
generated test translation units, tools and third-party directories (including
`tools/gtest`) are excluded by the production-root allowlist.
Use `--compiler PATH`, `--gcov PATH`, `--jobs N` or `--gtest-source PATH` when needed;
the last option retains the existing offline GoogleTest override. By default,
building, CTest and gcov extraction use all logical CPUs; `--jobs N` overrides
that worker count. After parallel CTest validation, the helper resets counters
and runs each currently registered GoogleTest executable once, sequentially,
to collect the report. This avoids lost updates when Windows GCC processes write
the same compiled core's `.gcda` files concurrently. Executables come from CTest
registration, so obsolete binaries left in the build tree are not replayed.
GCC and gcov
must come from the same toolchain. This is an optional local diagnostic, with no
coverage threshold, CI job or additional merge gate. Coverage does not establish
complete requirement verification. Entries without instrumentation data do not
provide executable-line or branch information and must not be interpreted as
proof that those files were exercised.

## Package and embedded configuration

The tests-disabled `library` preset builds and exports the compiled core and
public headers without acquiring GoogleTest. Public API units live in `tests/`;
internal units live in `core/tests/` and receive private include access.
Install it with `cmake --install build/library --config Release --prefix path/to/install`.
Future issues add the implemented parser/schema targets and their public headers.
Schema, CLI and editor directories are future components, not available options.

Embedded builds use a caller-owned CMake toolchain file and
`-DADAPTIVE_JSON5_BUILD_TESTS=OFF`; the core must not depend on host GoogleTest.
See [embedded requirements](../../docs/embedded.md). Embedded compiler/runtime and device-specific execution remain unverified until
the consuming project supplies them. No particular SDK or vendor port is mandated.

GitHub Actions runs these jobs for every pull request; updating a pull request cancels
its older in-progress runs. The merge-check workflows (`unit-tests`, validation tests,
`schema-conformance`, `formatting`, `tools`, `sanitizers`, `compiler-diversity`,
`misra-cpp`, `clang-tidy`, the two self-checks and `fuzz`) also run on every push to `main` and every Monday at 03:23 UTC,
so runner and toolchain drift shows without pull requests (#130):

- `unit-tests`: host GoogleTest on Ubuntu, exceptions OFF and ON, RTTI OFF, in `Debug`
  in `Release` with the packaging flags of `tools/package_release.py`, and with
  `ADAPTIVE_JSON5_EISEL_LEMIRE=OFF` (the scratch-based decimal conversion, ADR 0005).
- `GCC units`: the same units with GCC on Linux aarch64 and Windows MinGW.
- Validation tests over the pinned fixtures, exceptions OFF and ON.
- `schema-conformance`: the pinned JSON-Schema-Test-Suite (draft7), exceptions OFF and ON.
- `formatting`: clang-format 23.1.6 from the official LLVM Linux release, and the SPDX
  header check (`tools/check_spdx.py`).
- `coverage-self-check`: GCC 14 and gcovr 8.6 must report the hand-derived coverage of
  `tests/coverage_self_check/reference.cpp` exactly (`tools/coverage_self_check.py`, #143); the
  coverage job runs the same check before its report.
- `gtest-self-check`: builds `tests/self_check` (option `ADAPTIVE_JSON5_BUILD_GTEST_SELF_CHECK`,
  OFF everywhere else) and passes only when its two deliberately failing cases are reported
  as failed, directly and through CTest (`tools/gtest_self_check.py`, #142).
- `tools`: all Python units under `tools/tests` (packaging, import, parent-project probe,
  analyzers) and a byte-for-byte regeneration of the three generated tables.
- `sanitizers`, `fuzz`, `compiler-diversity` (GCC 13 and Clang 18) and `misra-cpp`
  (CodeQL security queries and the MISRA C++:2023 pack, failing on any result not justified
  in the source); see `AGENTS.md`.
- `clang-tidy`: clang-tidy 23.1.6 (pinned LLVM release) with `.clang-tidy` on the production sources, failing on
  findings not in `tools/clang-tidy-baseline.json` (`tools/static_analysis_gate.py`, #146).
- `examples`: builds the example programs and checks their output. It is non-blocking.
- `cli`: builds `adaptive_json5_examples` with the schema component and runs it on known
  example files (`ctest -L cli_smoke`), comparing exit codes and output with
  `cli/test/expected`. It is informative until the owner makes it required.

The branch protection on `main` lists the required checks; `AGENTS.md` names the jobs that
must pass before merging.

## Component switches and bottom toolbar

Three independent component switches select what to prepare/build:

| Switch | Default | Current scaffold behavior |
| --- | --- | --- |
| `ADAPTIVE_JSON5_BUILD_LIBRARY` | ON | Build/export/install the compiled core and public headers |
| `ADAPTIVE_JSON5_BUILD_EXECUTABLE` | OFF | Example programs and the `adaptive_json5_examples` command-line tool (`cli/`), installed as component `cli` with its own version (`ADAPTIVE_JSON5_CLI_VERSION`) |
| `ADAPTIVE_JSON5_BUILD_TESTS` | ON at root, OFF as subproject | Fetch/build/run host GoogleTest units |
| `ADAPTIVE_JSON5_BUILD_VALIDATION_TESTS` | OFF | Build/run the conformance validation tests in `tests/validation` |

Select `Debug: Library`, `Release: Library`, `Debug: Example executable`,
`Debug: Command-line tool with the schema component` (`cli`),
`Debug: Unit Tests`, `Debug: Unit Tests (exceptions ON)`, `Debug: Official JSON & JSON5 Validation Tests`
or `Debug: Official JSON & JSON5 Validation Tests (exceptions ON)` in the bottom CMake
configuration-preset control. Then select its matching build preset and press
Build. Test presets are provided for unit and validation configurations. CMake Tools must be
installed/enabled and the repository opened as a folder. If controls are hidden,
run **CMake: Select Configure Preset** once and check that VS Code's status bar is
shown. Tracked settings keep configure/build/test presets and actions visible.

Native generator/compiler selection follows your environment; no Linux compiler,
Ninja, WSL or SDK is hardcoded. Use personal presets for toolchain overrides.
The `dev`, `dev-exceptions` and `library` aliases keep earlier commands working.
When both library and tests are OFF, no install package or GoogleTest is produced.
The metadata interface remains available internally for test build settings.

## Using all logical processors

For local PowerShell builds and unit runs on the current PC:

```powershell
$unitJobs = [Environment]::ProcessorCount
cmake --build --preset debug-unit-tests --parallel $unitJobs
ctest --preset debug-unit-tests --parallel $unitJobs
cmake --build --preset debug-unit-tests-exceptions --parallel $unitJobs
ctest --preset debug-unit-tests-exceptions --parallel $unitJobs
```

The structural refactor was checked with 32 parallel workers on this host. This
is a local execution setting, not a fixed processor requirement for consumers.
