# Platform support

Status at M5 (2027-01-02). Every cell is `not started` until there is evidence for it. A
build-only result is never recorded as a device result, and simulation is never recorded as RF
interoperability.

| Board / target | compile-link | host simulation | device boot | peripherals | real functionality | RF interoperability | Notes |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Heltec WiFi LoRa 32 V4 (ESP32-S3) — priority target | done — Blood-ESP32 `esp32s3` staticlib linked into an ESP-IDF v6.1.1 app | not a simulator: 864 host unit/golden tests cover the role logic; no device simulator | done — cold boot, DTR/RTS reset and saved-preference restore on the lab board (evidence `m5-usb-device-info.log`, `m5-radio-bringup.log`, `m5-board-peripherals.log`, `m5-radio-apply.log`, `m5-kiss-modem.log`, `m5-terminal-chat.log`, `m5-repeater.log`, `m5-room.log`, `m5-sensor.log`, `m5-oled-ui.log`, `m5-espnow-bridge.log`, `m5-companion-wifi.log`, `m5-companion-ble.log`, `m5-companion-ui.log`, `m5-final-pass.log`) | partial — SX1262 RX + noise floor + RX boosted gain, KCT8103L LNA control, battery ADC, MCU temperature, RTC, USB Serial/JTAG, SSD1306 OLED over I2C (screens rendered by the server UI task and, on the three companion shells, the companion-new UI task; device frame hashes equal the host renderer; a frame whose chunk fails after the I2C timeout retry is re-sent on the next pass), GPIO0 user button read (click/long-press state machine host-tested, not physically pressed), Wi-Fi station + ESP-NOW broadcast for the ESP-NOW bridge repeater (no over-the-air peer), NimBLE BLE peripheral for the BLE companion (MeshCore UART service, LE SC MITM bond, random per-boot PIN while the display is bound; saved ble.pin wins and the static 123456 is the display-init-failed fallback); NOT GPS/sensor drivers | partial — companion role over USB (device query, time, battery/storage, CLI commands, radio params apply/retune, `set radio.rxgain`, `get/set radio.fem.rxgain`, prefs persistence) KISS modem shell over USB (SetHardware commands, GET/SET_RADIO retune, refused TX -> TX_DONE 0x00) and terminal chat shell over USB (welcome, help/ver/time/clock/card, RTC with NOINIT backup, boot advert created with TX refused) repeater shell over USB (console CLI: role/name/public.key/radio, advert, stats-radio/core, fem rxgain and name persisted in NVS, OLED server UI) and room server shell over USB (role/name/public.key/radio, get acl, room.post, setperm, stats JSON, OLED server UI) and sensor shell over USB (role/name/public.key/radio, magic, get acl, stats JSON, LNA from the loaded fem_rxgain, OLED server UI); OLED UI bound for repeater/room/sensor and the three companion shells (companion-new UI task, GPIO0 button, RTC); plus the ESP-NOW bridge repeater shell (bridge.type/enabled/delay/channel/secret/source CLI, espnow begin/stop/restart on the device, `MB:BRIDGE espnow running`) plus the companion Wi-Fi firmware (TCP frame transport on :5000, Wi-Fi STA join/reconnect via saved `wifi.ssid`/`wifi.pwd` prefs or the upstream placeholder build flags, DEVICE_INFO + CLI over TCP evidenced; no mDNS advertisement) and the companion BLE firmware (NimBLE peripheral + Wi-Fi endpoint behind one MultiSerialInterface, pairing/bond + GATT UART service + CMD_DEVICE_QUERY/CMD_GET_DEVICE_TIME over notify evidenced with btmon); no radio messaging (RX only) | not started — RF transmit refused, allowlist empty | Lab test configuration (§9.2): bench modem 915 MHz / 250 kHz / SF10 / CR4/5, RX only; pinned production env defaults (869.618/62.5/SF8) are not used on the lab board. Evidence covers the nine Heltec V4 shells above (companion USB, companion Wi-Fi, companion BLE, KISS modem, terminal chat, repeater, ESP-NOW bridge repeater, room server, sensor) plus the companion display UI (`m5-companion-ui.log`) and the M5 final pass (`m5-final-pass.log`: all nine shells rebuilt at the final revision and re-flashed with boot markers and console/protocol probes); Wi-Fi mDNS advertisement, expansion-kit sensor bus, GPS/sensor drivers, the companion physical-button and deep-sleep paths, OLED/TFT/R8 display variants and the other non-OLED env variants are not built or evidenced |
| Other upstream ESP32 variants (44 other variant directories) | not started | not started | not started | not started | not started | not started | No hardware allocated |
| STM32 variants | not started | not started | not started | not started | not started | not started | No hardware allocated |
| nRF52 variants | not started | not started | not started | not started | not started | not started | No hardware allocated |
| rp2040 variants | not started | not started | not started | not started | not started | not started | No hardware allocated |
| Host simulation (deterministic virtual radio) | — | not started | — | — | not started | — | Simulator results are labelled simulator results |
| Linux host build of translated core/tests | done — `blood check` clean; unit/golden/differential suites 864/864 | — | — | — | done — host-testable role logic | — | Host tests only; not firmware evidence |

## Upstream target families

The pinned upstream tree contains 97 variant directories under `variants/` (45 ESP32, 42 nRF52,
6 STM32, 4 RP2040) and 51 board JSON definitions plus 4 linker scripts under `boards/` (see
`parity-manifest.json` entries `VAR-*` and `BOARD-*`).

Requirement text, behaviour, destinations, symbols, tests, build flags and per-role applicability
are recorded in `parity-manifest.json` for the translated entries (M4 sign-off); files left
inventoried keep empty metadata with `notes` naming what is still missing. The Heltec V4 firmware
binding is the only board binding with device evidence so far.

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
