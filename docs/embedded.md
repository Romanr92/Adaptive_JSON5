# OS-agnostic embedded integration

J5-101 requires the generic core to run without an operating-system dependency
after compilation into a compatible embedded project. This includes bare-metal
and embedded OS deployments. MICROSAR is one example, not a dedicated vendor
port, SDK or workflow requirement. The same core remains useful in hosted projects.

## Core integration contract

- Explicit in-memory bytes/length input; no files, processes, sockets, environment,
  clocks, locale or OS thread calls in parse/value/conversion operations.
- Errors are explicit result/error values and never thrown, including conversion,
  access, allocation and budget failures. Compiler exception support may be
  enabled in the consumer without changing the library's error API.
- No required exception or RTTI runtime. Maintain minimal allocation-free error
  reporting when richer diagnostics cannot be constructed.
- Caller-supplied fallible storage, configurable budgets and bounded cleanup;
  never assume a default global heap is available or recoverable.
- Specify the required C/C++ runtime subset before choosing containers or
  conversion engines. A device must supply a compatible C++17 compiler and the
  documented runtime/storage facilities; no desktop data model is assumed.
- Record static initialization, alignment, byte order, integer-size assumptions,
  stack/work storage and actual compiler/device limitations: see
  [recorded runtime facts](#recorded-runtime-facts) below.
- Keep optional schema-engine and all CLI/editor/GoogleTest dependencies outside
  the embedded core target. No vendor implementation is imported.

## Recorded runtime facts

Measured on the host for #136 (review FS-06, DOC-03). They describe the parser library
`AdaptiveJSON5::parser` built like a release package: CMake Release (`-O3`), exceptions
and RTTI OFF. Re-measure with your target's compiler and flags; the commands are given.

### Runtime facilities the library needs

From the built `libadaptive_json5_parser.a` (`nm -u -C`, `objdump -h`):

| Facility | Used for |
| --- | --- |
| `memcpy` (`<cstring>`) | Copying object representations and bytes (DEV-023) |
| `ldexp`, `ldexpf` (`<cmath>`) | Scaling in exact floating conversion |
| `fegetround` (`<cfenv>`) | Reading the rounding mode; exception flags are not used |
| Header-only C++17: `std::variant`, `std::optional`, `<type_traits>`, `<limits>`, `std::launder`, placement new, `std::max_align_t` | Result values, owned storage and object lifetime in caller memory (DEV-001) |

Nothing else is linked from libstdc++ or libc. There are **no static constructors**
(no `_GLOBAL__sub_I_*` symbols, no `.init_array` or `.ctors` sections), so the library
needs no C++ startup code beyond what the consuming project already runs. A toolchain
whose GCC enables `-fstack-protector` by default (Ubuntu) also references
`__stack_chk_fail`. Re-check on a target with
`nm -u -C libadaptive_json5_parser.a` and `objdump -h libadaptive_json5_parser.a`.

### Data-model assumptions

Each assumption has a `static_assert` and a host unit in
`tests/api/data_model_tests.cpp` (`J5_101_DataModel.*`); a target that does not meet one
fails to compile that unit.

| Assumption | Why | Unit |
| --- | --- | --- |
| `CHAR_BIT == 8`; `unsigned char` holds one octet | UTF-8 input is read one octet per `char` | `BytesAreOctets` |
| Two's-complement integers | Integer conversion ranges and bit patterns | `SignedIntegersAreTwosComplement` |
| `std::int64_t`, `std::uint64_t`, `std::uint32_t` and `std::uintptr_t` exist | Fixed-width arithmetic; address checks for alignment and input/buffer overlap (DEV-003) | `FixedWidthAndPointerSizedIntegersExist` |
| No public object needs more than `alignof(std::max_align_t)` | Caller storage aligned to `max_align_t` can hold every object | `PublicTypesNeedNoExtendedAlignment` |
| ASCII-compatible execution character set for the grammar characters | The parser compares UTF-8 octets with character literals (DEV-015) | `ExecutionCharactersAreAscii` |
| `float` and `double` are IEEE 754 binary32 and binary64 | Exact decimal-to-binary conversion | `FloatingTypesAreIeee754` |

Byte order does not matter: the library reads input byte by byte and never reinterprets
multi-byte integers from the input.

Object sizes on x86-64 (MinGW-w64 GCC 15.2.0): `json5_document` 344 B, `parsed_document`
320 B, `parse_options` 104 B, `resource_limits` 88 B, `json5_value` 80 B,
`accounted_storage` 64 B, `error` 48 B, `value_view` 24 B. They differ on 32-bit targets.

### Stack usage

`python tools/stack_usage.py [--compiler g++ | --toolchain <cmake toolchain file>]` builds
the parser with GCC's `-fstack-usage -fcallgraph-info=su`, merges the call graphs and
reports, for every public entry point, the deepest call chain and the sum of its frames.
The project forbids recursion; the analysis fails if the call graph has a cycle. Every
frame is static (no variable-length arrays or `alloca`).

Host figures, x86-64 MinGW-w64 GCC 15.2.0, CMake Release (`-O3`), exceptions and RTTI OFF:

| Entry point | Worst-case stack |
| --- | ---: |
| `json5_document::parse` | 8272 B |
| `parse_document` | 7296 B |
| `compare_numbers` | 2176 B |
| `json5_value::as_float` / `as_double` | 1824 B / 1792 B |
| `to_float` / `to_double` | 1680 B / 1648 B |
| `owned_number::copy_spelling` | 1136 B |
| `json5_value::member` | 1080 B |
| `json5_value::as_int64` / `as_uint64` | 984 B |
| `value_view::find_member` | 888 B |
| `json5_iterator::next` | 840 B |
| `json5_value::as_string` / `name` | 808 B |
| `describe` (error) | 736 B |
| `json5_value::at` | 504 B |

The `stack-usage` workflow measures them again with the Linux x86-64 release compiler (GCC 13)
on every pull request (job summary) and, after each merge, publishes the two parse entry points
and the largest other one as README badges; those CI figures, not the host table above, are
current for the Linux x86-64 package. The script lists all 58 entry points. Not included in a figure: the caller's storage
callbacks, which the parser calls through function pointers (add their own stack), and
external functions such as `memcpy`. A figure is valid only for that compiler, target and
optimization level; measure again with the target toolchain, for example the AdaptivePi
SDK's CMake toolchain file.

### Work units and time

Work units bound how much the parser does; they are **not a worst-case execution time
(WCET)**. One unit is not a fixed number of instructions, and time on a device also
depends on caches, interrupts, memory wait states and the caller's storage callbacks.

To relate work to time on a target:

1. Choose representative documents, including the largest and deepest ones the product
   accepts.
2. For each document, find the work it costs: the smallest `max_work_units` for which the
   parse succeeds (a binary search over the budget; a lower budget fails with
   `resource_limit` and `limit_reason()` work).
3. Time each parse on the target with its production configuration (cycle counter or
   timer, interrupts as in production), many times, and keep the maximum.
4. Divide the maximum time by the work units to get a time-per-unit figure; take the
   largest over all documents and add the product's safety margin.
5. A product bound is then `max_work_units` times that figure. Confirm it with a timing
   analysis or measurement method that the product's safety process accepts; these steps
   do not replace a WCET analysis.

### Running the units on a target (proposed, owner to confirm)

The units run on hosts only today: CMake refuses `ADAPTIVE_JSON5_BUILD_TESTS` when
cross-compiling, and GoogleTest needs a hosted C++ runtime. Proposed plan for a
representative target, the AdaptivePi AArch64 profile (Yocto 5.0.20 SDK, Cortex-A57):

1. Allow the units in a cross build for hosted Linux targets only (an explicit option,
   still off by default), built with the AdaptivePi SDK toolchain file.
2. Run them in QEMU user mode (`qemu-aarch64` with the SDK sysroot) in CI, as a first
   step that needs no hardware.
3. Run the same binaries on the AdaptivePi board (or its QEMU system image), and record
   the results and the stack and timing figures above for that target.
4. Bare-metal targets stay out of this plan: they need a test runner without a hosted
   runtime, which is a separate decision.

This plan changes the current rule that GoogleTest is host-only, so it needs the
owner's decision before any of it is implemented.

Until then, one manual consumer smoke test exists: the published 0.2.2 AdaptivePi package,
linked into an AdaptivePi application, parsed a document correctly on QEMU AArch64
(Cortex-A57, Poky 5.0.20, Linux PREEMPT_RT); see the
[evidence record](evidence/2026-12-12-adaptivepi-qemu-aarch64-smoke.md). It is not the unit
suite on a target.

## Optional schema and CLI components

`AdaptiveJSON5::schema` (`ADAPTIVE_JSON5_BUILD_SCHEMA`) and the CLI
(`adaptive_json5_cli_core`, `adaptive_json5_examples`) are separate targets that
link the parser; the parser target never links them. A parser-only build omits
their sources and the embedded Draft-07 meta-schema data.

The schema library follows the same runtime rules as the parser: caller storage
only, explicit budgets, no exceptions, RTTI, locale, environment, clocks or
threads, and only freestanding-friendly standard headers (`<algorithm>`,
`<array>`, `<cstddef>`, `<cstdint>`, `<cstring>`, `<limits>`, `<new>` for placement,
`<optional>`, `<string_view>`, `<type_traits>`, `<utility>`). It may be compiled
into an embedded project, but no device support is claimed for it.

The CLI is host-only: it uses `<cstdio>` files and streams and a heap storage
adapter, and it is never part of an embedded target.

For storage callbacks, limit defaults, failure and retry behavior, and sizing a
memory pool and work budget for a target, see
[memory, limits and failure behavior](memory-and-limits.md).

## Generic CMake integration

Use the consuming project's toolchain file for compiler, linker, archiver,
sysroot and platform flags. Freestanding toolchains that cannot link CMake probe
executables may set `CMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY` there.

```sh
cmake -S . -B build/embedded -DCMAKE_TOOLCHAIN_FILE=path/to/toolchain.cmake -DADAPTIVE_JSON5_BUILD_TESTS=OFF -DADAPTIVE_JSON5_ENABLE_EXCEPTIONS=OFF -DADAPTIVE_JSON5_ENABLE_RTTI=OFF
```

This configures the compiled `AdaptiveJSON5::parser` component target without
host tests. Caller-storage/value/lexical components and the internal P033 engine
and public complete-document `parse_document()` entry exist. Actual embedded
toolchain execution/support must still be established separately.

`ADAPTIVE_JSON5_EISEL_LEMIRE` (default `ON`) compiles a read-only table of 651
128-bit powers of five (about 10 KB, `core/src/value/power_of_five_table.cpp`,
generated by `tools/generate_power_of_five_table.py`). It is for the Eisel–Lemire
step of floating-point conversion ([ADR 0005](adr/0005-allocation-free-number-reads.md),
decision 3), which lets `as_double()` and `as_float()` convert decimals of up to 19
significant digits without scratch. Set it to `OFF` to save the table on targets with
little ROM: conversion results stay identical, but more numbers use scratch. Units cover
both settings: the table units and the scratch-free expectations follow the option.

## Unit evidence and support claims

Host GoogleTest units exercise caller-storage failure/cleanup and parser behavior
with exceptions and RTTI disabled. These host results do not establish embedded
compiler/runtime support. Record that support separately; no device execution,
real-time bound, universal compiler compatibility or certification is inferred
from host units. No vendor-specific acceptance or deployment job is required.
