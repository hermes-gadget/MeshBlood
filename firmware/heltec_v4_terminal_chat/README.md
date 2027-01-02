# Heltec V4 terminal chat firmware (M5 slice 6)

**EXPERIMENTAL — NOT FOR DAILY USE.** Blood-authored MeshBlood terminal chat
firmware for the Heltec WiFi LoRa 32 V4 (heltec_v4_terminal_chat env: OLED board
build flags, MAX_CONTACTS=350, MAX_GROUP_CHANNELS=1, console-only UI). Boots the
`simple_secure_chat` role — BaseChatMesh + Mesh/Dispatcher routing, the Public
channel, the terminal command set (`help`, `ver`, `card`, `list`, `time`,
`clock`, `send`, `public`, `set …`), identity/prefs/contact persistence in NVS,
and the 1.2 s flood self-advert — with the SX1262 radio (bench modem profile
915 MHz / 250 kHz / SF10 / CR 4/5 as the §9.2 lab test configuration, continuous
receive, real-modem airtime estimator) and the ESP32RTCClock-equivalent RTC
(system time restored from RTC NOINIT memory after reset, seed 1 Mar 2026,
`time <epoch>` + `clock`).

**RF transmit stays refused** — `DeviceRadio.start_send_raw` returns false, so
the boot self-advert and any `send`/`public` frame never reach the air. The I2C
external-RTC probe of `AutoDiscoverRTCClock` is not bound (no RTC chip is fitted
on this board; the ESP32RTCClock fallback is the effective clock). No display
UI, GPS, Wi-Fi or BLE is bound in this build.

Build from the MeshBlood repository root:

```sh
BLOOD_STD_STORE=/path/to/std-store BLOOD_CC=/path/to/esp-clang/bin/clang \
  blood build --target esp32s3 --opt s --emit staticlib -o firmware/heltec_v4_terminal_chat/main/libmeshblood.a
cd firmware/heltec_v4_terminal_chat
. /path/to/esp-idf/export.sh
export IDF_TOOLCHAIN=clang
idf.py set-target esp32s3
idf.py build
```

Boot diagnostics (see `docs/evidence/m5-terminal-chat.log`):

```
MeshBlood Heltec V4 terminal chat boot (RX on, TX off)
===== MeshCore Chat Terminal =====
WELCOME  NONAME
   (enter 'help' for basic commands)
MB:CHAT OK fem=kct8103l sf=10 bw=250000 cr=5 freq=915000000 rtc=1772323209 idp=189
MB:BATT raw=244 mv=4261
MB:CHAT RX-READY in_rx=1 noise=-94 mcu_c10=249
```
