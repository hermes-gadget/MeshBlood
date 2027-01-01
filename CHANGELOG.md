# Changelog

## 0.0.1 — 2027-01-01 (M0 corrections after independent review)

- Parity manifest now covers the full pinned upstream tree: 988 paths / 128,411 lines, including the
  10 `.github/` paths that were missing. CI downloads the pinned upstream tree and asserts exact
  path coverage (`check_ledger.py --tree-root`).
- Wording correction: `docs/PARITY.md` now states that `inventoried` entries are inventory rows,
  not completed requirements; per-entry requirement fields (behaviour, symbols, roles, platforms,
  build flags, tests, evidence, reviewer, last verified commit) are part of the schema.
- README hero image is labelled as AI-generated concept artwork with corrected alt text
  (`assets/meshblood-concept-art.png`).
- UPSTREAM.md: the Blood baseline is the public upstream pin `f7d9eb3e638c7ec3cf9be08106c6a36b1f4e230d`;
  the older local v0.0.25 study copy is explicitly not an upstream baseline. Local host paths
  removed from public docs.
- Corrected counts: 97 variant directories = 45 ESP32 / 42 nRF52 / 6 STM32 / 4 RP2040; `boards/` is
  51 board JSON files + 4 linker scripts.
- THIRD_PARTY_NOTICES.md: full platform/framework list, the complete `lib_deps` list from the
  pinned build files, and the Nordic nRF5 SDK note.
- CI: actions pinned by commit SHA; ledger workflow checks path coverage against the pinned tree.
- Branch protection enabled on both repositories' `main` (no force-push, no deletion; ledger check
  required on MeshBlood).
- Added `docs/architecture.md` (upstream layers, data flow, planned Blood layout).
- Recorded the independent M0 review and its resolution in `docs/ASTRA-SIGNOFFS.md`; Astra
  re-review requested.

## 0.0.0 — 2027-01-01 (M0 baseline)

- Created MeshBlood as a standalone public repository (not a fork) of
  `hermes-gadget`, independent of the upstream MeshCore project.
- Pinned upstream MeshCore `main` at `0ec908371c9e3e6c9244edff323990cfcf794a88`
  (2026-12-10) and recorded the v1.19.0 release-tag mapping in `UPSTREAM.md`.
- Inventoried the pinned upstream tree: one ledger entry per tracked path in
  `parity-manifest.json`; human summary in `docs/PARITY.md`. All entries are `inventoried`.
  (The first cut covered 978 paths; 0.0.1 corrects it to the full 988.)
- Added documentation: experimental warning in `README.md`, `UPSTREAM.md`,
  `THIRD_PARTY_NOTICES.md`, `docs/platform-support.md`, `docs/toolchain-feasibility.md`,
  `docs/legacy-rf-test-policy.md`, `docs/ASTRA-SIGNOFFS.md`.
- Toolchain probe (Blood 0.0.25): no ESP32/Xtensa target exists in the compiler; recorded in
  `docs/toolchain-feasibility.md`. The ESP32-S3 target work is tracked in Blood-ESP32.
- No runtime code has been translated yet.
