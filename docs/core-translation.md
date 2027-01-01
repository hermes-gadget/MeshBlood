# Core translation contract (M2)

Status: M2 work in progress (2027-01-01). The pinned upstream is MeshCore
`0ec908371c9e3e6c9244edff323990cfcf794a88`. This file fixes the Blood contracts for the core
slice so translations, tests and the parity ledger agree. Mirrors upstream semantics unless a
"Difference" line says otherwise; every difference is also recorded in `parity-manifest.json`.

## Package

- `package.blood` at the repository root, `src: "."`, so `src/` holds implementation and
  `tests/` holds tests.
- Namespaces mirror the layout: `meshblood.core` (`src/core/`), `meshblood.routing`
  (`src/routing/`), `meshblood.golden` (`tests/golden/`), `meshblood.tests` (`tests/unit/`).
- Blood has no `import`; items in the same package are reached by full name
  (`meshblood.core.Packet`).
- No `std` dependency is declared: `std.*` is built in.
- Build/test host compiler: the pinned Blood-ESP32 compiler (see `UPSTREAM.md`) with
  `BLOOD_STD_STORE` pointing at a compiler-matched sealed std store, e.g.

      BLOOD_STD_STORE=/path/to/stdstore blood test tests/unit/packet_tests.blood

## Slice 1 modules

### `src/core/meshcore.blood` — `MeshCore.h` constants

`NAMESPACE meshblood.core`

| Blood const | Value | Upstream |
| --- | --- | --- |
| `MAX_HASH_SIZE` | 8 | `MAX_HASH_SIZE` |
| `PUB_KEY_SIZE` | 32 | `PUB_KEY_SIZE` |
| `PRV_KEY_SIZE` | 64 | `PRV_KEY_SIZE` |
| `SEED_SIZE` | 32 | `SEED_SIZE` |
| `SIGNATURE_SIZE` | 64 | `SIGNATURE_SIZE` |
| `MAX_ADVERT_DATA_SIZE` | 32 | `MAX_ADVERT_DATA_SIZE` |
| `CIPHER_KEY_SIZE` | 16 | `CIPHER_KEY_SIZE` |
| `CIPHER_BLOCK_SIZE` | 16 | `CIPHER_BLOCK_SIZE` |
| `CIPHER_MAC_SIZE` | 2 | `CIPHER_MAC_SIZE` |
| `PATH_HASH_SIZE` | 1 | `PATH_HASH_SIZE` |
| `MAX_PACKET_PAYLOAD` | 184 | `MAX_PACKET_PAYLOAD` |
| `MAX_GROUP_DATA_LENGTH` | 165 | `MAX_PACKET_PAYLOAD - CIPHER_BLOCK_SIZE - 3` |
| `MAX_PATH_SIZE` | 64 | `MAX_PATH_SIZE` |
| `MAX_TRANS_UNIT` | 255 | `MAX_TRANS_UNIT` |
| `BD_STARTUP_NORMAL`, `BD_STARTUP_RX_PACKET` | 0, 1 | `MeshCore.h` |

`MainBoard` and `RTCClock` (virtual interfaces in `MeshCore.h`) are platform contracts; they are
translated with the platform/services slice (M5 work), not here.

### `src/core/packet.blood` — `Packet.h` / `Packet.cpp`

`NAMESPACE meshblood.core`

Constants: `PH_ROUTE_MASK = 0x03`, `PH_TYPE_SHIFT = 2`, `PH_TYPE_MASK = 0x0F`, `PH_VER_SHIFT = 6`,
`PH_VER_MASK = 0x03` (all `u8`); `ROUTE_TYPE_TRANSPORT_FLOOD = 0`, `ROUTE_TYPE_FLOOD = 1`,
`ROUTE_TYPE_DIRECT = 2`, `ROUTE_TYPE_TRANSPORT_DIRECT = 3`; `PAYLOAD_TYPE_REQ = 0x00`,
`RESPONSE = 0x01`, `TXT_MSG = 0x02`, `ACK = 0x03`, `ADVERT = 0x04`, `GRP_TXT = 0x05`,
`GRP_DATA = 0x06`, `ANON_REQ = 0x07`, `PATH = 0x08`, `TRACE = 0x09`, `MULTIPART = 0x0A`,
`CONTROL = 0x0B`, `RAW_CUSTOM = 0x0F`; `PAYLOAD_VER_1 = 0x00` .. `PAYLOAD_VER_4 = 0x03`.
Each named `PAYLOAD_TYPE_<X>` and `PAYLOAD_VER_<N>` as upstream.

