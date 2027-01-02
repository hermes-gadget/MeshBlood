# MeshBlood Heltec V4 ESP-NOW bridge repeater (`heltec_v4_repeater_bridge_espnow`)

**EXPERIMENTAL — NOT FOR DAILY USE.**

Blood-language firmware for the Heltec WiFi LoRa 32 V4 (ESP32-S3, SX1262, KCT8103L FEM,
SSD1306 OLED) reproducing the upstream `heltec_v4_repeater_bridge_espnow` env: the
repeater role from `examples/simple_repeater` with the `WITH_ESPNOW_BRIDGE` build
(`ESPNowBridge`, `src/helpers/bridges/ESPNowBridge.cpp`) instead of `NullBridge`.

- Entry: `meshblood_repeater_espnow_firmware_run` (Blood
  `src/platform/repeater_firmware.blood`, `repeater_firmware_run_with(REPEATER_BRIDGE_ESPNOW)`),
  selected in `main/main.c`; project name `meshblood_espnow_repeater`.
- Bridge: `src/platform/espnow_bridge.blood` (Fletcher-16, 0xC03E magic, XOR with
  `bridge_secret`, duplicate gate) driven by the ESP-NOW byte transport in `main/main.c`
  (`mb_espnow_*`: Wi-Fi STA, channel from prefs, `esp_now_init`, broadcast peer, RX ring).
- Boot defaults: bench profile 915 MHz / 250 kHz / SF10 / CR4.5, LoRa TX refused; bridge
  state and channel/secret come from the saved prefs (`bridge.enabled`,
  `bridge.channel`, `bridge.secret`, `bridge.delay`, `bridge.source` CLI keys).
- CLI on USB serial: `get bridge.type` -> `espnow`, `set bridge.enabled on|off`,
  `set bridge.channel 1..14`, `set bridge.secret <text>`, `set bridge.delay <ms>`,
  `set bridge.source tx|rx`, plus the repeater CLI and the OLED server UI screens.
- The ESP-NOW bridge is a network-isolation aid only: the XOR secret is upstream's
  non-cryptographic design and is not a security boundary.

Not covered: over-the-air ESP-NOW frames to a second peer (no second device); see
`docs/evidence/m5-espnow-bridge.log`. Written in Blood; the C shim only moves bytes
through ESP-IDF. Licence: MIT (see the repository root).
