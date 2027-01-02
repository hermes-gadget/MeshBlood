# Heltec V4 repeater firmware (M5 slice 7)

**EXPERIMENTAL — NOT FOR DAILY USE.** Blood-authored MeshBlood repeater firmware
for the Heltec WiFi LoRa 32 V4 (heltec_v4_repeater env: OLED board flags,
MAX_NEIGHBOURS=50, console-only). Boots the `simple_repeater` role — the
dispatcher/Mesh routing, admin CLI over USB console, ACL, region map, neighbour
table, rate limiters, packet counters and the 1.2 s boot advert — with the
SX1262 radio (bench modem profile 915 MHz / 250 kHz / SF10 / CR 4/5 as the §9.2
lab test configuration, continuous receive) and the Heltec V4 board adapter
(battery ADC, on-die MCU temperature, KCT8103L FEM rxgain, ESP32RTCClock-
equivalent RTC, ESP32 reset-reason strings). Preferences (`/prefs.json`),
identity (`/identity/_main.id`) and the other role files persist in NVS.

**RF transmit stays refused** — `DeviceRadio.start_send_raw` returns false, so
`advert` and any forwarding never reach the air. The SSD1306 OLED (I2C 17/18, reset 21,
address 0x3C) is bound with the server UI task (boot screen, node name/FREQ/SF/BW/CR
screen, 20 s auto-off, GPIO0 user button click wake / 1000 ms long-press screen
hand-off; the button actions are host-tested but were not physically pressed). No
Ethernet, GPS, Wi-Fi, BLE, sensor drivers or bridge is bound; power saving's deep sleep is a
blocking wait in this build (the receiver keeps listening); `power off` records
the request and parks the shell (no battery-latched cutoff is wired).

Build from the MeshBlood repository root:

```sh
BLOOD_STD_STORE=/path/to/std-store BLOOD_CC=/path/to/esp-clang/bin/clang \
  blood build --target esp32s3 --opt s --emit staticlib -o firmware/heltec_v4_repeater/main/libmeshblood.a
cd firmware/heltec_v4_repeater
. /path/to/esp-idf/export.sh
export IDF_TOOLCHAIN=clang
idf.py set-target esp32s3
idf.py build
```

Boot diagnostics (see `docs/evidence/m5-repeater.log`):

```
MeshBlood Heltec V4 repeater boot (RX on, TX off)
MB:REPEATER OK fem=kct8103l sf=10 bw=250000 cr=5 freq=915000000 id=ok idp=189 rtc=1772323474 reset=Unknown reset reason (11)
MB:BATT raw=244 mv=4261
MB:REPEATER RX-READY in_rx=1 noise=-73 rx=0 mcu_c10=259
```