`pub struct Packet { header: u8, payload_len: u16, path_len: u16, transport_codes: [u16; 2],
path: [u8; 64], payload: [u8; 184], snr: i8 }` — field order as upstream; fields are `pub`.
`Packet.new()` zero-fills every field (upstream's constructor leaves `transport_codes`, `path`,
`payload`, `_snr` uninitialised; zero-fill is the documented difference — `read_from` overwrites
the fields it uses). No `@derive(Copy)`: the struct is 258 bytes, the `large_copy_struct` lint
flags implicit copies above 64 bytes, and Blood parameters borrow by default, so a `Packet` is
passed by borrow and moved explicitly where ownership transfers.

Functions (all `pub`, receiver `p: Packet` unless `mut`):

- `Packet.route_type(p) -> u8`, `is_route_flood(p) -> bool`, `is_route_direct(p) -> bool`,
  `has_transport_codes(p) -> bool`
- `payload_type(p) -> u8`, `payload_ver(p) -> u8`
- `path_hash_size(p) -> u8` (`(path_len >> 6) + 1`), `path_hash_count(p) -> u8` (`path_len & 63`),
  `path_byte_len(p) -> u8` (`count * size`, u8 arithmetic as upstream — the product is <= 64*3)
- `set_path_hash_count(mut p, n: u8)`, `set_path_hash_size_and_count(mut p, sz: u8, n: u8)`
- `write_path(mut dest: [u8], src: [u8], path_len: u8) -> u64` (returns bytes written; 0 when
  `count*size > MAX_PATH_SIZE`); `copy_path(mut dest: [u8], src: [u8], path_len: u8) -> u8`
- `is_valid_path_len(path_len: u8) -> bool` (`hash_size == 4` is invalid; `count*size <= 64`)
- `mark_do_not_retransmit(mut p)` (`header = 0xFF`), `is_marked_do_not_retransmit(p) -> bool`
- `get_snr(p) -> f32` (`snr` as f32 / 4.0)
- `get_raw_length(p) -> i32` (`2 + path_byte_len + payload_len + (4 if transport codes)`)
- `write_to(p, mut dest: [u8]) -> u8` — header, [4 transport code bytes little-endian],
  path_len byte, path bytes, payload bytes; returns the byte count. `dest` must be at least
  `MAX_TRANS_UNIT` (upstream assumes `MAX_MTU_SIZE`).
- `read_from(mut p, src: [u8]) -> bool` — exact upstream acceptance rules: `path_len` byte must
  pass `is_valid_path_len`; after header (+4 codes) + path_len + path bytes there must be at
  least one more byte (`i >= len` -> false), and the remaining length must be <= 184. On failure
  the packet fields read so far are left as parsed (upstream behaviour; callers must check the
  result). `header` is assigned first, then `transport_codes` (or zeroed), then `path_len`.
- `calculate_packet_hash(p, mut out: [u8]) -> bool` — SHA-256 over `payload_type` byte, then (only
  when type is `PAYLOAD_TYPE_TRACE`) the two `path_len` bytes little-endian, then
  `payload[0..payload_len]`; writes the **first `out.len()` bytes** of the 32-byte digest (callers
  pass `MAX_HASH_SIZE` = 8; `out.len()` 1..=32 is accepted). Returns false when `out.len() == 0` or
  `out.len() > 32` (leaving `out` untouched). Uses `std.crypto.Sha256`.

### `src/core/utils.blood` — `Utils.h` / `Utils.cpp` non-crypto helpers

`NAMESPACE meshblood.core`

- `is_hex_char(c: u8) -> bool` — `c == '0'` or `hex_val(c) > 0` (upstream quirk preserved: the
  digit `'0'` is special-cased, other digits/A-F/a-f return true, everything else false).
- `to_hex(src: [u8]) -> str` — uppercase hex, exactly `2*len` chars, no newline (upstream writes
  into a caller buffer with a NUL; Blood returns an owned `str`).
- `from_hex(mut dest: [u8], src_hex: str) -> bool` — false unless `src_hex.len() == 2*dest.len()`;
  otherwise fills `dest` with `(hex_val(hi) << 4) | hex_val(lo)`. Upstream `hexVal` maps any
  non-hex character to 0 and does not reject it — preserved (documented quirk).
- `is_zeroes(buf: [u8]) -> bool`
- `parse_text_parts(text: str, max_num: u64, separator: u8) -> Vec<str>` — upstream mutates the
  buffer in place and yields up to `max_num` NUL-terminated parts; Blood returns up to `max_num`
  slices of `text` split on `separator`. `""` -> empty Vec. `"a,b"`, max_num 1 -> `["a"]`.
  `"a,b,c"`, max_num 2 -> `["a", "b"]` (upstream drops the rest for the caller because the
  separator after the last stored part is NUL-ed). `max_num == 0` -> empty Vec.

Crypto (`Utils::sha256`, `encrypt`, `decrypt`, `encryptThenMAC`, `MACThenDecrypt`) is the M3
crypto slice: signatures and AES-128 usage now, binding to vetted primitives + known-answer tests
in M3. `RNG` is a platform service seam (M5 slice).

