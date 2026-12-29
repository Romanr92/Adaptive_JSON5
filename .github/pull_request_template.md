## Behavior

Describe the concrete behavior introduced or fixed, with a before/after example
where useful.

## Requirements and issue

Closes #<!-- issue number -->

Requirements: <!-- J5-IDs -->

## Safety and security impact

Change impact analysis for the ISO 26262 safety work (ISO 26262-8, clause 8) and the
ISO/SAE 21434 cybersecurity work; see `docs/ISO26262-safety/safety-plan.md` and
`docs/ISO21434-cybersecurity/cybersecurity-plan.md`. Answer this for every pull
request, including documentation-only changes. AI agents must fill it in too.

- [ ] This change does **not** affect any software safety requirement (SSR,
  `docs/requirements.md` section K), cybersecurity requirement (CSR, section L), SEooC
  assumption (`docs/ISO26262-safety/seooc-assumptions.md`) or cybersecurity assumption
  (`docs/ISO21434-cybersecurity/cybersecurity-assumptions.md`).
- [ ] This change **does** affect them. Affected SSR, CSR or assumption IDs and how:
  <!-- for example: SSR-02 and CSR-02, a new limit is enforced; A-05, unchanged -->
- [ ] If this change closes or narrows a gap listed in the safety or security documents
  (safety and cybersecurity manuals, software safety analysis, TARA, cybersecurity case,
  verification strategy, `CHANGELOG.md` known anomalies), those documents are updated in
  this pull request. Not applicable otherwise.

## Validation

Required merge checks (see `AGENTS.md`); tick what you ran locally, CI runs all of them:

- [ ] Host unit tests pass with exceptions OFF and ON, RTTI OFF (Linux x86-64, ARM64, MinGW; Debug and Release).
- [ ] Tool units and the byte-identical table regeneration pass (`tools` workflow).
- [ ] The GoogleTest self-check reports its deliberate failures (`gtest-self-check` workflow).
- [ ] The gcovr self-check reports the known coverage of the reference file (`coverage-self-check` workflow).
- [ ] Validation tests over the pinned third-party fixtures pass, exceptions OFF and ON.
- [ ] Schema conformance (JSON-Schema-Test-Suite draft7) passes, exceptions OFF and ON.
- [ ] Sanitizer (ASan + UBSan) and fuzz jobs pass.
- [ ] Clang (second compiler) jobs pass.
- [ ] Static analysis reports no new findings (`clang-tidy` workflow; `misra-cpp`: CodeQL security and MISRA C++:2023).
- [ ] clang-format 23.1.6 check passes.
- [ ] Branch coverage does not drop (blocking once full branch coverage is reached).
- [ ] New source files carry the SPDX and copyright header (`python tools/check_spdx.py`).
- [ ] Named unit references and affected essential public API/limit contracts are accurate; no separate per-issue report is required.
- [ ] New or changed tests, code and design decisions are mapped in `docs/requirements-registry.json`, and `python tools/traceability.py --write-docs` reports no problems and no unmapped tests.
- [ ] Incorporated source/data/fixtures have recorded versions and notices.

## Remaining limitations

Describe unsupported behavior or unresolved Draft contracts relevant to this change.
