# Changelog

## 0.0.0 — 2027-01-01 (M0 baseline)

- Created MeshBlood as a standalone public repository (not a fork) of
  `hermes-gadget`, independent of the upstream MeshCore project.
- Pinned upstream MeshCore `main` at `0ec908371c9e3e6c9244edff323990cfcf794a88`
  (2026-12-10) and recorded the v1.19.0 release-tag mapping in `UPSTREAM.md`.
- Inventoried the pinned upstream tree: 978 paths / 128,070 lines, one ledger entry each in
  `parity-manifest.json`; human summary in `docs/PARITY.md`. All entries are `inventoried`.
- Added documentation: experimental warning in `README.md`, `UPSTREAM.md`,
  `THIRD_PARTY_NOTICES.md`, `docs/platform-support.md`, `docs/toolchain-feasibility.md`,
  `docs/legacy-rf-test-policy.md`, `docs/ASTRA-SIGNOFFS.md`.
- Toolchain probe (Blood 0.0.25): no ESP32/Xtensa target exists in the compiler; recorded in
  `docs/toolchain-feasibility.md`. The ESP32-S3 target work is tracked in Blood-ESP32.
- No runtime code has been translated yet.
