# Platform support

Status at the M0 baseline (2027-01-01). Every cell is `not started` until there is evidence for
it. A build-only result is never recorded as a device result, and simulation is never recorded as
RF interoperability.

| Board / target | compile-link | host simulation | device boot | peripherals | real functionality | RF interoperability | Notes |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Heltec WiFi LoRa 32 V4 (ESP32-S3) — priority target | not started | not started | not started | not started | not started | not started | Lab board on the Raspberry Pi; RF-off required for future lab firmware, not implemented or validated; no RF transmission authorised. Toolchain evidence only (see docs/toolchain-feasibility.md): Blood-ESP32 compiles, links and runs small Blood programs on the board after a chip reset — no MeshBlood code exists yet |
| Other upstream ESP32 variants (44 other variant directories) | not started | not started | not started | not started | not started | not started | No hardware allocated |
| STM32 variants | not started | not started | not started | not started | not started | not started | No hardware allocated |
| nRF52 variants | not started | not started | not started | not started | not started | not started | No hardware allocated |
| rp2040 variants | not started | not started | not started | not started | not started | not started | No hardware allocated |
| Host simulation (deterministic virtual radio) | — | not started | — | — | not started | — | Simulator results are labelled simulator results |
| Linux host build of translated core/tests | not started | — | — | — | not started | — | Host tests only; not firmware evidence |

## Upstream target families

The pinned upstream tree contains 97 variant directories under `variants/` (45 ESP32, 42 nRF52,
6 STM32, 4 RP2040) and 51 board JSON definitions plus 4 linker scripts under `boards/` (see
`parity-manifest.json` entries `VAR-*` and `BOARD-*`).

Per-role applicability is **not recorded yet**: every ledger entry is `inventoried` and its
`roles`, `platforms`, `build_flags` and `requirement` fields are empty. Populating them is required
work before the affected subsystems are translated (execution brief §4).

## Evidence rules

- Toolchain support for the ESP32-S3 target itself is recorded in [docs/toolchain-feasibility.md](toolchain-feasibility.md) and in Blood-ESP32's boot record (pin `04de073`): IR emission, staticlib build and three boot demos on the Heltec V4.
- `compile-link`: the pinned Blood-ESP32 compiler produced an object/firmware for this target from
  Blood source, with the exact revisions recorded.
- `host simulation`: translated logic runs under the deterministic simulator on the host.
- `device boot`: the physical board boots a Blood-authored firmware image and produces its
  expected serial output after a cold boot.
- `peripherals`: the named peripheral (display, radio, storage, buttons, sensors) is exercised on
  the board.
- `real functionality`: the role's actual behaviour passes its role-level acceptance checks.
- `RF interoperability`: an independently authorised peer exchange on a verified lawful legacy
  profile (never the current UK main/narrow profile — see
  [legacy-rf-test-policy.md](legacy-rf-test-policy.md)).

## Per-family architecture, ABI and toolchain assessment

Measured from the pinned upstream tree (`platformio.ini` `platform =` chain per variant; 97
variant directories, 45 ESP32, 42 nRF52, 6 STM32, 4 RP2040):

| Upstream family (platform) | Variants | Architecture / ABI | Upstream toolchain | Blood-ESP32 status | Gap to a first build |
| --- | --- | --- | --- | --- | --- |
| ESP32-S3 (Xtensa LX7) — `espressif32@6.11.0`, incl. `heltec_v4`, `heltec_v4_r8`, `heltec_v3`, `xiao_s3` | 18 | 32-bit Xtensa LX7, ILP32, windowed ABI | Arduino-ESP32 2.x (GCC 8.4) | `esp32s3` target exists (Phase A/C); scalar staticlib links and starts | export-wrapper thread-local frames, heap, timers, peripherals; C ABI borrowed from SysV64 |
| ESP32 (Xtensa LX6) — `espressif32@6.11.0` | 19 | 32-bit Xtensa LX6, ILP32 | Arduino-ESP32 2.x | none | new LX6 target row + runtime |
| ESP32-C3 (RISC-V RV32IMC) — `espressif32@6.11.0` | 5 | 32-bit RISC-V ILP32 | Arduino-ESP32 2.x | none | new RISC-V target row + ABI + runtime |
| ESP32-C6 (RISC-V) — pioarduino `platform-espressif32` 53.03.13 | 3 | 32-bit RISC-V ILP32 | Arduino-ESP32 3.x | none | new RISC-V target row |
| nRF52 (Cortex-M4F) — `nordicnrf52` (Adafruit nRF52 fork) | 42 | 32-bit ARMv7E-M Thumb-2, AAPCS | arm-none-eabi GCC | none | ARMv7E-M target row (upstream Blood has aarch64, no 32-bit ARM), AAPCS classifier |
| STM32WL (Cortex-M4 + M0+ radio) — `ststm32@19.7.1` | 6 | 32-bit ARMv7E-M Thumb-2, AAPCS | arm-none-eabi GCC | none | ARMv7E-M target row; dual-core radio coprocessor boundary |
| RP2040 (Cortex-M0+) — `platform-raspberrypi` (earlephilhower) | 4 | 32-bit ARMv6-M Thumb, AAPCS | arm-none-eabi GCC | none | ARMv6-M target row |

Notes: the ESP32 families come from two Arduino-ESP32 major versions (2.x for LX6/LX7/C3,
3.x for C6 only), so their SDK boundaries differ. The Xtensa profile currently borrows the SysV64
C ABI classifier (pointer width checked); ARM/RISC-V rows will need their own classifiers rather
than a borrowed one.
