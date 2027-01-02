# MeshBlood

> ## ⚠️ EXPERIMENTAL MESHCORE-COMPATIBLE FIRMWARE — NOT FOR DAILY USE
>
> MeshBlood is an experiment in translating [MeshCore](https://github.com/meshcore-dev/MeshCore) into the
> [Blood](https://blood-lang.org) programming language and in developing embedded compiler support.
> Expect bugs, incompatibilities, instability and potentially data loss. Use it only on a dedicated,
> recoverable test device. Do not use it for essential, production, unattended, daily-driver or
> emergency communication — for ordinary use, install the official MeshCore firmware.

<img src="assets/meshblood-concept-art.png" width="520" alt="Concept artwork: the word MESHBLOOD glowing on a stylised Heltec board screen">

*Concept artwork (AI-generated illustration; a stylised Heltec board, not a photograph of running firmware).*

MeshBlood is an independent, open-source, faithful translation of the upstream MeshCore C++
implementation into Blood. It is not a GitHub fork, and it is not affiliated with, endorsed by or part
of the MeshCore project. The pinned upstream tree
(`0ec908371c9e3e6c9244edff323990cfcf794a88`) is the behavioural reference and the source of the
protocol, the feature set and the tests that define parity.

**Status: M0, M1, M2, M3 and M4 signed off; M5 (Heltec V4 firmware) evidenced and awaiting
sign-off.** The Blood-ESP32 toolchain is host- and board-verified (see
[docs/toolchain-feasibility.md](docs/toolchain-feasibility.md)).
The core, identity, storage and interface layer is translated to Blood and host-tested against
the pinned upstream: `Packet`, `MeshCore.h` constants, `Utils` (hex/text, AES-128 ECB, SHA-256,
encryptThenMAC/MACThenDecrypt, RNG::nextInt), `UTF8Helpers`, `RoutingPolicy`, `SimpleMeshTables`,
`Stream`, `Dispatcher`, `Mesh`, `Identity`/`LocalIdentity` (expanded-key Ed25519),
`StaticPoolPacketManager`, the `MeshNode` adapter, `AdvertDataHelpers`, `TxtDataHelpers`,
`IdentityStore`/`KeyValueStore`, `ConfigSerializer`/`DynamicConfigSerializer`,
`CompanionNodePrefs`/`CommonRadioPrefs`/`CommonGpsPrefs`, `ClientACL`, `RegionMap`,
`TransportKeyStore`, `StatsFormatHelper`, `ReplyEchoGuard`, `CommonCLI`, `BaseChatMesh` (with
the `ChatMeshApp` callbacks), `MeshEventListener` and `BaseSerialInterface` interface traits.
The M4 role layer translates every example role (`src/roles/`: companion_radio,
simple_repeater, simple_room_server, kiss_modem, simple_sensor, simple_secure_chat) including
the `main.cpp` application policy (console/Ethernet routing, startup, loop order, boot
adverts, feature-gated commands, identity import/export).

**M5 Heltec V4 firmware:** nine firmware shells on the ESP32-S3 target — companion radio
(USB, Wi-Fi, BLE), KISS modem, terminal chat, repeater, room server, sensor and the ESP-NOW
bridge repeater — with the SX1262 radio driver (continuous RX, noise floor, LNA/FEM control,
transmit refused), SSD1306 display with the server and companion UI tasks, battery ADC, MCU
temperature, RTC, USB Serial/JTAG, Wi-Fi station, NimBLE peripheral and ESP-NOW transport
bindings in `src/platform/` and the ESP-IDF projects under `firmware/`. Device evidence:
[docs/evidence/m5-final-pass.log](docs/evidence/m5-final-pass.log); gate summary:
[docs/gates/M5.md](docs/gates/M5.md). RF transmit is disabled on the bench profile
([docs/legacy-rf-test-policy.md](docs/legacy-rf-test-policy.md)).

864 Blood tests (host), 20 packet + 29 identity + 22 crypto + 41 advert + 20 text-format golden
vector lines and C++ oracle harnesses linking unmodified upstream sources. Astra signed off
M2 at `a585379`, M3 at `41d702a` and M4 at `0a6e5dd` (host-only); gate summaries are in
[docs/gates/](docs/gates/).
Cryptography is conformance-tested only — read
[docs/crypto-assurance.md](docs/crypto-assurance.md) for the assurance boundary and the
deployment gate. See [docs/core-translation.md](docs/core-translation.md) for the contracts,
[docs/PARITY.md](docs/PARITY.md) for the ledger and [UPSTREAM.md](UPSTREAM.md) for the exact
revisions.

## Layout

- `src/core/`, `src/routing/`, `src/roles/` — the Blood translation of the MeshCore core,
  protocol, identity, routing, storage and the six example roles.
- `src/platform/` — Blood platform modules for the Heltec V4: SX1262, SSD1306, board
  peripherals, serial/Wi-Fi/BLE/ESP-NOW transports, the companion and server UI tasks and the
  nine firmware shells.
- `firmware/` — the nine ESP-IDF application projects (C entry shim + Blood staticlib).
- `tests/` — unit, golden-vector and differential tests (`tests/unit/`, `tests/golden/`).
- `docs/` — parity, platform support, toolchain feasibility, gate evidence, evidence logs and
  the RF test policy.

## Documents

- [UPSTREAM.md](UPSTREAM.md) — pinned MeshCore and Blood revisions, licences, sync state.
- [docs/crypto-assurance.md](docs/crypto-assurance.md) — cryptography provenance, evidence and deployment gate.
- [docs/gates/](docs/gates/) — gate evidence summaries (M3, M4, M5).
- [docs/architecture.md](docs/architecture.md) — upstream layers, data flow and the planned layout.
- [docs/PARITY.md](docs/PARITY.md) — the parity ledger (`parity-manifest.json` is the machine copy).
- [docs/platform-support.md](docs/platform-support.md) — target and feature support matrix.
- [docs/toolchain-feasibility.md](docs/toolchain-feasibility.md) — Blood ESP32-S3 toolchain work.
- [docs/legacy-rf-test-policy.md](docs/legacy-rf-test-policy.md) — the authorised RF testing policy.
- [docs/ASTRA-SIGNOFFS.md](docs/ASTRA-SIGNOFFS.md) — the independent review ledger.
- [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) — upstream licences and attribution.

## Related repositories

- [hermes-gadget/Blood-ESP32](https://github.com/hermes-gadget/Blood-ESP32) — adds the ESP32-S3 target
  and freestanding runtime to the Blood compiler. At pin `9a22c500a` it builds a static library
  that links into an ESP-IDF app; its boot demos and the M1 sign-off are recorded in that
  repository. Blood-ESP32 contains no MeshCore or MeshBlood code.

## Licence

MeshBlood is MIT licensed — see [LICENSE](LICENSE). Upstream MeshCore is MIT licensed; its notice and
the notices of other bundled third-party components are reproduced in
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