### `src/routing/simple_mesh_tables.blood` — `helpers/SimpleMeshTables.h`

`NAMESPACE meshblood.routing`

- `pub const MAX_PACKET_HASHES: u64 = 160` (upstream `128 + 32`).
- `pub struct SimpleMeshTables { hashes: [u8; 1280], next_idx: u64, direct_dups: u32,
  flood_dups: u32 }`, `SimpleMeshTables.new()` zeroed.
- `was_seen(mut t, p: meshblood.core.Packet) -> bool` — linear scan of the 160 8-byte slots with
  `calculate_packet_hash`; on a hit increments `direct_dups` when `p.is_route_direct()` else
  `flood_dups` and returns true. Pure query otherwise (does not insert).
- `mark_seen(mut t, p)` — writes the hash at `next_idx * 8`, then `next_idx = (next_idx + 1) % 160`.
- `clear(mut t, p)` — zeroes the first matching slot and stops.
- `num_direct_dups(t) -> u32`, `num_flood_dups(t) -> u32`, `reset_stats(mut t)`.
- `restoreFrom`/`saveTo` (ESP32-only `File` serialisation in the header) are deferred to the
  storage/platform slice; they are recorded as deferred in the ledger, not implemented here.

## Tests and golden vectors

- `tests/unit/packet_tests.blood` — unit tests for every `Packet` helper, including
  `is_valid_path_len` boundary cases (`hash_size == 4` invalid, `count*size` 64 vs 65) and
  `read_from` acceptance rules.
- `tests/golden/packet_vectors.blood` — `meshblood.golden.PACKET_VECTORS`, generated by the
  controller-owned oracle harness (`tools/oracle/packet_oracle.cpp`) that compiles the unmodified
  upstream `src/Packet.cpp` at the pinned SHA against a real SHA-256. `tests/unit/packet_golden_tests.blood`
  replays every line against the Blood `Packet`.
- `tests/unit/utils_tests.blood` — the upstream `test_utils/test_tohex.cpp` cases plus the
  quirk/boundary cases described above.
- `tests/unit/simple_mesh_tables_tests.blood` — the upstream `test_mesh_tables` cases
  (`wasSeen` purity, dup stats per route type, ring wrap at 160, `clear` removes one entry).

## Ledger updates

For each file above the `parity-manifest.json` entry gets `requirement`, `behaviour`,
`destination` (Blood file + symbol), `tests` (test names) and `status` moving from `inventoried`
to `host verified` only after the controller has run the tests and recorded the output.


## Slice 1 result (2027-01-01)

All four modules are translated and host-tested with the pinned Blood-ESP32 compiler
(`/tmp/blood-cb`) and a compiler-matched sealed std store:

    BLOOD_STD_STORE=/tmp/stdstore-cb blood test \
      tests/unit/packet_tests.blood tests/unit/packet_golden_tests.blood \
      tests/unit/utils_tests.blood tests/unit/simple_mesh_tables_tests.blood
    ok listed=0 picked=47 executed=47 passed=47 failed=0 skipped=0 refused=0

Raw log: `docs/evidence/m2-slice1-tests.log`. Summary:

| Module | Upstream | Tests | Coverage |
| --- | --- | --- | --- |
| `src/core/packet.blood` | `src/Packet.h`, `src/Packet.cpp` | `tests/unit/packet_tests.blood` (16), `tests/unit/packet_golden_tests.blood` (20 vectors) | complete file |
| `src/core/meshcore.blood` | `src/MeshCore.h` | `tests/unit/utils_tests.blood` (constant table) | constants only; `MainBoard`/`RTCClock` interfaces are platform-slice work |
| `src/core/utils.blood` | `src/Utils.h`, `src/Utils.cpp` | `tests/unit/utils_tests.blood` (19) | hex/text helpers only; crypto and `RNG` are M3/platform-slice work |
| `src/routing/simple_mesh_tables.blood` | `src/helpers/SimpleMeshTables.h` | `tests/unit/simple_mesh_tables_tests.blood` (11) | complete except the ESP32-only `File` `restoreFrom`/`saveTo` (storage slice) |

`blood check` passes on all four modules; `blood lint` leaves two advice-level `manual_for_else`
notes in `simple_mesh_tables.blood` (no errors).

## Slice 2 modules

### `src/routing/routing_policy.blood` — `helpers/RoutingPolicy.h`

`NAMESPACE meshblood.routing`

