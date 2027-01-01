# Initial architecture

Status: M0 design sketch (2027-01-01), updated for the M2 core slice: `src/core/` and `src/routing/`
now hold the first Blood modules (see docs/core-translation.md). This describes how the pinned
upstream layers map into the MeshBlood layout.

## Upstream layers (pinned at `0ec90837…`)

| Upstream path | What it is | Ledger subsystem |
| --- | --- | --- |
| `src/` | Core library: `Packet`, `Identity`, `Utils`, `MeshCore.h`, `Dispatcher`, `Mesh` | `core` |
| `src/helpers/` | Shared platform helpers and application support: `BaseChatMesh`, `CommonCLI`, `ConfigSerializer`, `IdentityStore`, `TransportKeyStore`, `RegionMap`, `RoutingPolicy`, display/sensor/bridge helpers, per-arch helpers (`esp32`, `nrf52`, `rp2040`, `stm32`, `radiolib`, `ui`, `wifi`, `ethernet`, `bridges`, `sensors`) | `helpers` |
| `examples/` | The six roles: `companion_radio`, `simple_repeater`, `simple_room_server`, `kiss_modem`, `simple_secure_chat`, `simple_sensor` | `role:*` |
| `arch/` | Architecture layers: `esp32`, `stm32` | `arch:*` |
| `boards/` | 51 board JSON definitions and 4 linker scripts | `boards` |
| `variants/` | 97 per-board variant configuration directories (647 PlatformIO `[env:…]` declarations across them) and board glue (`*Board.cpp/.h`, pin maps, RF front-end control) | `variants` |
| `lib/` | Bundled third-party trees (`ed25519`, `nrf52` SoftDevice API) | `lib` |
| `test/` | Upstream native unit tests and mocks | `tests` |
| `.github/` | Upstream CI workflows and actions (inventoried, not translated) | `ci` |

## Data flow in the upstream design

1. A radio driver (for example `variants/heltec_v4` + `arch/esp32`, via RadioLib) receives and
   transmits raw LoRa frames.
2. `src/Packet` is the fundamental unit: a header byte (route type, payload type, payload version),
   a path array and a payload (encrypted where applicable); the payload-type table lives in
   `Packet.h`
   (`PAYLOAD_TYPE_REQ`, `RESPONSE`, `TXT_MSG`, `ACK`, `ADVERT`, `GRP_TXT`, `GRP_DATA`, `ANON_REQ`,
   `PATH`, `TRACE`, `MULTIPART`, `CONTROL`, `RAW_CUSTOM`).
3. `Dispatcher`/`Mesh` own routing state (seen-packet tables, path state, timeouts) and dispatch
   packets.
4. `helpers/BaseChatMesh` (and derived per-role meshes in `examples/*/MyMesh.cpp`) implement
   contacts, channels, adverts and the command/event surface.
5. Transports (USB serial, BLE, Wi-Fi/TCP, KISS serial) carry the companion/KISS interfaces, while
   `CommonCLI` exposes the configuration and management surface.

## Planned MeshBlood source layout

```text
src/
  core/          Packet, Dispatcher, Mesh, MeshCore constants
  protocol/      payload encode/decode, message categories, version handling
  identity/      Identity, key handling, vetted crypto bindings
  routing/       route modes, queues, path state, dedupe, scheduling
  storage/       config/contact/channel persistence, versioning
  transports/    USB serial, BLE, Wi-Fi/TCP, KISS framing
  radio/         radio abstraction and drivers
  platform/      clock, random, storage, radio interface seams (test substitution points)
  roles/
    companion/  repeater/  room_server/  kiss/  secure_chat/  sensor/
boards/
  heltec_v4/  ...other verified upstream variants...
tests/
  unit/  golden/  differential/  simulated/  hardware/
```

The layout keeps a 1:1 correspondence with the upstream path in each `parity-manifest.json`
entry, recorded in the entry's `destination` field. Translated entries so far: `src/Packet.*` ->
`src/core/packet.blood` (host verified), `src/MeshCore.h` constants -> `src/core/meshcore.blood`,
`src/Utils.*` hex/text -> `src/core/utils.blood`, `src/helpers/SimpleMeshTables.h` ->
`src/routing/simple_mesh_tables.blood`; all other entries still have a null `destination`. Interfaces around clock, random, storage, radio
and host transports let deterministic tests substitute controlled services without changing real
runtime behaviour; board code stays separate from simulation code.

## Boundaries

- Production logic is Blood. Compiler output, bootloaders, ESP-IDF libraries and other vendor
  SDK/platform infrastructure are platform infrastructure, not an alternative MeshCore
  implementation (see the execution brief §3.2).
- Host tests and simulation live beside the firmware code but are never counted as hardware or RF
  evidence.
- The pin, licence notices and ledger rules are in [UPSTREAM.md](../UPSTREAM.md),
  [THIRD_PARTY_NOTICES.md](../THIRD_PARTY_NOTICES.md) and [PARITY.md](PARITY.md).
