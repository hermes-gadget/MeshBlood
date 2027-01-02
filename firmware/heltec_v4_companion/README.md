# Heltec V4 companion firmware (M5 slice 4)

**EXPERIMENTAL — NOT FOR DAILY USE.** Blood-authored MeshBlood companion
firmware for the Heltec WiFi LoRa 32 V4 (OLED). This slice boots the companion
role over USB Serial/JTAG with NVS-backed storage, a SX1262 radio bring-up
(heltec V4 board/FEM pins, chip init, bench modem profile 915 MHz / 250 kHz /
SF10 / CR 4/5 as the lab test configuration, private sync word, CRC on,
continuous receive with IRQ polling, per-packet RSSI/SNR status and the
64-sample noise-floor average), the role's loaded `RadioPrefs` applied to the
chip after `begin` (and on every change, e.g. USB `CMD_SET_RADIO_PARAMS`), and
the Heltec V4 board peripherals wired so far: battery ADC
(`CMD_GET_BATT_AND_STORAGE`), FEM-type manufacturer name
("Heltec V4.3 OLED" on the KCT8103L V4.3 board), the KCT8103L LNA gain control
with `get/set radio.fem.rxgain` + `fem_rxgain` persistence, and
`set radio.rxgain on|off` writing the SX126x RX boosted gain.
**RF transmit stays refused** — `DeviceRadio.start_send_raw` returns false, the
lab allowlist is empty (`docs/legacy-rf-test-policy.md`). The modem runs the
§9.2 lab bench profile, never the UK main/narrow profile. No display, Wi-Fi,
BLE, GPS or user button is bound yet.

Build from the MeshBlood repository root:

```sh
BLOOD_STD_STORE=/path/to/std-store BLOOD_CC=/path/to/esp-clang/bin/clang \
  blood build --target esp32s3 --opt s --emit staticlib -o firmware/heltec_v4_companion/main/libmeshblood.a
cd firmware/heltec_v4_companion
. /path/to/esp-idf/export.sh
export IDF_TOOLCHAIN=clang
idf.py set-target esp32s3
idf.py build
```

The C shim in `main/main.c` installs ESP-IDF services, initialises the SPI bus
and ADC oneshot, and moves GPIO/SPI/ADC values for the Blood drivers, then
enters `meshblood_firmware_run`; all radio, board policy, role and protocol
logic is Blood.

Boot diagnostics on the serial console (see `docs/evidence/m5-radio-bringup.log`,
`docs/evidence/m5-board-peripherals.log` and `docs/evidence/m5-radio-apply.log`):

```
MeshBlood Heltec V4 companion boot (RX on, TX off)
MB:RADIO OK fem=kct8103l sf=10 bw=250000 cr=5 freq=915000000 errs=0 ptype=1 ver=SX1261 V
MB:RADIO CFG sf=10 bw=250000 cr=5 freq=915000000 rxgain=1
MB:BATT raw=244 mv=4261
MB:RX-READY in_rx=1 noise=-93 raw=188
```
