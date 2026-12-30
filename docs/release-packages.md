# Static library release packages

Publishing a GitHub release runs `release-library.yml` for the released commit.
Published prereleases are included; saving a draft does not publish packages.
The numeric tag version must match `project(AdaptiveJSON5 VERSION ...)`, e.g.
`0.2.2`, `v0.2.2`, `0.2.2-rc.1` or `v0.2.2-rc.1` for CMake version `0.2.2`.
The optional `v` prefix is preserved in archive names and download URLs; use the
exact tag when importing a package. Packaging does not establish
parser conformance or ECU runtime verification.

## Version rule

- Bump `project(AdaptiveJSON5 VERSION ...)` in the first change after a release that
  breaks the public API, not at release time. `main` then never claims the version of
  a release whose API it no longer has.
- Before 1.0, a patch bump is enough (for example `0.2.0` to `0.2.1`); the minor
  version moves at milestones (`0.3.0` at the end of M4).
- Before 1.0, the package version file uses CMake's `ExactVersion` compatibility:
  `find_package(AdaptiveJSON5 0.2.2 CONFIG)` finds a `0.2.2` package, while `0.2` and
  `0.2.0` do not. `tools/tests/test_import_release.py` checks this on a real install.

## Targets and contents

| Profile | Target and toolchain |
| --- | --- |
| `linux-x86_64-gcc` | Ubuntu 24.04 x86-64, GCC 13, glibc/libstdc++ |
| `linux-aarch64-gcc` | Ubuntu 24.04 ARM64, GCC 13, glibc/libstdc++ |
| `windows-x86_64-mingw-gcc` | Windows x86-64, MSYS2 UCRT64 MinGW-w64 GCC, UCRT/libstdc++ |
| `adaptivepi-aarch64-yocto5.0.20-sdk0.2.0-gcc` | AdaptivePi v0.2.0 SDK: AArch64 Poky Linux, Cortex-A57 tuning, Yocto 5.0.20 |

macOS is not packaged. Windows binaries are for MinGW, not MSVC. Generic Linux
ARM64 is separate from the AdaptivePi SDK profile. Another ECU operating system,
CPU tuning, libc or vendor SDK needs its own compatible source build/profile.

Each `AdaptiveJSON5-<tag>-<profile>.tar.gz` extracts to:

```text
AdaptiveJSON5-<tag>-<profile>/
  libadaptive_json5_parser.a
  include/adaptive_json5/          # Public .hpp files, except the optional hosted/ header
  lib/cmake/AdaptiveJSON5/        # Relocatable targets and version/build information
  build-info.json
  share/AdaptiveJSON5/            # README, licenses, dependency notices and import helper
  SHA256SUMS                      # SHA-256 of every file in the package
```

Packages contain the embedded parser only. They are built with `ADAPTIVE_JSON5_BUILD_HOSTED=OFF`,
so `AdaptiveJSON5::hosted` and `hosted/parse.hpp` are not included; build from source to
use the hosted option. The `.a` sits beside `include/`. Private headers, tests and GoogleTest are
excluded. Adjacent release assets `<archive>.sha256` and `<archive>.json` identify
its checksum and exact source/toolchain/build metadata. The package still needs
the matching C/C++ runtime: `.a` does not incorporate libstdc++, libgcc or libc
automatically. Windows consumers need the matching UCRT64 toolchain/runtime.

Builds use C++17, Release optimization, position-independent code, no LTO,
exceptions OFF and RTTI OFF. Flags remain private to library compilation; the
exported target requires C++17 without changing parent flags or forcing consumer
exception/RTTI settings. Library errors still use explicit result/error values.
Caller-provided storage remains required; no default allocator is introduced.

Metadata records the exact commit, compiler/version/triple, libstdc++ string ABI,
flags, pointer size, MinGW CRT/thread model, source/data versions and SDK checksum.
The separate `packaging_revision` identifies the packaging tool/import helper
revision, which may be newer than the immutable library source during recovery.
Runner package updates can change
compiler patch/runtime versions; manifests describe actual builds, not a promise
of byte-identical rebuilds. Binary imports reject different compiler versions,
compiler targets, operating systems, pointer sizes, MinGW CRT/thread models and
libstdc++ string ABIs. These checks do not prove compatibility with an older glibc.
Use the same toolchain distribution/runtime and compatible target flags, or
rebuild from source.

## ABI policy