Enums (upstream variant names in parentheses; C++ scoped-style constants become enum variants):

    pub enum ReplyRoute { PathReturn, DirectSupplied, DirectOutPath, Flood }
    // REPLY_ROUTE_PATH_RETURN, REPLY_ROUTE_DIRECT_SUPPLIED, REPLY_ROUTE_DIRECT_OUT_PATH, REPLY_ROUTE_FLOOD
    pub enum ReplyScope { Request, Default, None }
    // REPLY_SCOPE_REQUEST, REPLY_SCOPE_DEFAULT, REPLY_SCOPE_NONE

Functions (`pub`):

- `is_flood_hop_limit_exceeded(p: meshblood.core.Packet, flood_max: u8, flood_max_unscoped: u8, flood_max_advert: u8) -> bool`
  — exact upstream order of checks: `hops = path_hash_count`; `hops >= flood_max` -> true;
  `route_type == FLOOD && hops >= flood_max_unscoped` -> true;
  `route_type == TRANSPORT_FLOOD && transport_codes[0] == 0 && hops >= flood_max_unscoped` -> true
  (scope 0 counts as unscoped); `payload_type == ADVERT && hops >= flood_max_advert` -> true; else
  false. (Caller has already checked `is_route_flood()` upstream; the function itself does not.)
- `choose_reply_route(inbound_is_flood: bool, have_supplied_path: bool, have_out_path: bool) -> ReplyRoute`
  — flood -> PathReturn; supplied path -> DirectSupplied; stored out path -> DirectOutPath; else Flood.
- `choose_reply_scope(request_scope_known: bool, request_was_unscoped_flood: bool, default_scope_known: bool) -> ReplyScope`
  — known -> Request; unscoped flood -> None; default known -> Default; else None.

### `src/core/utf8_helpers.blood` — `helpers/UTF8Helpers.h`

`NAMESPACE meshblood.core`

Upstream takes `const char*`/`const uint8_t*` plus a length. Blood takes slices and uses the slice
length as the byte length; the C `' '` checks stay (a NUL byte inside the slice still terminates or
fails a sequence exactly as upstream treats it).

- `is_utf8_continuation(byte: u8) -> bool` — `(byte & 0xC0) == 0x80`.
- `valid_utf8_prefix_length(text: [u8], max_bytes: u64) -> u64` — upstream `validUtf8PrefixLength`:
  scan from 0 while `offset < text.len()` and `text[offset] != 0`; lead byte sets sequence length
  (<=0x7F -> 1; 0xC2..=0xDF -> 2; 0xE0..=0xEF -> 3; 0xF0..=0xF4 -> 4; else break); break when
  `offset + seq > max_bytes`; every continuation byte must exist (`offset + i < text.len()`), be
  non-zero and satisfy `is_utf8_continuation`, else break; for length 3 reject overlongs
  `E0 A0` and surrogates `ED > 9F`; for length 4 reject `F0 < 90` and `F4 > 8F`; else advance.
  Returns the byte length of the valid prefix. (A slice shorter than `max_bytes` is bounded by its
  length; upstream reads until its NUL, which is the same when the slice is the string content and
  the NUL was excluded.)
- `is_valid_utf8_text_and_padding(data: [u8]) -> bool` — upstream `isValidUtf8TextAndPadding`:
  before the first NUL byte: reject control chars `< 0x20` except `\t`, `\n`, `\r`; decode with
  the same lead-byte table (no overlong/surrogate second-byte checks here — upstream has none);
  reject truncated sequences and bad continuation bytes. After the first NUL: zero bytes are
  padding; the single byte immediately after the NUL may be an "extended attempt byte"
  (`offset == null_pos + 1 && first >= 4 && first != 0xFF`); any other non-zero byte is false.

## Slice 2 result (2027-01-01)

    BLOOD_STD_STORE=/tmp/stdstore-cb blood test \
      tests/unit/routing_policy_tests.blood tests/unit/utf8_helpers_tests.blood
    ok listed=0 picked=30 executed=30 passed=30 failed=0 skipped=0 refused=0

Raw log plus controller oracle output (unmodified upstream `RoutingPolicy.h` + `Packet.cpp` and
`UTF8Helpers.h` harnesses): `docs/evidence/m2-slice2-tests.log`; harness sources in `tools/oracle/`.
Both modules are complete file translations: `HELP-0044` and `HELP-0054` are host verified.

### `src/core/dispatcher.blood` — `Dispatcher.h`, `Dispatcher.cpp`

`NAMESPACE meshblood.core`

C++ virtual classes become Blood traits with named receivers and `Self`; the dispatcher state is a
plain struct passed separately, so a "host" (the Mesh/role side that overrides the C++ virtual hooks)
implements `DispatcherHost`, and every dispatcher function is generic over the host and the three
interfaces:

    pub fn Dispatcher.loop<H: DispatcherHost, R: Radio, C: MillisecondClock, M: PacketManager>(
        mut d: Dispatcher, mut h: H, mut r: R, mut c: C, mut m: M)

