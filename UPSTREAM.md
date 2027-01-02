# Upstream baseline

Recorded 2027-01-01 (UTC). This file records the pinned upstream revisions, the release mapping,
the Blood toolchain baseline and the sync state. The parity ledger (`parity-manifest.json`) carries
the same pinned revision on every entry.

## MeshCore — the behavioural oracle

- Repository: <https://github.com/meshcore-dev/MeshCore>
- Documentation: <https://docs.meshcore.io/> · flasher list: <https://meshcore.io/flasher>
- Licence: MIT — Copyright (c) 2025 Scott Powell / rippleradios.com
  (full text in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md))

### Pinned reference revision

| Field | Value |
| --- | --- |
| Ref | `main` |
| Commit | `0ec908371c9e3e6c9244edff323990cfcf794a88` |
| Commit date | 2026-12-10 12:44:40 +1100 |
| Subject | Merge pull request #4057 from DaveMeade/docs/meshage-data-type |
| Recorded | 2027-01-01 |
| Latest observed | `0ec908371c9e3e6c9244edff323990cfcf794a88` (checked 2027-01-01) |

### Release mapping

| Release tag | Commit | Date |
| --- | --- | --- |
| `companion-v1.19.0` | `a2921870ce519bc05db29e1a8aa6d717ba19624c` | 2026-12-03 |
| `repeater-v1.19.0` | `a2921870ce519bc05db29e1a8aa6d717ba19624c` | 2026-12-03 |
| `room-server-v1.19.0` | `a2921870ce519bc05db29e1a8aa6d717ba19624c` | 2026-12-03 |

The pinned reference is `main` at `0ec90837…`, which is ahead of the v1.19.0 release tags. Upstream
`dev` and feature branches are not part of the baseline.

### Tree inventory

988 inventoried paths / 128,411 lines at the pinned commit. Every tracked path has a ledger entry
in `parity-manifest.json` (`status: inventoried`); the per-subsystem counts are in
[docs/PARITY.md](docs/PARITY.md), and CI compares the manifest's path set against the pinned
upstream tree.

`arch/esp32` and `arch/stm32` are upstream architecture layers. `variants/` holds 97 per-board
environment directories (575 files: 45 ESP32, 42 nRF52, 6 STM32, 4 RP2040), `boards/` holds 51 board
JSON definitions plus 4 linker scripts (55 files), `lib/` holds the bundled ed25519 and nrf52 SDK
trees, and `examples/` holds the six roles: `companion_radio`, `simple_repeater`,
`simple_room_server`, `kiss_modem`, `simple_secure_chat`, `simple_sensor`.

## Blood compiler baseline

- Project: <https://github.com/anomalyco/blood> (compiler, standard library and skills in one repo;
  default branch `dev`, MIT licence)
- Pinned upstream revision: `dev` at `f7d9eb3e638c7ec3cf9be08106c6a36b1f4e230d` (2026-12-31,
  `refactor(store_v2): derive Ordinal and Variants on IndexKind (#14195)`) — the same pin recorded
  by Blood-ESP32
- Supported-target table at this revision (`docs/targets.md`): macOS (arm64/x64), Linux
  (x86_64/arm64, glibc and musl), Windows (x64/arm64), wasm32 (unknown/wasi), Apple app targets,
  Android arm64. **No ESP32 / Xtensa target exists.** Blood describes itself as early pre-alpha.
- Probe compiler installed on the build host: `blood 0.0.25 (store vintage #e480e909)`. The initial
  `--target xtensa-esp32s3-elf` probe in [docs/toolchain-feasibility.md](docs/toolchain-feasibility.md)
  was run with this binary; a local study copy of the v0.0.25 tree on a private Forge branch (not an
  upstream commit) was read alongside it. Neither is an upstream baseline for pinning.

MeshBlood pins **Blood-ESP32** commit `9a22c500a835eb2f7356d9dc763f4317aa6bb03b` (Phase D/E
compiler `ecd949451`, Phase F `frame-pointer=none`, heap/trap evidence, a record-validated
cold-boot log, review-2/3 fixes, the tag-3 heap alignment fix and the Xtensa movemask lowering
fix PR #18; a development pin, not a release).

## Toolchain (to pin in M1)

| Component | Version / revision | Status |
| --- | --- | --- |
| ESP-IDF | v6.1.1 (clang toolchain) | used by Blood-ESP32 for the first boot demos |
| Espressif LLVM/Clang | esp-21.1.3_20260408 (ESP-IDF v6.1.1 tool) | used by Blood-ESP32 as `BLOOD_CC` |
| Blood-ESP32 | `9a22c500a835eb2f7356d9dc763f4317aa6bb03b` (development pin, not a release) |
| Blood (upstream baseline) | `f7d9eb3e638c7ec3cf9be08106c6a36b1f4e230d` (`dev`) | pinned |
| Probe compiler (build host) | `blood 0.0.25` | used for the M1 probe only |

## Build environment

- Linux x86_64 build host, 12 vCPU, 20 GB RAM, Ubuntu 24.04 userland.
- gcc 13.3.0, clang 18.1.3, python 3.14.9, platformio (`pio`).
- Upstream checkouts, probes and reference builds live outside the repository so the repo stays
  source-only; their paths are not part of this public baseline.

## Existing MeshCore fork (must remain untouched)

| Field | Value |
| --- | --- |
| Fork | `hermes-gadget/MeshCore-SignatureFreeZone` |
| Parent | `meshcore-dev/MeshCore` |
| Default branch | `signature-free-zone` |
| Head at baseline | `cf9c365ba17b707553e73a83182d38f6fe373c0d` |
| Last push | 2026-10-13 |

MeshBlood is a fresh standalone repository, not a fork. This fork is not modified by MeshBlood work.

## Known limitations at baseline

- No Blood source exists in this repository yet (M0).
- Upstream Blood has no ESP32-S3 target; Blood-ESP32 adds `esp32s3` (pinned above). On the Heltec
  V4 a Blood static library runs loops from runtime arguments, a timer callback, a software
  restart, a `std.buf` heap demo and two trap paths; two cold power-on boots each recorded the
  Blood results after the calls returned (docs/toolchain-feasibility.md). No radio code yet, and
  heap code only at `--opt 0`.
- The designated lab board is the Heltec WiFi LoRa 32 V4 attached to the Raspberry Pi (see
  [docs/legacy-rf-test-policy.md](docs/legacy-rf-test-policy.md)).

## Sync state

- Last sync check: 2027-01-02 — Blood-ESP32 `main` moved to `9a22c500a` (PR #18, Xtensa movemask
  lowering) and is pinned; MeshCore `main` equals its pin; upstream Blood `dev` has newer heads
  (observed only, the pin stays at `f7d9eb3e`).
- Sync procedure is specified in the execution brief §11 and will be documented in
  `docs/maintenance.md` in M8.

## Update check

`python3 tools/check_upstreams.py` is a read-only check: it compares the pins above with the
public heads of MeshCore `main`, Blood `dev` and Blood-ESP32 `main` through the GitHub API and
exits non-zero when a newer head is observed. It never fetches into the tree or moves a pin.

Latest run (2027-01-02): all three pins were found in this file and compared; MeshCore `main`
equals its pin, Blood-ESP32 `main` equals its pin, and upstream Blood `dev` has newer heads
(a new commit lands every few minutes — observed only, the pin stays at `f7d9eb3e`). Re-run the
command to see the current heads.