Decided in [ADR 0007](adr/0007-public-api-storage-abi-and-index-identity.md).
The library promises **no binary compatibility between releases**, including patch
releases. When you upgrade, rebuild the library and every piece of your C++ code
that includes its headers. A release can change the size or layout of public
objects, the storage callback signatures and the error enumerations. There is no
versioned inline namespace yet. This will be reviewed once the API is stable.

This rule covers binary compatibility only. Source changes between releases are
listed in the release notes.

Code that includes the library and the library itself must agree on:

- the compiler and its C++ standard library ABI (for example the libstdc++
  string ABI), recorded in the package metadata above;
- the target architecture, pointer size and calling convention;
- packing and alignment flags (`-fpack-struct`, `-malign-*` and similar), which
  change the layout of public objects;
- the release: public types such as `value_index`, `storage_callbacks` and the
  document objects can change between releases.

Settings that only select an algorithm inside the compiled library do not change
the ABI. `ADAPTIVE_JSON5_EISEL_LEMIRE` selects how decimal numbers are converted and
changes no public declaration. The test, schema, executable and hosted build flags
add or remove components without changing the core library's public types. The
library itself is built with exceptions and RTTI OFF and reports failures through
result values. A consumer built with exceptions or RTTI ON can call the library,
because no library exception or `typeid` crosses the API. The C++ runtime must still
match, as listed above.

## CMake consumption

After extracting, set `CMAKE_PREFIX_PATH` to the package root and use:

```cmake
find_package(AdaptiveJSON5 0.2.2 EXACT CONFIG REQUIRED COMPONENTS parser)
target_link_libraries(my_application PRIVATE AdaptiveJSON5::parser)
```

The target supplies headers and the archive. Include headers as
`<adaptive_json5/parser.hpp>`; `include/` is not part of their spelling.
The exported `AdaptiveJSON5_VERSION`, `AdaptiveJSON5_RELEASE_TAG`,
`AdaptiveJSON5_SOURCE_REVISION`, `AdaptiveJSON5_PACKAGE_PROFILE`,
`AdaptiveJSON5_COMPILER_VERSION`, `AdaptiveJSON5_TARGET_TRIPLE`,
`AdaptiveJSON5_EXCEPTIONS` and `AdaptiveJSON5_RTTI` expose package information
to CMake. In C++, `<adaptive_json5/version.hpp>` (generated by CMake and installed
with the other headers) holds `c_header_version`: the package version and whether
the library was built with exceptions, RTTI and Eisel-Lemire. `library_version()`
returns the same values from the compiled library, so a consumer can check that the
header it includes and the archive it links come from the same build (J5-093).
`AdaptiveJSON5_RELEASE_TAG` is the exact tag a release
package was built from (for example `0.2.2` or `0.2.2-rc.1`); it is empty for a
source build.

Components: `parser` and `build_options` are always present. `hosted` is found
only when the optional hosted library is installed, which needs a source build with
`ADAPTIVE_JSON5_BUILD_HOSTED=ON`; release packages never contain it, so
`COMPONENTS hosted` fails for them with a message saying so:

```cmake
find_package(AdaptiveJSON5 0.2.2 EXACT CONFIG REQUIRED COMPONENTS parser hosted)
target_link_libraries(my_tool PRIVATE AdaptiveJSON5::hosted)
```

The optional `schema` component (ADR 0006) exists only in source builds with
`ADAPTIVE_JSON5_BUILD_SCHEMA=ON`; release packages do not contain it yet, so a
required `schema` component fails there, as do unknown components. A source build
installs and exports the static library as `AdaptiveJSON5::schema` (component
`schema`), its public headers under `adaptive_json5/schema/` and the BSD-3-Clause
notice of the embedded Draft-07 meta-schema; it depends only on
`AdaptiveJSON5::parser`. Capabilities are listed in [schema/README.md](../schema/README.md).
The host command-line tool `adaptive_json5_examples` (P056–P059, [cli/](../cli/README.md))
is likewise not part of the release packages. A source build with
`ADAPTIVE_JSON5_BUILD_EXECUTABLE=ON` builds it (the `cli` preset adds the schema
component); `cmake --install <build> --component cli` installs only the executable to
`bin/`. It has its own version (`ADAPTIVE_JSON5_CLI_VERSION`, reported by
`adaptive_json5_examples version` together with the library version and source
revision) and depends only on the parser and, optionally, the schema library. Parser and
embedded consumers never build or need it.

