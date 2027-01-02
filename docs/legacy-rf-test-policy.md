# Legacy RF test policy

MeshBlood is developed on a lab bench with one designated Heltec WiFi LoRa 32 V4 attached to the
Raspberry Pi. This policy is a hard constraint on every MeshBlood or Blood-ESP32 test that can
transmit.

## Never

- **Do not transmit on the current UK main / narrow MeshCore profile.** It is forbidden for RF
  testing, including aliases and any profile with equivalent radio parameters.
- Do not send advertisements, messages, management commands, test floods or background traffic to
  the live UK mesh.
- Do not use third-party nodes, traffic, accounts or messages as a test harness; do not decode or
  retain unrelated traffic.
- Do not assume a MeshCore preset makes a hardware configuration lawful: check the actual
  frequency, bandwidth, spreading factor, coding rate, transmit power (including antenna gain),
  occupied bandwidth and duty cycle against the applicable Ofcom technical conditions
  (IR 2030) and the device's limits.

## Default state — implementation status

The following are requirements for the lab firmware and test harnesses:

- RF **disabled by default** at boot.
- Transmit refused unless a verified allowlisted legacy profile is explicitly selected.
- The refusal validated offline, after cold boot, after reset, after configuration restore and
  after any role change.

**Status (M5 — nine Heltec V4 shells on the lab board: companion USB, companion Wi-Fi,
companion BLE, KISS modem, terminal chat, repeater, ESP-NOW bridge repeater, room server and
sensor):** MeshBlood's Heltec V4 builds implement the transmit-off default:
`DeviceRadio.start_send_raw` returns false for every call, no SX1262 TX register or PA path is
programmed (role TX power preferences are stored only), and the boot banners report
`(RX on, TX off)`. The behaviour is covered by host tests (`tests/unit/heltec_v4_tests.blood`,
`sx1262_tests.blood`, `kiss_platform_tests.blood`, `chat_platform_tests.blood`, `repeater_platform_tests.blood`, `room_platform_tests.blood`, `sensor_platform_tests.blood`) and by the board boot logs in
`docs/evidence/m5-radio-bringup.log`, `m5-board-peripherals.log`, `m5-radio-apply.log`,
`m5-kiss-modem.log`, `m5-terminal-chat.log`, `m5-repeater.log`, `m5-room.log`, `m5-sensor.log`,
`m5-espnow-bridge.log`, `m5-companion-wifi.log`, `m5-companion-ble.log`, `m5-companion-ui.log`
and `m5-final-pass.log` (cold boot, DTR/RTS reset, saved-preference restore, a KISS TX attempt that ends in `HW_RESP_TX_DONE 0x00`, the terminal chat boot advert
the repeater `advert` command, the room server `room.post`/advert path and the sensor boot
advert (stats-core `queue_len` 1) queued with transmit refused). The fix-point: every firmware release must keep
`start_send_raw` false until a profile is added to the allowlist below.

The lab firmware's modem runs the bench profile **915 MHz / 250 kHz / SF10 / CR 4/5** — a
receive-only bench test configuration that does not overlap the UK main/narrow profile. The
pinned production env defaults (869.618 MHz / 62.5 kHz / SF8 / CR 5) are **not** used by the lab
firmware: listening there would decode live UK mesh traffic, which this policy forbids. The
production defaults remain covered by the role contract tests only.

**The allowlist below is empty — no RF transmission is authorised and none has taken place.**

## Allowlist

| Profile | Frequency | BW | SF | CR | Power | Occupied BW | Verified against | Date |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| *none* | | | | | | | | |

**The allowlist is currently empty — no RF transmit is authorised.** A profile is added only when
its parameters are measured from upstream source/history and checked against the current Ofcom
conditions and the lab hardware, and the result is recorded in this table with its evidence.

## Test conduct

- Use synthetic lab identities, separate from UKMesh and personal identities. Never publish real
  node IDs, locations, keys or messages.
- Use owned, explicitly authorised peers only; prefer shielded/attenuated bench setups.
- Keep traffic low duty-cycle and minimal; halt immediately if the profile or isolation is no
  longer assured.
- Record for every RF test: firmware commit, compiler revision, profile identifier and verified
  parameters, synthetic test IDs, pass criteria, results.
- Recovery: know and verify the recovery image/method before replacing firmware; keep the owner's
  existing firmware, settings and identity backed up privately (never in Git).

## Scope of this policy

This is a lab-test restriction. The lab firmware configuration above is the only lab
configuration so far; no general MeshBlood release exists yet. A general release, when prepared,
is intended to preserve upstream configuration parity, including support for the narrow profile,
with the restriction living in the lab test configuration and the test procedure rather than the
product feature set.