The host hook `on_recv_packet` receives the dispatcher state as `mut d: Dispatcher` plus the packet
**by move** (the host decides: free, hold, or queue — ownership is the C++ `Packet*` decision made
explicit). Trait methods that store a `Packet` take `move packet: Packet`; read-only parameters are
plain borrows.

Constants: `ACTION_RELEASE: u32 = 0`, `ACTION_MANUAL_HOLD: u32 = 1`,
`action_retransmit(pri: u8) -> u32` = `((1 + pri) << 24)`,
`action_retransmit_delayed(pri: u8, delay: u32) -> u32` = `((1 + pri) << 24) | (delay & 0xFF_FFFF)`,
`ERR_EVENT_FULL: u16 = 1`, `ERR_EVENT_CAD_TIMEOUT: u16 = 2`, `ERR_EVENT_STARTRX_TIMEOUT: u16 = 4`,
`ERR_EVENT_DIAG1: u16 = 256`, `MAX_RX_DELAY_MILLIS: u32 = 32000`, `MIN_TX_BUDGET_RESERVE_MS: u64 = 100`,
`MIN_TX_BUDGET_AIRTIME_DIV: u32 = 2`, `NOISE_FLOOR_CALIB_INTERVAL: u64 = 2000`.

Traits:

    pub trait MillisecondClock { fn get_millis(mut c: Self) -> u64; }

    pub trait Radio {
        fn begin(mut r: Self);
        fn recv_raw(mut r: Self, mut bytes: [u8], sz: i64) -> i64;      // returns 0 or packet length
        fn get_est_airtime_for(r: Self, len_bytes: i64) -> u32;
        fn packet_score(r: Self, snr: f32, packet_len: i64) -> f32;
        fn start_send_raw(mut r: Self, bytes: [u8], len: i64) -> bool;
        fn is_send_complete(mut r: Self) -> bool;
        fn on_send_finished(mut r: Self);
        fn loop(mut r: Self);
        fn get_noise_floor(r: Self) -> i64;
        fn trigger_noise_floor_calibrate(mut r: Self, threshold: i64);
        fn set_cad_enabled(mut r: Self, enable: bool);
        fn reset_agc(mut r: Self);
        fn is_in_recv_mode(r: Self) -> bool;
        fn is_receiving(mut r: Self) -> bool;
        fn get_last_rssi(r: Self) -> f32;
        fn get_last_snr(r: Self) -> f32;
    }

    pub trait PacketManager {      // the seven methods the dispatcher calls
        fn alloc_new(mut m: Self) -> Option<Packet>;
        fn free(mut m: Self, move packet: Packet);
        fn queue_outbound(mut m: Self, move packet: Packet, priority: u8, scheduled_for: u64);
        fn get_next_outbound(mut m: Self, now: u64) -> Option<Packet>;
        fn get_outbound_count(m: Self, now: u64) -> i64;
        fn queue_inbound(mut m: Self, move packet: Packet, scheduled_for: u64);
        fn get_next_inbound(mut m: Self, now: u64) -> Option<Packet>;
    }

    pub trait DispatcherHost {
        fn on_recv_packet(mut h: Self, mut d: Dispatcher, move pkt: Packet) -> u32;
        fn log_rx_raw(mut h: Self, snr: f32, rssi: f32, raw: [u8], len: i64);
        fn log_rx(mut h: Self, pkt: Packet, len: i64, score: f32);
        fn log_tx(mut h: Self, pkt: Packet, len: i64);
        fn log_tx_fail(mut h: Self, pkt: Packet, len: i64);
        fn get_airtime_budget_factor(h: Self) -> f32;
        fn calc_rx_delay(h: Self, score: f32, air_time: u32) -> i64;
        fn get_cad_fail_retry_delay(h: Self) -> u32;
        fn get_cad_fail_max_duration(h: Self) -> u32;
        fn get_interference_threshold(h: Self) -> i64;
        fn get_cad_enabled(h: Self) -> bool;
        fn get_agc_reset_interval(h: Self) -> u32;
        fn get_duty_cycle_window_ms(h: Self) -> u64;
    }

Upstream virtual defaults (traits have no default bodies in Blood) are published as helpers:
`default_airtime_budget_factor() -> f32` (1.0), `default_calc_rx_delay(score: f32, air_time: u32) -> i64`
(`(std.f64.pow(10.0, 0.85f64 - score.to_f64()) - 1.0) * air_time.to_f64()` cast with `to_i64`, upstream
truncation), `default_cad_fail_retry_delay() -> u32` (200), `default_cad_fail_max_duration() -> u32`
(4000), `default_interference_threshold() -> i64` (0), `default_cad_enabled() -> bool` (false),
`default_agc_reset_interval() -> u32` (0), `default_duty_cycle_window_ms() -> u64` (3_600_000).

