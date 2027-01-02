# Changelog

## 0.0.81 — 2027-01-02 (M5 final pass: pin Blood-ESP32 9a22c500a, SSD1306 flush self-heal)

- Blood-ESP32 pin bumped `1c8f0842b` -> `9a22c500a835eb2f7356d9dc763f4317aa6bb03b`: PR #18
  ("compiler/llvm/simd: scalar Xtensa Movemask lowering (fixes #17)", the squash merge of the
  branch the M5 slices built as `1c8f0842b` + PR #18). UPSTREAM.md prose + toolchain table row
  and docs/toolchain-feasibility.md updated. A compiler built from the pinned commit with the
  0.0.29 bootstrap differs from `/tmp/blood-m5h3` only in the embedded linker-version string
  (21 bytes at one offset); with its own std store it runs tests/unit 864/864 and reproduces
  `firmware/heltec_v4_repeater/main/libmeshblood.a` byte-for-byte
  (md5 555f3922d0e21f256a01487364c130fa).
- `Ssd1306`: `ssd1306_bus_service` re-dirties the frame when `flush_errors > 0`, so a data
  chunk that failed even after the 5 ms retry is re-sent in full on the next loop pass
  instead of leaving a 16-pixel strip stale. Trigger: the M5 final pass saw one splash chunk
  fail all retries (`oled_errs=1`) in one pre-self-heal Wi-Fi companion boot; 13 further
  Wi-Fi companion boots and the companion USB/BLE boots then showed `oled_errs=0`.
- `docs/evidence/m5-final-pass.log`: all nine Heltec V4 shells rebuilt at this revision and
  re-flashed — binaries with md5/size, boot markers, and the USB / TCP / KISS / console
  probes for the companion USB, companion Wi-Fi, companion BLE, KISS modem, terminal chat,
  repeater, room server, sensor and ESP-NOW bridge repeater shells (boot I2C timeout counts
  0-5 per boot, every frame `oled_errs=0`).
- README updated for M4/M5 status, layout, 864 host tests and the Blood-ESP32 pin;
  docs/platform-support.md (final-pass evidence, self-heal note, 864/864 host row),
  docs/core-translation.md (I2C retry wording + M5 final pass section),
  docs/legacy-rf-test-policy.md (nine shells) updated.
- Tests: tests/unit 864/864 (fresh run); `blood check` ok; lint clean on `ssd1306.blood`;
  ledger unchanged (988 entries, 929 inventoried, 59 host verified).

## 0.0.80 — 2027-01-02 (M5: companion display UI, companion RTC binding)

- New `src/core/display_text.blood`: DisplayDriver base-body helpers as free functions
  (`translate_utf8_to_blocks`, `draw_text_left_align`/`draw_text_right_align`,
  `draw_text_ellipsized`, `print_word_wrap_default`), printf-shaped float/int
  formatting and `ui_datetime_from_epoch` (RTClib civil UTC fields). Adaptation:
  non-ASCII runs become `?` because Blood `str` cannot hold the CP437 0xDB block.
- New `src/platform/companion_ui.blood` + `companion_ui_icons.blood`: translation of
  upstream `helpers/ui/companion-new/UITask.{h,cpp}` (splash, home pages FIRST/RECENT/
  RADIO/BLUETOOTH/ADVERT/GPS/DISCOVERY/SHUTDOWN, message preview, alert popup, page
  input, discovery, recents, BLE toggle, GPS toggle/trigger, advert, hibernate arm,
  auto-off, 3400 mV low-battery screen for the BLE env, `CompanionUiListener` event
  adapter). Heltec V4 build flags are `CompanionUiFlags`; requests (advert, discover,
  BLE toggle, GPS, prefs save, hibernate, low battery) are returned to the shell.
- New `src/platform/ui_frame_hash.blood`: host entry `meshblood.platform.main`
  (`blood run meshblood.platform.main -- splash | home ...`) recomputing the device
  `MB:UI frame fb=` FNV-1a hashes; golden hashes in `companion_ui_tests.blood`.
- `tests/unit/companion_ui_tests.blood` (+44) and one `heltec_v4_tests` epoch test:
  tests/unit 864/864 with compiler `/tmp/blood-m5h3`; `blood check` ok; lint clean on
  changed files (remaining companion_mesh unwired_export warnings are pre-existing).
- Companion shells (`firmware.blood`, `companion_wifi_firmware.blood`,
  `companion_ble_firmware.blood`): SSD1306 init + "Loading..." splash before radio,
  `companion_ui_begin` after interface start, UI step after `app_step`, GPIO0
  `MomentaryButton`, `MB:UI frame fb=... oled_errs=` markers, discovered-contact name
  lookup (`CompanionNode.ui_discover_contact_name`), per-shell flags
  (Wi-Fi IP lines, BLE page + random PIN + 3400 mV auto screen).
- Companion RTC binding: `mb_rtc_begin/get/set/tick` added to the three companion C
  shims (NOINIT backup, 1 Mar 2026 seed); `platform.now` is now the RTC epoch,
  `set_epoch` raises `time_set_requested` and the shell persists it (CLI/CMD_SET_DEVICE_TIME).
- `DeviceAbi` gains `power_off` (`mb_power_off`, PA rail hold + esp_deep_sleep_start,
  all wakeups disabled) in all nine firmware `main.c`; `Ssd1306` gains `flush_errors`
  and a one-shot chunk retry (5 ms) with the C transmit timeout raised to 500 ms.
- Device evidence `docs/evidence/m5-companion-ui.log`: final binaries USB
  2,235,904 B md5 74864abc72d8aa14ff2a4af251d09f61, Wi-Fi 2,924,592 B md5
  6b62aeb68b6a8b336d74b524c0c1f7ee, BLE 3,187,440 B md5 0da1f1b072b9d2c9771fb45589c2093b;
  splash/home/clock/IP/connected frames match the host hash tool exactly; dynamic BLE
  PIN 584072 paired/bonded, then saved pin 424242 won; Wi-Fi joined 192.168.1.214 with
  credentials written over BLE CLI; TCP DEVICE_INFO answered while the UI showed
  `conn=1`. Physical button presses, hibernate and low-battery deep sleep are host-tested
  only; GPS page renders from the CliSensors stub (NMEA provider is the M6 boundary).
- `docs/platform-support.md` updated: OLED UI now bound for the companion shells, dynamic
  BLE PIN active, 864 host tests; firmware READMEs updated.

## 0.0.79 — 2027-01-02 (M5: companion BLE transport on Heltec V4)

- New `src/platform/serial_ble.blood`: upstream `helpers/esp32/SerialBLEInterface`
  state machine (4-deep TX/RX frame queues, 60 ms notify spacing, unsigned-wrap
  `isWriteBusy`, connect/disconnect transitions with queue clear + 1 s advertising
  restart, `enable`/`disable`, `CompanionSerialEndpoint.begin` storing prefix/name/pin)
  + `serial_ble_service` shadow/live pass driving the NimBLE shim (`BleAbi` in
  `device_ble_abi.blood`). Failed `mb_ble_begin` retries back off 5 s.
- New `src/platform/companion_transport.blood`: `AllTransports` endpoint (kind selects
  the live BLE or Wi-Fi endpoint in place) so one `MultiSerialInterface` can register
  both upstream heltec_v4_companion_radio_ble transports.
- New `src/platform/companion_ble_firmware.blood` (`meshblood_ble_firmware_run`) and
  `firmware/heltec_v4_companion_ble/`: ESP-IDF v6.1.1 app with NimBLE peripheral
  (MeshCore UART service 6E400001…, RX 0002 / TX 0003 encrypted+MITM authenticated,
  LE SC + MITM + bonding, static passkey, NVS bonds, scan-response name, `@@MAC`
  substitution, 4-deep write ring), ATT MTU preference 185, BLE feature flags per
  upstream env; main task stack 64 KiB + NimBLE config trimmed to fit the controller.
- `tests/unit/serial_ble_tests.blood` (+7): tests/unit 819/819 with compiler
  /tmp/blood-m5h3 (`1c8f0842b` + PR #18). `blood check` ok.
- Device evidence `docs/evidence/m5-companion-ble.log`: app 3,099,616 B MD5
  f27a9c49829dc341ceeed3a57fd95564; boot `MB:BLE began=1 pin=123456 prefix=MeshCore-
  name=MB-RPT`, `MB:BLE init rc=0 heap=42384 dma=34596`; bluetoothctl pair with
  passkey 123456 → Paired/Bonded yes, device `ev=enc st=0` + `MB:BLE client connected`;
  btmon ATT trace: CCCD subscribe, write 1601 → 82-byte DEVICE_INFO notify (13, 14,
  175, 40, "3 Dec 2026", "Heltec V4.3 OLED", "v1.19.0", repeat_en 1, path_hash_mode 0),
  write 05 → 5-byte CURR_TIME notify (09, 56 s).
- `firmware/heltec_v4_companion_ble/README.md`, docs/platform-support.md: nine Heltec V4
  shells evidenced; companion display UI, Wi-Fi mDNS, expansion-kit sensors and TFT/R8
  variants remain marked untested. PIN is the static 123456 fallback until the
  companion display UI binds (upstream dynamic-PIN rule needs a display).

## 0.0.78 — 2027-01-02 (Xtensa movemask fix landed; str.find workaround removed)

- Blood-ESP32 PR #18 (fixes issue #17): `emit_lane_movemask` no longer forms a wide
  `<W x i1>` vector on Xtensa (scalar `extractelement` lane fold); runtime
  `(v == c).bitmask()` works for W >= 16 on the ESP32-S3. Built here as compiler
  `/tmp/blood-m5h3` (from 1c8f0842b + PR #18) with its own std store.
- Removed the scalar `meshblood.core.find_byte` workaround: `common_cli.blood`
  (`set` split on ' '), `device_store.blood` ('/' split), `companion_mesh.blood`
  (`set_custom_var` ':' split) and `sensor`/`repeater`/`room` `setperm` (' ' split) are
  back to `s.find("x") ?? s.len`; the helper is deleted from `utils.blood`.
- Tests: 812/812 with the new compiler; `blood check` ok.
- Device proof `docs/evidence/m5-xtensa-find-fix.log`: repeater firmware rebuilt
  (2,864,000 B MD5 d7d46b4d5af1e4367e04c4a2684fa0fc) and flashed; serial console
  `set name MB-LONGNAME-16PLUS` -> OK (18-byte argument tail), `get name` ->
  `> MB-LONGNAME-16PLUS`, `get role` -> `> repeater`, `set radio.fem.rxgain off` -> OK,
  `get radio.fem.rxgain` -> `> off`; name restored to MB-RPT.
- docs/platform-support.md: dropped the #17 workaround note (the defect is fixed in
  Blood-ESP32 PR #18).

## 0.0.77 — 2027-01-02 (M5 slice 12: Heltec V4 companion Wi-Fi firmware)

- **SerialWifiInterface** `src/platform/serial_wifi.blood`: upstream TCP frame transport
  (enable/disable, 4-deep send queue, `'>'` TX frames, `'<'` RX frames with header parse,
  oversize and foreign-frame skip, MAX_FRAME_SIZE refusal), `CompanionSerialEndpoint`
  begin(port), the shadow/live `serial_wifi_service` (bind, accept-replaces-client, flush
  one queued frame, read socket, `-1` drops connected) and `serial_wifi_service_multi`.
- **HeltecV4Platform Wi-Fi**: start/disconnect/reconnect request buffers, 8-slot link
  event queue (`wifi_next_event`), `wifi_link`, `wifi_ip_buf` and `heltec_v4_wifi_service`
  (performs the request, drains the shim event ring, sets the link only when got-IP and
  the address is readable).
- **Companion Wi-Fi shell** `src/platform/companion_wifi_firmware.blood`, entry
  `meshblood_firmware_wifi_run` (ffi symbol added): companion role over
  `MultiSerialInterface<SerialWifiInterface>`, `features.wifi_interface=true`,
  `companion_begin_multi` with the Wi-Fi endpoint (port 5000), shell loop with the radio
  pump, Wi-Fi/TCP services, `MB:WIFI`/`MB:TCP` markers.
- **DeviceAbi / shims**: `wifi_start`/`wifi_disconnect`/`wifi_reconnect`/`wifi_take_event`/
  `wifi_got_ip`/`wifi_ip` and `tcp_listen`/`tcp_poll_client`/`tcp_read`/`tcp_write`; all
  seven shims gain the ESP-IDF Wi-Fi STA + lwIP non-blocking TCP server/client block. New
  project `firmware/heltec_v4_companion_wifi` (`meshblood_companion_wifi`).
- **Device evidence** `docs/evidence/m5-companion-wifi.log`: repo-default build
  (2,860,368 B MD5 35611327271e885aca4b3efc5ffd9c95) joins via saved prefs, gets
  192.168.1.214, serves TCP:5000 from the controller: CMD_DEVICE_QUERY ->
  RESP_CODE_DEVICE_INFO (82 B: "3 Dec 2026", "Heltec V4.3 OLED", "v1.19.0"); CLI frames
  `get name` -> `> MB-RPT`, `get radio` -> `> 915.0,250,10,5`; `set wifi.ssid`/`set
  wifi.pwd` stored in prefs and used after reflash; retry path observed (first join
  fails, 10 s retry connects). Bench credentials live only in the device NVS.
- **Tests**: `tests/unit/serial_wifi_tests.blood` +5 -> unit suite **812/812**; lint 0.
- Notes: mDNS advertisement not implemented (ENABLE_ESP_MDNS flag; no IDF mDNS component
  in the pinned toolchain), no BLE transport, no companion display UI. Calling
  `DeviceAbi.wifi_ip` (an `@ptr out` extern) from a helper `needs` function left the
  output array zero on target; the IP copy was moved into the entry shell (noted for
  Blood-ESP32 follow-up).

## 0.0.76 — 2027-01-02 (M5 slice 11: Heltec V4 ESP-NOW bridge repeater)

- **ESP-NOW bridge** `src/platform/espnow_bridge.blood`: BridgeBase Fletcher-16 and the
  ESPNowBridge frame codec (0xC03E magic, checksum, XOR with `bridge_secret`), EspNowBridge
  state (want_running / sdk_on, channel, secret, shared SimpleMeshTables seen table, tx/rx
  queues), `RepeaterBridge` impl and the shadow/live `espnow_bridge_service` pass.
- **RepeaterBridge** gained `sync_prefs`, `take_received`, `accept_received` (the ownership
  adaptation of `BridgeBase::handleReceivedPacket`); `RepeaterMesh.poll_bridge` syncs prefs
  and drains frames through its own packet manager with the `bridge_delay` offset;
  `apply_cli` syncs prefs before begin/end/restart.
- **Repeater shell**: one body `repeater_firmware_run_with(bridge_kind)` for both builds;
  the role always holds `EspNowBridge` (kind NONE never starts it). New entry
  `meshblood_repeater_espnow_firmware_run` (ffi symbol added in `package.blood`).
- **DeviceAbi / shims**: `espnow_begin(channel)` / `espnow_end()` / `espnow_send` /
  `espnow_recv`; all six shims carry the ESP-NOW byte transport (Wi-Fi STA, channel,
  `esp_now_init`, callbacks, broadcast peer, 8-frame RX ring). New project
  `firmware/heltec_v4_repeater_bridge_espnow` (`meshblood_espnow_repeater`).
- **Defect found and worked around**: `str.find` with a 1-byte needle returns NotFound on
  ESP32-S3 for haystacks of 16+ bytes (std `find_byte` SIMD `(u8x16 == splat).bitmask()`
  reads 0 on Xtensa; device probe `MB:PROBE f15=4 f16=999 f17=999 f19=999 n16=5`), which
  broke every `set <key> <value>` with a 16+-byte argument tail. Filed as Blood-ESP32 #17;
  MeshBlood now uses the scalar `meshblood.core.find_byte` (src/core/utils.blood) for its
  six `find(" ")`/`find("/")`/`find(":")` splits.
- **Tests**: `tests/unit/espnow_bridge_tests.blood` +7; unit suite **807/807**; lint 0.
- **Board evidence** `docs/evidence/m5-espnow-bridge.log`: espnow build boots with
  `bkind=3`, Wi-Fi STA + `ESPNOW init`, `MB:BRIDGE espnow running`, OLED hashes unchanged;
  bridge CLI get/set verified (type/enabled/delay/channel/secret/source, disable -> enable
  restarts the shim without a crash); plain repeater rebuild reports `bkind=0` and
  `bridge.type > none`. Apps: espnow 2,893,904 B MD5 54e0ef628369de64f3be134a1b4685b0,
  plain repeater 2,893,904 B MD5 97b5b7b8e25af059a854a84afea2bbd8.

## 0.0.75 — 2027-01-02 (M5 slice 10: Heltec V4 OLED display and server UI task)

- **Display core** `src/core/display_driver.blood`: `DisplayDriver` trait (pure virtuals as
  required methods, defaulted virtuals as `default_*` helpers), the SSD1306 colour palette as
  `UI_*` constants, `draw_text_centered`/`right_align`/`left_align`, `draw_text_ellipsized`,
  `display_frame_hash` (FNV-1a 64). `translateUTF8ToBlocks`/`setBusyHook` deferred (no `str`
  for the CP437 0xDB byte; no e-ink driver bound).
- **SSD1306 driver** `src/platform/ssd1306.blood`: 128x64 1-bit frame buffer, Adafruit_GFX
  classic 5x7 font (glcdfont table, BSD; THIRD_PARTY_NOTICES.md), scaled glyphs, write()
  wrap/newline/CR, drawBitmap, fillRect/drawRect, getTextWidth = 6*size*len; bus helpers
  send the Adafruit_SSD1306 init list, DISPLAYON/OFF and display() window + 0x40 data chunks
  (50 kHz, 16-byte chunks). `DeviceAbi` gains `i2c_init`/`i2c_probe`/`i2c_write`; all six
  IDF shims implement them with `i2c_master` (bus reset + 5 ms + retry on failure).
- **MomentaryButton** `src/core/momentary_button.blood`: click / long press / multi-click
  window / cancel / repeat flag state machine; pin mode via `DeviceAbi.gpio_mode`.
- **Server UI task** `src/platform/server_ui.blood` (upstream `server/UITask` +
  `BaseUITask`): boot screen (meshcore logo, website, version, role label), main screen
  (node name, FREQ/SF, BW/CR), 20 s auto-off, click wake, long press -> 3 s "Turning OFF"
  screen then the power-off decision returned to the shell.
- **Shells**: repeater, room and sensor run `ssd1306_bus_begin` + "Please wait..." splash
  before the radio bring-up, `server_ui_begin` after the role begin, set `display_class`,
  run `server_ui_loop` on the platform `ui_loop` flag, poll `MomentaryButton` on GPIO0 each
  pass, and emit `MB:OLED` frame-hash markers.
- **Tests**: `tests/unit/display_ui_tests.blood` +17; unit suite **800/800**.
- **Board evidence** `docs/evidence/m5-oled-ui.log`: `oled=ok` on all three shells;
  device boot-frame hashes (repeater 6575351860994147116, room 18001357333477728376,
  sensor 1190892865488981398) and main-frame hash 2946537870994215481 identical to the host
  renderer; apps: repeater 2,231,616 B MD5 c5bb9d36fa004dd204a4574977b407b3, room
  2,203,120 B MD5 3c6911f3f244ab83a0ffef18cb7b49b0, sensor 2,213,136 B MD5
  0bf9b1bc221533e1e21d8e80909927d2.

## 0.0.74 — 2027-01-02 (M5 slice 9: Heltec V4 sensor firmware shell)

- **New firmware shell** `src/platform/sensor_firmware.blood` (`meshblood_sensor_firmware_run`)
  for `heltec_v4_sensor`: SensorBoard/SensorSensors/SensorRadioDriver/SensorFileOps/
  SensorAppPlatform impls on the repeater platform types, MeshNodeHost + MeshNode over
  `SensorMesh` with `SensorAppState` (battery time series, low/critical triggers, `magic`
  command), `SensorConsole`, identity load_or_create before `SensorMesh.start`, loaded typed
  `fem_rxgain` drives the KCT8103L LNA (build default 1), build 915/250/SF10/CR5 tx 10,
  "Heltec v4 Sensor".
- **Loop**: USB bytes → `SensorConsole.read` (echo consumed prefix incl. LF, command →
  `SensorMesh.handle_command` timestamp 0 → `SensorConsole.format_reply`), radio pump +
  driver shadow sync, `SensorMesh.app_step` (board_loop first), `role.serial_log` flushed raw
  (`get acl`), rtc tick request, 1 Hz battery/MCU sample, `MB:SENSOR` markers (incl. `lna=`).
  Display UI not bound.
- **New IDF project** `firmware/heltec_v4_sensor` (app `meshblood_sensor.bin`, 2,180,656
  bytes, MD5 `e1ae7a78f8bf9b4ce8ed60bfab3b3157`); `package.blood` ffi symbols add
  `meshblood_sensor_firmware_run`.
- **Tests**: `tests/unit/sensor_platform_tests.blood` +5; unit suite **783/783**.
- **Board evidence** `docs/evidence/m5-sensor.log`: boot markers (`MB:SENSOR OK … lna=1
  id=ok idp=189 rtc=… reset=Unknown reset reason (11)`, `MB:BATT`, `MB:SENSOR RX-READY
  in_rx=1 rx=0 mcu_c10=259`), CLI `get role` → `> sensor`, `get name/public.key/radio`,
  `magic` → `**Magic now done**`, `get acl` (`ACL:` raw), `stats-core` (`queue_len:1` = the
  queued boot advert, TX refused), `stats-radio` JSON.

## 0.0.73 — 2027-01-02 (M5 slice 8: Heltec V4 room server firmware shell)

- **New firmware shell** `src/platform/room_firmware.blood` (`meshblood_room_firmware_run`)
  for `heltec_v4_room_server`: RoomBoard/RoomSensors/RoomRadioDriver/RoomFileOps/RoomAppPlatform
  impls on the repeater platform types, MeshNodeHost + MeshNode over `RoomMesh`, `RoomConsole`,
  identity load_or_create before `RoomMesh.start` (MeshNode.begin + RoomMesh.begin + immediate
  16 s zero-hop advert), loaded typed `fem_rxgain` drives the KCT8103L LNA, build
  915/250/SF10/CR5 tx 10, "Heltec Room", ROOM_PASSWORD "hello", MAX_UNSYNCED_POSTS 32.
- **Loop**: `RoomConsole.poll_serial` (NoConsoleEthernet), radio pump + driver shadow sync,
  `RoomMesh.app_step`, `role.serial_log` flushed raw to the console (the `get acl` listing),
  rtc tick request, 1 Hz battery/MCU sample, `MB:ROOM` markers. Display UI not bound.
- **New IDF project** `firmware/heltec_v4_room` (app `meshblood_room.bin`, 2,163,840 bytes,
  MD5 `2ca2cab92adc2a81876d812e49a8a755`); `package.blood` ffi symbols add
  `meshblood_room_firmware_run`.
- **Tests**: `tests/unit/room_platform_tests.blood` +5; unit suite **778/778**.
- **Board evidence** `docs/evidence/m5-room.log`: boot markers (`MB:ROOM OK … id=ok idp=189
  rtc=… reset=Unknown reset reason (11)`, `MB:BATT`, `MB:ROOM RX-READY in_rx=1`), CLI
  `get role` → `> room_server`, `get name/public.key/radio`, `get acl` (`ACL:` raw),
  `room.post hello from the lab` → `OK`, `setperm abc 3` → `Err - bad pubkey`,
  `stats-core`/`stats-radio` JSON, saved prefs from the earlier shells loaded from NVS.

## 0.0.72 — 2027-01-02 (M5 slice 7: Heltec V4 repeater firmware shell)

- **New firmware shell** `src/platform/repeater_firmware.blood` (`meshblood_repeater_firmware_run`)
  for `heltec_v4_repeater`: `RepeaterUsbSerial`, `HeltecV4RepeaterBoard` (RepeaterBoard +
  CliBoard + StatsBoard: fem rxgain command writing the typed RadioPrefs, battery/MCU temp,
  ADC multiplier, reset-reason strings, MainBoard defaults), `HeltecV4RepeaterSensors`
  (RepeaterSensors + CliSensors, no GPS), `HeltecV4RepeaterRtc` (RtcClock + CliClock),
  `HeltecV4RepeaterPlatform` (RepeaterAppPlatform + RoleConsoleEthernet + Radio delegating to
  the live DeviceRadio).
- **DeviceRadio** gains `RepeaterRadioDriver` + `RadioDriverStats`; the role owns that copy as
  its `radio_driver` and `repeater_copy_requests`/`repeater_copy_stats` mirror requests to
  `platform.radio` and counters/last RSSI/SNR back. `DeviceFileStore` gains `RepeaterFileOps`
  and `device_fs_preload_paths`; repeater preloads identity, prefs, com_prefs, s_contacts,
  regions2, packet_log.
- **Shell** loads/creates identity before `RepeaterHost.begin`, applies the loaded typed
  `fem_rxgain` to the KCT8103L LNA (upstream attachDynamicPrefs reads it through the store),
  and loops `RepeaterConsole.poll_serial` (NoConsoleEthernet) + radio pump + `RepeaterHost.app_step`
  + rtc tick/sleep/power-off/reboot requests + 1 Hz battery/MCU sample, with `MB:REPEATER` markers.
- **New IDF project** `firmware/heltec_v4_repeater` (app `meshblood_repeater.bin`, 2,182,192
  bytes, MD5 `6f8752b6d572fd9bf62335b1294697a7`); `package.blood` ffi symbols add
  `meshblood_repeater_firmware_run`.
- **Tests**: `tests/unit/repeater_platform_tests.blood` +10; unit suite **773/773**.
- **Board evidence** `docs/evidence/m5-repeater.log`: boot markers (`MB:REPEATER OK … id=ok
  idp=189 rtc=… reset=Unknown reset reason (11)`, `MB:BATT`, `MB:REPEATER RX-READY in_rx=1
  noise=-73`), CLI `get role/name/public.key/radio`, `advert` → `OK - Advert sent`,
  `stats-radio`/`stats-core` JSON, `set radio.fem.rxgain off/on` persisted across reset,
  `set name MB-RPT` persisted, identity and prefs loaded from NVS.

## 0.0.71 — 2027-01-02 (M5 slice 6: Heltec V4 terminal chat shell, RTC, real-modem airtime)

- **New firmware shell** `src/platform/chat_firmware.blood` (`meshblood_chat_firmware_run`) for
  the `heltec_v4_terminal_chat` env: `ChatUsbConsole` (SecureChatConsole over USB Serial/JTAG),
  `HeltecV4ChatPlatform` (SecureChatClock + SecureChatAppPlatform: epoch cache, `time <epoch>`
  write request, `rtc_tick` request, `apply_radio` capture, watchdog no-op
  (HAS_EXTERNAL_WATCHDOG undefined)), `SecureChatNode` begin -> show_welcome -> console pump,
  loop with `MB:CHAT` markers, 1 Hz battery sample, 350 contacts / 1 channel / tx 10 build.
- **RTC**: `DeviceAbi.rtc_begin/rtc_get/rtc_set/rtc_tick`; the terminal-chat shim implements the
  ESP32RTCClock equivalent (RTC_NOINIT backup time/magic 0xAA55CC33, seed 1772323200 = 1 Mar 2026,
  deep-sleep keeps system time). `AutoDiscoverRTCClock` I2C probe is not bound (no RTC chip on
  this board).
- **DeviceModemAir** (`device_services.blood`): real `sx1262_airtime_ms` estimator mirroring the
  applied SX1262 modulation; synced after every bring-up/retune in the companion shell (replaces
  the fixed 8 ms/byte `DeviceAir`) and used by the chat role. `device_radio_apply_build` added
  for the chat role's `apply_radio`.
- **New IDF project** `firmware/heltec_v4_terminal_chat` (app `meshblood_terminal_chat.bin`,
  1,852,464 bytes, MD5 `a983ebb3d67744d5a208265803a751a2`); companion rebuilt/re-flashed with the
  airtime change (2,131,680 bytes, MD5 `3cf139a1a21723773ba9474f4662f500`).
- **Tests**: `tests/unit/chat_platform_tests.blood` +4; unit suite **763/763**.
- **Board evidence** `docs/evidence/m5-terminal-chat.log`: welcome text, `MB:CHAT OK … rtc=… idp=189`,
  `help`/`ver`/`time 1800000000` (`OK - clock set!`) replies, RTC survived a DTR/RTS reset
  (`rtc=1800000006`), `clock` readout, `card` biz-card hex; recheck in `m5-radio-apply.log`.

## 0.0.70 — 2027-01-02 (M5 slice 5: Heltec V4 KISS modem firmware shell)

- **New firmware shell** `src/platform/kiss_firmware.blood`: `meshblood_kiss_firmware_run`
  entry for the `heltec_v4_kiss_modem` env — `KissUsbSerial` (KISS byte stream over USB
  Serial/JTAG, 1024-byte tx cap), `HeltecV4KissBoard` (fem rxgain board commands with the
  synchronous state flip the KissModem set-then-query probe needs, battery/MCU temperature
  readings, manufacturer by FEM, deferred delay/reset requests), `KissNoSensors`, and the shell
  loop around `KissModem.app_step` with 1 Hz battery/MCU sampling and `MB:KISS` markers.
- **DeviceRadio implements `KissRadio`**: setParams request applied by the pump
  (`MB:KISS CFG` marker), RX boosted gain request, current RSSI, rx/tx/error stats counters,
  noise-floor calibration, recv_raw; `start_send_raw` stays refused and TX power is only recorded.
- **`DeviceAbi.mcu_temp_c10`** + ESP-IDF `temperature_sensor` in the shim (ESP32-S3 on-die
  temperature).
- **New IDF project** `firmware/heltec_v4_kiss_modem` (app `meshblood_kiss_modem.bin`,
  1,512,928 bytes, MD5 `f0c24f379514277c381a75c57a0dcb8a`); `package.blood` ffi symbols gain
  `meshblood_kiss_firmware_run`.
- **Tests**: `tests/unit/kiss_platform_tests.blood` +6; unit suite **759/759**.
- **Board evidence** `docs/evidence/m5-kiss-modem.log`: boot markers (`MB:KISS OK … id=ok
  idp=189`, `MB:BATT … mcu_c10=249`, `MB:KISS RX-READY in_rx=1 noise=-94`); KISS probe replies
  GET_VERSION/GET_BATTERY/GET_MCU_TEMP/GET_DEVICE_NAME/GET_CAPABILITIES/GET_STATS/GET_IDENTITY/
  GET_RADIO/GET_RX_BOOSTED_GAIN/GET_FEM_STATE; `SET_RADIO` retunes the chip (`MB:KISS CFG
  sf=9 bw=125000 freq=915500061`) and restores; a KISS TX attempt ends `HW_RESP_TX_DONE 0x00`
  (refused, no transmission).

## 0.0.69 — 2027-01-02 (M5 slice 4: role RadioPrefs applied to the SX1262, RX boosted gain CLI)

- **Radio apply path**: `device_radio_apply(hw, prefs)` mirrors MyMesh.cpp:994-996 — sets frequency
  (`radio_freq_hz`), modulation (`radio_bw_hz`, sf, cr), RX boosted gain from the role's loaded
  prefs and restarts continuous receive. The shell calls it after `CompanionNode.begin`, prints an
  `MB:RADIO CFG sf=.. bw=.. cr=.. freq=.. rxgain=..` marker with what the chip holds, and
  re-applies whenever the role's applied `RadioPrefs` change (USB `CMD_SET_RADIO_PARAMS` or CLI).
- **`set radio.rxgain on|off`** (`CommonCliCallbacks.set_rx_boosted_gain`): HeltecV4Platform now
  records the request (returns true, SX1262 supports RX boosted gain) and the shell writes it
  with `sx1262_set_rx_boosted_gain`, printing the CFG marker.
- **Lab test configuration documented** in `radio_build`: bench profile 915 MHz / 250 kHz / SF10 /
  CR4/5 (RX only, §9.2) with the pinned env capacities (350 contacts, queue 16, TX 10/max 22,
  RX boosted gain 1). Pinned production env defaults (869.618/62.5/SF8/CR5) remain covered by the
  role contract tests.
- **Tests**: `tests/unit/heltec_v4_tests.blood` +3 (Hz conversion, build defaults, rxgain request);
  unit suite **753/753**.
- **Board evidence** `docs/evidence/m5-radio-apply.log`: app 2,123,680 bytes, MD5
  `a973a9ae47b614e26d3a5d33a52c649a`; boot loaded saved prefs and retuned the chip
  (`CFG sf=9 bw=125000 freq=915104004`), `CMD_SET_RADIO_PARAMS` restored the bench profile with
  RESP_CODE_OK + CFG line, `set/get radio.rxgain` replies, and the rxgain state persisted across
  a DTR/RTS reset.

## 0.0.68 — 2027-01-02 (M5 slice 3: Heltec V4 board peripherals — battery ADC, FEM name, LNA control)

- **Battery ADC**: C shim `mb_adc_battery_raw` (ESP-IDF `adc_oneshot`, ADC1 channel 0 = GPIO1,
  12-bit RTC width shifted right 2 per sample like Arduino `analogReadResolution(10)`, 8 samples
  averaged) + `DeviceAbi.adc_battery_raw`; the firmware shell drives PIN_ADC_CTRL (GPIO37) high
  for 10 ms around the read once a second and Blood scales it (`heltec_v4_batt_mv`:
  `(adc_mult * (3.3/1024) * raw) * 1000`, truncated to u16) into `HeltecV4Platform.battery`.
  `CMD_GET_BATT_AND_STORAGE` now reports the real millivolts (4261 mV on USB).
- **Manufacturer name by FEM type**: `HeltecV4Platform.fem_kct` (set from the SX1262 driver's
  GPIO2 FEM detect) selects "Heltec V4.3 OLED" (KCT8103L) vs "Heltec V4 OLED" (GC1109) —
  `CMD_DEVICE_QUERY` now reports "Heltec V4.3 OLED" on the lab board.
- **KCT8103L LNA control**: `sx1262_set_fem_lna` (CTX pin low = LNA on, high = bypass; false for
  GC1109), platform `lna_can_control` / `lna_enabled` / `lna_request`, `attach_dynamic_prefs`
  reads `fem_rxgain:"1"` from the dynamic prefs text and requests the LNA state at begin, and
  `cli_variant` implements HeltecV4Board::handleCommand's `get radio.fem.rxgain` /
  `set radio.fem.rxgain on|off` replies (including upstream's 2-byte "on"/3-byte "off" prefix
  matching) with radio-pref persistence (`fem_rxgain`).
- **Tests**: `tests/unit/heltec_v4_tests.blood` — 6 tests (battery scaling values, manufacturer
  by FEM, attach fem_rxgain, CLI unsupported/on/off/suffix edges). Unit suite **750/750**.
  Lint 0 findings on the changed files.
- **Board evidence** `docs/evidence/m5-board-peripherals.log`: app 2,122,528 bytes, MD5
  `e652de0ee404dd53750ee549220cba60`; boot `MB:BATT raw=244 mv=4261`; `CMD_GET_BATT_AND_STORAGE`
  -> 4261 mV; `CMD_DEVICE_QUERY` manufacturer "Heltec V4.3 OLED"; CLI `set radio.fem.rxgain
  off/on` replies + `get` readback, and persistence across a DTR/RTS reset.

## 0.0.67 — 2027-01-02 (M5 slice 2: SX1262 radio bring-up, continuous RX, noise floor)

- **SX1262 driver** (`src/platform/sx1262.blood`, `src/platform/device_abi.blood`,
  `firmware/heltec_v4_companion/main/main.c`): Heltec V4 GPIO/SPI primitives in the C shim; the
  Blood driver runs the RadioLib-equivalent bring-up on the board — FEM power/type detect
  (KCT8103L on V4.3), reset + standby retry, DIO3 TCXO 1.8 V, calibrate, DC-DC regulator,
  private sync word 0x1424, 140 mA OCP, DIO2 RF switch, 915 MHz / BW 250 kHz / SF10 / CR 4/5
  (auto LDRO), CRC on, RX boosted gain + 0x8B5 RX patch, continuous RX. Transmit stays refused
  (`DeviceRadio.start_send_raw` false; lab allowlist empty).
- **DeviceRadio wrapper state** (`src/platform/device_radio.blood`): receive buffer, per-packet
  RSSI/SNR from GetPacketStatus, IRQ classification (RX_DONE / CRC / header error / preamble /
  header valid), 64-sample noise-floor average (SAMPLING_THRESHOLD 14, clamp -120), packet
  score and LoRa airtime from the RadioLib formulas, reset-AGC request. All trait methods stay
  pure; `device_radio_begin`/`device_radio_pump` run the hardware side in the firmware shell.
- **Firmware shell** (`src/platform/firmware.blood`): radio bring-up before `CompanionNode.begin`,
  per-pass pump, boot diagnostics (`MB:RADIO ...`, `MB:RX-READY ...`), banner "(RX on, TX off)".
- **Contact table reservation** (`src/core/base_chat_mesh.blood`): `reset_contacts` reserves the
  full slot count before pushing — the 358-slot Vec no longer doubles through 512 (peak ~2.1x
  the table) on the 319 KiB heap, which had started to trap out of memory once the SPI driver
  ate ~10 KiB of DRAM.
- **Tests**: `tests/unit/sx1262_tests.blood` — 21 tests (frequency word, bandwidth/coding-rate/
  LDRO/preamble/sync-word encoders, packet status decode, packet score, airtime, noise-floor
  sampling, recv_raw/truncation, TX refusal). Whole unit suite 744/744 passed
  (`BLOOD_NO_VERDICT_CACHE=1 BLOOD_STD_STORE=/tmp/stdstore-m5h2 /tmp/blood-m5h2 test tests/unit`).
- **Board evidence** `docs/evidence/m5-radio-bringup.log`: app 2,110,016 bytes, MD5
  `8e677d1b325c01317e3a175ff25ebce6`; `MB:RADIO OK fem=kct8103l sf=10 bw=250000 cr=5
  freq=915000000 errs=0 ptype=1 ver=SX1261 V`; `MB:RX-READY in_rx=1 noise=-93 raw=190`;
  CMD_DEVICE_QUERY still answered over USB. No over-the-air receive is claimed (RF transmit
  refused, allowlist empty); `firmware/heltec_v4_companion/README.md` updated to slice 2.

## 0.0.66 — 2027-01-02 (M5 slice 1 WIP; pin Blood-ESP32 1c8f0842b)

- Pinned Blood-ESP32 `1c8f0842b`: tag-3 heap alignment fix (PR #15) — ESP-IDF `malloc` is only
  4-byte aligned, `std.rt` buffer/string blocks now request 16-byte alignment via `posix_memalign`.
  Fixes the `TRAP_DOUBLE_FREE` in `buf_free_sized` that blocked the Heltec V4 companion
  `CompanionNode.begin`; the firmware now builds at `--opt s` and answers companion frames over
  USB Serial/JTAG.
- M5 WIP branch: Heltec V4 platform bindings, ESP-IDF firmware shell, USB companion interface,
  `CMD_DEVICE_QUERY` / `GET_DEVICE_TIME` / `GET_BATT_AND_STORAGE` evidence; RF still disabled.

## 0.0.65 — 2027-01-02 (M4 review 25 fixes: alias elimination publication, full speculative roster reset, startup identity helper tests)

- **Alias elimination**: clearing matching transient alias forces normalized permanent image
  publication even for byte-identical filtered images; failed publication restores prior
  roster/barrier; direct/composed/handoff tests incl multiple aliases and same-capacity
  restart.
- **Speculative reset**: full roster snapshot/reset regardless of permanent count, incl
  transient-only hosts; only permanent delta carries; lookup/removal/persistence tests.
- **Identity helpers**: direct RoomMesh/SensorMesh load_or_create_identity tests (stored,
  valid draw, 00/FF retries, 11th exhaustion, reload); caller-side startup comments; room
  main row links all 48 room tests; sensor main row links seven sensor-mesh + five
  sensor-app tests incl new identity regressions.
- **Docs/ledger**: symbol-qualified deletion citations; current provenance corrected.
  723/723 (374 role + 5 helper; companion 165, repeater 68, room 48, KISS 24, sensor 39,
  sensor app 5, secure chat 25).

## 0.0.64 — 2027-01-02 (M4 review 24 fixes: transient/permanent same-key recovery promotion)

- **Recovery promotion**: clears matching transient aliases on speculative roster, pins
  existing permanent edits, routes staged permanent promotions through permanent allocator;
  failed merges restore RAM/barrier and discard eviction effects; publication verifies
  permanent-slot membership/capacity; transient/permanent tests with full favourite,
  replaceable, spare capacity, hidden matches and same constrained-build restart.
- **Command path**: binary CMD_REMOVE_CONTACT refusal during recovery and success after.
- **Docs/ledger**: deletion citations, review-23 provenance (seven notes), historical method
  counts, repeater startup identity attribution to main.cpp row, companion note typo.
  715/715 (366 role + 5 helper; companion 163, repeater 68, room 45, KISS 24, sensor 36,
  sensor app 5, secure chat 25).

## 0.0.63 — 2027-01-02 (M4 review 23 fixes: bootstrap after direct load, eviction filesystem routing, staged protection)

- **Bootstrap**: composed begin sets Public obligation even after direct failed load,
  preserving staged channels; direct failure→begin→empty/missing destination variants.
- **Eviction effects**: blob deletion routed through authoritative restore fs, serial on
  host, duplicate/surviving keys suppressed; distinct stores, failed publication/retry/
  success, duplicate/reintroduced/packed tests.
- **Staged protection**: merged edits protected under capacity pressure, unsatisfiable merge
  rejected atomically retaining barrier/RAM/bytes; tests multiple additions/changed+addition.
- **Docs/API**: DataStoreHost fourteen methods; deletion-boundary citation fixed; historical
  method counts qualified; ledger provenance; KISS identity persistence attribution.
  713/713 (364 role + 5 helper; companion 161, repeater 68, room 45, KISS 24, sensor 36,
  sensor app 5, secure chat 25).

## 0.0.62 — 2027-01-02 (M4 review 22 fixes: Public bootstrap across handoffs, public commit-before-release, deferred overwrite effects)

- **Bootstrap**: Public boot-default obligation carried through intermediate restores incl
  no-edit handoffs; missing/zero-length destination tests, RAM name/key, save/restart.
- **Public API commit**: direct and composed recovery publish staged edits before clearing
  barriers; failed write restores staged RAM/state; failed direct-save→repeated load/begin→
  retry→restart tests both tables incl handoff.
- **Overwrite effects**: speculative overwrite callbacks queue eviction keys; intermediate/
  failed discard; authoritative success replays advert-blob deletion/serial notification;
  tests intermediate large roster + failed final write.
- **Docs/API**: contact deletion tombstone boundary documented; DataStoreHost thirteen
  methods; 3-source/intervening-edit/destination-change tests; metadata wording fixes.
  708/708 (359 role + 5 helper; companion 156, repeater 68, room 45, KISS 24, sensor 36,
  sensor app 5, secure chat 25).

## 0.0.61 — 2027-01-02 (M4 review 21 fixes: staged delta across recovery queue, pending-source identity/absence)

- **Staged delta**: intermediate restores preserve staged RAM/baseline; only final
  authoritative restore commits; failed commits retain staging/barrier; combined-sequence
  tests both tables.
- **Pending source resolution**: resolve by stable ID + designation before table selection
  incl legitimate absence; separate restore for different destination; both directions tests.
- **Docs/API**: DataStoreHost eleven methods; standalone migration preconditions; volatile
  queues host adaptation. 703/703 (354 role + 5 helper; companion 151, repeater 68, room 45,
  KISS 24, sensor 36, sensor app 5, secure chat 25).

## 0.0.60 — 2027-01-02 (M4 review 20 fixes: multi-source recovery queues, migration guard, source-bound marker)

- **Recovery queues**: per-table pending entries keyed by (source id, secondary);
  independent failures retained; restore A doesn't clear B; saves blocked until queue clears;
  tests both tables two-source.
- **Migration guard**: startup restores pending primary + staged edits before deferring
  migration to a later begin; existing secondary precedence; repeated begin tests.
- **Marker bound to source**: pending byte + 8-byte LE secondary source id; replacement
  media/malformed/legacy fail closed; A→B replacement refused→A remount retires→import/restart;
  erase unchanged.
- **Non-blocking**: explicit fixture IDs + opposite-volume test; canonical path adapter note;
  ledger typo; gate evidence wording. 699/699 (350 role + 5 helper; companion 147, repeater 68,
  room 45, KISS 24, sensor 36, sensor app 5, secure chat 25).

## 0.0.59 — 2027-01-02 (M4 review 19 fixes: source-bound recovery barrier, rescue marker protection, provenance)

- **Source-bound recovery**: `CompanionFileOps.storage_source_id`; failed table reads latch
  save barrier with failed source id + volume; only same-source complete restore clears;
  wrong-source missing/empty cannot bypass; test direct A failure → composed B save → direct A
  save preserving bytes → repair → originals+addition; secondary removal/replacement/remount.
- **Rescue rm**: refuses `/_main.id.pending` and `UserData/_main.id.pending`; erase unchanged;
  poll_rescue tests import refusal/remount protection.
- **Provenance**: populated-host baseline snapshot; overlays only post-failure changed/added
  records, repaired image wins unchanged defaults; tests.
- **Metadata**: GPS helper ownership MyMesh.h row; DataStoreHost nine methods. 693/693 (344
  role + 5 helper; companion 141, repeater 68, room 45, KISS 24, sensor 36, sensor app 5,
  secure chat 25).

## 0.0.58 — 2027-01-02 (M4 review 18 fixes: recovery-safe public DataStore API, rebuild offline guard)

- **DataStore API**: `load_contacts`/`load_channels` return `Option<u64>` (None failure,
  Some(0) missing/empty); direct and role APIs share recovery state via DataStoreHost; public
  saves refuse unresolved replacement; direct-API regressions for both tables incl. repair and
  restart; contacts delayed save vs channels synchronous save documented.
- **Rescue rebuild**: refuses format while `/_main.id.pending` exists and ExtraFS offline;
  explicit erase unchanged; production regression through rebuild/remount.
- **Metadata**: companion destination/applyGpsPrefs helper, DataStore packed note, sensor main
  RX-gain note, identity reload wording. 690/690 (341 role + 5 helper; companion 138, repeater
  68, room 45, KISS 24, sensor 36, sensor app 5, secure chat 25).

## 0.0.57 — 2027-01-02 (M4 review 17 fixes: failed-load recovery state, marker fault tests)

- **Failed-load recovery**: contacts/channels loaders distinguish missing/empty from
  failed/short/oversized reads; independent recovery flags; mutations/saves retry complete
  restore then apply accepted updates (staged additions preserved), else I/O errors/defer with
  no write; rescue rebuild refuses unresolved tables; startup→failed restore→mutation→delayed
  save→restart tests for contacts (delayed five-second save) and channels (synchronous
  set-channel save), plus identity reload discarding unsaved RAM-only edits as upstream.
- **Markers/tests**: marker create/delete/staging-cleanup fault injection; abandoned .moving
  cleanup; documented failed-`/_main.id.pending` limitation; secondary_exists access counting;
  zero-record packed file wording qualification.
- **Ledger**: GPS/CLI/RX-gain notes moved to MyMesh rows; companion_interval_seconds on
  MyMesh.cpp row. 688/688 (339 role + 5 helper; companion 136, repeater 68, room 45, KISS 24,
  sensor 36, sensor app 5, secure chat 25).

## 0.0.56 — 2027-01-02 (M4 review 16 fixes: rescue gating, migration recovery publication, packed blob extent)

- **Rescue**: secondary ls/cat/rm gated on secondary_available; enforcing fixture; mounted
  rescue tests and absent-secondary no-access/mutation tests.
- **Migration recovery**: atomic no-clobber publish_secondary staging; failed outward copies
  keep primary authoritative across saves/restarts; published secondary wins; reverse identity
  import blocked while stale secondary copy unresolved; saved JSON prefs outrank legacy
  /new_prefs; recovery tests.
- **Packed blobs**: migration keeps actual copied extent (max 20×180 = 3,600 bytes, no zero
  padding); missing-file preallocation unchanged; put replaces matching key or oldest existing
  record without growing short files that contain at least one complete record (zero-record
  file grows to 180 bytes); tests.
- **Docs/tests**: oversized secondary direct-load and per-volume storage reporting; ledger
  sensor/KISS symbol ownership and linked tests; room 45 count; contract residue fixed
  (required CompanionFileOps methods, historical draft note, MAX_GROUP_CHANNELS attribution,
  /contacts). 679/679 (330 role + 5 helper; companion 127, repeater 68, room 45, KISS 24,
  sensor 36, sensor app 5, secure chat 25).

## 0.0.55 — 2027-01-02 (M4 review 15 fixes: two-volume startup migration/selection, whole-image adaptation, metadata cleanup)

- **Storage volumes**: CompanionFileOps explicit secondary availability/read/write; startup
  automatically migrates when secondary present, store init precedes mesh init; contacts,
  channels and packed blobs on selected data volume; identity/prefs//bl primary; upstream
  move/noclobber/preallocation order tested with real two-volume fixture.
- **Migration**: whole-image read/write only (128 KiB ceiling, size+1 allocation, single read
  and all-or-nothing write, source preserved on failure); chunking claims removed; short-read,
  exact-ceiling and ceiling+1 tests.
- **Docs/tests**: ledger attribution/count cleanup (RepeaterConsole/RoomMesh.start/RoomConsole
  moved to main.cpp rows, companion mDNS/Wi-Fi/BLE helpers, sensor main GPS notes); 45/36 counts;
  eleven-lint-target provenance; secure-chat malformed loader deviation documented.
  671/671 (322 role + 5 helper; companion 119, repeater 68, room 45, KISS 24, sensor 36,
  sensor app 5, secure chat 25).

## 0.0.54 — 2027-01-02 (M4 review 14 fixes: cross-build contact loading, full-image migration, secure-chat binding contract)

- **Companion loading**: complete `/contacts3` image streamed through production allocator
  (file size + probe byte, 128 KiB ceiling); 350→100 overwrite retains newest 100, disabled
  keeps prefix, favourites preserved, all-favourite refusal, partial records ignored, identity
  reload same path.
- **Migration**: full contacts/channels images copied independent of roster capacity with
  no-clobber and source-intact rules; 350→100 byte-identical test.
- **Secure-chat binding**: `SecureChatAppPlatform.apply_radio(config)` once inside `begin`
  replaces fallback-constant setter rows.
- **Docs/tests**: MAX_NEIGHBOURS build-selectable; capacity/loader prose and ledger
  attribution cleaned; 40/8 channel profile tests; Heltec RX independent assertion; empty
  build name/password constructor tests. 664/664 (315 role + 5 helper; companion 112,
  repeater 68, room 45, KISS 24, sensor 36, sensor app 5, secure chat 25).

## 0.0.53 — 2027-01-02 (M4 review 13 fixes: companion queue/contact capacity, secure-chat capacities, startup recipe retirement)

- **Companion queue**: `CompanionRadioBuild.offline_queue_size` (16 default; 256 in
  heltec_v4/station_g2 BLE/Wi-Fi envs) with exact upstream channel-first eviction, all-direct
  drop and FIFO semantics; tests at 16/128/256.
- **Contact capacity**: companion `max_contacts` (100 default, 350 variants) through
  BaseChatMesh, DataStore reads/saves/migration (53,200 bytes), allocation and device query
  (50/175); secure chat `max_contacts` (100/350) and `max_group_channels` (40/1) with
  14,000/49,000-byte heap contact buffers, full-roster restart/overflow/query and channel tests.
- **Secure-chat startup**: retired old apply-radio-after-begin recipe; `begin` applies the
  effective radio config once before the boot advert; `show_welcome` ordering is the only
  remaining difference; M5 must not reapply.
- **Tests**: 653/653 (304 role + 5 helper; companion 104, repeater 67, room 44, KISS 24,
  sensor 35, sensor app 5, secure chat 25); wire-level TX power ceiling tests; Heltec profile
  RX boost reset + driver assert.
- **Ledger/docs**: metadata attribution/count fixes, fallback-only constants note, evidence
  wording, contract update.

## 0.0.52 — 2027-01-02 (M4 review 12 fixes: build-supplied radio parameters and first-boot identity across all five firmware roles)

- **Companion**: `CompanionRadioBuild` gains frequency/bandwidth/SF/CR/TX power + optional max
  (absent inherits TX power); saved prefs override before clamping; startup/self-info/TX
  commands share the maximum; `CompanionPlatform.max_tx_power()` removed.
- **Secure chat**: `SecureChatRadioBuild` + `SecureChatMesh.new_with_radio` +
  `SecureChatAppPlatform.apply_radio`; startup applies saved frequency/power with build
  BW/SF/CR before the boot advert.
- **Repeater/room/sensor**: build structs gain LORA_* radio params plus advert name, latitude,
  longitude, admin password (room optional ROOM_PASSWORD); added `SensorRadioBuild` +
  `SensorMesh.new_with_radio_build`; all applied before saved prefs with C++ fallbacks preserved.
- **Tests**: fallback, PlatformIO (869.618/62.5/8/5/20), station_g2 (TX 7/max 19, advert
  identity), heltec_v4 (TX 10/max 22), saved overrides, effective startup driver args/snapshots
  and decoded first-boot adverts; 648/648 (299 role + 5 helper; companion 101, repeater 67,
  room 44, KISS 24, sensor 35, sensor app 5, secure chat 23).
- **Ledger/docs**: ROLE symbol and attribution corrections; contract RX boost defaults and
  rxgain ordering prose fixed; evidence hygiene notes.

## 0.0.51 — 2027-01-02 (M4 review 11 fixes: repeater/room build-selected RX boost, role ledger metadata corrections, KISS test strengthening)

- **Repeater/room RX boost defaults**: `RepeaterRadioBuild`/`RoomRadioBuild` +
  `new_with_radio_build` seed `rx_boosted_gain = 0` unless `USE_SX1262`/`USE_SX1268`, then
  `SX126X_RX_BOOSTED_GAIN` if set else 1, before saved prefs (fem_rxgain stays 1); saved prefs
  override; final value applied once to the driver at startup and reported by `get radio.rxgain`.
  Tests cover neither radio, SX1262/SX1268, explicit 0/1, station_g2, both saved overrides,
  driver value and CLI readback for both roles.
- **Ledger metadata**: RateLimiter row corrected (single counter, RTC seconds, wrapping
  addition); room destination names shared `repeater_mesh.blood` for `RoleConsoleEthernet`;
  sensor destination names `sensor_app.blood` for `SensorAppState`/`SensorConsole`; KISS
  `main.cpp` no boot advert; companion `main.cpp` no longer claims MyMesh constructor radio
  defaults/identity selection (moved to MyMesh.cpp row); stale counts fixed.
- **Tests/docs**: KISS exhaustion test reloads the persisted 11th candidate; valid-seed test
  uses index 3; contract RX-gain ordering passages rewritten; GPS flag note and retry comments
  fixed.
- Tests: 637/637 (288 role + 5 helper); check ok; lint 0.

## 0.0.50 — 2027-01-02 (M4 review 10 fixes: NRF52 selector, RX gain driver dispatch, companion identity policy + build radio defaults, role ledger metadata)

- **NRF52 selector**: repeater command dispatch derives `cli.nrf52 = role.nrf52_platform`, tying
  sleep, `powersaving on/off` and `get bootloader.ver` to one selector; conflicting stored CLI
  flag, both states, ESP32 non-bridge and bridge cases tested.
- **RX boosted gain**: exact two-byte `"on"` decision; repeater/room/sensor always call
  `set_rx_boosted_gain_mode(enabled)` synchronously (short/nonmatching suffix → false), store the
  pref, return the driver's real OK/`Error: unsupported`; `SensorRadioDriver` gains the seam and
  sensor's `set_rx_boosted_gain` records the request for the role to drive; tests cover
  on/off/only/o/empty/garbage/reject/persisted readback.
- **Companion identity**: `CompanionPlatform.radio_new_identity()` +
  `companion_select_identity()` — stored identity reused; failed load draws initial + up to 10
  reserved-prefix retries (11 candidates, 11th saved on exhaustion), saved once, both `self_id`
  copies set; tests cover reuse/valid/reserved/exhaustion/persistence.
- **Companion radio build defaults**: `CompanionRadioBuild`, `radio_build()`,
  `companion_build_prefs()` apply fem_rxgain 1, RADIO_FEM_TXGAIN default/override and
  SX1262/SX1268 rx_boosted_gain default 1 / SX126X_RX_BOOSTED_GAIN override before saved prefs;
  tests cover defaults, overrides, saved precedence and legacy byte 92.
- **Ledger/docs**: all 21 `ROLE-*` entries populated with requirement, behaviour, symbols, roles,
  platforms; GPS notes removed from RateLimiter/TimeSeriesData, companion text removed from chat
  note; KISS retry deviation stated precisely with exhaustion tests; comments/contract residue
  fixed.
- Tests: 635/635 (286 role + 5 helper; companion 99, repeater 64, room 40, KISS 24, sensor 33,
  sensor app 5, secure chat 21); check ok; lint 0.

## 0.0.49 — 2027-01-02 (M4 review 9 fixes: value-aware setting presence, ENV_INCLUDE_GPS command/CLI consistency, ledger/contract cleanup)

- **Setting presence**: new shared `common_setting_present(sensors, key)` — true only when the
  first matching name has a `Some` value (`Some("")` present; absent value = missing key; later
  duplicates ignored). Companion `companion_apply_gps_prefs` and repeater/room/sensor `begin`
  GPS blocks write legacy `gps_interval` only when it returns true; GPS apply still runs when
  skipped. Mocks expose genuine values; absent/empty/missing/duplicate/positive/zero tests.
- **Companion `CMD_SET_CUSTOM_VAR`**: setter always called and OK/ERR reply preserved; GPS pref
  update+save gated behind `env_include_gps`; `gps_interval` parsed with C-`atoi`-compatible
  helper (whitespace, sign, trailing garbage, saturating 32-bit, two's-complement cast, clamp
  0..86400) — `"-5"`→86400, `"86401"`→86400, `" 42xyz"`→42, `"abc"`→0; command-path tests with
  `/prefs.json` persistence.
- **Role CLI aliases**: repeater/room/sensor set `cli.gps_aliases = role.env_include_gps` on
  every `CommonCli.handle_command`; enabled/disabled `gps setloc` and `gps advert` role-path
  tests with a conflicting stored option.
- **Ledger/contract**: six MyMesh/SensorMesh entries and three contract passages no longer
  defer `ENV_INCLUDE_GPS` apply; physical sensor/GPS driver calls remain M5; secure-chat
  startup ordering deviation + guard/display M5 adapter obligations + board-variant note added;
  welcome/`has_esp_mdns`/provenance residue corrected.
- Tests: 618/618 (269 role + 5 helper); check ok; lint 0.

## 0.0.48 — 2027-01-02 (M4 review 8 fixes: GPS startup preference application in all four roles, derived companion mDNS eligibility, production-pool wrap test, docs residue)

- **GPS startup policy** (`env_include_gps`, default off; `ENV_INCLUDE_GPS == 1` only in
  `[sensor_base]`): companion `companion_apply_gps_prefs` runs once per node at
  `CompanionNode.start_interface` — writes legacy `gps_interval` only when present and > 0, then
  `common_gps_apply`; single-link GPS builds defer the display hook until `start_interface`.
  Repeater/room/sensor at the end of each role `begin` write the persisted decimal interval
  whenever the sensor exposes `gps_interval` (including zero), then `common_gps_apply` with the
  guard flag. Mock-sensor tests: default-off no calls, ordered interval → guard/fix → period/on,
  zero/nonzero, missing setting, GPS hardware absent still writes interval.
- **Companion mDNS**: `has_esp_mdns` replaced by source flag `esp_mdns`;
  `companion_has_esp_mdns = wifi_interface && esp_mdns` (independent of connection state);
  four-combination truth table + plan test.
- **Boot advert coverage**: production `StaticPoolPacketManager` wrap test — RTC 1000 vs millis
  `0xFFFFF000`, deadline `0x00002E80`, no early dispatch pre-wrap, dispatch at `0x00002E81`.
- **Docs**: stale `rescue_dual_interface` refs, bare-`begin` boot-advert instructions and old
  secure-chat setup recipe rewritten; duplicate CHANGELOG heading removed; welcome LF
  normalization vs Arduino CRLF documented as a deviation; provenance wording updated.
- Tests: 599/599 (250 role + 5 helper); check ok; lint 0.

## 0.0.47 — 2027-01-02 (M4 review 7 fixes: boot adverts queued at composed startup, welcome output, button evidence, docs/ledger)

- **Boot advert timing**: removed deferred boot intents from `RepeaterMesh.begin`, `RoomMesh.begin`
  and `SensorMesh.begin`. Boot adverts are now created and queued immediately at the composed
  startup boundary — `RepeaterHost.begin` (16,000 ms zero-hop) and new `RoomMesh.start` /
  `SensorMesh.start` (`MeshNode.begin` + role `begin` + `create_self_advert` +
  `Mesh.send_zero_hop(…, 16000)`). Advert timestamp and deadline are anchored to the startup
  clock (32-bit wrap): startup at 1,000 → `scheduled_for = 17000` before any pass; delayed first
  pass at 5,000 does not move it; wrap at `0xFFFFF000` → `0x00002E80`. `send_self_advertisement`
  remains the runtime API; secure-chat `begin` unchanged (already immediate).
- **Welcome output**: removed the extra blank line after the public-key hex (key + exactly one
  newline, matching `printHex` + `println`); exact host LF byte-sequence test added (console
  seam normalizes newlines to LF; Arduino `Serial.println` CRLF difference documented as a
  deviation in the contract).
- **Button tests**: added t=0 sentinel restart test and 1501 ms first-poll firing test (returning
  mock repeats `power_off` on later held passes, matching upstream's never-returns assumption).
- **Docs**: removed stale `rescue_dual_interface` field references; contract setup/D17 no longer
  instructs M5 to schedule a separate secure-chat advert; `SecureChatClock +
  SecureChatAppPlatform` naming; M5 platform-ownership obligation; fixed CHANGELOG duplicate
  headings; ledger notes/counts refreshed (companion 77, repeater 51, room 29, sensor 22,
  secure chat 21; totals 227 role + 5 helper).
- Tests: 576/576; check ok; lint 0.

## 0.0.46 — 2027-01-02 (M4 review 6 sweep: room, sensor and secure-chat application steps)

- **Room** (`RoomMesh.app_step`): Ethernet maintain/line-read when `ethernet_interface` → mesh
  step → sensors loop → UI loop when `display_class` → RTC tick → board loop → watchdog loop when
  `has_external_watchdog`; `RoomAppPlatform` seams; default-false flags.
- **Sensor** (`SensorMesh.app_step`): board loop → mesh step → sensors loop → UI loop → RTC tick
  → watchdog loop; `SensorAppPlatform` seams; default-false flags.
- **Secure chat** (`SecureChatNode.app_step`): mesh step (incl. console) → RTC tick → watchdog
  loop when `has_external_watchdog`; `SecureChatAppPlatform` seam.
- Ordered-trace and feature-gate tests for each; repeated passes preserve the single boot advert.
- Tests: 570/570 (221 role tests: companion 77 + repeater 48 + room 28 + kiss 22 + sensor 21 +
  sensor app 5 + secure chat 20; 5 helper tests); check ok; lint 0.
- Docs: gate sweep section + table/counts, contract update, README.

## 0.0.45 — 2027-01-02 (M4 review 6 fixes: repeater application loop + button/power-saving policy, default-enabled boot adverts, companion derived flag + causal ordering tests)

- **Repeater app step** (`RepeaterHost.app_step`): ordered board loop → Ethernet maintain/read
  (when `ethernet_interface`) → user-button state machine (1500 ms hold → power-off, release
  reset, wrap) → mesh step → sensors → UI (`display_class`) → RTC → watchdog
  (`has_external_watchdog`) → power-saving decision (`powersaving_enabled && !has_pending_work()`:
  NRF52 `board_sleep(0)`, else strict `millisHasNowPassed(120 s)` → `board_sleep(30)`), behind
  `RepeaterAppPlatform`; flags `advert_on_boot` (true), `display_class`, `ethernet_interface`,
  `has_external_watchdog`, `nrf52_platform`, `user_button`, `powersaving_firstsleep_secs` (120).
- **Boot adverts** (`ENABLE_ADVERT_ON_BOOT=1`, default true): one advert scheduled at startup in
  `RepeaterMesh.begin` / `RoomMesh.begin` / `SensorMesh.begin` (16,000 ms zero-hop) and
  `SecureChatNode.begin` (1,200 ms flood via `send_self_advert`).
- **Companion**: `rescue_dual_interface` is derived (`wifi_interface && wifi_rp2040 &&
  !usb_interface`) with an eight-case truth table; serial mock releases `pending_rx` only in its
  `r#loop` (deferred-receipt causal test); queued-outbound NRF52 sleep suppression/resumption
  test; `"mesh;"` epoch marker renamed.
- **Ledger/docs**: HELP-0035 metadata populated (`build_flags: ["MAX_INTERFACES"]`, default 4);
  main.cpp ledger notes and gate boundaries updated; superseded Wi-Fi-loop wording rewritten;
  ledger evidence line labelled and final 934/54 counts stated.
- Tests: 566/566 (217 role tests: companion 77 + repeater 48 + room 27 + kiss 22 + sensor 20 +
  sensor app 5 + secure chat 18; 5 helper tests); check ok; lint 0.

## 0.0.44 — 2027-01-02 (M4 review 5 fixes: MultiSerialInterface + companion registration, companion loop core/outer/e-ink refresh steps, Wi-Fi retry timeout override)

- **Multiplexer (`src/core/multi_serial_interface.blood`)**: production translation of
  `src/helpers/MultiSerialInterface.h` — capacity 4, first-free-slot registration with hole
  reuse, slot-handle removal (Blood has no pointers), all-BLE enable/disable vs first-BLE read,
  enabled-gated aggregate connected/busy state, broadcast writes that continue past partial
  failure and return `len` only if all enabled endpoints wrote `len`, first-enabled receive
  priority, loop over entries, `loop_with` helper. `HELP-0035` host verified; 5 helper tests.
- **Companion interface registration**: `CompanionSerialEndpoint::begin`,
  `CompanionLinkEndpoints<E>`, `companion_begin_multi` registering Bluetooth iff
  `ble_pin_defined`, Wi-Fi iff `wifi_interface` and the boot plan started, then optional
  USB/Ethernet/HardwareSerial in upstream order (new features `usb_interface`,
  `ethernet_interface`, `hardware_serial`), reporting missing endpoints/full table and then
  enabling the manager via `start_interface`. Driver tests for multi-endpoint routing,
  broadcast, disabled links, registration order and fifth-link rejection.
- **Companion loop split**: `core_step` (mesh step with serial receive/rescue after
  `Dispatcher.r#loop`, then interface loop, then `sensors_loop`), `app_step` (core, UI loop when
  `display_class`, RTC tick, board loop, watchdog loop when `has_external_watchdog`, NRF52 board
  sleep when idle, Wi-Fi retry last), and `refresh_step`/`refresh_step_with` (only `core_step`
  while the e-ink busy hook is installed and no refresh active; nested suppressed). New
  `CompanionPlatform` seams `sensors_loop`, `ui_loop`, `rtc_tick`, `board_loop`, `watchdog_loop`,
  `board_sleep`; features `eink_refresh_loop`, `has_external_watchdog`, `nrf52_platform`.
- **N1**: `wifi_retry_timeout_ms: Option<u32>` override for RP2040 `WIFI_RETRY_TIMEOUT`.
  `blood-lint.json` lists the two move-only generic endpoint structs as `affine`.
- Tests: 549/549 (200 role tests: companion 74 + 40 + 25 + 22 + 18 + 5 + 16; 5 helper tests);
  check ok; lint 0. Docs: gate review-5 section, contract update, README/CHANGELOG.

## 0.0.43 — 2027-01-02 (M4 review 4 fixes: ESP32/RP2040 Wi-Fi retry policies, BLE display_ready gating, ledger build_flags re-extraction)

- **companion Wi-Fi retry variants**: `CompanionFeatures.wifi_rp2040` selects ESP32
  (event-driven: `wifi_next_event` disconnected/got-ip events, 10 s default interval, timestamp 0,
  `wifi_disconnect()`+`wifi_reconnect()`, post-call timestamp) or RP2040 (polled link state with
  upstream link-change condition, 30 s default, post-join initial timestamp, 5 s timeout,
  `wifi_begin_no_block`, post-call timestamp). Strict `>` thresholds, wrapping arithmetic,
  `wifi_retry_interval_ms: Option<u32>` override, `wifi_boot_plan` credentials, blank-SSID +
  enabled-pref quirk implemented and tested. New `CompanionPlatform` seams: `display_ready`,
  `wifi_now_ms`, `wifi_next_event`, `wifi_disconnect`, `wifi_reconnect`, `wifi_begin_no_block`,
  `wifi_set_timeout` (mocks updated; clock-advancing join/reconnect tests).
- **BLE random PIN**: `companion_ble_setup` requires `display_class && platform.display_ready()
  && ble_pin_code == 123456`; failed display init → static code, no RNG draw; begin-level tests.
- **Ledger**: `build_flags` for every `ROLE-*` entry and `HELP-0074` re-extracted from all
  identifiers in `#if`/`#ifdef`/`#ifndef`/`#elif` expressions (`#elif` included), adding compound
  operands previously missed.
- Tests: 537/537 (193 role tests: companion 67, repeater 40, room 25, kiss 22, sensor 18 + sensor
  app 5, secure chat 16); lint 0. Docs: gate review-4 section + provenance note, contract update
  (review 4), ASTRA-SIGNOFFS review 3/4 rows, `poll_rescue` driver-API wording, sensor entry
  wording fix.

## 0.0.42 — 2027-01-02 (M4 review 3 fixes: companion identity import/export + startup/Wi-Fi/BLE/mDNS policy, KISS application loop, ledger build_flags)

- **companion identity**: `CompanionFeatures.private_key_import` / `private_key_export` (default
  **true**, matching upstream `arduino_base`) select enabled export (65-byte
  `[RESP_CODE_PRIVATE_KEY, self_id]` frame) and import (validate → persist → replace identity →
  OK, or illegal-arg/file-IO error; reloads contacts to invalidate ECDH shared secrets), with
  disabled frames still selectable; six synthetic-key tests.
- **companion startup/connection policy**: build config on `CompanionMesh` (`build_wifi_ssid/pwd`,
  `ble_pin_defined/ble_pin_code/ble_name_prefix`, firmware version/date/time, `mdns_tcp_port`,
  retry interval); effective `get wifi.ssid` with build-default fallback; `companion_ble_setup`
  (stored pin, static code, display+123456 random pin in upstream bounds, ble_name override);
  `companion_wifi_start_plan` + `CompanionPlatform.wifi_start`/`wifi_reconnect` seams;
  `companion_wifi_loop` link-state tracking and interval retry with rollover;
  `companion_mdns_name`/`companion_mdns_plan` (feature-gated `has_esp_mdns`, name sanitisation and
  63-char cap, TXT metadata). `CompanionNode.begin` applies BLE setup and the Wi-Fi start plan.
- **KISS application loop**: `KissModem.app_step` reproduces `examples/kiss_modem/main.cpp`
  ordering — modem loop → guarded ordinary receive (suppressed while transmitting or host-output
  backed up) → board loop → 2000 ms noise-floor calibration trigger (clock resampled) → radio
  loop; `KissBoard.board_loop`, `KissRadio.trigger_noise_floor_calibrate`/`radio_loop` added to
  the seams; six tests for receive, suppression/resumption, calibration timing/rollover and order.
- Tests: 531/531 (187 role tests: companion 61, repeater 40, room 25, kiss 22, sensor 18 + sensor
  app 5, secure chat 16); lint 0. Ledger: `build_flags` populated for every ROLE entry and
  HELP-0074 from the pinned upstream `#if`/`#ifdef` tokens; ROLE-COMPANION-0005, ROLE-KISS-0003
  destinations/notes/tests recorded. Docs: gate review-3 section, contract update (review 3),
  ASTRA-SIGNOFFS M4 review 3 row, evidence log with raw command output.

## 0.0.41 — 2027-01-02 (M4 review 2 fixes: rescue per-poll console, companion feature-gated CLI, repeater/room console + Ethernet routing)

- **companion rescue console**: `CompanionNode.poll_rescue(input) -> { consumed, command }`
  reproduces upstream `checkCLIRescueCmd` per loop pass — drains up to 79 bytes, echoes every
  consumed byte (LF included) before any reply, dispatches at most once and only when the final
  stored byte is CR (78-char buffer forces CR at index 78), leaves unread input for the next poll;
  headless dual-interface mode (`CompanionFeatures.rescue_dual_interface`) serves framed + rescue
  in the same pass.
- **companion optional configuration**: `CompanionFeatures { pin_buzzer, wifi_interface,
  display_class }` gate upstream's buzzer (`get/set buzzer`), Wi-Fi (`wifi.ssid/pwd/clear/
  enabled/status/ip`, link state via new `CompanionPlatform.wifi_connected`/`wifi_ip` seams) and
  UI (`ui.*` incl. backlight-delay variants and `gps_action`) commands with exact replies and pref
  persistence; build-default flood scope (`default_flood_scope_name`) initialised before persisted
  prefs load with auto key.
- **repeater/room console routing**: `RepeaterConsole` (160-byte buffers) and `RoomConsole`
  (152-byte buffers) translate the `main.cpp` serial framing loops and `EthernetCLI.h` host policy
  (`eth.status` local precedence, mesh fallback, banner/client replacement, line framing, reply
  routing) behind a mockable `RoleConsoleEthernet` seam — 17 new mock-transport tests.
- Tests: 509/509 (165 role tests: companion 45, repeater 40, room 25, kiss 16, sensor 18 + sensor
  app 5, secure chat 16); lint 0. Docs: gate/review-2 section, contract update (review 2),
  ASTRA-SIGNOFFS rows for M4 review 1/2, provenance correction in the review-1 evidence log,
  parity legend wording fix.

## 0.0.40 — 2027-01-02 (M4 review 1 fixes: contact capacity 100, sensor app policy, rescue CLI, bridge/side-detector/dynamic-prefs seams, ADC/TZ CLI)

- **Contact capacity**: `BaseChatMesh.max_contacts` (default header `MAX_CONTACTS` = 32) and
  `BaseChatMesh.set_capacity()`; companion and secure chat now use the examples' 100 permanent
  contacts (+8 anon). Companion device query advertises `max_contacts / 2` = 50; secure chat's
  `/contacts` loader reads 16,384 bytes and round-trips 100 records (14,000 bytes).
- **simple_sensor application**: `SensorApp` trait + `NoSensorApp` + `SensorAlerts`; new
  `src/roles/sensor_app.blood` with `SensorAppState` (24 h @ 5 min battery series, 3.6 V low /
  3.4 V critical trigger policy, `querySeriesData`, `magic`) and `SensorConsole` (160-byte serial
  framing). Loop order fixed to upstream: subscriber pushes → `onSensorDataRead` → alert queue.
- **companion**: `get adc.multiplier` reads the effective board value
  (`CompanionPlatform.get_adc_multiplier`), exact `%.3f` / `%.1f` / `%.2f` replies; full rescue CLI
  (`checkCLIRescueCmd`: 80-byte line buffer, echo, handled-command precedence, `rebuild`/`erase`/
  `ls`/`cat`/`rm` on primary + secondary volumes, unknown); `attach_dynamic_prefs` seam; DataStore
  tests for secondary-volume migration, pre-existing destination and packed `/adv_blobs`.
- **repeater/room**: `RepeaterBridge` seam (begin/end/send_packet by `bridge_pkt_src`/loop/
  is_running), anon clock bridge feature bits, CLI bridge state/restart intents, side-detector
  config through the radio seam; `attach_dynamic_prefs` seam calls.
- Tests: 478/478 (134 role tests: companion 31, repeater 31, room 17, kiss 16, sensor 18 + sensor
  app 5, secure chat 16); lint 0. Docs: `docs/gates/M4.md` rewritten with review 1 fixes;
  `docs/core-translation.md` gains the authoritative "M4 review 1 fixes" contract update and marks
  folded worker drafts as historical.

## 0.0.39 — 2027-01-01 (M4 slices 22+23: simple_sensor and simple_secure_chat roles — M4 role modules complete)

- `src/roles/sensor_mesh.blood`: `SensorMesh` (MeshHooks + HostServices + `SensorCli` CommonCliCallbacks
  recorder), `TimeSeriesData`/`MinMaxAvg` ring buffers, telemetry package building and querying
  (AVG_MIN_MAX, SUBSCRIBE/UNSUBSCRIBE with min_deltas and scope names, ACCESS_LIST, shared-login GPS
  rules), subscriber push/alerts, custom commands, regions, stats, persistence, loop.
- `src/roles/secure_chat.blood`: `SecureChatMesh` (ChatMeshApp for the terminal chat), `SecureChatRole`
  (BaseChatMesh + MeshHooks/HostServices), `SecureChatNode` driver — contacts list/import/export
  (`/contacts` codec), to/send flood+direct with computed ACK crc and both timeout formulas, public
  group datagram with name prefix, `set`/`help`/`ver`/`clock`/`time`/`list`/`reset path` commands,
  serial line assembly, identity/prefs persistence.
- Tests: `sensor_mesh_tests.blood` 18, `secure_chat_tests.blood` 14; suite 448/448; lint 0.
- Ledger: ROLE-SENSOR-0003/0004 (TimeSeriesData) host verified; ROLE-SENSOR-0001/0002 (SensorMesh) and
  ROLE-CHAT-0001 (main.cpp role logic, board wiring M5) inventoried with destination/tests/evidence
  and notes naming the deferred regions; ROLE-SENSOR-0005 main.cpp untouched (M5).

## 0.0.38 — 2027-01-01 (M4 slices 20+21: simple_room_server and kiss_modem roles)

- `src/roles/room_mesh.blood`: `RoomMesh` (MeshHooks + HostServices + `RoomCli` CommonCliCallbacks
  recorder), room post queue with unique timestamps/wrap/dedup, room.post and system posts, admin/
  read-write/guest login by password with ACL membership and replay checks, push queue + ACK/timeout,
  regions, adverts, stats (52-byte ServerStats), telemetry, persistence, loop.
- `src/roles/kiss_modem.blood`: `KissModem` KISS TNC role — FEND/FESC framing, all standard KISS
  commands (DATA, TXDELAY, PERSISTENCE, SLOTTIME, TXTAIL, FULLDUPLEX, SETHARDWARE, RETURN) and the
  33 SetHardware subcommands, 255-byte RX parser, TX state machine with two-slot frame queue,
  backpressure/TxBusy reporting, radio RX polling, identity persistence helpers.
- Tests: `room_mesh_tests.blood` 16, `kiss_modem_tests.blood` 16; suite 416/416; lint 0.
- Ledger honesty pass: companion/repeater/room `MyMesh.*` entries stay `inventoried` with destination,
  tests and evidence filled and notes naming the deferred optional regions; `KissModem.*` host
  verified.

## 0.0.37 — 2027-01-01 (M4 slices 18+19: companion_radio and simple_repeater roles)

- `src/roles/companion_data_store.blood`: `CompanionDataStore`/`DataStoreHost` — contacts, channels,
  prefs, identity and advert-blob persistence with upstream file layouts and migration.
- `src/roles/companion_mesh.blood`: `CompanionMesh` (the `ChatMeshApp` value with the companion's 28
  callbacks and companion protocol state), `CompanionRole` (`MeshHooks` + `HostServices` +
  `DataStoreHost`), `CompanionNode` (dispatch loop, serial command-frame protocol
  `handle_cmd_frame` with the upstream CMD_*/PUSH_CODE_*/RESP_CODE_*/ERR_CODE_* constants, pending
  sends). Platform seams: `CompanionPlatform`, `CompanionFileOps` (M5 bindings).
- `src/roles/repeater_mesh.blood`: `RepeaterMesh` role with `RepeaterCli` (`CommonCliCallbacks`),
  `RateLimiter`, `RepeaterBoard`/`RepeaterSensors`/`RepeaterRadioDriver`/`RepeaterFileOps`/
  `RepeaterTables` seams, forwarding/ignore policy, advert timers, regions/ACL CLI, neighbour table,
  telemetry (LPP helpers), stats replies, persistence, loop. RS232/ESPNow bridges and
  USE_LR2021/GPS-apply regions guarded out (optional features, later slices).
- Tests: `companion_mesh_tests.blood` 17, `repeater_mesh_tests.blood` 24; suite 384/384; lint 0.
  Ledger host verified: ROLE-COMPANION-0001..0004 (DataStore.*, MyMesh.*), ROLE-REPEATER-0001..0003
  (MyMesh.*, RateLimiter.h). `examples/*/main.cpp` remains inventoried (M5 board bindings).

## 0.0.36 — 2027-01-01 (M3 slice 17: MeshEventListener and BaseSerialInterface interface headers)

- `src/core/mesh_event_listener.blood`: `MeshEventListener` trait (11 event callbacks).
- `src/core/serial_interface.blood`: `BaseSerialInterface` framing trait + `MAX_FRAME_SIZE` 176.
- `tests/unit/interfaces_tests.blood` 2 tests; suite 340/340. `HELP-0034` (MeshEventListener.h)
  and `HELP-0011` (BaseSerialInterface.h) host verified.

## 0.0.35 — 2027-01-01 (M3 slice 16: CommonCLI, CLI prefs, CommonRadioPrefs/CommonGpsPrefs bodies, ftoa)

- `src/core/common_cli.blood`: `CliNodePrefs` (+ `CliBridgePrefs`/`CliGpsPrefs`/`CliPowerPrefs`/
  `CliRepeatPrefs`/`CliRoomPrefs`), `CommonCliCallbacks`, `CliBoard`/`CliSensors`/`CliClock` seams,
  `CommonCli.load_prefs`/`save_prefs`/`load_prefs_int` (legacy migration), `handle_command`/
  `handle_set_cmd`/`handle_get_cmd`/`handle_region_cmd`, `build_advert_data`, and the
  `CommonRadioPrefs.cpp` (get_by_key/set_by_key/handle_command) + `CommonGpsPrefs.cpp`
  (set_gps_enabled/period, apply_guard_reference, on_clock_set_manually, apply, handle_command) bodies.
- `src/core/txt_data_helpers.blood`: `str_helper_ftoa`/`str_helper_ftoa3` (upstream 7-digit
  truncating ftoa), completing TxtDataHelpers.
- `tools/oracle/txtdata_oracle.cpp` + `tests/golden/txtdata_vectors.blood` (20 oracle KAT lines);
  `tests/unit/common_cli_tests.blood` 7 + `tests/unit/txtdata_golden_tests.blood` 2; suite 338/338.
  Ledger host verified: HELP-0015/0016 (CommonCLI), HELP-0017/0019 (CommonGpsPrefs.cpp,
  CommonRadioPrefs.cpp), HELP-0052/0053 (TxtDataHelpers).

## 0.0.34 — 2027-01-01 (M3 slices 14+15: node prefs, ACL, region map, stats, echo guard, transport keys)

- `src/core/node_prefs.blood`: `NodePrefs` + `RadioPrefs` (CommonRadioPrefs.h), `GpsPrefs`
  (CommonGpsPrefs.h), `RepeatPrefs`, `CompanionPrefs`, `WifiPrefs`, `UiPrefs`, `DynamicConfigSerializer`
  `custom`, `GuardReference`, `TELEM_MODE_*`/`ADVERT_LOC_*`/`NODE_PREFS_*` constants, accessors.
- `src/core/client_acl.blood`: `ClientInfo`/`ClientACL` (load/save/save_filtered/clear/get_client_idx/
  put_client/apply_permissions) with the 136-byte `/s_contacts` record layout.
- `src/core/region_map.blood`: `RegionEntry`/`RegionMap` on the `TransportKeyStore` (put/find/by
  name/by id/home/default/remove/clear/reset, text + buffer exports).
- `src/core/stats_format_helper.blood` (`format_core_stats`/`format_radio_stats`/`format_packet_stats`,
  `StatsBoard`/`OutboundTotal`/`RadioDriverStats`), `src/core/reply_echo_guard.blood`
  (`ReplyEchoGuard`, FNV-1a hash), `src/core/transport_key_store.blood` (`TransportKey`,
  `TransportKeyStore`, HMAC transport codes 0000/FFFF reservation).
- Tests: `node_prefs_tests.blood` 14, `helpers_extra_tests.blood` 30; suite 329/329.
  Ledger host verified: HELP-0013/0014 (ClientACL), HELP-0018 (CommonGpsPrefs.h), HELP-0020
  (CommonRadioPrefs.h), HELP-0021 (CompanionNodePrefs.h), HELP-0041/0042 (RegionMap),
  HELP-0043 (ReplyEchoGuard), HELP-0049 (StatsFormatHelper), HELP-0050/0051 (TransportKeyStore).
  `CommonGpsPrefs.cpp`, `CommonRadioPrefs.cpp` and the `CompanionNodePrefs` .cpp slices remain
  inventoried (CLI/key-value/apply paths).

## 0.0.33 — 2027-01-01 (M3 slice 13: ConfigSerializer + DynamicConfigSerializer)

- `src/core/config_serializer.blood`: `ConfigSerializerHooks` (`structure(ConfigContext)`, dirty
  flags), `ConfigSerializer<H>` (`save_serial`, `load_serial`, `is_dirty`, `clear_dirty`,
  `mark_dirty`), `ConfigContext` tokenizer + `def_*` overloads, `DynamicConfigSerializer<F:
  KeyValueStore>` (implements hooks + KeyValueStore), `NoFallback`; upstream `{key:value}` format,
  escapes, `CONFIG_MAX_DEPTH`/`KEYLEN`/`TOKEN_LEN` limits preserved.
- `tests/unit/config_serializer_tests.blood` 19 tests (15 upstream ports + 4 extra); suite 285/285.
  `HELP-0022`/`HELP-0023` (ConfigSerializer.cpp/.h) and `HELP-0025`/`HELP-0026`
  (DynamicConfigSerializer.cpp/.h) host verified.

## 0.0.32 — 2027-01-01 (M3 slice 12c: BaseChatMesh receive path complete)

- `ChatMeshApp` trait (28 methods) for the upstream `BaseChatMesh` protected virtuals; role is now
  `BaseChatMesh<G, C, M, A, P: ChatMeshApp>` with `pub app: P`; overwrite policy, timeout
  calculators, storage blobs, log/CLI hooks and `send_flood_scoped` scope callbacks live on the app.
- Receive path translated: `on_advert_recv` (auto-add rules, transient/permanent slots, storage
  blob, discovery callbacks), `on_peer_data_recv` (TXT_MSG plain/CLI_DATA/CLI_COMMAND/SIGNED_PLAIN,
  REQ/RESPONSE, ACK hash + PATH return or `send_ack_to`, CLI reply datagrams, contact request/
  response), `on_peer_path_recv`, `on_contact_path_recv`, `on_ack_recv`, `handle_return_path_retry`,
  `on_group_data_recv`, `check_loop` (send-timeout callback).
- `pending_sends: Vec<PendingSend>` (PathReturn, Datagram, Ack, MultiAck, StoredAdvert; Flood /
  Direct / ZeroHopCodes) + `flush_pending(b, m, d)` — the role's own packets from inside hooks are
  queued and sent at the end of the same loop pass.
- `tests/unit/base_chat_mesh_tests.blood` 41 tests (14 new, two driving a real `MeshNode` receive
  end to end); suite 266/266. `HELP-0009`/`HELP-0010` (BaseChatMesh.cpp/.h) host verified.

## 0.0.31 — 2027-01-01 (M3 slice 12b: BaseChatMesh services + outbound surface)

- `BaseChatMesh<G: Rng, C: MillisecondClock, M: PacketManager, A: AirtimeEstimator>` owns `rng`,
  `clock`, `mgr`, `airtime`, implements `HostServices`, and `get_retransmit_delay` now uses the
  airtime seam (new `AirtimeEstimator` trait in `mesh_hooks.blood`), replacing the slice-11
  placeholder. RTC cache (`rtc_now`, `last_unique_ts`, `sync_rtc`, `get_current_time_unique`).
- Outbound surface: `send_flood_scoped` (contact/channel), `create_self_advert`(+`_at`),
  `compose_msg_packet`, `send_message`, `send_command_data`, `send_group_message`,
  `send_group_data`, `send_ack_to`, `share_contact_zero_hop`, `export_contact`, `import_contact`
  (advert blob = raw `Packet.write_to`, no separate checksum at this pin), `send_login`,
  `send_anon_req`, `send_request`(+`_data`), connections (`ConnectionInfo` + start/stop/has/
  mark/check_ack/check), channels (`add_channel` with base64 PSK, get/set/find, capacity 40 or 0),
  timeout calculators and `AdvertBlobStore` seam.
- `tests/unit/base_chat_mesh_tests.blood` 27 tests (15 ported + 12 new); suite 252/252.
- Receive hooks, pending-send intents + `flush_pending`, and `loop()` remain slice 12c (documented
  placeholders); `HELP-0009`/`HELP-0010` stay inventoried.

## 0.0.30 — 2027-01-01 (M3 slice 12a: roles own services; TxtDataHelpers subset)

- Composition change: the role owns its platform services and implements `MeshHooks + HostServices`;
  `MeshNodeHost<H, T> { role, mesh }` implements `DispatcherHost`; `MeshNode<H, T, R> { host, d,
  radio }`; `MeshNodeCore` removed (a wrapper could not let a role call `Mesh.send_flood` from
  inside a hook). `mesh_node_tests` updated; test-local `BcmRole` wrapper in
  `base_chat_mesh_tests` until `BaseChatMesh` owns its services (slice 12b).
- `src/core/txt_data_helpers.blood`: `TXT_TYPE_*`/`DATA_TYPE_*` constants, `str_helper_strncpy`,
  `str_helper_strzcpy`, `str_helper_is_blank`, `str_helper_from_hex` (+7 tests); `ftoa`/`ftoa3`
  deferred to the CommonCLI slice.
- 240/240 tests.

## 0.0.29 — 2027-01-01 (M3 slice 11: BaseChatMesh contacts foundation)

- `src/core/base_chat_mesh.blood`: `ContactInfo` (+ shared-secret cache, flag helpers, name
  helpers), `ChannelDetails`, `ContactsIterator`, and the contact-slot part of `BaseChatMesh`
  (`new`/`reset_contacts`, `allocate_contact_slot`, `populate_contact_from_advert`,
  `search_peers_by_hash`, `get_peer_shared_secret`, `reset_path_to`, `recent_contact_indexes`,
  `search_contacts_by_prefix`, `lookup_contact_by_pub_key`, `add_contact`, `remove_contact`,
  `get_contact_by_idx`, `bootstrap_rtc_time`, iterator) plus `impl MeshHooks` with the upstream
  defaults and documented slice-12 placeholders.
- `tests/unit/base_chat_mesh_tests.blood` (15): port of upstream `test_empty_contact_slots`
  (zero-key secret; forged zero-secret TXT_MSG rejected through `MeshNode.r#loop`; empty anon slots
  skipped by hash search/lookup/prefix search; populated transient slot with `lastmod = 0`) and
  slot-management tests.
- Ledger: `HELP-0012` (ChannelDetails.h) and `HELP-0024` (ContactInfo.h) host verified;
  `HELP-0009`/`HELP-0010` (BaseChatMesh) stay inventoried until slice 12. 233/233 tests.

## 0.0.28 — 2027-01-01 (M3 slice 10: storage seams + advert data)

- `src/core/storage.blood`: `KeyValueStore` and `FileStore` seams, `MemoryStream` over `Stream`.
- `src/core/identity_store.blood`: `IdentityStore<F: FileStore>` (`begin`, `load`, `load_with_name`,
  `save`, `save_with_name`; `dir/name.id`, Stream order pub||prv, 32-byte NUL-padded name).
- `src/core/advert_data.blood`: `AdvertDataBuilder`, `AdvertDataParser`, `format_relative_time_diff`
  and the `ADV_*` constants (upstream `helpers/AdvertDataHelpers.{h,cpp}`).
- `tools/oracle/advert_oracle.cpp` (unmodified upstream `AdvertDataHelpers.cpp`) +
  `tests/golden/advert_vectors.blood` + `tests/unit/advert_data_tests.blood` (6 ENC / 9 PARSE /
  26 TIME cases); `tests/unit/storage_tests.blood` (14; includes save → restart → load).
- Ledger: `HELP-0002`, `HELP-0003` (AdvertDataHelpers), `HELP-0031`, `HELP-0032` (IdentityStore),
  `HELP-0033` (KeyValueStore) host verified. 218/218 tests. Evidence:
  `docs/evidence/m3-slice10-tests.log`.

## 0.0.27 — 2027-01-01 (M2 sign-off)

- Astra M2 review 2: **PASS** at `a585379` (host-only core-semantics sign-off; B1-B4 resolved).
- Fresh uncached controller run recorded (200 executed / 200 passed) in `docs/evidence/m2-review1-fixes.log`.
- Non-blocking review notes documented in `docs/core-translation.md` and `docs/ASTRA-SIGNOFFS.md`.

## 0.0.26 — 2027-01-01 (M2 review 1 fixes)

- `src/core/static_pool_packet_manager.blood`: production `PacketQueue` + `StaticPoolPacketManager`
  (upstream `src/helpers/StaticPoolPacketManager.{h,cpp}`) implementing `PacketManager` (14 tests).
- `HostServices` trait (dispatcher.blood): clock, RNG and packet manager are now carried by the
  host; Dispatcher and Mesh functions take `(d, h[, r])` with no separate c/g/mgr parameters.
- `src/core/mesh_node.blood`: production adapter for the upstream `Mesh::onRecvPacket` override —
  `MeshNodeCore` (role + services), `MeshNodeHost` (`DispatcherHost`) and `MeshNode` (host +
  dispatcher + radio with disjoint-field `begin`/`r#loop`); 3 integration tests drive real advert
  frames through `Dispatcher.r#loop`.
- `MeshHooks` `on_*` hooks take `mut pkt` (upstream non-const `Packet*`) so roles can mark packets
  do-not-retransmit; ACK-marking test added.
- Dispatcher time maths at the 32-bit target word (`(long)(now - timestamp) > 0`,
  `future_millis` wraps at 32 bits) with rollover tests; `action_retransmit_delayed` ORs the delay
  unmasked like upstream.
- Ledger: `HELP-0047`/`HELP-0048` (StaticPoolPacketManager) host verified; CORE-0001/0002/0005/0006
  notes updated. 200/200 tests. Evidence: `docs/evidence/m2-review1-fixes.log`.

## 0.0.25 — 2027-01-01 (slice 8: RNG::nextInt, SimpleMeshTables storage)

- `Rng` trait now mirrors upstream `class RNG` (random only); `RNG::nextInt` is
  `rng_next_int<G: Rng>` in `utils.blood` (LE u32 from random, `(num % (max-min)) + min`), used by
  the mesh retransmit/CAD helpers.
- `SimpleMeshTables.save_to`/`restore_from` over the `Stream` trait (upstream ESP32-only
  `saveTo`/`restoreFrom(File)`): 1280 ring bytes + u32 next index.
- 3 new tests, whole suite 179/179. Ledger: `CORE-0010`, `CORE-0011` (Utils.cpp/.h) and
  `HELP-0046` (SimpleMeshTables.h) now host verified. Evidence: `docs/evidence/m2-slice8-tests.log`.

## 0.0.24 — 2027-01-01 (slice 7 differential oracle)

- `tools/oracle/mesh_oracle.cpp`: deterministic A..K trace from the **unmodified** upstream
  Mesh.cpp/Dispatcher.cpp/Packet.cpp/Utils.cpp/Identity.cpp + lib/ed25519, with oracle-only
  `AES.h` (FIPS-197 AES-128 ECB), `Ed25519.h` (rverify shim) and `Stream.h` (println enabled);
  trace in `docs/evidence/m2-slice7-oracle.txt`.
- `tests/unit/mesh_differential_tests.blood`: replays all 11 steps (signed advert bytes, sendFlood
  queue entry, peer TXT decrypt, advert forward + self hash, duplicate, ACK crc, group text, anon
  request, TRACE end/next-hop, path return payload) — all equal to upstream. Whole suite 176/176.

## 0.0.23 — 2027-01-01 (slice 7: Mesh.cpp / Mesh.h)

- `src/core/mesh_hooks.blood`: `GroupChannel`, `MeshTables`/`Rng`/`RtcClock` traits, `MeshHooks`
  (18 hooks), `Mesh<T: MeshTables>` state, `default_get_retransmit_delay`, `default_mesh_cad_fail_retry_delay`.
- `src/core/mesh.blood`: begin/loop, on_recv_packet (all payload types), route_recv_packet,
  remove_self_from_path, forward_multipart_direct, route_direct_recv_acks, all create_* builders and
  send_* functions; receive path uses the real Blood crypto/identity modules.
- `Identity.from_bytes`, `impl MeshTables for SimpleMeshTables`, 21 mesh tests (`MeshTestHost`),
  whole suite 175/175, check + lint clean. Ledger: `CORE-0005` (Mesh.cpp), `CORE-0006` (Mesh.h)
  host verified. Evidence: `docs/evidence/m2-slice7-tests.log`.

## 0.0.22 — 2027-01-01 (slice 6: Stream port)

- `src/core/stream.blood`: `Stream` trait (read_bytes, write_bytes, print_byte, print_str,
  println) modelling the Arduino Stream/Print surface used by identity persistence and hex prints.
- `src/core/utils.blood`: `print_hex` over `Stream` (upstream `Utils::printHex`).
- `src/core/identity.blood`: `Identity.read_from/write_to/print_to`, `LocalIdentity.read_from_stream/
  write_to_stream/print_to_stream` with upstream short-circuit behaviour; the Stream overloads that
  were pending are done. Ledger: `CORE-0003`, `CORE-0004` host verified.
- 7 stream tests; whole unit suite 154/154; check + lint clean. Evidence:
  `docs/evidence/m2-slice6-tests.log`.

## 0.0.21 — 2027-01-01 (slice 5: expanded-key Ed25519, Identity/LocalIdentity)

- `src/core/ed25519_expanded.blood`: derive/sign/key-exchange over MeshCore's 64-byte expanded
  Ed25519 private key (SHA-512(seed) clamped) — std.crypto only signs from a 32-byte seed, so an
  imported upstream key could not sign without this. Edwards arithmetic over `std.bigint`,
  RFC 8032 vectors.
- `src/core/identity.blood`: `Identity` (verify via std, hash-prefix helpers, matches) and
  `LocalIdentity` (from_seed, sign, shared secret, upstream `validate_private_key`, 64/96-byte
  write_to_bytes/read_from_bytes). Stream overloads deferred to the Stream port slice.
- `tools/oracle/identity_oracle.cpp`: links unmodified upstream `lib/ed25519/*.c` and emits 29
  KEY/PUB/SIGN/EXCH vectors; `tests/golden/identity_vectors.blood` + golden test replay them.
  20/20 tests pass; check + lint clean.

## 0.0.20 — 2027-01-01 (M2 slice 4: AES-128 + Utils crypto)

- `src/core/aes128.blood`: pure-Blood FIPS-197 AES-128 (key expansion, encrypt_block,
  decrypt_block) — std.crypto only exposes AES via AEAD, while MeshCore uses raw AES-128-ECB.
- `src/core/utils.blood`: `sha256`, `sha256_two`, `encrypt`, `decrypt`, `encrypt_then_mac`,
  `mac_then_decrypt` (AES-128-ECB + HMAC-SHA256 truncated to 2 bytes, upstream semantics).
- `tools/oracle/crypto_kat.py`: deterministic KAT generator (cryptography AES-128-ECB +
  HMAC-SHA256); `tests/golden/crypto_kat_vectors.blood` holds its 22 vectors and
  `tests/unit/utils_crypto_golden_tests.blood` replays them all. 11/11 crypto tests pass.
- Evidence: `docs/evidence/m2-slice4-tests.log`; check + lint clean. Ledger `CORE-0010`/`CORE-0011`
  remain partial (printHex Stream sink + RNG platform seam outstanding).

## 0.0.19 — 2027-01-01 (M2 slice 3: Dispatcher)

- `src/core/dispatcher.blood`: full `Dispatcher.cpp` translation — begin/loop, tx-budget duty-cycle
  accounting, outbound send assembly and expiry, flood rx-delay + inbound queue, action dispatch,
  `try_parse_packet`, CAD/AGC/non-rx timers, error flags, counters. C++ virtual interfaces become
  Blood traits (`MillisecondClock`, `Radio`, `PacketManager`, `DispatcherHost`) with the dispatcher
  state as a plain struct (contract: `docs/core-translation.md`, slice 3 amendments).
- `tests/unit/dispatcher_tests.blood`: 38 mock-based tests; `tests/unit/dispatcher_differential_tests.blood`:
  the 8-step oracle scenario.
- `tools/oracle/dispatcher_oracle.cpp`: differential harness built from the unmodified upstream
  `Dispatcher.cpp` + `Packet.cpp`; its trace (`docs/evidence/m2-slice3-tests.log`) is the expected
  value source for the Blood differential test.
- Ledger: `CORE-0001` host verified; `CORE-0002` partial (four role-facing `PacketManager` methods
  arrive with the Mesh slice). 39/39 Blood tests pass; `blood check` and `lint` clean.

## 0.0.18 — 2027-01-01 (M2 slice 2: RoutingPolicy, UTF8Helpers)

- `src/routing/routing_policy.blood`: `is_flood_hop_limit_exceeded`, `choose_reply_route`,
  `choose_reply_scope` with `ReplyRoute`/`ReplyScope` enums — 15 tests ported from the upstream
  gtest cases plus the scope-0 rule.
- `src/core/utf8_helpers.blood`: `is_utf8_continuation`, `valid_utf8_prefix_length`,
  `is_valid_utf8_text_and_padding` — 15 tests (4 upstream cases + padding edge cases).
- Controller oracle harnesses committed (`tools/oracle/routing_policy_oracle.cpp`,
  `tools/oracle/utf8_oracle.cpp`); output in `docs/evidence/m2-slice2-tests.log`.
- Ledger: `HELP-0044`, `HELP-0054` host verified; 30/30 Blood tests pass.

## 0.0.17 — 2027-01-01 (M2 slice 1: Packet, MeshCore constants, Utils hex/text, SimpleMeshTables)

- Blood package at the repository root (`package.blood`, `src: "."`); contract in
  `docs/core-translation.md`.
- `src/core/packet.blood`: full `Packet.h`/`Packet.cpp` translation — wire format, path packing,
  `write_to`/`read_from`, `get_raw_length`, `calculate_packet_hash` (`std.crypto.Sha256`) — host
  verified with 16 unit tests and 20 golden vectors replayed from the controller-built upstream
  oracle (`tools/oracle/`, unmodified `src/Packet.cpp` + real SHA-256).
- `src/core/meshcore.blood` (constants), `src/core/utils.blood` (to_hex, from_hex, is_hex_char,
  is_zeroes, parse_text_parts) and `src/routing/simple_mesh_tables.blood` translated and tested
  (11 + 19 tests); remaining parts recorded as partial in the ledger (`MainBoard`/`RTCClock`,
  Utils crypto/RNG, `restoreFrom`/`saveTo`).
- `docs/evidence/m2-slice1-tests.log`: 47/47 Blood tests pass with the pinned compiler.
- Ledger: 2 entries host verified (`CORE-0008`, `CORE-0009`), 4 partially translated.

## 0.0.16 — 2027-01-01 (pin a50bcc8e; M1 signed off)

- MeshBlood `docs/ASTRA-SIGNOFFS.md`: M1 row records the round-3 **PASS** (Astra,
  `gpt-6.3-astra`, MeshBlood `13c645e` / Blood-ESP32 `6650640a`) — narrow ESP32-S3 toolchain
  feasibility only. Full review history in Blood-ESP32 `docs/ASTRA-SIGNOFFS.md`.
- Pin moves to Blood-ESP32 `a50bcc8e`: review-3 non-blocking fixes (invalid cold-boot log reset,
  `scripts/smoke.sh` exit-status check, README/log links, clean-commit rebuild with POWERON
  records seq 6/7).

## 0.0.15 — 2027-01-01 (pin 6650640a; review 2 recorded)

- Pinned Blood-ESP32 `6650640a`, which records the M1 review 2 verdict in its sign-off ledger.

## 0.0.14 — 2027-01-01 (pin 76e75555; ABI scope wording)

- Pinned Blood-ESP32 `76e75555`: by-value aggregate FFI is documented as unverified (the borrowed
  SysV64 row compiles but its classification is untested); scalar/pointer exports are the
  verified boundary.

## 0.0.13 — 2027-01-01 (M1 review 2 fixes: canonical pin, cold-boot record, honest limits)

- UPSTREAM.md: full 40-char Blood-ESP32 pin everywhere (the short SHA broke
  `tools/check_upstreams.py`, which now matches all three pins again); limitation text updated.
- docs/toolchain-feasibility.md: pin line 92 and cold-boot row updated to the record-validated
  method (`6cad219c3`, two POWERON boots with results/marker/CRC recorded after the calls).
- Blood-ESP32 `6cad219c3`..: docs contradictions fixed, heap example completed, Phase F
  regression log, smoke script.

## 0.0.12 — 2027-01-01 (trap evidence; pin 6cad219c3)

- Pinned Blood-ESP32 `6cad219c3`: overflow and bounds traps recorded on the Heltec V4.
- docs/toolchain-feasibility.md: error-path row.

## 0.0.11 — 2027-01-01 (Phase F pin 5466e3cf6; heap works on the board)

- Pinned Blood-ESP32 `5466e3cf6` (Phase F): Xtensa units/runtime emit `frame-pointer=none`
  (the Xtensa frame pointer in `a7` was clobbering the sixth argument register; a 24-byte record
  came back with garbage high words).
- docs/toolchain-feasibility.md: multi-word ABI fixed; `std.buf` heap demo runs on the Heltec V4
  (`blood_heap_sum(50) = 1225`, `--opt 0` + compiler-matched std store).

## 0.0.10 — 2027-01-01 (cold power-on boot evidence; pin 5c24cb984)

- Pinned Blood-ESP32 `5c24cb984`: cold power-on boot recorded on the Heltec V4 (ESP_RST_POWERON in
  NVS after a hand unplug/replug) and the first heap attempt's trap documented.
- docs/toolchain-feasibility.md: cold-boot and heap rows.

## 0.0.9 — 2027-01-01 (Blood-ESP32 Phase D pin)

- Pinned Blood-ESP32 `ecd949451` (Phase D): non-trivial `@export` functions compile, link into an
  ESP-IDF v6.1.1 app and run on the Heltec V4 after a chip reset (`blood_sum(100) = 5050`,
  `blood_fact(10) = 3628800`, timer ticks, software-triggered second boot).
- docs/toolchain-feasibility.md: Phase D measurements and the `std.buf` `--opt 0` caveat.
- UPSTREAM.md: pin and status wording updated.

## 0.0.8 — 2027-01-01 (M1 review corrections)

- docs/platform-support.md: per-family architecture, ABI and toolchain assessment for the 97
  upstream variants (45 ESP32 / 42 nRF52 / 6 STM32 / 4 RP2040) with Blood-ESP32 gaps.
- UPSTREAM.md: Espressif LLVM and ESP-IDF versions recorded, Blood-ESP32 state reconciled,
  read-only update check documented.
- tools/check_upstreams.py: read-only comparison of the pins with public heads (MeshCore main,
  Blood dev, Blood-ESP32 main); reports a newer head without moving a pin.
- docs/toolchain-feasibility.md: boot row states reset boot and constant-folded loops.

## 0.0.7 — 2027-01-01 (Blood-ESP32 pin; M1 toolchain evidence)

- Pinned Blood-ESP32 `04de073dcc474ee8741ee1d41c3b77ba1d11dde0`: `esp32s3` target emits IR, builds
  a staticlib, and three tiny Blood programs boot on the Heltec V4 (Blood-ESP32
  `docs/esp32s3-boot.md`).
- `docs/toolchain-feasibility.md` updated with the measured results; README, UPSTREAM and
  platform-support point at the pin. MeshBlood itself still has no translated code.

## 0.0.6 — 2027-01-01 (M0 signed off)

- Independent Astra review (`gpt-6.3-astra`) signed off M0 at MeshBlood `0583c42` /
  Blood-ESP32 `fd96f3c`: PASS with no remaining blockers. Recorded in `docs/ASTRA-SIGNOFFS.md`.
- M0 is the source baseline and inventory gate only — not M1, firmware or release approval.

## 0.0.5 — 2027-01-01 (M0.5 corrections after fourth Astra review)

- `CONTRIBUTING.md` and `docs/platform-support.md`: the remaining "RF disabled by default" statements
  replaced by the requirement wording — RF-off required for future lab firmware, not implemented or
  validated, no RF transmission authorised.
- `tools/check_ledger.py`: id and blob patterns use `fullmatch` with ASCII digits, rejecting a
  trailing newline.
- Blood-ESP32 (`fd96f3c`): its platform-support Heltec row uses the same requirement wording.

## 0.0.4 — 2027-01-01 (M0.4 corrections after third Astra review)

- `THIRD_PARTY_NOTICES.md`: corrected the meshtiny note (`variants/meshtiny/variant.h` exists but
  carries no LGPL paragraph); stated that the remaining 60 of 97 variant files carry no copyright
  notice; Espressif licence texts are linked from Blood-ESP32, not reproduced.
- `docs/legacy-rf-test-policy.md`: RF-off/refusal wording is now a set of requirements marked
  **not implemented or validated**; scope section no longer describes an existing general release
  or lab configuration.
- `tools/check_ledger.py`: entry ids must match the ledger id format, `upstream_blob` must be a
  40-hex git blob id, verified statuses need non-blank evidence and last_verified_commit, and with
  `--tree-root` each entry's blob id is compared with the pinned file content.
- `tools/build_parity_manifest.py`: regeneration fails closed (resets verification) when the
  previous manifest has a missing or invalid blob identity.
- `docs/toolchain-feasibility.md`: host probe described accurately (five lines with namespace and
  blank line).
- Blood-ESP32 (`f601ef2`): latest observed Blood `dev` revision recorded separately from the pin
  (`cc2e22069`, 2027-01-01T03:18Z) and probe wording corrected.

## 0.0.3 — 2027-01-01 (M0.3 corrections after second Astra review)

- `README.md`: Blood-ESP32 is described as the project to add the ESP32-S3 target, not one that
  provides it; GitHub repository descriptions for both repos changed to prospective wording.
- `THIRD_PARTY_NOTICES.md`: LGPL-2.1-or-later classification for the 20 upstream files that carry
  LGPL text (`arch/esp32/AsyncElegantOTA/src/Hash.h` plus 19 variant files), the AsyncElegantOTA
  LGPL exception, the 18 Seeed MIT files, and a translation obligation note.
- `tools/check_ledger.py`: field-type checks, status-consistency rules (verified statuses need
  evidence and last_verified_commit; blocked/not applicable need notes), `totals.by_subsystem`
  check, `upstream_blob` required.
- `tools/build_parity_manifest.py`: records `upstream_blob` per entry and resets verification when
  a pinned file's content changes; persists `id_counters` high-water marks so deleted ids are never
  recycled; the coverage snapshot is computed from the ledger statuses instead of hardcoded zeros.
- Blood-ESP32 (`3ff731d`): Espressif toolchain probe status recorded in UPSTREAM.md and
  Espressif licence links distinguished from reproduced notices.

## 0.0.2 — 2027-01-01 (M0.2 corrections after Astra review)

- Corrected overclaims: `docs/platform-support.md` no longer says per-role applicability is recorded
  (the ledger fields are empty at M0); `docs/architecture.md` says the `destination` mapping is
  planned and currently null, uses "payload (encrypted where applicable)", and describes the 97
  variant directories as carrying 647 PlatformIO `[env:…]` declarations;
  `docs/toolchain-feasibility.md` states the host probe used the installed 0.0.25 binary, not the
  pinned `dev` source.
- `THIRD_PARTY_NOTICES.md`: added a source-header notice audit (92 upstream files) with a per-notice
  table and notes on the licence text carried in the OLEDDisplay/ST7789Spi/Adafruit/Nordic headers.
- `tools/build_parity_manifest.py` preserves entry ids and populated fields across regeneration; new
  paths take fresh ids after the highest existing one.
- `tools/check_ledger.py` validates the full field schema, rejects duplicate paths and, with
  `--tree-root`, compares per-file line counts with the pinned tree.
- Blood-ESP32: README no longer claims a delivered ESP32 target or an existing MeshBlood pin;
  workspace paths removed from UPSTREAM.md (Blood-ESP32 commit `cbeda559`).

## 0.0.1 — 2027-01-01 (M0 corrections after independent review)

- Parity manifest now covers the full pinned upstream tree: 988 paths / 128,411 lines, including the
  10 `.github/` paths that were missing. CI downloads the pinned upstream tree and asserts exact
  path coverage (`check_ledger.py --tree-root`).
- Wording correction: `docs/PARITY.md` now states that `inventoried` entries are inventory rows,
  not completed requirements; per-entry requirement fields (behaviour, symbols, roles, platforms,
  build flags, tests, evidence, reviewer, last verified commit) are part of the schema.
- README hero image is labelled as AI-generated concept artwork with corrected alt text
  (`assets/meshblood-concept-art.png`).
- UPSTREAM.md: the Blood baseline is the public upstream pin `f7d9eb3e638c7ec3cf9be08106c6a36b1f4e230d`;
  the older local v0.0.25 study copy is explicitly not an upstream baseline. Local host paths
  removed from public docs.
- Corrected counts: 97 variant directories = 45 ESP32 / 42 nRF52 / 6 STM32 / 4 RP2040; `boards/` is
  51 board JSON files + 4 linker scripts.
- THIRD_PARTY_NOTICES.md: full platform/framework list, the complete `lib_deps` list from the
  pinned build files, and the Nordic nRF5 SDK note.
- CI: actions pinned by commit SHA; ledger workflow checks path coverage against the pinned tree.
- Branch protection enabled on both repositories' `main` (no force-push, no deletion; ledger check
  required on MeshBlood).
- Added `docs/architecture.md` (upstream layers, data flow, planned Blood layout).
- Recorded the independent M0 review and its resolution in `docs/ASTRA-SIGNOFFS.md`; Astra
  re-review requested.

## 0.0.0 — 2027-01-01 (M0 baseline)

- Created MeshBlood as a standalone public repository (not a fork) of
  `hermes-gadget`, independent of the upstream MeshCore project.
- Pinned upstream MeshCore `main` at `0ec908371c9e3e6c9244edff323990cfcf794a88`
  (2026-12-10) and recorded the v1.19.0 release-tag mapping in `UPSTREAM.md`.
- Inventoried the pinned upstream tree: one ledger entry per tracked path in
  `parity-manifest.json`; human summary in `docs/PARITY.md`. All entries are `inventoried`.
  (The first cut covered 978 paths; 0.0.1 corrects it to the full 988.)
- Added documentation: experimental warning in `README.md`, `UPSTREAM.md`,
  `THIRD_PARTY_NOTICES.md`, `docs/platform-support.md`, `docs/toolchain-feasibility.md`,
  `docs/legacy-rf-test-policy.md`, `docs/ASTRA-SIGNOFFS.md`.
- Toolchain probe (Blood 0.0.25): no ESP32/Xtensa target exists in the compiler; recorded in
  `docs/toolchain-feasibility.md`. The ESP32-S3 target work is tracked in Blood-ESP32.
- No runtime code has been translated yet.
