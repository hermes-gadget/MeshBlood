# MeshBlood Heltec V4 companion BLE firmware (`heltec_v4_companion_ble`)

**EXPERIMENTAL — NOT FOR DAILY USE.**

Blood-language firmware for the Heltec WiFi LoRa 32 V4 (ESP32-S3, SX1262, KCT8103L FEM,
SSD1306 OLED) reproducing the upstream `heltec_v4_companion_radio_ble` env: the companion
radio role (`examples/companion_radio`) with BLE (`BLE_PIN_CODE=123456` dynamic rule,
`OFFLINE_QUEUE_SIZE=256`), `ENABLE_WIFI_INTERFACE` + `ENABLE_ESP_MDNS`, no
`ENABLE_USB_INTERFACE`.

- Entry: `meshblood_ble_firmware_run` (Blood `src/platform/companion_ble_firmware.blood`),
  selected in `main/main.c`; project name `meshblood_companion_ble`. The C shim only moves
  bytes through ESP-IDF/NimBLE; all queueing, framing and role policy is Blood.
- Transports: both upstream BLE-build interfaces register in one `MultiSerialInterface`
  via `meshblood.platform.AllTransports` (`src/platform/companion_transport.blood`):
  `SerialBleInterface` (`src/platform/serial_ble.blood`, upstream
  `helpers/esp32/SerialBLEInterface`) and `SerialWifiInterface` (TCP :5000, as in the
  Wi-Fi shell).
- BLE: NimBLE peripheral in `main/main.c` (`mb_ble_*` shim): MeshCore UART service
  `6E400001-B5A3-F393-E0A9-E50E24DCCA9E` with RX write `...0002` and TX notify `...0003`
  (both encrypted + MITM-authenticated), LE Secure Connections + MITM + bonding with a
  static passkey (`ble_sm_configure_static_passkey`, bonds in NVS), advertising with the
  128-bit service UUID plus scan-response name `MeshCore-<name>`, `@@MAC` name
  substitution, and a 4-deep ring of written frames. Each write is one companion frame
  (raw payload, no serial `'<'` header) and each notification is one queued frame,
  spaced 60 ms apart by the Blood `SerialBleInterface` (`SBLE_WRITE_MIN_INTERVAL`), with
  the upstream 1 s advertising restart after a disconnect and the "stop advertising on
  authenticated connect" rule. Preferred ATT MTU is 185 (upstream sets 176) so any
  `MAX_FRAME_SIZE` (176-byte) frame fits one notification.
- PIN: `companion_ble_setup` gives the dynamic random PIN only when a display is present
  (`display_class && display_ready && BLE_PIN_CODE == 123456`). This build binds the SSD1306
  OLED to the companion-new UI task (`src/platform/companion_ui.blood`), so on a healthy
  panel the PIN is drawn from the role RNG in 100000..999999 each boot (`MB:BLE began=1
  pin=<random>`); a saved `ble.pin` still wins, and a failed display init falls back to the
  static `123456` with no RNG draw. The BLE page of the UI shows the radio state icon.
- Memory: to fit the BLE controller beside the 128 KiB Blood main stack the ESP-IDF main
  task stack is 64 KiB and the NimBLE roles/config are trimmed (`MAX_CONNECTIONS=1`,
  no central/observer, no 5.0 features, `BT_CTRL_BLE_MAX_ACT=2`, msys pools 8/8). Boot
  prints `MB:BLE init rc=0 heap=... dma=...` (measured 42,384 B free heap, 34,596 B
  DMA/internal-free after NimBLE init).
- Boot markers: `MB:BLE began=1 pin=<random-or-saved> prefix=MeshCore- name=<node>`,
  `MB:BLE init rc=0 ...`, `MB:BLE client connected/gone`, `MB:BLE wr len=<n>`,
  `MB:BLE ev=connect/disconnect/enc st=<status>`. Evidence: `docs/evidence/m5-companion-ble.log`.
- Display: SSD1306 OLED + companion-new UI task + GPIO0 button (`companion_ui.blood`,
  `MB:UI frame fb=...` markers; host recomputation via `meshblood.platform.main`), RTC
  NOINIT clock bound; the 3400 mV low-battery auto screen applies to this env only.
- Known gaps: Wi-Fi mDNS advertisement is not wired (the IDF mDNS component is absent from the pinned
  toolchain; the same boundary as the Wi-Fi shell); no expansion-kit sensors; no GPS.

Written in Blood; the C shim only moves bytes through ESP-IDF/NimBLE. Licence: MIT (see
the repository root).