`PacketManager` here declares the dispatcher subset; `get_outbound_total`, `get_free_count`,
`get_outbound_by_idx`, `remove_outbound_by_idx` are role-facing and join with the Mesh slice.

`pub struct Dispatcher` (all fields `pub` for tests): `outbound: Option<Packet>`,
`outbound_expiry: u64`, `outbound_start: u64`, `total_air_time: u64`, `rx_air_time: u64`,
`next_tx_time: u64`, `cad_busy_start: u64`, `radio_nonrx_start: u64`, `next_floor_calib_time: u64`,
`next_agc_reset_time: u64`, `prev_isrecv_mode: bool`, `n_sent_flood: u32`, `n_sent_direct: u32`,
`n_recv_flood: u32`, `n_recv_direct: u32`, `tx_budget_ms: u64`, `last_budget_update: u64`,
`duty_cycle_window_ms: u64`, `err_flags: u16`.

`Dispatcher.new(now: u64) -> Dispatcher` — the constructor: outbound None, totals 0,
`next_tx_time = now`, zero timestamps, `err_flags = 0`, `radio_nonrx_mode... prev_isrecv_mode = true`,
`tx_budget_ms = 0`, `last_budget_update = 0`, `duty_cycle_window_ms = 3600000`.

Functions (exact upstream flow; `millis` arithmetic is wrapping where upstream relies on unsigned
wrap — use `wrapping_sub`/`wrapping_add`):

- `Dispatcher.begin<H, R, C, M>(mut d: Dispatcher, mut h: H, mut r: R, mut c: C, mut m: M)` —
  only `d`, `h`, `r`, `c` are used; upstream resets the four counters and `_err_flags`, sets
  `radio_nonrx_start = now`, `duty_cycle_window_ms = h.get_duty_cycle_window_ms()`,
  `tx_budget_ms = (duty_cycle_window_ms * duty_cycle) as u64` with
  `duty_cycle = 1.0f32 / (1.0f32 + h.get_airtime_budget_factor())` (compute the product in f32 or
  f64 exactly as upstream: `(unsigned long)(duty_cycle_window_ms * duty_cycle)` — f32 multiply then
  truncate), `last_budget_update = now`, `r.begin()`, `prev_isrecv_mode = r.is_in_recv_mode()`.
- `Dispatcher.update_tx_budget<H, C>(mut d: Dispatcher, h: H, c: C)` (private helper; exposed `pub`
  for tests) — now/elapsed (wrapping), max_budget, refill, only updates `last_budget_update` when
  refill > 0, clamps to max.
- `Dispatcher.loop<H, R, C, M>` — noise-floor calibrate timer, `r.loop()`, rx-mode tracking and the
  8-second `ERR_EVENT_STARTRX_TIMEOUT`, outbound completion/timeout, AGC reset timer, inbound queue,
  `check_recv`, `check_send`, including the upstream early `return` while an outbound send is in
  flight.
- `Dispatcher.check_recv<...>` / `Dispatcher.check_send<...>` (private; readable flow in upstream) —
  `check_send` duty-budget gate (`est_airtime / MIN_TX_BUDGET_AIRTIME_DIV`), `next_tx_time` wait,
  CAD-busy tracking and `ERR_EVENT_CAD_TIMEOUT`, raw frame assembly (header, LE transport codes,
  path_len byte, `write_path`, payload), the `len + payload_len > MAX_TRANS_UNIT` drop,
  `outbound_expiry = future_millis(est_airtime(len) * 3 / 2)` and `start_send_raw` failure path.
- `Dispatcher.process_recv_packet<H, M>(mut d: Dispatcher, mut h: H, mut m: M, move pkt: Packet)` —
  `on_recv_packet`; `ACTION_RELEASE` -> free; `ACTION_MANUAL_HOLD` -> nothing; else priority =
  `(action >> 24) - 1`, delay = `action & 0xFFFFFF`, `queue_outbound(pkt, priority, future_millis(delay))`.
- `Dispatcher.try_parse_packet(mut pkt: Packet, raw: [u8]) -> bool` — `raw` is a slice of the
  received length (`len = raw.len()`): header; reject `payload_ver > PAYLOAD_VER_1`; transport codes
  (two little-endian u16) or zeros; `path_len` byte; reject path mode 3; `path_byte_len =
  (path_len & 63) * hash_size`, reject `> MAX_PATH_SIZE` or overrunning `len`; copy path;
  `payload_len = len - i`; reject `> 184`; copy payload. Guards must keep every read in bounds.
- `Dispatcher.obtain_new_packet<M>(mut d: Dispatcher, mut m: M) -> Option<Packet>` — alloc; on None
  set `ERR_EVENT_FULL`; else clear `payload_len`, `path_len`, `snr`.
