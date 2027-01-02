# MeshBlood Heltec V4 companion Wi-Fi firmware (`heltec_v4_companion_wifi`)

**EXPERIMENTAL — NOT FOR DAILY USE.**

Blood-language firmware for the Heltec WiFi LoRa 32 V4 (ESP32-S3, SX1262, KCT8103L FEM,
SSD1306 OLED) reproducing the upstream `heltec_v4_companion_radio_wifi` env: the
companion radio role (`examples/companion_radio`) with `ENABLE_WIFI_INTERFACE`, a Wi-Fi
station link and the TCP frame transport on port 5000 (no USB companion interface).

- Entry: `meshblood_firmware_wifi_run` (Blood `src/platform/companion_wifi_firmware.blood`),
  selected in `main/main.c`; project name `meshblood_companion_wifi`.
- Transport: `src/platform/serial_wifi.blood` implements upstream
  `helpers/wifi/SerialWifiInterface` (frames `'<' + uint16 LE length + payload` from the
  app, `'>' + length + payload` to the app, 4-deep queue, oversize/wrong-type skip) over
  the lwIP TCP server in `main/main.c` (`mb_wifi_*` / `mb_tcp_*` shim).
- Wi-Fi: station join handled by `HeltecV4Platform` wifi requests/events; SSID and
  password come from the saved prefs (`wifi.ssid`, `wifi.pwd`, `wifi.enabled`), set over
  the companion CLI (`set wifi.ssid ...`, `set wifi.pwd ...`, then reboot) or from the
  build flags whose upstream defaults are the `"myssid"` / `"mypwd"` placeholders (this
  repo ships the placeholders; never commit real credentials). The role retries a
  dropped link every 10 s.
- Boot: bench LoRa profile 915 MHz / 250 kHz / SF10 / CR4.5 with LoRa TX refused; serial
  markers `MB:WIFI began=1 port=5000`, `MB:WIFI up ip=<addr>`, `MB:TCP client
  connected/gone`. Evidence: `docs/evidence/m5-companion-wifi.log`.
- Display: SSD1306 OLED + companion-new UI task + GPIO0 button (`src/platform/companion_ui.blood`,
  `MB:UI frame fb=` markers, host recomputation via `blood run meshblood.platform.main`);
  the Wi-Fi build shows the IP line on the home page and has no BLE page. RTC NOINIT clock
  bound (seed 1 Mar 2026, set via CMD_SET_DEVICE_TIME).
- Known gaps: no mDNS advertisement (ENABLE_ESP_MDNS is not wired - the IDF mDNS
  component is absent from the pinned toolchain); no BLE transport. The TCP link carries
  the normal companion protocol (device query, CLI, messages).

Written in Blood; the C shim only moves bytes through ESP-IDF. Licence: MIT (see the
repository root).
