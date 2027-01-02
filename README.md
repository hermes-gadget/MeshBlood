# MeshBlood

> ## ⚠️ EXPERIMENTAL MESHCORE-COMPATIBLE FIRMWARE — NOT FOR DAILY USE
>
> MeshBlood is an experiment in translating [MeshCore](https://github.com/meshcore-dev/MeshCore) into the
> [Blood](https://blood-lang.org) programming language and in developing embedded compiler support.
> Expect bugs, incompatibilities, instability and potentially data loss. Use it only on a dedicated,
> recoverable test device. Do not use it for essential, production, unattended, daily-driver or
> emergency communication — for ordinary use, install the official MeshCore firmware.

<img src="assets/meshblood-concept-art.png" width="520" alt="Concept artwork: the word MESHBLOOD glowing on a stylised Heltec board screen">

*Concept artwork (AI-generated illustration; a stylised Heltec board, not a photograph of running firmware — no MeshBlood firmware exists yet).*

MeshBlood is an independent, open-source, faithful translation of the upstream MeshCore C++
implementation into Blood. It is not a GitHub fork, and it is not affiliated with, endorsed by or part
of the MeshCore project. The pinned upstream tree
(`0ec908371c9e3e6c9244edff323990cfcf794a88`) is the behavioural reference and the source of the
protocol, the feature set and the tests that define parity.

**Status: M0, M1, M2 and M3 signed off (host-only).** The Blood-ESP32 toolchain is
host- and board-verified (see [docs/toolchain-feasibility.md](docs/toolchain-feasibility.md)).
The core, identity, storage and interface layer is translated to Blood and host-tested against
the pinned upstream: `Packet`, `MeshCore.h` constants, `Utils` (hex/text, AES-128 ECB, SHA-256,
encryptThenMAC/MACThenDecrypt, RNG::nextInt), `UTF8Helpers`, `RoutingPolicy`, `SimpleMeshTables`,
`Stream`, `Dispatcher`, `Mesh`, `Identity`/`LocalIdentity` (expanded-key Ed25519),
`StaticPoolPacketManager`, the `MeshNode` adapter, `AdvertDataHelpers`, `TxtDataHelpers`,
`IdentityStore`/`KeyValueStore`, `ConfigSerializer`/`DynamicConfigSerializer`,
`CompanionNodePrefs`/`CommonRadioPrefs`/`CommonGpsPrefs`, `ClientACL`, `RegionMap`,
`TransportKeyStore`, `StatsFormatHelper`, `ReplyEchoGuard`, `CommonCLI`, `BaseChatMesh` (with
the `ChatMeshApp` callbacks), `MeshEventListener` and `BaseSerialInterface` interface traits; M4 role
work has translated every example role (`src/roles/`: companion_radio, simple_repeater,
  simple_room_server, kiss_modem, simple_sensor, simple_secure_chat). Hardware setup in
  `examples/*/main.cpp` and physical platform bindings remain M5/M6; the simple_sensor
  application policy (`sensor_app.blood`), the repeater/room serial and Ethernet CLI routing
  (`RepeaterConsole`/`RoomConsole`), the companion feature-gated buzzer/Wi-Fi/UI commands,
  identity import/export, BLE/Wi-Fi/mDNS startup policy, the `MultiSerialInterface` multiplexer
  and companion interface registration, the companion loop core/outer/e-ink refresh steps, the repeater application loop
  (`RepeaterHost.app_step`, button/power-saving policy), the room/sensor/secure-chat application
  loops, default-enabled boot advertisement scheduling, and the KISS application loop
  (`KissModem.app_step`) are host-tested.
635 Blood tests (host), 20 packet + 29 identity + 22 crypto + 41 advert + 20 text-format golden
vector lines and C++ oracle harnesses linking unmodified upstream sources. Astra M2 review 2
passed at `a585379` and M3 review 2 passed at `41d702a` (both host-only); the M3 gate
evidence summary is [docs/gates/M3.md](docs/gates/M3.md).
Cryptography is conformance-tested only — read
[docs/crypto-assurance.md](docs/crypto-assurance.md) for the assurance boundary and the
deployment gate. See [docs/core-translation.md](docs/core-translation.md) for the contracts,
[docs/PARITY.md](docs/PARITY.md) for the ledger and [UPSTREAM.md](UPSTREAM.md) for the exact
revisions.

## What will be here

- `src/` — the Blood translation of the MeshCore core, protocol, identity, routing, storage,
  transports, radio and roles (`companion_radio`, `simple_repeater`, `simple_room_server`,
  `kiss_modem`, `simple_secure_chat`, `simple_sensor`).
- `boards/` — the Heltec V4 first, then the other upstream board variants.
- `tests/` — unit, golden-vector, differential, simulated and hardware evidence.
- `docs/` — parity, platform support, toolchain feasibility, build/flash and RF test policy.

## Documents

- [UPSTREAM.md](UPSTREAM.md) — pinned MeshCore and Blood revisions, licences, sync state.
- [docs/crypto-assurance.md](docs/crypto-assurance.md) — cryptography provenance, evidence and deployment gate.
- [docs/gates/](docs/gates/) — gate evidence summaries (M3).
- [docs/architecture.md](docs/architecture.md) — upstream layers, data flow and the planned layout.
- [docs/PARITY.md](docs/PARITY.md) — the parity ledger (`parity-manifest.json` is the machine copy).
- [docs/platform-support.md](docs/platform-support.md) — target and feature support matrix.
- [docs/toolchain-feasibility.md](docs/toolchain-feasibility.md) — Blood ESP32-S3 toolchain work.
- [docs/legacy-rf-test-policy.md](docs/legacy-rf-test-policy.md) — the authorised RF testing policy.
- [docs/ASTRA-SIGNOFFS.md](docs/ASTRA-SIGNOFFS.md) — the independent review ledger.
- [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) — upstream licences and attribution.

## Related repositories

- [hermes-gadget/Blood-ESP32](https://github.com/hermes-gadget/Blood-ESP32) — adds the ESP32-S3 target
  and freestanding runtime to the Blood compiler. At pin `04de073` it emits Xtensa IR and builds a
  static library that links into an ESP-IDF app; three tiny Blood programs boot on a Heltec WiFi
  LoRa 32 V4. No MeshCore translation, peripheral or radio code exists yet.

## Licence

MeshBlood is MIT licensed — see [LICENSE](LICENSE). Upstream MeshCore is MIT licensed; its notice and
the notices of other bundled third-party components are reproduced in
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