| Preset | Builds |
| --- | --- |
| `release-library` | Parser library only (release `.a`) |
| `debug-unit-tests` | Library, unit tests (including the CLI units in `cli/test`) |
| `validation-tests` | Library and the pinned-fixture validation tests |
| `debug-example` | Library, example programs and `adaptive_json5_examples` |
| `cli` | Library, schema component and `adaptive_json5_examples`; `ctest -L cli_smoke` runs the smoke tests |
| `cli-no-schema` | Library and `adaptive_json5_examples` without the schema component (schema cases are reported as unsupported) |

Smoke tests: `ctest --preset cli` or `ctest --preset cli-no-schema` after building the
preset, or `python tools/cli_smoke.py` to run every built CLI variant with the output of each
case and a PASSED/FAILED verdict. Both read `cli/test/smoke_cases.json` and compare with
`cli/test/expected`.

For future AdaptivePi use, vendor `cmake/ImportAdaptiveJSON5.cmake` from a pinned
repository revision into that consumer. This task changes only Adaptive_JSON5;
it does not edit AdaptivePi or implement manifest parsing. After the consumer's
`project(... LANGUAGES CXX)` and toolchain selection:

```cmake
include(cmake/ImportAdaptiveJSON5.cmake)
adaptive_json5_import_release(
    VERSION 0.2.2
    SHA256 "<replace with the reviewed 64-digit archive SHA-256>"
)
target_link_libraries(my_application PRIVATE AdaptiveJSON5::parser)
```

This version illustrates the initial package version, not evidence of an existing
release. Pin the checksum in version-controlled consumer configuration; do not
fetch an unreviewed checksum dynamically or use `latest`. The helper selects the
OS/compiler-target profile, downloads over verified TLS, verifies the checksum
and imports the package. An unknown target fails with a source-build instruction.
`PROFILE` selects an explicit supported profile; imported metadata still checks
compatibility. Source consumers should pin a release or exact commit too.

**The release tag must match exactly.** `VERSION` is compared, character for
character, with the tag the package was built from: `v0.2.0` and `0.2.0` are
different releases, as are `0.2.0-rc.1` and `0.2.0-rc.2`, and `0.2.0-rc.9` does not
accept a final `0.2.0` package. The check runs for `ROOT`, `ARCHIVE`, downloaded and
already cached packages alike. The helper reads `AdaptiveJSON5_RELEASE_TAG`, or, for
packages built before it was exported, `release_tag` from the package's
`build-info.json`. A package without a release tag, such as a source install passed as
`ROOT`, is rejected: import source builds with `find_package` instead. The helper
passes `AdaptiveJSON5_RELEASE_TAG` to the caller.

For the current AdaptivePi profile, source the matching SDK environment before
configuring and set its identity before importing:

```cmake
set(AdaptiveJSON5_EXPECTED_SDK_SHA256
    "abd5aeb0b6243362c8fafc88c33eb501f62354add112a6509d0ec974cec017d6")
```

This digest pins the `Romanr92/adaptive-pi` release `v0.2.0` installer
`poky-glibc-x86_64-adaptive-pi-image-cortexa57-qemuarm64-toolchain-5.0.20.sh`.
The release workflow verifies it before installation. Future SDK changes need
a new profile/checksum; a matching compiler name alone is insufficient.
Cross-compilation does not establish device runtime support or timing bounds.

Verified archives are cached under the consumer build directory. For offline
use add `ARCHIVE /path/to/the.tar.gz` with the same SHA256, or
`ROOT /path/to/extracted/package` for an explicitly trusted local installation.
`CACHE_DIR` selects a shared cache, with a lock for concurrent configure calls.
Choose a short cache path if a Windows toolchain cannot handle long include paths.
Call the helper once before defining consumers; it rejects an already defined target.
The helper never acquires GoogleTest or changes parent flags.

## Release checklist

