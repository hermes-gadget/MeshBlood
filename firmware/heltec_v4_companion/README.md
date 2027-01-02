# Heltec V4 companion firmware (M5 slice 1)

**EXPERIMENTAL — NOT FOR DAILY USE.** Blood-authored MeshBlood companion
firmware for the Heltec WiFi LoRa 32 V4 (OLED). This slice boots the companion
role over USB Serial/JTAG with NVS-backed storage and **RF transmit disabled**
(the radio driver returns to the radio slice). No display, Wi-Fi, BLE, GPS,
ADC battery reading or SX1262 peripheral is bound yet.

Build from the MeshBlood repository root:

```sh
BLOOD_STD_STORE=/path/to/std-store BLOOD_CC=/path/to/esp-clang/bin/clang \
  blood build --target esp32s3 --opt 0 --emit staticlib -o firmware/heltec_v4_companion/main/libmeshblood.a
cd firmware/heltec_v4_companion
. /path/to/esp-idf/export.sh
export IDF_TOOLCHAIN=clang
idf.py set-target esp32s3
idf.py build
```

The C shim in `main/main.c` only installs ESP-IDF services and enters
`meshblood_firmware_run`; all role logic is Blood.