- `Dispatcher.release_packet<M>(mut d: Dispatcher, mut m: M, move pkt: Packet)`,
  `Dispatcher.send_packet<M>(mut d: Dispatcher, mut m: M, move pkt: Packet, priority: u8,
  delay_millis: u32)` (invalid `path_len` or `payload_len > 184` -> free, else queue),
  `Dispatcher.millis_has_now_passed<C>(d: Dispatcher, c: C, timestamp: u64) -> bool`
  (`(now.wrapping_sub(timestamp)).to_i64() > 0`), `Dispatcher.future_millis<C>(d: Dispatcher, c: C,
  millis_from_now: i64) -> u64` (`now.wrapping_add(millis_from_now.to_u64())`), and the getters
  `get_total_air_time`, `get_receive_air_time`, `get_remaining_tx_budget`, `get_num_sent_flood`,
  `get_num_sent_direct`, `get_num_recv_flood`, `get_num_recv_direct`, `Dispatcher.reset_stats(mut d)`
  (zero the four counters and `err_flags`).

Debug-print macros (`MESH_DEBUG_PRINTLN`, `MESH_PACKET_LOGGING`) are compiled out upstream and are
not translated; the `getLogDateTime` hook is therefore omitted. `snr` is stored as
`(last_snr * 4.0f32).to_i8()`.

#### Slice 3 amendments (made while translating, recorded for the Mesh slice)

- `loop` is a Blood keyword: the `Radio` method is declared `fn r#loop(mut r: Self)` and the
  dispatcher function `pub fn Dispatcher.r#loop<...>`, called as `r.r#loop()` / `Dispatcher.r#loop(...)`.
- `DispatcherHost.on_recv_packet` takes `mut pkt: Packet` (mutable borrow), **not** `move pkt`:
  the dispatcher keeps ownership and then frees or queues the packet itself, and the Mesh host
  mutates it (`mark_do_not_retransmit`) before returning the action. Every other hook is a read
  borrow.
- `send_packet` and `process_recv_packet` also take the clock: `send_packet<C: MillisecondClock,
  M: PacketManager>(mut d, mut c, mut m, move pkt, priority, delay_millis)` and
  `process_recv_packet<H, C, M>(mut d, mut h, mut c, mut m, move pkt)`. `millis_has_now_passed`,
  `future_millis` and `update_tx_budget` take `mut c: C` (the clock trait's `get_millis` takes
  `mut c: Self`).
- `update_tx_budget`, `check_recv`, `check_send` and `process_recv_packet` are `pub` so tests and
  later role code can drive them.
- `check_send` writes path bytes through a 64-byte scratch array with `Packet.write_path` and copies
  them into the raw frame (same bytes as upstream's in-place `writePath(&raw[len], ...)`).
- `try_parse_packet` adds in-bounds guards only (`len == 0`, `i >= len`, `i + 4 > len` for transport
  codes); everything else is upstream's arithmetic. There is no payload-length byte on the wire:
  `[0x11, 0x00, 0x05, 1, 2, 3, 4, 5]` is path_len 0 and a 6-byte payload.


## Slice 3 result (2027-01-01)

    BLOOD_STD_STORE=/tmp/stdstore-cb blood test tests/unit/dispatcher_tests.blood \
      tests/unit/dispatcher_differential_tests.blood
    ok listed=0 picked=39 executed=39 passed=39 failed=0 skipped=0 refused=0

`blood check` and `blood lint` are clean on `src/core/dispatcher.blood` (0 findings). The C++
differential oracle (`tools/oracle/dispatcher_oracle.cpp`, built from the unmodified upstream
`Dispatcher.cpp` + `Packet.cpp` with mocks) prints the eight-step trace used as the expected
values in `tests/unit/dispatcher_differential_tests.blood`; both are recorded in
`docs/evidence/m2-slice3-tests.log`. Ledger: `CORE-0001` (Dispatcher.cpp) host verified; the
`Dispatcher.h` entry stays partial because the four role-facing `PacketManager` methods
(`get_outbound_total`, `get_free_count`, `get_outbound_by_idx`, `remove_outbound_by_idx`) arrive
with the Mesh slice.

### Slice 4 — `src/core/aes128.blood` and the `Utils.cpp` crypto functions

`NAMESPACE meshblood.core`

MeshCore's `Utils::encrypt/decrypt` use **raw AES-128-ECB blocks** (`AES128::setKey`,
`encryptBlock`, `decryptBlock` — the Arduino AES library), with a zero-padded final partial block
on encrypt and block-aligned truncation on decrypt. Blood's `std.crypto` AES is only exposed as
AEAD (GCM), so slice 4 adds a small pure-Blood AES-128 (FIPS 197) module and then the Utils
wrappers, with `std.crypto.Sha256` / `std.crypto.HmacSha256` for the hash and MAC.

