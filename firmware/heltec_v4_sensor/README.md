# Heltec V4 sensor firmware (M5 slice 9)

**EXPERIMENTAL — NOT FOR DAILY USE.** Blood-authored MeshBlood sensor firmware for
the Heltec WiFi LoRa 32 V4 (heltec_v4_sensor env: ADVERT_NAME "Heltec v4 Sensor",
ADMIN_PASSWORD "password", SSD1306 OLED with the server UI task). Boots the
`simple_sensor` role with `SensorAppState` (battery time series, low/critical
battery triggers, the `magic` custom command) — sensor CLI, ACL, region map,
telemetry and alert queue, and the 16 s zero-hop boot advert — with the SX1262
radio (bench modem profile 915 MHz / 250 kHz / SF10 / CR 4/5 as the §9.2 lab
test configuration, continuous receive) and the Heltec V4 board adapter (battery
ADC, MCU temperature, KCT8103L FEM rxgain, RTC, reset-reason strings).
Preferences, identity, ACL, regions and packet log persist in NVS.

**RF transmit stays refused** — adverts and alert/telemetry pushes never reach
the air. The SSD1306 OLED shows the server UI screens (boot screen, node name/FREQ/SF/
BW/CR, 20 s auto-off, GPIO0 user button click/long-press handling that is host-tested
only). No Ethernet, GPS, Wi-Fi, BLE or sensor drivers are bound (the `io` command reads
the MainBoard default 0).

Build from the MeshBlood repository root:

```sh
BLOOD_STD_STORE=/path/to/std-store BLOOD_CC=/path/to/esp-clang/bin/clang \
  blood build --target esp32s3 --opt s --emit staticlib -o firmware/heltec_v4_sensor/main/libmeshblood.a
cd firmware/heltec_v4_sensor
. /path/to/esp-idf/export.sh
export IDF_TOOLCHAIN=clang
idf.py set-target esp32s3
idf.py build
```

Boot diagnostics (see `docs/evidence/m5-sensor.log`):

```
MeshBlood Heltec V4 sensor boot (RX on, TX off)
MB:SENSOR OK fem=kct8103l sf=10 bw=250000 cr=5 freq=915000000 lna=1 id=ok idp=189 rtc=1772324293 reset=Unknown reset reason (11)
MB:BATT raw=244 mv=4261
MB:SENSOR RX-READY in_rx=1 rx=0 mcu_c10=259
```