1. The version on `main` matches the release ([version rule](#version-rule)).
2. All required checks, including the `Release` unit leg and the `tools` job, passed on
   the release commit.
3. Add a row for the release to the
   [evidence scope table](conformance.md#evidence-scope-per-release): build types,
   exception modes, hosts and compilers its CI runs covered, and what they did not.
4. Write the release notes from the [template](../CHANGELOG.md#release-notes-template)
   in [`CHANGELOG.md`](../CHANGELOG.md), including the known anomalies from the
   known-limits tables of the safety and cybersecurity manuals.
5. Pin the README quick start (`GIT_TAG`) and the version examples in this document to
   the new tag.
6. Create the tag and publish the release with the `CHANGELOG.md` entry as its text; the
   packages are built and attached below.

## Verifying a release package

Each release attaches, next to every `AdaptiveJSON5-<tag>-<profile>.tar.gz`:

| Asset | Purpose |
| --- | --- |
| `<archive>.sha256` | Detects a corrupted download. It is uploaded with the archive, so it does not detect tampering on its own. |
| `<archive>.json` | Build manifest: source commit, compiler, flags and toolchain identity. |
| `<archive>.spdx.json` | SPDX 2.3 SBOM: the library, every file in the archive with SHA-1 and SHA-256, and the Unicode Character Database versions its tables come from (`tools/release_sbom.py`). |
| `toolchain-<profile>.txt` | Exact toolchain package versions of the build (Ubuntu `dpkg`, MSYS2 `pacman`, AdaptivePi SDK checksum). |

Inside the package, `SHA256SUMS` lists the SHA-256 of every file; check an extracted package
with `cd AdaptiveJSON5-<tag>-<profile> && sha256sum -c SHA256SUMS`. The package also contains
the repository `README.md`, `LICENSE`, `NOTICE` and the Unicode license under
`share/AdaptiveJSON5/`.

Tampering is detected through **GitHub artifact attestations** (Sigstore-signed): the release
workflow attests SLSA build provenance and the SBOM for every archive (#131). Verify a
downloaded archive with the GitHub CLI:

```sh
gh attestation verify AdaptiveJSON5-0.2.2-linux-x86_64-gcc.tar.gz --repo Romanr92/Adaptive_JSON5
gh attestation verify AdaptiveJSON5-0.2.2-linux-x86_64-gcc.tar.gz --repo Romanr92/Adaptive_JSON5 \
  --predicate-type https://spdx.dev/Document/v2.3
```

The first command proves that the archive was built by this repository's `release-library`
workflow from the recorded commit; the second that its SBOM was attested for exactly that
archive. Releases before 0.2.2 have no attestations or SBOMs; 0.1.0 has packages with
`.sha256` files only, and 0.2.0 and 0.2.1 have no packages (their package builds failed;
see #131).

## Building and publishing

Native example, with GCC, CMake 3.25+, Ninja and Python 3.9+:

```sh
python3 tools/package_release.py --version 0.2.2 \
  --platform linux-x86_64-gcc --compiler g++-13 --build-dir build/release-package
```

Use a clean checkout. `--allow-dirty` marks unpublished local development output;
the workflow never uses it. `--expected-commit` checks the release event's commit.
Version/profile strings are passed as process arguments, never shell code.

A manual workflow run normally builds all four packages as workflow artifacts
without uploading a release. Leaving **publish** unchecked intentionally skips
the publish job. On `release: published`, all builds must succeed before the
publishing job verifies checksums and attaches archives/manifests. Only that job
has `contents: write`. Existing assets are not overwritten on reruns. Keep assets
editable while this after-publication workflow attaches files; immutable-release
publishing would require attaching files before publishing instead.

### Recover an existing release

If an older release failed because it used a tag without `v`, rerunning that old
run still uses its original workflow/tooling. After merging the fix, open
**Actions > release-library > Run workflow**, choose `main`, enter the exact
existing release tag (e.g. `0.1.0`), and check **publish**. This explicitly attaches
packages to that existing release. The workflow checks out its immutable tagged
library source separately and runs the corrected packaging tools from the selected
workflow revision. Library source and packaging-tool revisions are both recorded;
the corrected import helper ships with the package. The tag is not moved.
A source older than the release-tag export (before #129) does not define
`AdaptiveJSON5_RELEASE_TAG`; its package still records `release_tag` in
`build-info.json`, which the import helper reads instead.

All four builds must pass before this recovery publish job runs. Already attached
assets are not overwritten. A failed dependency build also causes publish to be
skipped, so inspect the first failed build rather than treating the skipped
publish job as the underlying failure.

PR quality checks remain GoogleTest units and formatting. The unit workflow adds
native ARM64 and MinGW executions in both exception modes with RTTI OFF. Consumer
configure/build/install checks are development checks, not a new integration CI
gate. The packaging tool, the import helper and the schema-enabled package have
regression tests (CMake 3.25+, a GNU `g++`, and Ninja or, on Windows without it,
MinGW Makefiles). The `tools` workflow runs them with the other Python units:

```sh
python3 tools/tests/test_package_release.py
python3 tools/tests/test_import_release.py
python3 tools/tests/test_schema_package.py
```

`test_schema_package.py` (J5-092) builds a small consumer that registers, compiles
and validates a schema and compares `version.hpp` with `library_version()`. It is
built once against an install found with `find_package(... COMPONENTS parser schema)`
and once with this repository added through `add_subdirectory`.