`src/core/aes128.blood`:

    pub struct Aes128 { pub rk: [u8; 176] }       // 11 round keys
    pub fn Aes128.new(key: [u8]) -> Aes128 requires key.len == 16
    pub fn Aes128.encrypt_block(a: Aes128, block: [u8; 16]) -> [u8; 16]
    pub fn Aes128.decrypt_block(a: Aes128, block: [u8; 16]) -> [u8; 16]

Standard FIPS-197 key schedule (SubWord/RotWord/Rcon) and the two cipher directions; S-box and
inverse S-box are private constant tables. Round keys are stored expanded (176 bytes).

`src/core/utils.blood` additions (same file as the hex/text helpers; slices carry the lengths,
`hash.len()` plays upstream's `hash_len`):

- `pub fn sha256(mut hash: [u8], msg: [u8])` — write the first `hash.len()` bytes of the 32-byte
  SHA-256 of `msg` (`std.crypto.Sha256`).
- `pub fn sha256_two(mut hash: [u8], frag1: [u8], frag2: [u8])` — same over both fragments.
- `pub fn encrypt(shared_secret: [u8], mut dest: [u8], src: [u8]) -> u64` — AES-128-ECB with key
  `shared_secret[0..16]`: every full 16-byte block, then, if bytes remain, one block zero-padded to
  16; returns the number of bytes written (a multiple of 16). `dest` must have room for
  `((src.len() + 15) / 16) * 16` bytes.
- `pub fn decrypt(shared_secret: [u8], mut dest: [u8], src: [u8]) -> u64` — ECB-decrypt
  `src.len() / 16` full blocks (upstream `while (sp - src < src_len)`, which for an unaligned
  length would read past the source; callers use `mac_then_decrypt`, which rejects unaligned
  input); returns bytes written.
- `pub fn encrypt_then_mac(shared_secret: [u8], mut dest: [u8], src: [u8]) -> u64` — encrypt into
  `dest[2..]`, then HMAC-SHA256 keyed with `shared_secret[0..32]` (`PUB_KEY_SIZE`, the whole
  secret) over the ciphertext, store the first `CIPHER_MAC_SIZE` = 2 bytes of the MAC at
  `dest[0..2]`, return `2 + enc_len`.
- `pub fn mac_then_decrypt(shared_secret: [u8], mut dest: [u8], src: [u8]) -> u64` — 0 when
  `src.len() <= 2` or `(src.len() - 2) % 16 != 0`; recompute the 2-byte MAC over `src[2..]` and
  compare with `src[0..2]` (upstream `memcmp`; a full-byte constant-time compare loop is
  equivalent in result); on match `decrypt` `src[2..]` into `dest` and return the block-aligned
  length, else 0.

Known-answer source: `tools/oracle/crypto_kat.py` (Python `cryptography` AES-128-ECB and
HMAC-SHA256) prints `AES128`/`ETM`/`MTD`/`MTDBAD` vector lines from the FIPS-197 block vector plus
synthetic secrets and message lengths 0, 1, 15, 16, 17, 31, 32 and 64.

#### Slice 4 notes and result (2027-01-01)

- `encrypt_then_mac` on an empty source returns the 2-byte MAC; upstream `mac_then_decrypt` rejects
  any input of length `<= CIPHER_MAC_SIZE` (2), so that 2-byte output is not decryptable — the
  upstream rule is preserved and the test documents it.
- Added bounds guards (documented in `utils.blood`): `encrypt`/`decrypt`/`encrypt_then_mac` return
  0 when `dest` is too small or `shared_secret` is shorter than 32 bytes; `sha256` clamps the copy
  to 32 bytes. Upstream would write past the buffer; callers always provide room.
- `mac_then_decrypt` compares the 2-byte MAC with a constant-time XOR/OR loop (same result as
  upstream `memcmp`).
- Not yet translated from `Utils.cpp`: `printHex` (needs an Arduino `Stream` sink — a small port to
  add with the logging/platform slice) and `RNG::nextInt` (platform `random()` seam, M5).

    BLOOD_STD_STORE=/tmp/stdstore-cb blood test tests/unit/utils_crypto_tests.blood \
      tests/unit/utils_crypto_golden_tests.blood
    ok listed=0 picked=11 executed=11 passed=11 failed=0 skipped=0 refused=0

`tests/golden/crypto_kat_vectors.blood` holds the 22 lines from `tools/oracle/crypto_kat.py`
(FIPS-197 AES-128 block vectors, the all-zero vector, 8 ETM/MTD length cases 0..64 and 4 MTDBAD
rejections); `tests/unit/utils_crypto_golden_tests.blood` replays all 22 against the Blood code.
Evidence: `docs/evidence/m2-slice4-tests.log`. `blood check` and `lint` are clean on
`src/core/aes128.blood` and `src/core/utils.blood`.
