# Heltec V4 KISS modem firmware (M5 slice 5)

**EXPERIMENTAL — NOT FOR DAILY USE.** Blood-authored MeshBlood KISS TNC firmware
for the Heltec WiFi LoRa 32 V4 (heltec_v4_kiss_modem build configuration: base
board, no OLED/UI). Boots the standalone `KissModem` role — KISS byte stream
over USB Serial/JTAG, SetHardware commands, identity file in NVS, two-slot
encoded-frame queue and the p-persistent CSMA TX state machine — with the
SX1262 radio (heltec V4 board/FEM pins, bench modem profile 915 MHz / 250 kHz /
SF10 / CR 4/5 as the §9.2 lab test configuration, continuous receive, noise-floor
calibration every 2 s) and the Heltec V4 board subset the role calls (battery
ADC, on-die MCU temperature, KCT8103L FEM rxgain via the board CLI text,
manufacturer name by FEM type). KISS `SET_RADIO` retunes the SX1262 from the
host and prints an `MB:KISS CFG` marker with the modem the chip holds.
**RF transmit stays refused** — `DeviceRadio.start_send_raw` returns false, so a
KISS TX attempt ends with a `HW_RESP_TX_DONE` failure and never reaches the PA.
No display, Wi-Fi, BLE, GPS, sensors or user button is bound in this build.

Build from the MeshBlood repository root:

```sh
BLOOD_STD_STORE=/path/to/std-store BLOOD_CC=/path/to/esp-clang/bin/clang \
  blood build --target esp32s3 --opt s --emit staticlib -o firmware/heltec_v4_kiss_modem/main/libmeshblood.a
cd firmware/heltec_v4_kiss_modem
. /path/to/esp-idf/export.sh
export IDF_TOOLCHAIN=clang
idf.py set-target esp32s3
idf.py build
```

The C shim in `main/main.c` installs ESP-IDF services (NVS, USB Serial/JTAG,
timer, RNG, reset, ADC oneshot, on-die temperature sensor) and moves bytes for
the Blood layers, then calls `meshblood_kiss_firmware_run` (exported from
`src/platform/kiss_firmware.blood`); the companion firmware live at the same time
in the static library exports `meshblood_firmware_run` and is not referenced by
this app.

Boot diagnostics (see `docs/evidence/m5-kiss-modem.log`):

```
MeshBlood Heltec V4 KISS modem boot (RX on, TX off)
MB:KISS OK fem=kct8103l sf=10 bw=250000 cr=5 freq=915000000 id=ok idp=189
MB:BATT raw=244 mv=4261 mcu_c10=249
MB:KISS RX-READY in_rx=1 noise=-94 rx=0
```
