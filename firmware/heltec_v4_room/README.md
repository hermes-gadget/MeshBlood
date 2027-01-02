# Heltec V4 room server firmware (M5 slice 8)

**EXPERIMENTAL — NOT FOR DAILY USE.** Blood-authored MeshBlood room server firmware
for the Heltec WiFi LoRa 32 V4 (heltec_v4_room_server env: ADVERT_NAME "Heltec Room",
ADMIN_PASSWORD "password", ROOM_PASSWORD "hello", SSD1306 OLED with the server UI task,
MAX_UNSYNCED_POSTS 32). Boots the `simple_room_server` role — room CLI, post
store, ACL, region map, packet counters and the 16 s zero-hop boot advert — with
the SX1262 radio (bench modem profile 915 MHz / 250 kHz / SF10 / CR 4/5 as the
§9.2 lab test configuration, continuous receive) and the Heltec V4 board adapter
(battery ADC, MCU temperature, KCT8103L FEM rxgain, RTC, reset-reason strings).
Preferences, identity, ACL, regions and packet log persist in NVS.

**RF transmit stays refused** — `advert`, `room.post` pushes and all forwarding
never reach the air. The SSD1306 OLED shows the server UI screens (boot screen, node
name/FREQ/SF/BW/CR, 20 s auto-off, GPIO0 user button click/long-press handling that is
host-tested only). No Ethernet, GPS, Wi-Fi, BLE, sensor drivers or bridge is bound.

Build from the MeshBlood repository root:

```sh
BLOOD_STD_STORE=/path/to/std-store BLOOD_CC=/path/to/esp-clang/bin/clang \
  blood build --target esp32s3 --opt s --emit staticlib -o firmware/heltec_v4_room/main/libmeshblood.a
cd firmware/heltec_v4_room
. /path/to/esp-idf/export.sh
export IDF_TOOLCHAIN=clang
idf.py set-target esp32s3
idf.py build
```

Boot diagnostics (see `docs/evidence/m5-room.log`):

```
MeshBlood Heltec V4 room server boot (RX on, TX off)
MB:ROOM OK fem=kct8103l sf=10 bw=250000 cr=5 freq=915000000 id=ok idp=189 rtc=1772323956 reset=Unknown reset reason (11)
MB:BATT raw=244 mv=4261
MB:ROOM RX-READY in_rx=1 rx=0 mcu_c10=259
```
