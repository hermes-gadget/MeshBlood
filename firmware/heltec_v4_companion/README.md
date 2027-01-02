# Heltec V4 companion firmware (M5 slice 2)

**EXPERIMENTAL — NOT FOR DAILY USE.** Blood-authored MeshBlood companion
firmware for the Heltec WiFi LoRa 32 V4 (OLED). This slice boots the companion
role over USB Serial/JTAG with NVS-backed storage and a SX1262 radio bring-up:
heltec V4 board/FEM pins, chip init, LoRa parameters (915 MHz / 250 kHz / SF10
/ CR 4/5 / private sync word / CRC on / RX boosted gain) and continuous
receive with IRQ polling, per-packet RSSI/SNR status and the 64-sample
noise-floor average. **RF transmit stays refused** — `DeviceRadio.start_send_raw`
returns false, the lab allowlist is empty (`docs/legacy-rf-test-policy.md`).
No display, Wi-Fi, BLE, GPS or ADC battery reading is bound yet.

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
and moves GPIO/SPI bytes for the Blood SX1262 driver, then enters
`meshblood_firmware_run`; all radio, role and protocol logic is Blood.

Boot diagnostics on the serial console (see `docs/evidence/m5-radio-bringup.log`):

```
MeshBlood Heltec V4 companion boot (RX on, TX off)
MB:RADIO OK fem=kct8103l sf=10 bw=250000 cr=5 freq=915000000 errs=0 ptype=1 ver=SX1261 V
MB:RX-READY in_rx=1 noise=-93 raw=188
```
