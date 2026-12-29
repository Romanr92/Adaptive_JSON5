# Threat analysis at the library boundary (TARA)

| Item | Value |
| --- | --- |
| Work product | Threat analysis and risk assessment for a component out of context (ISO/SAE 21434, clause 15 methods) |
| Issue | [#139](https://github.com/Romanr92/Adaptive_JSON5/issues/139) |
| Status | Draft, not reviewed |
| Scope | Parser library `AdaptiveJSON5::parser`. Assumptions in [cybersecurity assumptions](cybersecurity-assumptions.md). |

## 1. Method

- **Attack feasibility** is rated with the **attack vector** method of ISO/SAE 21434.
  It fits a library well and only uses what is known at the library boundary: how the
  attacker reaches the library.

  | Attack vector | Attack feasibility |
  | --- | --- |
  | Network (for example crafted messages over Ethernet) | High |
  | Adjacent (for example a local bus or a nearby wireless link) | Medium |
  | Local (code or access on the same ECU) | Low |
  | Physical (hands-on access to the hardware) | Very low |

- **Impact** (safety, financial, operational and privacy damage) depends on the vehicle
  and the function. Like the [software FMEA](../ISO26262-safety/software-safety-analysis.md#12-where-the-effect-stops),
  this analysis **stops at the library boundary**: it says what the integrator's code
  would see. The integrator rates the impact and the risk value in their own TARA,
  using the threats below as input.
- Every input is assumed to come from the network, so every runtime threat is rated
  **High** feasibility. This is deliberate: the library cannot know where its input
  comes from.

## 2. Assets

What an attacker could harm at the library boundary, and which cybersecurity property
matters for each:

| ID | Asset | Property | Why it matters |
| --- | --- | --- | --- |
| AS-1 | The parsed data: values, member names and the structure of the document | Integrity | The integrator acts on it; a wrong or ambiguous value can drive a wrong decision |
| AS-2 | The parsing service: the ability to parse valid input within the planned time and memory | Availability | A parse that fails, hangs or runs too long can stop the function that needs the data |
| AS-3 | The memory around the library: the integrator's buffer, the stack and whatever lies next to them | Integrity | Corrupting it can break other software or let an attacker take control |
| AS-4 | The input and anything derived from it, such as error messages and a retained copy | Confidentiality | The input may contain data that must not leave the ECU |
| AS-5 | The library itself: its source, its build tools and its release packages | Integrity and authenticity | A tampered build reaches every integrator |

## 3. Threats

| ID | Threat | Attacker goal | Attack vector → feasibility | Effect at the library boundary |
| --- | --- | --- | --- | --- |
| T-01 | **Memory corruption from crafted input**, such as a buffer overflow (AS-3) | G-1 take control | Network → **High** | The library reads or writes outside the input or its buffer. This is the top threat. |
| T-02 | **Ambiguous data accepted as valid**, for example duplicate member names: one parser keeps the first value, another keeps the last, so a gateway and an ECU read the same message differently | G-2 integrity | Network → **High** | A document is accepted whose meaning depends on which parser reads it. |
| T-03 | **Denial of service from crafted input**: deep nesting, huge numbers or strings, many members, slow lookups | G-3 availability | Network → **High** | Parsing or access takes too long or too much memory, or valid data is rejected. |
| T-04 | **Information leak**, through error messages or retained copies of the input | G-4 confidentiality | Network → **High** | Data leaves the library in a place the integrator did not expect. |
| T-05 | **Supply-chain tampering** with the Unicode data, CI actions, compiler or release packages | G-1, G-2 | Network (to the build system) → **High** | The library itself is built differently from its reviewed source. |
| T-06 | **Injection through strings or member names**: content that is harmless to the parser but is later interpreted by something else, such as a shell command, a file path, a log line or a script, or an embedded zero byte that cuts a key short for C string functions (`"admin\u0000x"` becomes `admin`) | G-1, G-2 | Network → **High** | The library returns the exact string, including control characters or zero bytes. The danger arises in the integrator's code. |

## 4. Controls

| ID | In the library | Planned in the library | By the integrator |
| --- | --- | --- | --- |
| T-01 | No heap; every access bounds-checked; checked size arithmetic; no recursion; input/buffer overlap detected ([SSR-01, SSR-08](../requirements.md#k-software-safety-requirements-iso-26262)) | — (blocking sanitizer and fuzz runs, #132, and a second compiler, #141, are in place) | Memory protection (MPU, PMP, MMU), stack guard regions, ASLR where the OS offers it ([CA-03](cybersecurity-assumptions.md#ca-03-how-memory-is-laid-out-and-why-it-matters)) |
| T-02 | The `reject_duplicates` duplicate-name policy; `member()` reports an ambiguous name as an error under the default policy | **Secure mode** (section 5) | Use secure mode, or at least `reject_duplicates`, for security-relevant data. **Authenticate the source**: a successful parse only means the syntax is valid, not that the sender is genuine |
| T-03 | Inclusive resource limits and the work budget ([SSR-02](../requirements.md#k-software-safety-requirements-iso-26262)); repeated `as_double()` reads give their scratch back, and `member()` is one linear pass (#124, [ADR 0005](../adr/0005-allocation-free-number-reads.md)); linear iteration over arrays and objects with `children()` (#154) | Dedicated fuzz targets for very long numbers and many members (SV-2); the general harness already reaches them (#132) | Choose every limit for the use case ([A-04](../ISO26262-safety/seooc-assumptions.md#a-04-the-integrator-sets-the-resource-limits)); watchdog or timing supervision |
| T-04 | Errors carry a code, a byte offset and an optional range, not memory contents; a copy of the input is kept only if the integrator enables `retain_copy` (off by default) | — | Decide where error messages and retained input go; do not send them to untrusted receivers |
| T-05 | Pinned GoogleTest commit; Unicode tables checked by unit tests; pinned CI actions, hashed tool installs, SBOM and attested releases from 0.2.2 (#131); a blocking second compiler (#141) | Vulnerability alert scanning beyond the Actions (SV-1) | Verify release checksums and attestations; build from a tagged release |
| T-06 | The library never runs or interprets values or member names: no evaluation, no format strings. To the library, a string is just text with an exact length | **Secure mode** rejects zero bytes, control characters and unpaired surrogates (section 5) | Treat every string and member name as untrusted. Escape it for its destination (shell, path, log, script). Always use the returned length: `as_string()` writes no terminating zero byte, and strings may contain zero bytes inside them. Append a terminator only after checking both |

Full escaping cannot live in the library, because the right escaping depends on where
the string goes next, and only the integrator knows that. A one-size-fits-all escape
would give false confidence.

## 5. Secure mode

Secure mode is a set of parse options (#145) for input that comes from a network or
another untrusted source. It is available: `secure_parse_options()` in
`adaptive_json5/options.hpp`.

- It is **off by default**, so the default behaviour stays fully standard.
- Turning it on enables **every** security option at once:
  - reject duplicate member names (`duplicate_names = reject_duplicates`);
  - reject zero bytes (`U+0000`), raw or escaped as `\0`, `\x00` or `\u0000`, in strings
    and member names (`zero_bytes = zero_byte_policy::reject`);
  - reject control characters U+0000 to U+001F, raw or escaped, in member names
    (`name_controls = name_control_policy::reject`);
  - reject unpaired surrogates, which by default only produce a warning
    (`unpaired_surrogates = unpaired_surrogate_policy::reject`).
- After turning it on, each option can still be switched off individually; the others
  stay on.
- Each rejection is an explicit `error_code::security_policy` error with a
  `security_reason` and the source range of the offending character or escape. Duplicate
  names keep `error_code::duplicate_policy`. Nothing is thrown or silently replaced.
- Within one string or name, syntax and encoding errors are reported first; otherwise the
  first error in source order wins.

> **⚠️ Secure mode is not fully standard JSON or JSON5.** It deliberately rejects some
> documents that the standards allow: duplicate member names, zero bytes and control
> characters in strings or member names, and unpaired surrogates. A valid document from
> another system may therefore fail to parse. Use secure mode only when you control both
> ends, or when rejecting these cases is what you want.

## 6. Residual risks

- Sanitizer and fuzz runs (#132) and static analysis (#146) block every pull request, but
  they find only what the tests and the fuzzer reach; they are not a proof of memory safety (T-01).
- The plain `as_double()` / `as_float()` still take scratch from the document's storage
  for numbers outside the scratch-free range (#124, ADR 0005 decision 5). Repeated reads
  no longer use the buffer up, but such reads share document state, so concurrent reads
  of one document need `as_double(scratch)` / `as_float(scratch)` or one thread per
  document (A-02, manual C-4.5).
- `at(index)` walks from the first element, so an `at(i)` loop over a large array is
  quadratic. The library offers linear iteration with `children()` (#154); the residual
  risk is an integrator who loops with `at(i)` anyway (T-03, manual C-4.6).
- Secure mode (#145) is opt-in. Without it, T-02 and T-06 rely on the integrator's own
  checks, apart from `reject_duplicates`.
- Impact ratings and risk values remain the integrator's job.
