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
- `restoreFrom`/`saveTo` (ESP32-only `File` serialisation in the header) are translated over the
  `Stream` trait as `save_to`/`restore_from` (slice 8): 1280 ring bytes then the u32 next index.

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
`docs/evidence/m2-slice3-tests.log`. Ledger: `CORE-0001` (Dispatcher.cpp) host verified;
`Dispatcher.h` host verified after the M2 review fixes, with the four role-facing `PacketManager`
methods (`get_outbound_total`, `get_free_count`, `outbound_at`, `remove_outbound_by_idx`)
implemented on the production `StaticPoolPacketManager` (slice 9).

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

### Slice 5 — `src/core/ed25519_expanded.blood` and `src/core/identity.blood` (`Identity.h`, `Identity.cpp`)

`NAMESPACE meshblood.core`

Why a second Ed25519 module: upstream stores the **expanded** private key — `lib/ed25519/keypair.c`
computes `prv_key = SHA-512(seed)` (first 32 bytes clamped: `e[0]&=248; e[31]&=63; e[31]|=64`) and
keeps those 64 bytes; `sign.c` uses `prv[0..32]` as the scalar and `prv[32..64]` as the nonce
prefix, `ed25519_derive_pub` is `ge_scalarmult_base(prv[0..32])` and `ed25519_key_exchange` is the
Montgomery ladder with scalar `prv[0..32]` on the Montgomery form of the peer's Ed25519 key
(`u = (y + 1) / (1 - y) mod p`). `std.crypto.ed25519` only accepts a 32-byte *seed*, so signatures
and public-key derivation over an imported 64-byte expanded key need this module. Verification
(public key only) uses `std.crypto.ed25519_verify_bytes`. Key exchange uses
`std.crypto.x25519(scalar, u)`; the Montgomery conversion and all field/scalar arithmetic use
`std.bigint.BigInt` (`add/sub/mul`, `shl/shr`, `div_rem`, `bit_and/or/xor`, `from_u64`, `parse`,
`to_str_radix`) — correctness first; a limb-specialised field is a later performance item
(`MAX_LIMBS` is large, so BigInt has room for the 512-bit hashes).

`src/core/ed25519_expanded.blood`:

    pub fn ed25519_derive_public(prv: [u8; 64]) -> [u8; 32]
    pub fn ed25519_sign_expanded(prv: [u8; 64], pub_key: [u8; 32], message: [u8]) -> [u8; 64]
    pub fn ed25519_key_exchange(prv: [u8; 64], other_pub_key: [u8; 32]) -> [u8; 32]

- `ed25519_derive_public`: Edwards base-point scalar multiplication by `prv[0..32]` (little-endian,
  already clamped), compressed as `y` little-endian with the low bit of `x` in the top bit (RFC
  8032 section 5.1.2).
- `ed25519_sign_expanded`: `r = SHA-512(prv[32..64] || message) mod L`, `R = r·B` compressed,
  `h = SHA-512(R || pub_key || message) mod L`, `S = (r + h·a) mod L` with `a = prv[0..32]` as an
  integer; signature is `R || S` (both 32 bytes little-endian). `L = 2^252 + 27742317777372353535851937790883648493`.
- `ed25519_key_exchange`: `u = (y + 1) * inv(1 - y) mod p` from `other_pub_key` (top bit of the last
  byte ignored, as `fe_frombytes`), `p = 2^255 - 19`, then the X25519 ladder with scalar
  `prv[0..32]` (clamp again: `e[0]&=248; e[31]&=63; e[31]|=64`, idempotent) and `u`, base point 9;
  output 32 bytes little-endian. `std.crypto.x25519` is the ladder; verify the library clamps or
  pre-clamp consistently.

`src/core/identity.blood`:

    pub struct Identity { pub pub_key: [u8; 32] }
    pub fn Identity.new() -> Identity                       // zeroed (upstream default ctor)
    pub fn Identity.from_hex(pub_hex: str) -> Identity      // Utils.from_hex over 64 hex chars
    pub fn Identity.copy_hash_to(i: Identity, mut dest: [u8]) -> u64   // dest.len() bytes of pub_key (upstream copies len)
    pub fn Identity.is_hash_match(i: Identity, hash: [u8]) -> bool     // first hash.len() bytes equal pub_key prefix
    pub fn Identity.verify(i: Identity, sig: [u8], message: [u8]) -> bool  // false unless sig.len() == 64; std.crypto.ed25519_verify_bytes
    pub fn Identity.matches(i: Identity, other: Identity) -> bool
    pub fn Identity.matches_pub_key(i: Identity, other_pubkey: [u8; 32]) -> bool

    pub struct LocalIdentity { pub pub_key: [u8; 32], pub prv_key: [u8; 64] }
    pub fn LocalIdentity.new() -> LocalIdentity             // zeroed (upstream default ctor)
    pub fn LocalIdentity.from_seed(seed: [u8; 32]) -> LocalIdentity   // prv = clamped SHA-512(seed); pub = derive (upstream `LocalIdentity(RNG*)` with the RNG seam external)
    pub fn LocalIdentity.from_hex(prv_hex: str, pub_hex: str) -> LocalIdentity
    pub fn LocalIdentity.sign(l: LocalIdentity, message: [u8]) -> [u8; 64]
    pub fn LocalIdentity.calc_shared_secret(l: LocalIdentity, other_pub_key: [u8; 32]) -> [u8; 32]
    pub fn LocalIdentity.validate_private_key(prv: [u8; 64]) -> bool
    pub fn LocalIdentity.write_to_bytes(l: LocalIdentity, mut dest: [u8]) -> u64   // upstream writeTo(uint8_t* dest, size_t max_len): 64 bytes (prv) if 64 <= max_len < 96; prv||pub (96) if max_len >= 96; 0 when max_len < 64
    pub fn LocalIdentity.read_from_bytes(mut l: LocalIdentity, src: [u8])        // upstream readFrom(const uint8_t*, len): 96 bytes -> prv||pub; 64 bytes -> prv, pub re-derived; other lengths unchanged

`validate_private_key` is upstream's exact check: derive `pub` from `prv`, reject `pub[0] == 0x00`
or `0xFF`; compute `ss1 = key_exchange(prv, test_client_pub)`, `ss2 = key_exchange(test_client_prv,
pub)` with the two hard-coded test-client keys from `Identity.cpp`; return true iff the two secrets
are equal and not all zero. `Identity.readFrom(Stream&)`/`writeTo(Stream&)`/`printTo(Stream&)` and
`LocalIdentity`'s Stream overloads wait for the Stream port slice (`src/core/stream.blood`); the
byte-array overloads above are the same serialisation.

Cross-check: `tools/oracle/identity_oracle.cpp` compiles upstream `lib/ed25519/*.c` and prints
`KEY`/`PUB`/`SIGN`/`EXCH` vectors (`prv` = SHA-512(seed) clamped) that the Blood golden test
replays.

#### Slice 5 notes and result (2027-01-01)

- `copy_hash_to` and `is_hash_match` cap at 32 bytes: a longer destination gets the 32-byte key and
  returns 32; a longer hash compares its first 32 bytes (upstream would read past `pub_key`).
- `Identity.from_hex` with a wrong-length string leaves the zeroed key (upstream leaves the field
  uninitialised); `Utils.from_hex`'s invalid-character quirk is preserved.
- `Identity` is `@derive(Copy)` (32 bytes); `LocalIdentity` is not (96 bytes, moved by value).
- `validate_private_key` is upstream's algorithm verbatim with the two test-client key tables; an
  all-zero `prv` derives the identity point (`pub[0] == 0x01`, so the 00/FF check does not fire) and
  the exchange check rejects it — asserted in the tests.
- Stream overloads (`readFrom(Stream&)`, `writeTo(Stream&)`, `printTo(Stream&)`, the `RNG*`
  constructor) are not translated yet; they wait for the Stream port slice (`src/core/stream.blood`).
  `LocalIdentity.from_seed` is the RNG-constructor equivalent with the randomness supplied by the
  caller.

    BLOOD_STD_STORE=/tmp/stdstore-cb blood test tests/unit/ed25519_expanded_tests.blood \
      tests/unit/identity_tests.blood tests/unit/identity_golden_tests.blood
    ok listed=0 picked=20 executed=10 passed=20 failed=0 skipped=0 refused=0 cached=10

`tests/golden/identity_vectors.blood` holds the 29 lines from
`tools/oracle/identity_oracle.cpp` (4 KEY, 4 PUB, 16 SIGN over four messages, 5 EXCH pairs) and
`tests/unit/identity_golden_tests.blood` replays all 29. Evidence:
`docs/evidence/m2-slice5-tests.log`. `blood check` and `lint` are clean on
`src/core/ed25519_expanded.blood` and `src/core/identity.blood`.

### Slice 6 — Stream port: `src/core/stream.blood`

`NAMESPACE meshblood.core`

Upstream `Identity`/`LocalIdentity` persist through Arduino `Stream&` (`readBytes`, `write`,
`print`, `println`) and `Utils::printHex(Stream&, …)` drives `Stream::print(char)`. Blood models
the little of `Stream`/`Print` those callers use as one trait; a platform binding implements it
over USB serial, a file or a buffer, and tests use an in-memory mock:

    pub trait Stream {
        fn read_bytes(mut s: Self, mut buf: [u8]) -> u64;   // bytes actually read (0..=buf.len())
        fn write_bytes(mut s: Self, data: [u8]) -> u64;     // bytes written (0..=data.len())
        fn print_byte(mut s: Self, b: u8);                  // one character, Arduino print(char)
        fn print_str(mut s: Self, t: str);
        fn println(mut s: Self);                            // Arduino println(): CR LF
    }

Added functions (all generic over `S: Stream`, names carry the `_stream` suffix where the
byte-array overload already exists):

- `utils.blood`: `pub fn print_hex<S: Stream>(mut s: S, src: [u8])` — uppercase hex, two
  `print_byte` calls per byte, no terminator (upstream `Utils::printHex`).
- `identity.blood`:
  - `pub fn Identity.read_from<S: Stream>(mut s: S) -> bool` — `read_bytes(32) == 32`.
  - `pub fn Identity.write_to<S: Stream>(i: Identity, mut s: S) -> bool` — `write_bytes(32) == 32`.
  - `pub fn Identity.print_to<S: Stream>(i: Identity, mut s: S)` — `print_hex` of the 32-byte key.
  - `pub fn LocalIdentity.read_from_stream<S: Stream>(mut l: LocalIdentity, mut s: S) -> bool` —
    `read_bytes(pub 32) == 32` then `read_bytes(prv 64) == 64`; on the first failure the second read
    is not attempted and `l` keeps what was read (upstream `success && (...)` short-circuits).
  - `pub fn LocalIdentity.write_to_stream<S: Stream>(l: LocalIdentity, mut s: S) -> bool` —
    `write_bytes(pub 32) == 32` then `write_bytes(prv 64) == 64`.
  - `pub fn LocalIdentity.print_to_stream<S: Stream>(l: LocalIdentity, mut s: S)` — upstream:
    `"pub_key: "` + hex(pub) + `println()`, `"prv_key: "` + hex(prv) + `println()`.

Tests (`tests/unit/stream_tests.blood`, `namespace meshblood.tests`): a `MockStream` holding a read
buffer + position and a write buffer, implementing `Stream`; cover `print_hex` (`[0xAB,0x00,0xFF] ->
"AB00FF"`), the Identity round trip (32 bytes), LocalIdentity round trip (96 bytes, pub then prv),
`print_to_stream` exact text (`"pub_key: <64 hex>\r\nprv_key: <128 hex>\r\n"`), and a short read
(`read_bytes` returning 10) making `read_from` false.

#### Slice 6 amendment and result (2027-01-01)

- Contract correction: `Identity.read_from` takes the identity to fill:
  `pub fn Identity.read_from<S: Stream>(mut i: Identity, mut s: S) -> bool` (upstream mutates `this`).
- Short reads/writes short-circuit exactly as upstream's `success && (...)`: a failed 32-byte
  public-key read skips the private-key read, and a failed public-key write skips the private-key
  write.
- `LocalIdentity.print_to_stream` text is `"pub_key: <64 hex>\r\nprv_key: <128 hex>\r\n"` (Arduino
  `println()` is CR LF).

    BLOOD_STD_STORE=/tmp/stdstore-cb blood test tests/unit/stream_tests.blood   -> 7/7 pass
    BLOOD_STD_STORE=/tmp/stdstore-cb blood test tests/unit/                   -> 154/154 pass

Evidence: `docs/evidence/m2-slice6-tests.log`. `blood check` and `lint` clean on `stream.blood`,
`utils.blood` and `identity.blood`. Ledger: `CORE-0003` (Identity.cpp) and `CORE-0004` (Identity.h)
now host verified (the `RNG*` constructor maps to `LocalIdentity.from_seed` with the RNG supplied by
the caller); `CORE-0010`/`CORE-0011` remain partial for `RNG::nextInt` only.

### Slice 7 — `src/core/mesh_hooks.blood` and `src/core/mesh.blood` (`Mesh.h`, `Mesh.cpp`)

`NAMESPACE meshblood.core`

Mesh is the layer above Dispatcher. Its C++ virtual hooks become one trait (`MeshHooks`), its
state a generic struct carrying the tables, and every function takes the dispatcher state and the
host alongside (the slice-3 pattern):

    pub struct GroupChannel { pub hash: [u8; 1], pub secret: [u8; 32] }   // PATH_HASH_SIZE, PUB_KEY_SIZE
    pub struct Mesh<T: MeshTables> { pub self_id: LocalIdentity, pub tables: T }
    pub fn Mesh.new(tables: T) -> Mesh<T>      // self_id starts zeroed (upstream ctor leaves it; the role assigns it)

`src/core/mesh_hooks.blood`:

    pub trait MeshTables {
        fn was_seen(mut t: Self, pkt: Packet) -> bool;
        fn mark_seen(mut t: Self, pkt: Packet);
        fn clear(mut t: Self, pkt: Packet);
    }
    pub trait Rng {
        fn next_int(mut g: Self, min: u32, max: u32) -> u32;   // upstream RNG::nextInt: random() % (max - min) + min
        fn random(mut g: Self, mut dest: [u8]);
    }
    pub trait RtcClock { fn get_current_time(mut c: Self) -> u32; }

    pub trait MeshHooks {
        fn allow_packet_forward(h: Self, pkt: Packet) -> bool;
        fn get_retransmit_delay(mut h: Self, pkt: Packet) -> u32;
        fn get_direct_retransmit_delay(mut h: Self, pkt: Packet) -> u32;
        fn get_extra_ack_transmit_count(h: Self) -> u8;
        fn filter_recv_flood_packet(mut h: Self, pkt: Packet) -> bool;
        fn search_peers_by_hash(mut h: Self, hash: [u8]) -> i64;
        fn get_peer_shared_secret(mut h: Self, mut dest_secret: [u8], peer_idx: i64);
        fn on_peer_data_recv(mut h: Self, pkt: Packet, typ: u8, sender_idx: i64, secret: [u8], data: [u8]);
        fn on_trace_recv(mut h: Self, pkt: Packet, tag: u32, auth_code: u32, flags: u8, path_snrs: [u8], path_hashes: [u8], path_len: u8);
        fn on_peer_path_recv(mut h: Self, pkt: Packet, sender_idx: i64, secret: [u8], path: [u8], path_len: u8, extra_type: u8, extra: [u8]) -> bool;
        fn on_advert_recv(mut h: Self, pkt: Packet, id: Identity, timestamp: u32, app_data: [u8]);
        fn on_anon_data_recv(mut h: Self, pkt: Packet, secret: [u8], sender: Identity, data: [u8]);
        fn on_path_recv(mut h: Self, pkt: Packet, sender: Identity, path: [u8], path_len: u8, extra_type: u8, extra: [u8]);
        fn on_control_data_recv(mut h: Self, pkt: Packet);
        fn on_raw_data_recv(mut h: Self, pkt: Packet);
        fn search_channels_by_hash(mut h: Self, hash: [u8], mut channels: [GroupChannel], max_matches: i64) -> i64;
        fn on_group_data_recv(mut h: Self, pkt: Packet, typ: u8, channel: GroupChannel, data: [u8]);
        fn on_ack_recv(mut h: Self, pkt: Packet, ack_crc: u32);
    }

Upstream default bodies, published as helpers (a role that wants the upstream default calls these):
`default_get_retransmit_delay<R: Radio, G: Rng>(mut r: R, mut g: G, pkt: Packet) -> u32`
(`t = (r.get_est_airtime_for(pkt.get_raw_length().to_i64()) * 52 / 50) / 2; g.next_int(0, 5) * t`),
`default_cad_fail_retry_delay<G: Rng>(mut g: G) -> u32` (`g.next_int(1, 4) * 120`, the Mesh override
of `DispatcherHost.get_cad_fail_retry_delay`). Document the other defaults in trait doc comments:
allow_packet_forward false, get_direct_retransmit_delay 0, get_extra_ack_transmit_count 0,
filter_recv_flood_packet false, search_peers_by_hash 0, search_channels_by_hash 0,
get_peer_shared_secret and all `on_*` hooks empty, `on_path_recv` is declared upstream but never
called by Mesh.cpp.

`impl meshblood.core.MeshTables for SimpleMeshTables` is added in
`src/routing/simple_mesh_tables.blood` (call the inherent methods by their full path inside the
impl, e.g. `meshblood.routing.SimpleMeshTables.was_seen(mut t, pkt)`, to avoid trait-method
recursion). `Identity.from_bytes(pub_key: [u8; 32]) -> Identity` (upstream
`Identity(const uint8_t* _pub)`) is added to `src/core/identity.blood`.

`src/core/mesh.blood` — functions (all generic over `T: MeshTables`; `m: Mesh<T>` is the mesh
state; `h: H` the role host; `d: Dispatcher` the dispatcher state; `c: C` clock; `g: G` rng;
`mgr: M` packet manager; `rtc: K` RTC clock):

    pub fn Mesh.begin<T: MeshTables, H: DispatcherHost, R: Radio, C: MillisecondClock, M: PacketManager>(
        m: Mesh<T>, mut h: H, mut d: Dispatcher, mut r: R, mut c: C, mut mgr: M)      // Dispatcher.begin
    pub fn Mesh.r#loop<T: MeshTables, H: DispatcherHost, R: Radio, C: MillisecondClock, M: PacketManager>(
        m: Mesh<T>, mut h: H, mut d: Dispatcher, mut r: R, mut c: C, mut mgr: M)      // Dispatcher.r#loop
    pub fn Mesh.on_recv_packet<T: MeshTables, H: MeshHooks, C: MillisecondClock, G: Rng, M: PacketManager>(
        mut m: Mesh<T>, mut h: H, mut d: Dispatcher, mut c: C, mut g: G, mut mgr: M, mut pkt: Packet) -> u32
    pub fn Mesh.route_recv_packet<T: MeshTables, H: MeshHooks>(
        m: Mesh<T>, mut h: H, mut pkt: Packet) -> u32
    pub fn Mesh.remove_self_from_path(mut pkt: Packet)
    pub fn Mesh.forward_multipart_direct<T: MeshTables, H: MeshHooks, C: MillisecondClock, M: PacketManager>(
        mut m: Mesh<T>, mut h: H, mut d: Dispatcher, mut c: C, mut mgr: M, mut pkt: Packet, delay_millis: u32) -> u32
    pub fn Mesh.route_direct_recv_acks<T: MeshTables, H: MeshHooks, C: MillisecondClock, M: PacketManager>(
        mut m: Mesh<T>, mut h: H, mut d: Dispatcher, mut c: C, mut mgr: M, mut pkt: Packet, delay_millis: u32)
    pub fn Mesh.create_advert<T: MeshTables, K: RtcClock, M: PacketManager>(
        m: Mesh<T>, mut d: Dispatcher, mut mgr: M, mut rtc: K, id: LocalIdentity, app_data: [u8]) -> Option<Packet>
    pub fn Mesh.create_path_return_hash<T: MeshTables, G: Rng, M: PacketManager>(
        m: Mesh<T>, mut d: Dispatcher, mut g: G, mut mgr: M, dest_hash: [u8], secret: [u8], path: [u8],
        path_len: u8, extra_type: u8, extra: [u8]) -> Option<Packet>
    pub fn Mesh.create_path_return<T: MeshTables, G: Rng, M: PacketManager>(
        m: Mesh<T>, mut d: Dispatcher, mut g: G, mut mgr: M, dest: Identity, secret: [u8], path: [u8],
        path_len: u8, extra_type: u8, extra: [u8]) -> Option<Packet>
    pub fn Mesh.create_datagram<T: MeshTables, M: PacketManager>(
        m: Mesh<T>, mut d: Dispatcher, mut mgr: M, typ: u8, dest: Identity, secret: [u8], data: [u8]) -> Option<Packet>
    pub fn Mesh.create_anon_datagram<T: MeshTables, M: PacketManager>(
        m: Mesh<T>, mut d: Dispatcher, mut mgr: M, typ: u8, sender: LocalIdentity, dest: Identity,
        secret: [u8], data: [u8]) -> Option<Packet>
    pub fn Mesh.create_group_datagram<T: MeshTables, M: PacketManager>(
        m: Mesh<T>, mut d: Dispatcher, mut mgr: M, typ: u8, channel: GroupChannel, data: [u8]) -> Option<Packet>
    pub fn Mesh.create_ack<T: MeshTables, M: PacketManager>(
        m: Mesh<T>, mut d: Dispatcher, mut mgr: M, ack: [u8]) -> Option<Packet>
    pub fn Mesh.create_multi_ack<T: MeshTables, M: PacketManager>(
        m: Mesh<T>, mut d: Dispatcher, mut mgr: M, ack: [u8], remaining: u8) -> Option<Packet>
    pub fn Mesh.create_raw_data<T: MeshTables, M: PacketManager>(
        m: Mesh<T>, mut d: Dispatcher, mut mgr: M, data: [u8]) -> Option<Packet>
    pub fn Mesh.create_trace<T: MeshTables, M: PacketManager>(
        m: Mesh<T>, mut d: Dispatcher, mut mgr: M, tag: u32, auth_code: u32, flags: u8) -> Option<Packet>
    pub fn Mesh.create_control_data<T: MeshTables, M: PacketManager>(
        m: Mesh<T>, mut d: Dispatcher, mut mgr: M, data: [u8]) -> Option<Packet>
    pub fn Mesh.send_flood<T: MeshTables, C: MillisecondClock, M: PacketManager>(
        mut m: Mesh<T>, mut d: Dispatcher, mut c: C, mut mgr: M, move pkt: Packet, delay_millis: u32, path_hash_size: u8)
    pub fn Mesh.send_flood_codes<T: MeshTables, C: MillisecondClock, M: PacketManager>(
        mut m: Mesh<T>, mut d: Dispatcher, mut c: C, mut mgr: M, move pkt: Packet, codes: [u16; 2],
        delay_millis: u32, path_hash_size: u8)
    pub fn Mesh.send_direct<T: MeshTables, C: MillisecondClock, M: PacketManager>(
        mut m: Mesh<T>, mut d: Dispatcher, mut c: C, mut mgr: M, move pkt: Packet, path: [u8], path_len: u8,
        delay_millis: u32)
    pub fn Mesh.send_zero_hop<T: MeshTables, C: MillisecondClock, M: PacketManager>(
        mut m: Mesh<T>, mut d: Dispatcher, mut c: C, mut mgr: M, move pkt: Packet, delay_millis: u32)
    pub fn Mesh.send_zero_hop_codes<T: MeshTables, C: MillisecondClock, M: PacketManager>(
        mut m: Mesh<T>, mut d: Dispatcher, mut c: C, mut mgr: M, move pkt: Packet, codes: [u16; 2],
        delay_millis: u32)

Notes carried into the translation:

- Slice parameters replace `(ptr, len)`: `ack: [u8]` of `create_ack`/`create_multi_ack` plays
  upstream's `ack` + `len`; `data: [u8]` plays `(ptr, len)` everywhere; `path: [u8]` with
  `path_len: u8` stays split because `send_direct` uses the u8 `path_len` as-is (TRACE appends
  `path_len` bytes to the payload; `copy_path` returns the encoded length). `create_advert`'s
  `app_data` is a slice (`len > MAX_ADVERT_DATA_SIZE` -> None).
- `send_flood`/`send_flood_codes`/`send_direct`/`send_zero_hop*` consume the packet (`move pkt`);
  the upstream early returns (TRACE for flood, bad `path_hash_size`) drop the packet without
  freeing it, and in Blood the moved value is simply dropped there.
- `on_recv_packet` mirrors Mesh.cpp's structure exactly: TRACE-direct branch (path_sz/offset,
  `is_hash_match` + `allow_packet_forward` + `!was_seen` -> append SNR byte, `ACTION_RETRANSMIT_DELAYED(5, d)`),
  zero-hop control, direct-with-path (early ACK, `self_id.is_hash_match(pkt.path, hash_size)`,
  MULTIPART/ACK handling, `remove_self_from_path`, `ACTION_RETRANSMIT_DELAYED(0, d)`), flood filter,
  then the payload-type switch (ACK, PATH/REQ/RESPONSE/TXT_MSG incl. peer search + MACThenDecrypt +
  PATH decoding + optional `create_path_return`/`send_direct`, ANON_REQ, GRP_DATA/GRP_TXT, ADVERT
  incl. signature check, RAW_CUSTOM, MULTIPART ack). All length comparisons use upstream's exact
  arithmetic; guard every index so no read can pass the packet or payload bounds.
- `forward_multipart_direct` and the MULTIPART-ACK case build a temporary `Packet tmp` (header,
  `copy_path`, payload_len-1, payload[1..]) and consult the tables with it.
- `get_peer_shared_secret(secret, j)` fills a 32-byte buffer; `MACThenDecrypt` from utils.blood
  works on `pkt.payload[i..payload_len]`.
- The `MESH_DEBUG_PRINTLN` calls and `getLogDateTime()` are compiled out and omitted.

#### Slice 7 result and amendments (2027-01-01)

- `Mesh.new` takes `move tables: T`: `pub fn Mesh.new<T: MeshTables>(move tables: T) -> Mesh<T>`.
- The mesh-level CAD-retry override helper is `default_mesh_cad_fail_retry_delay<G: Rng>(mut g: G) -> u32`
  (the no-arg `default_cad_fail_retry_delay()` in `dispatcher.blood` is the Dispatcher default, 200 ms).
- Blood has no `~`, so `header &= ~PH_ROUTE_MASK` is `header & 0xFCu8`; hex literals with a leading
  zero and an integer suffix (`0x0Fu8`) are rejected by the loader, so masks are written `15u8`/`3u8`.
- Self identity methods go through `Identity.from_bytes(m.self_id.pub_key)` (no inheritance).
- Bounds guards added where upstream would read past a slice: payload sub-slices clamp at 184; a
  TRACE hash compare is skipped if the window leaves the payload; the GRP channel scan is capped at
  4; `create_multi_ack` returns None if `1 + len > 184`; a malformed peer PATH `extra_len` clamps to 0.
  None of these changes valid-packet arithmetic.
- Tests: `tests/unit/mesh_tests.blood` (21 tests, `MeshTestHost` implements `MeshHooks` +
  `DispatcherHost`; reuses `MockClock`/`MockManager` from `dispatcher_tests.blood`, so both files
  compile together). 38 + 21 = 59 pass; whole suite 175/175. Evidence:
  `docs/evidence/m2-slice7-tests.log`.

### Slice 7 differential oracle — `tools/oracle/mesh_oracle.cpp` (+ `tools/oracle/AES.h`)

Goal: run the **unmodified** upstream `src/Mesh.cpp` (with `Dispatcher.cpp`, `Packet.cpp`,
`Utils.cpp`, `Identity.cpp`, `lib/ed25519/*.c`) against a MockMesh role and print a deterministic
trace; `tests/unit/mesh_differential_tests.blood` replays the same scenario through Blood's
`Mesh` and asserts every printed value.

We need a real AES-128 for `Utils.cpp` because upstream's `test/mocks/AES.h` is a no-op.
`tools/oracle/AES.h` provides `class AES128 { void setKey(const uint8_t*, size_t); void
encryptBlock(uint8_t*, const uint8_t*); void decryptBlock(uint8_t*, const uint8_t*); }` as a
FIPS-197 AES-128 ECB implementation (include path order: `tools/oracle` before `test/mocks` so
this file and the real `SHA256.h` win over the mocks). The oracle prints AES KAT lines first:
key `000102…0f`, plaintext `00112233445566778899aabbccddeeff` → ciphertext
`69c4e0d86a7b0430d8cdb78070b4c55a` and decrypt back.

Oracle scenario (fixed seeds; `seed(S)` = bytes `S, S+7, S+14 … (32 bytes)` mod 256; self seed
= `seed(1)`, peer seed = `seed(101)`; RTC time `0x11223344`; `allowPacketForward` knob; fixed
`getRetransmitDelay` = 100; peer secret = bytes `0x40+i`; one group channel hash `0x5A`, secret
bytes `0x60+i`). Lines are `step=<letter> key=value …`:

- AES KAT lines (ct / pt), then
- `step=A` createAdvert(self, app={0xAA,0xBB,0xCC}) → `plen` `hdr` `hex` of the whole payload;
- `step=B` sendFlood(advert, delay 500, phs 1) → queued packet observation `q_hdr` `q_pri`
  `q_delay` `seen` (tables.wasSeen);
- `step=C` createDatagram(TXT_MSG, dest=self, secret, data={0x31,0x32,0x33}) from the peer mesh,
  header rewritten to flood phs 1, `onRecvPacket` → `action`, `hook` name + `typ` `data` hex,
  `dnr` (marked do-not-retransmit);
- `step=D` allowPacketForward=true; onRecvPacket of a fresh advert from the peer →
  `action` (hex), `path_count`, `path_hash` (first byte), `hook`, `ts`;
- `step=E` same packet again → `action`, `hooks` count unchanged (wasSeen);
- `step=F` createAck(4 bytes {0x11,0x22,0x33,0x44}), flood phs 1, onRecvPacket → `hook`, `crc`;
- `step=G` createGroupDatagram(GRP_TXT, channel, data={0x47,0x48}) → onRecvPacket → `hook`,
  `typ`, `data`, `chash`;
- `step=H` peer createAnonDatagram(ANON_REQ, peer_local, dest=self, secret, data={0x61,0x62}) →
  onRecvPacket → `hook`, `sender` (hex pub), `data`, `dnr`;
- `step=I` createTrace(tag 0xA1B2C3D4, auth 0x01020304, flags 0x00) + path {self hash, 0x77} via
  sendDirect-like path set — onRecvPacket → `action`, `hook`, `tag`, `auth`; (TRACE with the hash
  at the expected offset and allowPacketForward=true → `action` = RETRANSMIT_DELAYED(5,100) and
  the appended SNR byte; `step=J`).
- `step=K` createPathReturn(dest=self identity, secret, path={0x09}, path_len 1, extra_type 0,
  extra={0x55,0x66}) with the RNG stub returning byte i → `plen`, `hex`.

The Blood side uses `tests/unit/mesh_tests.blood`'s `MeshTestHost` + `MockRtc`/`MockRng`/
`SimpleMeshTables` with the same knobs; the differential test asserts equality of every field.

#### Differential oracle result (2027-01-01)

The oracle builds and runs (13 trace lines; AES KAT `ct=69c4e0d86a7b0430d8cdb78070b4c55a`, decrypt
back to the NIST plaintext). Bottom line: Blood's `Mesh` reproduces upstream byte-for-byte on
every step: the signed advert payload (103 bytes, Ed25519 over the same message), the sendFlood
queue entry (hdr 0x11, priority 3, 500 ms, path hash size 1, marked seen), the decrypted peer
TXT (16-byte block `313233…00`, do-not-retransmit), the forwarded advert (action 0x02000064,
self hash `e4` appended, timestamp 0x11223344, peer id, app `4455`), duplicate suppression, the
ACK (crc 0x44332211), group text (typ 0x05, `4748…`, channel 0x5A), anon request (sender id,
`6162…`, do-not-retransmit), TRACE end (`tag=a1b2c3d4 auth=01020304 flags=00 path_len=2
snrs=0000 hashes=e477`), TRACE next-hop (action 0x06000000, SNR byte 0x06 appended, path_len 1)
and the path-return payload (`e4e45919d33a6515d0a10ee6c95664af04bea3d3`).

Three oracle-only headers were needed in `tools/oracle`: `AES.h` (real AES-128 ECB, since
upstream's test AES mock is a no-op), `Ed25519.h` (the `rweather/Crypto` class `Identity.cpp`
includes; not vendored in the pinned tree) and `Stream.h` (mock Stream with `println` enabled).
`tools/oracle` precedes `test/mocks` on the include path. Evidence:
`docs/evidence/m2-slice7-oracle.txt`.

### Slice 8 — `RNG::nextInt` and `SimpleMeshTables` storage (`Utils.h`/`Utils.cpp`, `SimpleMeshTables.h`)

- `Rng` trait now mirrors upstream `class RNG` exactly: one method, `random(mut g: Self, mut dest: [u8])`.
  Upstream's non-virtual `RNG::nextInt` (Utils.cpp 18-22) is the free function
  `pub fn rng_next_int<G: Rng>(mut g: G, min: u32, max: u32) -> u32` in `utils.blood`
  (little-endian u32 from `random()`, `(num % (max - min)) + min`, no guard — `max <= min` traps as
  upstream divides by zero). `default_get_retransmit_delay` and `default_mesh_cad_fail_retry_delay`
  call it.
- `SimpleMeshTables.save_to<S: Stream>(t, mut s) -> bool` / `restore_from<S: Stream>(mut t, mut s) -> bool`
  translate upstream's ESP32-only `saveTo(File)`/`restoreFrom(File)`: 1280 ring bytes (160 × 8-byte
  packet hash) then the u32 next index little-endian. Upstream returns void; Blood returns whether
  the full 1284 bytes moved. A restored index is taken modulo 160 (bounds guard: upstream would keep
  any corrupted u32 and later index out of bounds).
- Tests: `rng_next_int` (bytes 03 04 05 06 -> 0x06050403, % 5 = 3; min offset), save_to layout
  (hash slot, next index LE), restore round trip plus ring continuation, short-stream failure.
  Whole suite 179/179. Evidence: `docs/evidence/m2-slice8-tests.log`.

### Slice 9 — M2 review 1 fixes: production queue, host services, `MeshNode`, 32-bit time

Astra's first M2 review (`c5a6ff2`) failed on four blocking findings; this slice is the fix.

**B1 — production packet queue.** `src/core/static_pool_packet_manager.blood` translates
`src/helpers/StaticPoolPacketManager.{h,cpp}`: `PacketQueue` (bounded Vec-backed queue, `add`,
`get` picking the lowest priority among entries whose 32-bit schedule is not in the future,
`count_before` with the `0xFFFFFFFF` count-all sentinel, `count`, `packet_at`, `remove_by_idx`)
and `StaticPoolPacketManager` (unused/send/rx queues, `alloc_new` from `unused`, `free` back to
`unused`, full queue returns the packet to `unused`, all 11 upstream methods) with
`impl PacketManager` for the 7 dispatcher-facing ones. Owned `Option<Packet>` replaces `Packet*`;
the upstream NULL guards have no Blood equivalent.

**B2 — Dispatcher/Mesh host integration.** Blood rejects passing a struct as host while also
passing its own fields (`aliased_call_arguments`), so the clock, RNG and packet manager moved
behind the host:

- `pub trait HostServices` (in `dispatcher.blood`): `now_ms`, `rng_next_int`, `rng_random`,
  `pkt_alloc`, `pkt_free`, `pkt_queue_outbound`, `pkt_next_outbound`, `pkt_outbound_count`,
  `pkt_queue_inbound`, `pkt_next_inbound`.
- Dispatcher functions take `H: DispatcherHost + HostServices` (or `H: HostServices`) and only
  `(mut d, mut h, mut r)` / `(mut d, mut h, move pkt, …)`: `begin`, `update_tx_budget`, `r#loop`,
  `check_recv`, `check_send`, `process_recv_packet`, `obtain_new_packet`, `release_packet`,
  `send_packet`, `millis_has_now_passed`, `future_millis`.
- Mesh functions likewise take `mut h: H` with `H: MeshHooks + HostServices` (begin/r#loop add
  `DispatcherHost`) — no `c`/`g`/`mgr` parameters any more.
- `src/core/mesh_node.blood` is the production adapter for the upstream `Mesh::onRecvPacket`
  override: `MeshNodeCore<H, G, C, M>` (`role` + `rng`/`clock`/`mgr`; implements `MeshHooks` by
  forwarding to `role` and `HostServices` over the services), `MeshNodeHost<H, T, G, C, M>`
  (`core` + `mesh`; implements `DispatcherHost` with `on_recv_packet → Mesh.on_recv_packet(mut
  h.mesh, mut h.core, mut d, mut pkt)`, empty log hooks, the Dispatcher defaults and
  `get_cad_fail_retry_delay → default_mesh_cad_fail_retry_delay(h.core.rng)` i.e.
  `Mesh::getCADFailRetryDelay`), and `MeshNode<H, T, G, C, M, R>` (`host` + `d` + `radio`, with
  `MeshNode.begin`/`MeshNode.r#loop` calling `Dispatcher.begin(… mut n.d, mut n.host, mut n.radio)`
  — disjoint fields). `tests/unit/mesh_node_tests.blood` drives raw advert frames through
  `MeshNode.r#loop` (hook fired once; allowPacketForward queues the forward at priority 1 with
  the 100 ms delay; duplicate frame delivers the hook once).

**B3 — mutable packets in the hooks.** Every `MeshHooks` hook that upstream declares with a
non-const `mesh::Packet*` now takes `mut pkt: Packet` (`on_peer_data_recv`, `on_trace_recv`,
`on_peer_path_recv`, `on_advert_recv`, `on_anon_data_recv`, `on_path_recv`,
`on_control_data_recv`, `on_raw_data_recv`, `on_group_data_recv`, `on_ack_recv`), so a role can
call `mark_do_not_retransmit()` as `BaseChatMesh::onAckRecv` does. Where a hook also receives a
slice of the packet (`on_trace_recv` path/SNR slices, `on_advert_recv` app data) the slice is
copied to a local first (Blood forbids a `mut pkt` argument beside views into it).
`DispatcherHost.get_cad_fail_retry_delay` now has a `mut` receiver (Blood requires impl and
trait conventions to match; upstream declares it `const` while drawing from the RNG).

**B4 — 32-bit target-width millis.** Upstream `unsigned long` millis is a 32-bit word on the
target: `millisHasNowPassed` is `(long)(now - timestamp) > 0`. All Dispatcher time comparisons and
additions now use the 32-bit word (`to_u32()` on every `now_ms()`/timestamp, `wrapping_sub(...)
.to_i32() > 0`, `future_millis` adds and wraps at 32 bits, stored timestamps are the truncated
word), with rollover tests in `dispatcher_tests.blood`: now=5 / deadline=0xfffffff5 passes
(16 ms elapsed), equality is not passed, half-word (0x80000000) is not passed, extended clocks
truncate, adding 2^32 to a deadline is invisible.

**Non-blocking fixes.** `action_retransmit_delayed` now ORs the delay unmasked like upstream
`ACTION_RETRANSMIT_DELAYED` (a delay above 24 bits corrupts the priority field exactly as
upstream does; the decoder still masks delay to 24 bits); the stale deferral statements above
are corrected. Upstream GoogleTest counts are 5 toHex / 8 SimpleMeshTables / 14 routing-policy /
4 UTF8Helpers (Blood suites keep extra cases).

Evidence: `docs/evidence/m2-review1-fixes.log` (200/200 tests at the end of this slice).

**Review 2 non-blocking notes (recorded at `a585379`).** `StaticPoolPacketManager.outbound_at`
and `PacketQueue.packet_at` return only an in-range boolean (upstream returns a `Packet*`
pointer); no pinned upstream production caller uses them and the packet storage is public.
`filter_recv_flood_packet` keeps a read borrow although upstream takes `Packet*`: the pinned
companion override (`examples/companion_radio/MyMesh.cpp`) does not mutate it, so the
blanket-`mut pkt` rule of slice 9 has this single exception. `Dispatcher.new(now)` stores `now`
untruncated in `next_tx_time`; every comparison truncates, so routing is unaffected.
`ACTION_MANUAL_HOLD` retention/release remains untested (no pinned upstream role returns it).
The mesh_node integration tests use `MockManager`; a combined `StaticPoolPacketManager` +
`MeshNode` test is wanted before role integration.

### Slice 10 — M3 storage and advert data

Three new modules for the M3 gate ("identity, vetted crypto, persistent state and
supported application-facing command/event interfaces"; gate: known-answer tests, synthetic
cross-implementation transactions, persistence/restart checks). Namespace `meshblood.core`.

**`src/core/storage.blood`** — the two storage seams and an in-memory stream:

    pub trait KeyValueStore {                       // upstream helpers/KeyValueStore.h
        fn set_by_key(mut s: Self, key: str, value: str) -> bool;
        fn get_by_key(mut s: Self, key: str, mut value: [u8]) -> bool;   // NUL-terminated into value
    }
    pub trait FileStore {                           // the FILESYSTEM seam IdentityStore uses
        fn mkdir(mut s: Self, path: str) -> bool;
        fn exists(s: Self, path: str) -> bool;
        fn read_file(mut s: Self, path: str, mut dest: [u8]) -> u64;      // whole file, 0 when missing
        fn write_file(mut s: Self, path: str, data: [u8]) -> bool;
    }
    pub struct MemoryStream { pub input: Vec<u8>, pub pos: u64, pub output: Vec<u8> }  // impl Stream

Upstream `KeyValueStore` methods are non-pure virtuals returning false; the Blood trait has no
defaults (an implementation supplies both). `FileStore` collapses upstream's
`open/read/write/close` `File` streaming to whole-file operations: the identity files are fixed
96/128-byte buffers, so `IdentityStore` reads the whole file into a buffer and hands it to
`LocalIdentity.read_from_stream` through a `MemoryStream`, and writes through a `MemoryStream`
whose output is stored.

**`src/core/identity_store.blood`** — `IdentityStore<F: FileStore>` (upstream
`helpers/IdentityStore.{h,cpp}`): `new(move fs: F, dir: str)`, `begin(mut s)` (mkdir when `dir`
starts with `/`), `load(mut s, name: str, mut id: LocalIdentity) -> bool`,
`load_with_name(mut s, name: str, mut id: LocalIdentity, mut display_name: [u8], max_name_sz: i64) -> bool`,
`save(s, name: str, id: LocalIdentity) -> bool`, `save_with_name(s, name: str, id: LocalIdentity, display_name: str) -> bool`.
File name is `dir + "/" + name + ".id"` (upstream `sprintf("%s/%s.id")`). File layout is the
upstream `Stream` order **pub_key (32) then prv_key (64)** — NOT the byte-array order of
`write_to_bytes` — and the optional display name is 32 bytes, NUL-padded, truncated to 31
characters. `load_with_name` reads `n = min(max_name_sz, 32)` name bytes and forces
`display_name[n - 1] = 0` (guard `n >= 1`; upstream would write `display_name[-1]` for
`max_name_sz <= 0`). A file shorter than 96 bytes fails the load.

**`src/core/advert_data.blood`** — `helpers/AdvertDataHelpers.{h,cpp}`: constants `ADV_TYPE_NONE`,
`ADV_TYPE_CHAT`, `ADV_TYPE_REPEATER`, `ADV_TYPE_ROOM`, `ADV_TYPE_SENSOR`, `ADV_LATLON_MASK`
0x10, `ADV_FEAT1_MASK` 0x20, `ADV_FEAT2_MASK` 0x40, `ADV_NAME_MASK` 0x80;
`AdvertDataBuilder` with `new(adv_type: u8)`, `set_name(mut b, name: str)`,
`set_location(mut b, lat: f64, lon: f64)` (`_lat = (int32)(lat * 1e6)`, truncating conversion),
`set_feat1`/`set_feat2`, `encode_to(b: AdvertDataBuilder, mut app_data: [u8]) -> u8` (same flag
order and UTF-8 prefix truncation via `valid_utf8_prefix_length(name_bytes, MAX_ADVERT_DATA_SIZE - i)`
as upstream); `AdvertDataParser` with `new(app_data: [u8], app_data_len: u8)` (upstream reads
`app_data[0]` even for length 0 — Blood returns an invalid parser for an empty slice), `is_valid`,
`get_type`, `get_feat1`, `get_feat2`, `has_name`, `name_bytes`/`name_len` (the NUL-terminated char
buffer as bytes), `has_lat_lon`, `get_int_lat`, `get_int_lon`, `get_lat`/`get_lon` (f64 division by
1e6), static `is_valid_name(name: str) -> bool` (rejects `[ ] \ : , ? *`); and
`pub fn format_relative_time_diff(seconds_from_now: i32, short_fmt: bool) -> str` implementing
`AdvertTimeHelper::formatRelativeTimeDiff` with `std.text.push_i64` ("%d secs %s", "%d mins %s",
"%d hours %s", "%d days %s", suffix "" / " ago" / " from now" — verify the exact spacing with the
C++ oracle).

#### Slice 10 result and amendments (2027-01-01)

- `IdentityStore.save` / `save_with_name` take `mut s` (their `FileStore.write_file` call needs a
  mut receiver; upstream `save` is non-const anyway).
- `str` has no `+` on this compiler: paths are built with interpolation (`"${s.dir}/${name}.id"`)
  and `format_relative_time_diff` builds text with `std.text.push_i64`/`std.text.push`.
- `AdvertDataParser` is `@derive(Copy)` (holds only copyable values).
- Parser guards vs upstream: an empty slice returns an invalid parser with flags 0 (upstream reads
  `app_data[0]` regardless); a flag that claims fields beyond `app_data_len` stops parsing and
  leaves `valid = false` (upstream `memcpy`s past the length check). With a non-empty backing slice
  and `app_data_len = 0` the flags byte is still read, matching the oracle's idx 8 line.
- Golden vectors: `tests/golden/advert_vectors.blood` (6 ENC + 9 PARSE + 26 TIME lines from
  `tools/oracle/advert_oracle.cpp`, trace in `docs/evidence/m3-slice10-advert-oracle.txt`);
  `tests/unit/advert_data_tests.blood` replays every field. Whole suite 218/218 (fresh run).
  Evidence: `docs/evidence/m3-slice10-tests.log`.

### Slice 11 — M3 contacts foundation: `src/core/base_chat_mesh.blood` (partial `BaseChatMesh`)

`helpers/ContactInfo.h`, `helpers/ChannelDetails.h` and the contact-slot part of
`helpers/BaseChatMesh.cpp`. The module stays `inventoried` until slice 12 lands messaging.

Constants: `OUT_PATH_UNKNOWN: u8 = 0xFF`, `MAX_CONTACTS: u64 = 32`, `MAX_ANON_CONTACTS: u64 = 8`,
`MAX_SEARCH_RESULTS: u64 = 24`, `MAX_CONNECTIONS: u64 = 16`, `MAX_TEXT_LEN: u64 = 160`,
`MSG_SEND_FAILED: i32 = 0`, `MSG_SEND_SENT_FLOOD: i32 = 1`, `MSG_SEND_SENT_DIRECT: i32 = 2`,
`REQ_TYPE_GET_STATUS: u8 = 1`, `REQ_TYPE_KEEP_ALIVE: u8 = 2`, `RESP_SERVER_LOGIN_OK: u8 = 0`.

**ContactInfo** — mirrors upstream `struct ContactInfo`, all `pub`:

    pub struct ContactInfo {
        pub id: Identity,                    // upstream mesh::Identity
        pub name: [u8; 32],                  // upstream char name[32], NUL-terminated
        pub typ: u8,                         // upstream `type` (ADV_TYPE_*)
        pub flags: u8,
        pub out_path_len: u8,
        pub shared_secret_valid: bool,
        pub out_path: [u8; 64],              // MAX_PATH_SIZE
        pub last_advert_timestamp: u32,      // by THEIR clock
        pub lastmod: u32,                    // by OUR clock
        pub gps_lat: i32,
        pub gps_lon: i32,
        pub sync_since: u32,
        pub shared_secret: [u8; 32]          // upstream private mutable
    }

`ContactInfo.new() -> ContactInfo` (all zero, `out_path_len` 0 — callers set
`OUT_PATH_UNKNOWN` where upstream does). Methods: `is_empty_slot(c) -> bool` (all 32 pub key bytes
zero), `is_fav`, `is_telem_base_allowed`, `is_telem_loc_allowed`, `is_telem_env_allowed`,
`is_remote_cli_allowed` (flag bits 0x01, 0x02, 0x04, 0x08, 0x10), `get_shared_secret(mut c,
self_id: LocalIdentity) -> [u8; 32]` (when `!shared_secret_valid`, compute
`self_id.calc_shared_secret(c.id.pub_key)` — verified: a zero public key yields the all-zero
secret, matching upstream — store it, set the flag, return a copy), `set_name(mut c, s: str)`
(upstream `StrHelper::strncpy` semantics: copy up to 31 bytes, NUL-terminate) and
`name_is(c, s: str) -> bool` (compare the C string bytes).

**ChannelDetails**: `pub struct ChannelDetails { pub channel: GroupChannel, pub name: [u8; 32] }`
(`GroupChannel` from mesh_hooks.blood).

**BaseChatMesh** — upstream `BaseChatMesh` is an abstract `mesh::Mesh` subclass. In Blood the
mesh state stays in `Mesh<T>` / `MeshNodeCore`; `BaseChatMesh` is the role-state struct and holds
its own `self_id: LocalIdentity` (upstream keeps it in the `mesh::Mesh` base; Blood hooks only see
the role, so the role keeps a copy that hosts set to the same identity):

    pub struct BaseChatMesh {
        pub self_id: LocalIdentity,
        pub contacts: Vec<ContactInfo>,      // size MAX_ANON_CONTACTS + MAX_CONTACTS (40)
        pub num_contacts: i64,
        pub matching_peer_indexes: [i64; 24],
        pub txt_send_timeout: u64,
        pub overwrite_when_full: bool,       // upstream shouldOverwriteWhenFull() hook
        pub last_overwrite: Option<[u8; 32]>,// pub key passed to onContactOverwrite(), if any
        pub peer_data_calls: u64,            // observability for the placeholder hook (slice 12)
        pub advert_calls: u64,               // observability for the placeholder hook (slice 12)
        pub ack_calls: u64,                  // observability for the placeholder hook (slice 12)
        pub group_data_calls: u64,           // observability for the placeholder hook (slice 12)
        pub peer_path_calls: u64             // observability for the placeholder hook (slice 12)
    }

Functions (upstream names in snake_case; `m` is `BaseChatMesh`):
`new(self_id: LocalIdentity) -> BaseChatMesh` (contacts = 40 fresh `ContactInfo.new()`),
`reset_contacts(mut m)` (40 fresh entries, `num_contacts = 8`),
`get_total_contact_slots(m) -> i64`, `get_num_contacts(m) -> i64` (`num_contacts - 8`),
`allocate_contact_slot(mut m, transient_only: bool) -> i64` (index or -1; exact upstream tie
rules — first slot with `typ == ADV_TYPE_NONE && lastmod < oldest` among 0..7 for transient, else
next free slot when `num_contacts < 40`, else when `overwrite_when_full` the oldest non-favourite
permanent slot whose pub key is recorded in `last_overwrite`),
`populate_contact_from_advert(mut m, idx: u64, id: Identity, parser: AdvertDataParser, timestamp: u32,
now_rtc: u32)` (zero the slot, id, `out_path_len = OUT_PATH_UNKNOWN`, name, type, lat/lon when
`has_lat_lon`, `last_advert_timestamp = timestamp`, `lastmod = now_rtc`),
`search_peers_by_hash(mut m, hash: [u8]) -> i64` (skips `is_empty_slot`, `Identity.is_hash_match`,
stores indexes in `matching_peer_indexes`, caps at 24),
`get_peer_shared_secret(mut m, mut dest_secret: [u8], peer_idx: i64)` (bounds-checked index into
`matching_peer_indexes`, copies `contacts[i].get_shared_secret(self_id)`; out-of-range leaves
dest untouched), `reset_path_to(mut m, idx: u64)`,
`recent_contact_indexes(m) -> Vec<u64>` (the `scanRecentContacts(last_n = 0)` order: descending
`last_advert_timestamp`; upstream `qsort` is unstable for ties — ties break by ascending index
here), `search_contacts_by_prefix(m, name_prefix: str) -> i64` (skip empty slots and empty names,
compare the C-string bytes), `lookup_contact_by_pub_key(m, pub_key: [u8], prefix_len: i64) -> i64`
(skip empty slots), `add_contact(mut m, contact: ContactInfo) -> bool` (`transient_only =
contact.typ == ADV_TYPE_NONE`; copies, `shared_secret_valid = false`), `remove_contact(mut m,
contact: ContactInfo) -> bool` (first non-empty slot with `id.matches(contact.id)`; shift down,
`num_contacts -= 1`), `get_contact_by_idx(m, idx: u32, mut contact: ContactInfo) -> bool`,
`bootstrap_rtc_time(m) -> u32` (latest `lastmod` over `num_contacts`; 0 when none, else latest + 1
— the RTC setter stays in the role), `ContactsIterator { pub next_idx: i64 }`,
`start_contacts_iterator(m) -> ContactsIterator` (`next_idx = 8`), `has_next(mut it: ContactsIterator,
m: BaseChatMesh, mut dest: ContactInfo) -> bool` (advance while `next_idx < get_total_contact_slots`).

`impl MeshHooks for BaseChatMesh`: `search_peers_by_hash` and `get_peer_shared_secret` call the
functions above; upstream inherited defaults: `allow_packet_forward` false,
`get_extra_ack_transmit_count` 0, `filter_recv_flood_packet` false, `get_direct_retransmit_delay`
0. **Placeholders until slice 12** (documented in the file header): `get_retransmit_delay` returns 0
(upstream's default needs RNG + radio airtime, which the Blood role does not own);
`on_peer_data_recv`, `on_advert_recv`, `on_ack_recv`, `on_group_data_recv`, `on_peer_path_recv`
only bump their call counters (and `on_peer_path_recv` returns false); `on_trace_recv`,
`on_anon_data_recv`, `on_path_recv`, `on_control_data_recv`, `on_raw_data_recv` are empty;
`search_channels_by_hash` returns 0. `on_peer_data_recv` takes `mut pkt` like every hook.

Tests: `tests/unit/base_chat_mesh_tests.blood` — port of upstream `test/test_empty_contact_slots`
(zero-pub-key secret is all zero for an arbitrary seed-derived key; a forged PAYLOAD_TYPE_TXT_MSG
addressed to `self_id` with src_hash 0x00, encrypted under the all-zero secret, is rejected when
the anon slots are empty: build the frame, run it through `MeshNode.r#loop` with `BaseChatMesh`
(F: self_id set on both the role and `Mesh.self_id`), assert `peer_data_calls == 0` and
`search_peers_by_hash([0]) == 0`; a real contact whose pub key starts 0x00 is found and looked up
by prefix; a populated transient slot with `lastmod = 0` still matches). Plus slot-management tests:
allocate (transient first, then sequential, then overwrite when full, favourites never overwritten,
transient never calls onContactOverwrite), remove shifts and shrinks, populate from advert incl.
lat/lon, recent ordering and ties, prefix search skips empty slots/names, iterator skips the 8
anon slots, bootstrap_rtc_time.

#### Slice 11 result and amendments (2027-01-01)

- All BaseChatMesh functions are `BaseChatMesh.<name>(…)` (dot-call needs the type-qualified
  name); `BaseChatMesh.new` takes `move self_id: LocalIdentity`.
- `ContactsIterator` is `@derive(Copy)`; `matching_peer_indexes` is initialised to `-1`.
- `lookup_contact_by_pub_key` clamps to 32 key bytes and the caller slice; a prefix longer than a
  contact's C string is modelled as NUL-padded.
- Whole suite 233/233; evidence `docs/evidence/m3-slice11-tests.log`. Ledger: `ChannelDetails.h`
  and `ContactInfo.h` host verified; `BaseChatMesh.cpp/.h` stay inventoried (slice-12
  placeholders are listed in the module header and the evidence log).

### Slice 12a — MeshNode composition change: roles own their services

The M2 composition (`MeshNodeCore<H,G,C,M>` holding role + rng/clock/mgr, `MeshNodeHost`
holding core + mesh) cannot support roles that send: upstream `BaseChatMesh` (and every role)
calls `Mesh::sendFlood/sendDirect/createDatagram` from inside its hooks, and with the services
inside the wrapper a role function could never call `Mesh.send_flood(mut m, mut h, mut d, …)`
with a host that is not the role itself (`aliased_call_arguments`). Upstream roles ARE the
`Mesh` subclass; the Blood shape that preserves that reach is:

    pub struct MeshNodeHost<H: MeshHooks + HostServices, T: MeshTables> { pub role: H, pub mesh: Mesh<T> }
    impl DispatcherHost for MeshNodeHost<H, T>        // on_recv_packet -> Mesh.on_recv_packet(mut h.mesh, mut h.role, mut d, mut pkt)
    impl HostServices for MeshNodeHost<H, T>          // forwards to h.role
    pub struct MeshNode<H: MeshHooks + HostServices, T: MeshTables, R: Radio> { pub host: MeshNodeHost<H,T>, pub d: Dispatcher, pub radio: R }
    MeshNode.begin / MeshNode.r#loop -> Dispatcher.begin/r#loop(mut n.d, mut n.host, mut n.radio)

`MeshNodeCore` is removed. A role struct now holds its platform services as fields (rng, clock,
mgr; RTC clock where the role needs it) and implements `MeshHooks + HostServices` itself (the
test role `MeshTestHost` already did). Any role method can then be called as
`Role.method(mut n.host.role, mut n.host.mesh, mut n.d, …)` — all disjoint fields — and inside it
`Mesh.send_flood(mut m, mut h.role, mut d, …)` type-checks with the role as the hook host.
`DispatcherHost.get_cad_fail_retry_delay(mut h)` on `MeshNodeHost` uses
`h.role.rng_next_int(1, 4) * 120` (HostServices), the same value as
`default_mesh_cad_fail_retry_delay` for a role whose RNG is its `rng` field.

#### Slice 12a result (2027-01-01)

- `src/core/mesh_node.blood` rewritten to the shape above; `MeshNodeCore` deleted. `MeshNodeHost.new(role, mesh)`, `MeshNode.new(host, d, radio)`; `get_cad_fail_retry_delay` = `role.rng_next_int(1,4) * 120`.
- `tests/unit/mesh_node_tests.blood`: role `MeshTestHost` (owns MockRng/MockClock/MockManager) goes straight into `MeshNodeHost`; clock set to 1000 as before.
- `tests/unit/base_chat_mesh_tests.blood`: temporary test-local `BcmRole { chat, rng, clock, mgr }` implementing `MeshHooks` (forwards to `chat`) + `HostServices`; `BaseChatMesh` gains its own services in slice 12b.
- `src/core/txt_data_helpers.blood`: TXT_TYPE_*/DATA_TYPE_* constants and `str_helper_strncpy`, `str_helper_strzcpy`, `str_helper_is_blank`, `str_helper_from_hex`; `ftoa`/`ftoa3` deferred to the CommonCLI slice (`HELP-0052`/`HELP-0053` stay inventoried). 7 tests.
- Suite 240/240. Evidence `docs/evidence/m3-slice12a-tests.log`.

### Slice 12b — completing `BaseChatMesh` (services, airtime seam, pending sends)

`BaseChatMesh` becomes `BaseChatMesh<G: Rng, C: MillisecondClock, M: PacketManager, A: AirtimeEstimator>`
with public fields `rng`, `clock`, `mgr`, `airtime` (inserted after `self_id`), implementing
`MeshHooks` (as before) and `HostServices` (forwarding to the four services). Constructor:
`BaseChatMesh.new(move self_id, move rng, move clock, move mgr, move airtime)`.

- **`AirtimeEstimator`** (trait in `src/core/mesh_hooks.blood`):
  `fn get_est_airtime_for(s: Self, len: i64) -> u32`. Upstream `Mesh::getRetransmitDelay`
  calls `_radio->getEstAirtimeFor(packet->getRawLength())`; a Blood role does not own the radio
  (the dispatcher does, as a sibling field), so the role owns an estimator configured to mirror
  the radio's modem settings: `t = (airtime.get_est_airtime_for(raw_len) * 52 / 50) / 2;
  return rng_next_int(0, 5) * t`. That replaces the slice-11 placeholder `get_retransmit_delay`.
- **RTC** is not owned by the role (upstream reads the global `getRTCClock()`): the role keeps a
  cache `pub rtc_now: u32` and `pub last_unique_ts: u32`; the driver calls
  `BaseChatMesh.sync_rtc(mut b, mut rtc: K)` (K: RtcClock) once per loop pass, and
  `BaseChatMesh.get_current_time_unique(b) -> u32` mirrors upstream `RTCClock::getCurrentTimeUnique`
  (same second as the previous call → +1, stored in `last_unique_ts`). Signature changes the
  slice-11 functions that took `now_rtc`: they now read `b.rtc_now`.
- **Sends from inside hooks.** A `MeshHooks` hook runs with only `h: Self` (the role): it cannot
  see `Mesh<T>` (tables, `mark_seen`) or the `Dispatcher`. Upstream sends directly from
  `onPeerDataRecv` / `onPeerPathRecv` / `onAckRecv` (`sendAckTo`, `createPathReturn` +
  `sendFloodScoped`, CLI replies, return-path retries). Blood role code therefore records a
  `PendingSend` intent in `pub pending_sends: Vec<PendingSend>` during the hook, and the node
  calls `BaseChatMesh.flush_pending(mut b, mut m: Mesh<T>, mut d: Dispatcher)` right after
  `Mesh.on_recv_packet` returns (same loop pass); flush builds the packet with the upstream
  `Mesh.create_*` / `send_flood` / `send_direct` / `send_zero_hop` functions using `b` as the
  hook host and clears the queue. The intent carries what the upstream call captured (contact
  index, delay, payload bytes, ack hash, path bytes, ...). This is the one structural deviation
  of the role layer and must be documented in the module header.
- All remaining upstream functions are translated with explicit context parameters where they
  need mesh/dispatcher/RTC: `… (mut b, mut m: Mesh<T>, mut d: Dispatcher, …, mut rtc)` — callers
  pass disjoint fields (`n.host.role`, `n.host.mesh`, `n.d`, `n.rtc`).

#### Slice 12b contract (folded from the worker draft, 2027-01-01; historical worker draft — the code, the controller integration notes below and docs/evidence logs are the verified contract, so the status lines inside this draft are superseded)

### Slice 12b — BaseChatMesh services, airtime, and outbound packets

Status: ported, unverified. References are to MeshCore pin `0ec908371c9e3e6c9244edff323990cfcf794a88`. This draft supersedes the slice 11 role shape and splits the receive-side work in the original slice 12b plan into slice 12c.

#### Role state and API

`BaseChatMesh<G: Rng, C: MillisecondClock, M: PacketManager, A: AirtimeEstimator>` owns public `rng: G`, `clock: C`, `mgr: M`, and `airtime: A`. It implements `MeshHooks` and `HostServices`; the latter forwards to the first three services. The new independent trait in `mesh_hooks.blood` is `pub trait AirtimeEstimator { fn get_est_airtime_for(s: Self, len: i64) -> u32; }`. Its modem settings must match the sibling radio's settings. The flood retransmit delay uses `((air * 52) / 50) / 2 * rng_next_int(0, 5)` in upstream `u32` arithmetic (`src/Mesh.cpp:17–20`). `Mesh<T>` stays a sibling of the role and must carry the same identity. Call sends with disjoint `mut n.host.role`, `mut n.host.mesh`, and `mut n.d`.

New public state: `rtc_now: u32`, `last_unique_ts: u32`, `channels: Vec<ChannelDetails>`, `num_channels: i64`, `connections: [ConnectionInfo; 16]`, and `send_timeouts: ChatSendTimeouts`. The RTC cache and unique timestamp start at zero. `sync_rtc` samples the platform clock; drivers should refresh the cache before using the role. If cached time is **less than or equal to** the last unique timestamp, increment with wrapping; otherwise use cached time (`src/MeshCore.h:98–125`). `populate_contact_from_advert` now reads the cache; `bootstrap_rtc_time` still returns the time for the caller to set. Adverts take the explicit `RtcClock` required by `Mesh.create_advert` and use current time, not the unique counter or cache (`src/Mesh.cpp:404–434`).

`ConnectionInfo` is `Copy`: public `server_id: Identity`, `next_ping: u64`, `last_activity: u32`, `keep_alive_millis: u32`, `expected_ack: u32`; slots are initially zero. `next_ping` follows Dispatcher’s `u64` storage for target-width 32-bit millis. New constants: `MAX_GROUP_CHANNELS: u64 = 40` (Blood build fallback matching the Heltec V4 companion environments; `MAX_GROUP_CHANNELS` is a build macro, not a `MeshCore.h` constant) and `MAX_GROUP_DATA_LENGTH: u64 = 165` (`src/MeshCore.h:14–23`), and `TXT_ACK_DELAY: u32 = 200` (`BaseChatMesh.cpp:9–11`). `ChatSendTimeouts` stores public `base_millis: u32`, `flood_factor: u32`, `direct_per_hop_factor: u32`, and `direct_per_hop_extra_millis: u32`.

In the signatures below `B = BaseChatMesh<G,C,M,A>`, `Mesh<T>` has `T: MeshTables`, `K: RtcClock`, and `S: AdvertBlobStore`. Each method is declared `pub fn BaseChatMesh.<name><…>` unless otherwise noted. `recipient_idx` / `contact_idx` refers to a populated role slot (absolute index, including anon slots); missing/empty/out-of-range slots give the failure result. Upstream `const ContactInfo&` can also refer to detached values; those must be inserted first in this API. Contact secrets are lazily cached in the original slots.

```text
new(move self_id: LocalIdentity, move rng: G, move clock: C, move mgr: M, move airtime: A) -> B
new_with_channel_capacity(move self_id: LocalIdentity, move rng: G, move clock: C, move mgr: M,
                          move airtime: A, channel_capacity: u64) -> B
sync_rtc(mut b: B, mut rtc: K)
get_current_time_unique(mut b: B) -> u32
populate_contact_from_advert(mut b: B, idx: u64, id: Identity, parser: AdvertDataParser, timestamp: u32)
calc_flood_timeout_millis_for(b: B, pkt_airtime_millis: u32) -> u32
calc_direct_timeout_millis_for(b: B, pkt_airtime_millis: u32, path_len: u8) -> u32
send_flood_scoped(mut b: B, mut m: Mesh<T>, mut d: Dispatcher, recipient_idx: i64, move pkt: Packet, delay_millis: u32)
send_flood_scoped_channel(mut b: B, mut m: Mesh<T>, mut d: Dispatcher, channel: GroupChannel, move pkt: Packet, delay_millis: u32)
create_self_advert(mut b: B, m: Mesh<T>, mut d: Dispatcher, mut rtc: K, name: str) -> Option<Packet>
create_self_advert_at(mut b: B, m: Mesh<T>, mut d: Dispatcher, mut rtc: K, name: str, lat: f64, lon: f64) -> Option<Packet>
compose_msg_packet(mut b: B, m: Mesh<T>, mut d: Dispatcher, recipient_idx: i64, timestamp: u32, attempt: u8, text: str) -> (Option<Packet>, u32)
send_message(mut b: B, mut m: Mesh<T>, mut d: Dispatcher, recipient_idx: i64, timestamp: u32, attempt: u8, text: str) -> (i32, u32, u32)
send_command_data(mut b: B, mut m: Mesh<T>, mut d: Dispatcher, recipient_idx: i64, timestamp: u32, attempt: u8, txt_type: u8, text: str) -> (i32, u32)
send_group_message(mut b: B, mut m: Mesh<T>, mut d: Dispatcher, timestamp: u32, channel: GroupChannel, sender_name: str, text: [u8]) -> bool
send_group_data(mut b: B, mut m: Mesh<T>, mut d: Dispatcher, channel: GroupChannel, path: [u8], path_len: u8, data_type: u16, data: [u8]) -> bool
send_ack_to(mut b: B, mut m: Mesh<T>, mut d: Dispatcher, recipient_idx: i64, ack_hash: [u8])
share_contact_zero_hop(mut b: B, mut m: Mesh<T>, mut d: Dispatcher, contact_idx: i64, mut storage: S) -> bool
export_contact(b: B, contact_idx: i64, mut storage: S, mut dest: [u8]) -> u8
import_contact(mut b: B, mut m: Mesh<T>, mut d: Dispatcher, src: [u8]) -> Option<Packet>
send_login(mut b: B, mut m: Mesh<T>, mut d: Dispatcher, recipient_idx: i64, password: str) -> (i32, u32, u32)
send_anon_req(mut b: B, mut m: Mesh<T>, mut d: Dispatcher, recipient_idx: i64, data: [u8]) -> (i32, u32, u32)
send_request(mut b: B, mut m: Mesh<T>, mut d: Dispatcher, recipient_idx: i64, req_type: u8) -> (i32, u32, u32)
send_request_data(mut b: B, mut m: Mesh<T>, mut d: Dispatcher, recipient_idx: i64, req_data: [u8]) -> (i32, u32, u32)
start_connection(mut b: B, d: Dispatcher, contact_idx: i64, keep_alive_secs: u16) -> bool
stop_connection(mut b: B, pub_key: [u8; 32])
has_connection_to(b: B, pub_key: [u8; 32]) -> bool
mark_connection_active(mut b: B, d: Dispatcher, contact_idx: i64)
check_connections_ack(mut b: B, d: Dispatcher, data: [u8]) -> i64
check_connections(mut b: B, mut m: Mesh<T>, mut d: Dispatcher)
add_channel(mut b: B, name: str, psk_base64: str) -> i64
get_channel(b: B, idx: i64, mut dest: ChannelDetails) -> bool
set_channel(mut b: B, idx: i64, src: ChannelDetails) -> bool
find_channel_idx(b: B, ch: GroupChannel) -> i64
ChannelDetails.new() -> ChannelDetails
AdvertBlobStore.get_blob_by_key(mut s: Self, pub_key: [u8; 32], mut dest: [u8]) -> u8
```

All remaining slice 11 role methods and free `has_next` now take the generic role; their other arguments and behaviour are unchanged. The channel hash search retains the trait signature `fn search_channels_by_hash(mut h: Self, hash: [u8], mut channels: [GroupChannel], max_matches: i64) -> i64`, and the retransmit delay retains `fn get_retransmit_delay(mut h: Self, pkt: Packet) -> u32`.

#### Parity notes and decisions

- **Flood scope and timeouts:** The two scope wrappers implement the BaseChatMesh defaults (one-byte path hash, plain flood, `BaseChatMesh.cpp:15–20`; `src/Mesh.h:202`). No companion region or path-hash-mode override (`MyMesh.cpp:478–511`). The contact/channel arguments retain the upstream split but are unused by these default wrapper bodies. Upstream timeout calculators are pure virtual (`BaseChatMesh.h:119–120`); this role defaults to the pinned companion formulas (`examples/companion_radio/MyMesh.cpp:108–111,875–883`), with integer coefficients so another host can supply a different base/factors. Flood is `500 + air * 16`; direct is `500 + (air * 6 + 250) * ((path_len & 63) + 1)`. Upstream's `float` intermediate can round on unrealistically large estimates; this translation uses wrapping `u32` arithmetic. The estimate uses the *pre-route* `Packet.get_raw_length()` like upstream (`BaseChatMesh.cpp:489,516,641,666,693,720`; `src/Packet.cpp:37–39`), even though the uninitialised-for-routing header currently implies four code bytes. Sends are queued, not transmitted by this role call.
- **Text/ACK:** `send_message` returns `(status, expected_ack, est_timeout)`; `send_command_data` returns `(status, est_timeout)`. Plain ACK is the first four SHA-256 bytes of timestamp LE, low-two-bit attempt byte, text bytes, and local public key, interpreted LE. The retry trailer (`NUL, attempt`) for attempts >3 is not hashed. Commands encode `txt_type` in the upper six bits and never add the trailer. Both successful paths set `txt_send_timeout`; failures leave it alone. Before a computation that would populate an upstream out-ref, its tuple field is zero. ACK/tag computed before allocation remains available if allocation fails (`BaseChatMesh.cpp:463–528`). `send_ack_to` takes the actual hash bytes (normally four or six) and uses the upstream flood/direct delays and optional multipart ACK (`:44–59`); the inherited extra count remains zero. The role rejects ACK input exceeding the packet payload limit.
- **Group sends/channels:** Group text is `timestamp LE | 0 | sender + ": " + bytes`, clipped to 160 text-plus-prefix bytes. Slice lengths replace caller-supplied signed lengths; a prefix longer than 160, an invalid/short direct path slice, or group data beyond 165 is rejected rather than reading invalid memory. Group data is `type LE16 | len:u8 | data` (`BaseChatMesh.cpp:530–585`). Group sends still accept a `GroupChannel` value with channel storage disabled. The default 40 slots match Heltec V4 companion environments (`variants/heltec_v4/platformio.ini:191–246`); `new_with_channel_capacity` caps at 40, and zero slots implements the `#else` stubs (`BaseChatMesh.cpp:973–984`). `get_channel`/`set_channel` address the full configured capacity, not just `num_channels`; only a successful add increments it. `add_channel` uses `std.enc.base64_decode_into` with strict standard padded Base64; malformed input does not change the slot or count. A 16-byte PSK is zero-padded in storage but hashed over 16 bytes; 32-byte adds hash all 32. `set_channel` infers 16 bytes from the all-zero second half, per upstream. `find_channel_idx` compares all 32 secret bytes and includes empty slots; `MeshHooks.search_channels_by_hash` instead scans for the first hash byte and skips empty names, preserving distinct matches for a hash collision (`:404–420,927–985`). Writes are bounded by the output slice as well as `max_matches`.
- **Contact blobs:** `export_contact` reads keyed storage, with no new format. The blob is a raw `Packet.write_to` advert: header, optional transport codes, encoded path length and path, then `pubkey[32] | timestamp LE32 | Ed25519 signature[64] | app data`. There is **no separate SHA-256 checksum or 64-byte contact record** at this pin. Mesh duplicate detection uses a separate hash (`src/Packet.cpp:41–49`); the 64 bytes on the wire are the advert signature. Receive-side storage normalisation to plain flood is `BaseChatMesh.cpp:143–151,191–192`. `AdvertBlobStore` is the explicit read seam for `getBlobByKey` (`BaseChatMesh.h:132–134`); implementors must respect the destination bounds and return zero on missing data or insufficient space. `share_contact_zero_hop` restores that blob and queues transport-direct with codes `[0,0]`, priority zero and no path; malformed/non-advert storage is rejected and released (the C++ caller ignores `readFrom`'s result). `import_contact` allocates, accepts a decoded advert type, does the same `header |= ROUTE_TYPE_FLOOD` as upstream, and clears its seen hash; the caller receives the owned packet for future loopback and must release it when done. It does not authenticate or insert the contact in this phase. No implicit synchronous receive, queued send, or separate contact-data codec is added (`:587–618`; `examples/companion_radio/MyMesh.cpp:1372–1405`).
- **Login and requests:** `send_login` returns `(status, login_key, est_timeout)` with a successful key equal to the first four recipient key bytes, little-endian; this is the companion's `pending_login` response match key (`MyMesh.cpp:1568–1585`), **not an ACK**. Pinned `BaseChatMesh::sendLogin` does not set `expected_ack` or a text timeout (`:620–653`). Room logins include `sync_since` after the unique timestamp, and the password is limited to 15 C-string bytes (no terminator on the wire). `send_anon_req`, `send_request`, and `send_request_data` return `(status, tag, est_timeout)`; tag is the little-endian unique timestamp. The typed request carries one type byte, four zero reserved bytes, then four RNG bytes. Raw request length is bounded as upstream; anon input exceeding its temporary buffer is rejected before composing (`:655–732`). C-string lengths stop at the first NUL; group text and other byte slices use all supplied bytes within the relevant limit.
- **Connections:** Scan order and deadlines follow `BaseChatMesh.cpp:734–849`: prefer an existing active match, otherwise use the last free slot. Stopping/expiry clears activity/timer/ACK but leaves the server ID, and stopping searches even inactive retained IDs. A four-byte ACK match clears the expected ACK and updates activity before contact lookup; result is the contact index or `-1`. Matches and reschedules are separate from text tracking. `check_connections` expires at 2.5× the keep-alive interval (integer seconds); a strictly passed millis deadline sends only via a known path, storing the keep-alive ACK before allocation and rescheduling even if allocation fails. Unknown contact/path simply waits for a later scan. No new periodic driver is added.
- **Slice 12c:** `on_advert_recv`, `on_peer_data_recv`, `on_peer_path_recv`, `on_ack_recv`, and `on_group_data_recv` retain the counters (peer-path returns false). `onContactPathRecv`, `handleReturnPathRetry`, receive-side storage/discovery, UI hooks, pending-send intents/flush and `loop()` including import loopback and timeout handling remain deferred. Inherited no-op hooks are unchanged.

### Slice 12c — BaseChatMesh receive path, app callbacks, pending sends, loop

Completes `helpers/BaseChatMesh.{h,cpp}`. Three pieces, one structural departure already announced
in 12b:

1. **App callbacks (`ChatMeshApp`).** Upstream `BaseChatMesh` is abstract: its receive functions
   call protected virtuals that the concrete app (`examples/companion_radio/MyMesh.cpp`, the
   repeater, room server, sensor) overrides. Blood has no inheritance, so the app is a trait
   implemented by a value stored on the role:

       pub trait ChatMeshApp {
           // one method per upstream BaseChatMesh virtual, upstream spelling in snake_case:
           // is_auto_add_enabled, should_auto_add_contact_type, on_contacts_full,
           // should_overwrite_when_full, get_auto_add_max_hops, on_contact_overwrite,
           // on_discovered_contact, process_ack, on_contact_path_updated, on_contact_path_recv,
           // on_message_recv, on_command_data_recv, on_cli_command_recv, on_signed_message_recv,
           // on_channel_message_recv, on_channel_data_recv, on_contact_request,
           // on_contact_response, on_send_timeout, handle_return_path_retry
           // (signatures: upstream arguments; ContactInfo&/const ContactInfo& become the
           // absolute contact index i64; char* reply buffers become mut reply: [u8] with a
           // returned length where upstream returns one; text as str or [u8]).
       }

   `BaseChatMesh<G, C, M, A, P: ChatMeshApp>` gains `pub app: P`;
   `new(move self_id, move rng, move clock, move mgr, move airtime, move app)`. Config virtuals
   that 12b had turned into fields (`overwrite_when_full`, `last_overwrite`) move to the trait
   (`should_overwrite_when_full`, `on_contact_overwrite`) so `allocate_contact_slot` takes the
   role and calls `b.app`. App callbacks receive only their own `mut a: Self` and value/slice
   arguments — they cannot borrow the chat state (Blood aliasing); anything the app wants to send
   from a callback is queued in app state and sent by the driver after the hook returns, and the
   protocol replies upstream builds from callback outputs (CLI reply text, contact-request reply
   bytes) are returned through the reply buffer as upstream does.

2. **Receive functions** (upstream bodies, verbatim semantics): `on_advert_recv`, `on_peer_data_recv`
   (TXT_MSG plain/CLI_DATA/CLI_COMMAND/SIGNED_PLAIN, REQ, RESPONSE, ANON_REQ handling, path
   returns, acks, CLI reply), `on_peer_path_recv`, `on_contact_path_recv`, `on_ack_recv`,
   `handle_return_path_retry`, `on_group_data_recv`, `search_channels_by_hash` (already real). The
   `impl MeshHooks for BaseChatMesh` hooks call them with `h` (the role) and `h.app`.

3. **Sends from hooks → `pending_sends` + `flush_pending`** (as announced in 12b): hooks cannot
   reach `Mesh<T>`/`Dispatcher`, so the receive functions push a `PendingSend` for every upstream
   `createPathReturn`/`createDatagram`/`createAck`/`sendAckTo`/`sendFloodScoped`/`sendDirect`
   issued inside them; `BaseChatMesh.flush_pending(mut b, mut m: Mesh<T>, mut d: Dispatcher)`
   (called by the driver right after `Mesh.on_recv_packet`, same loop pass) builds each packet
   with the upstream `Mesh.create_*`/`send_*` function (role as hook host) and clears the queue.
   `PendingSend` carries exactly the upstream call arguments.

4. **`loop()`** becomes the role-side step `BaseChatMesh.check_loop(mut b)`: the `txt_send_timeout`
   expiry calls `app.on_send_timeout()` and clears the timer; upstream `_pendingLoopback`
   (the packet returned by `import_contact`) is the driver's business (`Mesh.on_recv_packet`
   then `Dispatcher.release_packet`), as is `Mesh.loop()` itself.

Deviation note for the ledger: the receive path is synchronous like upstream except that packets
the role originates inside a hook are queued and sent by `flush_pending` at the end of the same
loop pass (upstream sends them immediately inside the hook).

#### Slice 12c contract (folded from the worker draft, 2027-01-01; historical worker draft — the code, the controller integration notes below and docs/evidence logs are the verified contract, so the status lines inside this draft are superseded)

# Slice 12c — BaseChatMesh receive path

Status: **ported, unverified**. Source: MeshCore pin `0ec908371c9e3e6c9244edff323990cfcf794a88`, `src/helpers/BaseChatMesh.cpp:123–462,1005–1019` and `BaseChatMesh.h:104–134,185–186`. The controller owns compilation and test execution. This draft supersedes the slice 12b receive placeholders; it does not port `examples/companion_radio/MyMesh.cpp`.

## Role and app API

`B = BaseChatMesh<G, C, M, A, P>` with `G: Rng`, `C: MillisecondClock`, `M: PacketManager`, `A: AirtimeEstimator`, `P: ChatMeshApp`. The role owns `pub app: P` and `pub pending_sends: Vec<PendingSend>`, initially empty. `MeshHooks` and `HostServices` retain their signatures. The five old hook counters still count calls through `MeshHooks`; direct calls to the inherent receive functions bypass those counters.

```text
BaseChatMesh.new(move self_id: LocalIdentity, move rng: G, move clock: C, move mgr: M,
                 move airtime: A, move app: P) -> B
BaseChatMesh.new_with_channel_capacity(move self_id: LocalIdentity, move rng: G, move clock: C,
                                       move mgr: M, move airtime: A, move app: P,
                                       channel_capacity: u64) -> B
```

Every previous role method and the free `has_next` now refers to the five-parameter role and requires `P: ChatMeshApp`; apart from the two constructors, existing public argument and return lists are unchanged. `overwrite_when_full` and `last_overwrite` are replaced by app policy and notification. `send_timeouts` moves out of the role: timeout wrappers call the app, which can use `ChatSendTimeouts.new()` and its `calc_flood_timeout_millis_for(s: ChatSendTimeouts, pkt_airtime_millis: u32) -> u32` and `calc_direct_timeout_millis_for(s: ChatSendTimeouts, pkt_airtime_millis: u32, path_len: u8) -> u32` helpers for the 12b coefficients and wrapping arithmetic. Explicit `AdvertBlobStore`, `export_contact`, `share_contact_zero_hop`, and `import_contact` keep their prior APIs. Scope wrappers now obtain framing from the app; `ChatFloodScope.new()` preserves the 12b plain flood, one-byte hash default.

All methods below are required; the receiver is read-only where shown. App callbacks cannot borrow `B`, its contact table, or the sibling Mesh/Dispatcher. A contact argument becomes its absolute index, including anon slots. Discovery also passes a short-lived `mut contact: ContactInfo` snapshot so a detached discovery (`idx == -1`) can be inspected. Mutations to a stored contact snapshot are committed on return. `process_ack` returns the live contact index on a match, `-1` otherwise. `on_contact_path_recv` returns `None` to delegate to base, or `Some(decision)` to replace base logic and return that reciprocal-path decision. `handle_return_path_retry` returns `true` to replace/suppress base retry, `false` to use it. `is_auto_add_enabled` is not consulted by the pinned receive code; `should_auto_add_contact_type` decides type policy. `save_prefs` and `enter_cli_rescue` are exposed but not called by this slice.

```blood
pub trait ChatMeshApp {
    fn is_auto_add_enabled(a: Self) -> bool;
    fn should_auto_add_contact_type(a: Self, typ: u8) -> bool;
    fn on_contacts_full(mut a: Self);
    fn should_overwrite_when_full(a: Self) -> bool;
    fn get_auto_add_max_hops(a: Self) -> u8;
    fn on_contact_overwrite(mut a: Self, pub_key: [u8; 32]);
    fn on_discovered_contact(mut a: Self, contact_idx: i64, mut contact: ContactInfo, is_new: bool, path_len: u8, path: [u8]);
    fn process_ack(mut a: Self, data: [u8]) -> i64;
    fn on_contact_path_updated(mut a: Self, contact_idx: i64);
    fn on_contact_path_recv(mut a: Self, contact_idx: i64, in_path: [u8], in_path_len: u8, out_path: [u8], out_path_len: u8, extra_type: u8, extra: [u8]) -> Option<bool>;
    fn on_message_recv(mut a: Self, contact_idx: i64, mut pkt: Packet, sender_timestamp: u32, text: [u8]);
    fn on_command_data_recv(mut a: Self, contact_idx: i64, mut pkt: Packet, sender_timestamp: u32, text: [u8]);
    fn on_cli_command_recv(mut a: Self, contact_idx: i64, mut pkt: Packet, sender_timestamp: u32, text: [u8], mut reply: [u8]) -> u64;
    fn on_signed_message_recv(mut a: Self, contact_idx: i64, mut pkt: Packet, sender_timestamp: u32, sender_prefix: [u8], text: [u8]);
    fn calc_flood_timeout_millis_for(a: Self, pkt_airtime_millis: u32) -> u32;
    fn calc_direct_timeout_millis_for(a: Self, pkt_airtime_millis: u32, path_len: u8) -> u32;
    fn on_send_timeout(mut a: Self);
    fn on_channel_message_recv(mut a: Self, channel: GroupChannel, mut pkt: Packet, timestamp: u32, text: [u8]);
    fn on_channel_data_recv(mut a: Self, channel: GroupChannel, mut pkt: Packet, data_type: u16, data: [u8]);
    fn on_contact_request(mut a: Self, contact_idx: i64, sender_timestamp: u32, data: [u8], mut reply: [u8]) -> u8;
    fn on_contact_response(mut a: Self, contact_idx: i64, data: [u8]);
    fn handle_return_path_retry(mut a: Self, contact_idx: i64, path: [u8], path_len: u8) -> bool;
    fn send_flood_scoped(mut a: Self, recipient_idx: i64, mut pkt: Packet, delay_millis: u32) -> ChatFloodScope;
    fn send_flood_scoped_channel(mut a: Self, channel: GroupChannel, mut pkt: Packet, delay_millis: u32) -> ChatFloodScope;
    fn get_blob_by_key(mut a: Self, pub_key: [u8; 32], mut dest: [u8]) -> u8;
    fn put_blob_by_key(mut a: Self, pub_key: [u8; 32], src: [u8]) -> bool;
    fn save_prefs(mut a: Self);
    fn enter_cli_rescue(mut a: Self);
}
```

`ChatFloodScope { codes: Option<[u16; 2]>, hash_size: u8 }` lets an app choose plain/transport flood (including packet-derived transport codes) and a hash width of 1–3. A scope callback sees the built, mutable packet and the requested delay. Mesh and the role perform the actual send; invalid widths release the allocated packet. Text callbacks get bytes before the first NUL (the slice is bounded, not itself NUL-terminated); peer text must first pass the pinned UTF-8/padding helper. CLI replies return the number of bytes written to a buffer of up to 163 text bytes; the first embedded NUL ends the reply, and zero/oversized lengths send nothing. Contact requests return the byte length written to a 255-byte reply buffer. Blob keys are always full public keys; read returns zero on missing/insufficient space and the stored bytes otherwise. A failed blob write does not block the contact update.

## Receive and driver API

The following are `pub fn BaseChatMesh.<name>` with the role bounds above and `T: MeshTables` where applicable. Parameters `sender_idx` refer to `matching_peer_indexes`, **not** absolute contact indexes.

```text
on_advert_recv(mut b: B, mut pkt: Packet, id: Identity, timestamp: u32, app_data: [u8])
on_peer_data_recv(mut b: B, mut pkt: Packet, typ: u8, sender_idx: i64, secret: [u8], data: [u8])
on_peer_path_recv(mut b: B, mut pkt: Packet, sender_idx: i64, secret: [u8], path: [u8], path_len: u8,
                  extra_type: u8, extra: [u8]) -> bool
on_contact_path_recv(mut b: B, idx: i64, in_path: [u8], in_path_len: u8, out_path: [u8], out_path_len: u8,
                     extra_type: u8, extra: [u8]) -> bool
on_ack_recv(mut b: B, mut pkt: Packet, ack_crc: u32)
handle_return_path_retry(mut b: B, idx: i64, path: [u8], path_len: u8)
on_group_data_recv(mut b: B, mut pkt: Packet, typ: u8, channel: GroupChannel, data: [u8])
export_contact_from_app(mut b: B, contact_idx: i64, mut dest: [u8]) -> u8
queue_share_contact_zero_hop(mut b: B, contact_idx: i64) -> bool
flush_pending(mut b: B, mut m: Mesh<T>, mut d: Dispatcher)
check_loop(mut b: B)
```

- **Advert:** Mesh authenticates and handles packet-level duplicates; the role drops invalid/nameless app data and replays (`timestamp <= last_advert_timestamp` for an existing key). A newer advert clears a matching transient `ADV_TYPE_NONE` slot and runs the new-contact flow. Type and hop policy gate only new contacts; a hop limit of `N` rejects `N` or more hops, independent of the path's hash width. A full table invokes detached discovery then `on_contacts_full`; permitted overwrite still picks the oldest non-favourite permanent contact, first on ties, and notifies with the victim key before replacing it. Only retained contacts cause blob storage. The blob is the raw signed packet with a plain-flood header (transport codes omitted) and its inbound path. The input header is restored. Existing outbound path/flags/sync/cache and omitted location stay intact. A new retained contact starts with `OUT_PATH_UNKNOWN`; the inbound path is passed to discovery, not installed as the outbound route. Pinned `is_new` is `true` only for a detached discovery and `false` for every stored slot, even immediately after insertion.
- **Text:** Plain text updates `lastmod`, notifies the app, then hashes the header and C-string text with the sender public key. Its six-byte ACK is the four-byte hash, extended attempt byte (zero if out of bounds), and one RNG byte. Signed text starts after a four-byte sender prefix, updates `sync_since` only to a greater timestamp, updates `lastmod`, and uses the local public key and the entire nine-byte header for a four-byte ACK. Neither CLI subtype gets an ACK from the role. A command's non-empty reply is a CLI-data TXT_MSG at a unique RTC timestamp; equality with the command timestamp increments only the wire value. Flood-received plain/signed text returns PATH with the ACK at `TXT_ACK_DELAY` (200 ms). Other text ACKs follow the stored outbound path or flood if unknown. CLI replies follow the stored outbound path or flood at `CLI_REPLY_DELAY_MILLIS` (600 ms), regardless of the incoming route.
- **Requests:** REQ with at least one byte after the LE timestamp invokes the app. Nonzero reply length yields PATH/RESPONSE on a received flood, otherwise a RESPONSE datagram via the stored route or flood; `SERVER_RESPONSE_DELAY` is 300 ms. RESPONSE notifies the app before a possible return-path retry. The pin has no base ANON_REQ receive handler (`on_anon_data_recv` is inherited empty). There is no contact-sharing branch in `onPeerDataRecv` at this pin. The new app-backed export and queue-share entry points let the driver share an advert produced by receive-side storage without calling an app callback with the role borrowed. `queue_share_contact_zero_hop` returns whether a blob was staged, not whether it reached the Dispatcher.
- **Path and ACK:** Default path handling copies the byte count implied by the encoded outbound path, updates `lastmod`, calls `on_contact_path_updated`, then dispatches an embedded ACK (at least four bytes) or nonempty RESPONSE. A recognized embedded ACK clears the text timer. Default returns `true`; Mesh already creates and sends the immediate reciprocal PATH for a flood that receives `true` (500 ms, not staged a second time). A recognized standalone ACK clears the timer and, if flooded and a stored outbound path is known, requests a retry *before* overwriting the header to mark do-not-retransmit. The default retry stages a direct PATH with no extra, embedding the received path and sending along the stored outbound path at 3000 ms. Matching is app policy; the 12b `check_connections_ack`/`mark_connection_active` helpers remain available to the driver.
- **Group:** Group text requires five bytes, accepts only subtype zero, and reads through the first NUL without applying peer UTF-8/padding validation (pinned behavior). Group binary parses LE16 type and u8 length and rejects a short header or oversized declared length. Only the declared bytes reach the app, not AES padding. Neither group subtype sends a reply at this layer.
- **Loop:** Driver syncs `rtc_now`, runs the Mesh/Dispatcher step, flushes pending sends in the same pass and calls `check_loop`. The role checks a nonzero 32-bit millis deadline with `signed(now - deadline) > 0`, invokes `on_send_timeout`, then clears the timer. The driver owns the packet returned by `import_contact`: dispatch through `Mesh.on_recv_packet`, release it through `Dispatcher.release_packet`, and flush any resulting intents. There is no role-owned `_pendingLoopback` and no automatic flush in generic `MeshNode`.

## Pending records and flush

```text
PendingSend {
    kind: PendingPacketKind, contact_idx: i64, dest: Identity, secret: [u8; 32],
    typ: u8, data: Vec<u8>, return_path: [u8; 64], return_path_len: u8,
    route: PendingRoute, delay_millis: u32
}
PendingRoute { mode: PendingRouteMode, path: [u8; 64], path_len: u8 }
```

All fields are public. `PendingPacketKind` variants:

| Kind | Builder and inputs |
| --- | --- |
| `PathReturn` | `Mesh.create_path_return` with captured `dest`, `secret`, inbound `return_path` + encoded length, extra type `typ`, and `data` |
| `Datagram` | `Mesh.create_datagram` with `typ`, `dest`, `secret`, and `data` |
| `Ack` | `Mesh.create_ack` with `data` as the four/six-byte ACK |
| `MultiAck` | `Mesh.create_multi_ack` with ACK bytes and remaining count `1` (extra precedes the normal ACK when configured; base count remains zero) |
| `StoredAdvert` | Allocate with Dispatcher, restore `data` as an advert using `Packet.read_from`, release on decode/type failure |

`PendingRouteMode` is `Flood` (app-selected `Mesh.send_flood`/`Mesh.send_flood_codes` with hash width), `Direct` (`Mesh.send_direct` with captured outbound `route.path`/`path_len`), or `ZeroHopCodes` (`Mesh.send_zero_hop_codes` with codes `[0, 0]`). The receive hook snapshots route choice, direct/return bytes, recipient identity, secret and payload; no contact lookup or ECDH is needed at flush. Flood codes/hash width are selected when the built packet exists. Flush takes the queue, processes it FIFO using `b` as hook/service host, and consumes every intent, including a refused build or pool allocation. Empty flush is a no-op. Mesh owns marking seen, prioritizing and handing packets to Dispatcher. Drivers should not leave pending work across loop passes.

## Differences and test coverage

- Allocation, construction, scoped-flood policy, duplicate marking and TX scheduling for role replies happen at flush rather than inside the callback. The receive packet may already have returned to the pool, so success on a saturated pool and the order of RNG draws for deferred PATH builders can differ. No RF transmission or app-specific send orchestration is added here.
- Slice lengths replace C++ terminator writes, pointer/length pairs and mutable aliases. Empty/short slices and invalid indices/path encodings are guarded. The missing extended-attempt byte is zero instead of reading beyond plaintext. Path callbacks receive read-only paths/extra bytes; they can replace base behavior but cannot mutate Mesh's simultaneous view of those buffers. App callbacks cannot call inherited stateful helpers synchronously as in C++; an app must track state it needs or return/record decisions for the driver. Scope callbacks choose framing rather than directly own the packet. `MyMesh`, role-specific CLI permission decisions, listener/host forwarding, and connection event orchestration remain M4.
- `tests/unit/base_chat_mesh_tests.blood`: 27 existing tests migrated to `MockApp`, plus 14 new tests. The signed advert and encrypted flood TXT_MSG fixtures run through `MockRadio` → `MeshNode.r#loop` → `Mesh` → the production BaseChatMesh hooks, and verify normalized storage/zero-hop sharing and the flushed encrypted PATH ACK respectively. Direct role tests cover transient promotion/replays, policy gates/full/overwrite, signed ACK and invalid TXT, both CLI subtypes with scoped flood, request FIFO/frozen path, path override and embedded ACK, standalone ACK retry, response override, group parsing, timer wrap, and failed allocation consuming the intent. Test fixtures use synthetic fixed seeds and mock services only. None was compiled or executed by the author.

#### Slice 13 contract (folded from the worker draft, 2027-01-01; historical worker draft — the code, the controller integration notes below and docs/evidence logs are the verified contract, so the status lines inside this draft are superseded)

# Slice 13 — `src/core/config_serializer.blood` (ConfigSerializer + DynamicConfigSerializer)

Status: ported, unverified. References are to MeshCore pin
`0ec908371c9e3e6c9244edff323990cfcf794a88`:
`src/helpers/ConfigSerializer.h` (76 lines), `src/helpers/ConfigSerializer.cpp` (335),
`src/helpers/DynamicConfigSerializer.h` (23), `src/helpers/DynamicConfigSerializer.cpp` (97),
`test/test_config_serializer/test_config_serializer.cpp` (319).

Files:

- `src/core/config_serializer.blood` — production translation (namespace `meshblood.core`).
- `tests/unit/config_serializer_tests.blood` — 19 tests (all 15 upstream `TEST` cases plus 4
  extra cases for the def overloads upstream does not test).
- this draft.

## What upstream is

`ConfigSerializer` is an abstract base class. A subclass overrides the protected pure virtual
`structure()` and calls the protected `def(...)` overloads for its settings. The same
`structure()` body serves both directions: with an `OP::WRITE` context `def` prints
`key:value`, with an `OP::READ` context it compares `key` with the key the parser recorded at
the current depth and parses the token into the caller's field.

The class has no checksum, no version field, and no other wire framing: `saveSerial` prints
`{`, lets `structure()` emit `key:value` pairs separated by commas, and prints `}`.
`loadSerial` tokenizes the same text. State: `_first` (comma suppression), `_depth` (the
depth `def` compares keys at), `_dirty` (`markDirty`/`isDirty`/`clearDirty`), and a `Context`
pointer to a protected nested `Context` (stream, op, tokenizer state, `rd_buf`, key stack
`_keys[CONFIG_MAX_DEPTH][CONFIG_MAX_KEYLEN]`, `success`).

`DynamicConfigSerializer` derives from both `ConfigSerializer` and `KeyValueStore`: its
settings are a runtime `key:value|key:value` text in `_config[MAX_DYNAMIC_CONFG]`, an optional
`KeyValueStore* fallback`, and it overrides `structure`, `setByKey`, `getByKey`.

## Wire format (unchanged)

```
config  = "{" [ pair *( "," pair ) ] "}"
pair    = key ":" value
key     = 1..15 * keychar                      ; keychar = A-Z a-z 0-9 "_"
value   = bare / string / object / blob
bare    = 1..127 * valuechar                   ; valuechar = 0-9 a-z "-" "."
string  = '"' * ( char / escape ) '"'          ; <= 127 decoded bytes
escape  = '\' ( '"' / '\' / '/' / 'n' / 'r' )  ; anything else is a parse error
object  = config
blob    = same syntax as string, uppercase hex text (2 bytes per input byte)
```

- Limits: `CONFIG_MAX_DEPTH` 8, `CONFIG_MAX_KEYLEN` 16 (keys <= 15 bytes), `CONFIG_MAX_TOKEN_LEN`
  128 (tokens <= 127 bytes, bare and quoted; a 128th byte is `TOK_ERROR`).
- Whitespace (space, tab, CR, LF) is allowed before `{`, around keys and values, after commas
  and before `}`; a bare value ends at `,`, `}` or whitespace (the terminator byte is kept as
  `pending` for the next token).
- Numbers: integers are printed decimal (`print(int)`/`print(unsigned int)`), floats with
  `print(float, 4)` and doubles with `print(double, 6)` — i.e. `%.4f`/`%.6f`; a zero float or
  double prints `0` (the shorter encoding). `bool` prints `true`/`false` and reads `token ==
  "true" || atoi(token) != 0`.
- A blob (`def(key, void*, len)`) is written `key:"HEX"` via `Utils::printHex` (uppercase) and
  read with `memset(value, 0, len)` then `Utils::fromHex`.
- Strings are written with `"`→`\"`, `\`→`\\`, LF→`\n`, CR→`\r`; `/`, tab and every other byte
  are written verbatim. A `strncpy`-style read keeps `len - 1` bytes plus a NUL.
- Keys may contain digits (`gr_1hop`): `is_key_char` accepts `0-9`.

`ConfigSerializer` writes and reads through `meshblood.core.Stream` (slice 6). No other
Platform dependency exists in these files.

## Blood shape

Blood has no inheritance, so the C++ shape maps to:

| Upstream | Blood |
| --- | --- |
| `class ConfigSerializer` (base object: `saveSerial`, `loadSerial`, `isDirty`, `clearDirty`, `markDirty`) | `pub struct ConfigSerializer<H: ConfigSerializerHooks> { pub hooks: H }` with `ConfigSerializer.save_serial`, `.load_serial`, `.is_dirty`, `.clear_dirty`, `.mark_dirty` |
| a subclass (`TestStruct`, …) and its `structure()` override | a value of a type implementing `pub trait ConfigSerializerHooks`; its fields are the subclass's data, `s.hooks` is the subclass object |
| protected `virtual void structure() = 0` | `fn structure(mut h: Self, mut c: ConfigContext)` |
| `virtual bool isDirty() const` / `virtual void clearDirty()` / protected `void markDirty()` | trait methods `is_dirty(h) -> bool`, `clear_dirty(mut h)`, `mark_dirty(mut h)` over the hook's `pub dirty: bool` field (the base's `_dirty`) |
| protected nested `class Context` (stream, op, `readNext`, `getToken`, `keyMatch`, `setKey`, `getKey`, `success`), `_first`, `_depth` | `pub struct ConfigContext` (`read_next`, `get_token`, `key_match`, `set_key`, `get_key`, `op_of`, `get_depth`, `success`, `first`, `depth`); `read_next` and the tokenizer constants are public because Blood has no `protected` |
| protected `def(...)` overloads | methods on `ConfigContext`: `def_str`, `def_blob`, `def_i32/i16/i8/u32/u16/u8`, `def_bool`, `def_f32`, `def_f64`, `def_sub`, plus `def_str_value` for the dynamic serializer's write path |
| `enum OP { READ, WRITE }` | `CONFIG_OP_READ: u8 = 0`, `CONFIG_OP_WRITE: u8 = 1` in `ConfigContext.op` |
| `DynamicConfigSerializer : ConfigSerializer, KeyValueStore` | `pub struct DynamicConfigSerializer<F: KeyValueStore>` implementing both `ConfigSerializerHooks` and `KeyValueStore` |
| `DynamicConfigSerializer(KeyValueStore* fallback = NULL)` | `DynamicConfigSerializer.new(move fallback: F)`; `NoFallback.new()` is the null store |

A hook is written exactly like upstream's `structure()`:

```blood
impl meshblood.core.ConfigSerializerHooks for TestStruct {
    fn structure(mut h: Self, mut c: meshblood.core.ConfigContext) {
        c.def_i32("age", mut h.age)
        c.def_u8("flags", mut h.flags)
        c.def_str("name", mut h.name)          // h.name: [u8; 16]
    }
    fn is_dirty(h: Self) -> bool { h.dirty }
    fn clear_dirty(mut h: Self) { h.dirty = false }
    fn mark_dirty(mut h: Self) { h.dirty = true }
}
```

## Public API (exact)

```text
CONFIG_MAX_DEPTH: u64 = 8
CONFIG_MAX_KEYLEN: u64 = 16
CONFIG_MAX_TOKEN_LEN: u64 = 128
MAX_DYNAMIC_CONFG: u64 = 128
CONFIG_OP_READ: u8 = 0
CONFIG_OP_WRITE: u8 = 1
CONFIG_TOK_ERROR: i64 = -1
CONFIG_TOK_EOF: i64 = 0
CONFIG_TOK_KEY: i64 = 1
CONFIG_TOK_VALUE: i64 = 2
CONFIG_TOK_START_OBJ: i64 = 3
CONFIG_TOK_END_OBJ: i64 = 4
CONFIG_TOK_WHITESPACE: i64 = 5
CONFIG_EXPECT_OPEN_BRACE: u64 = 0
CONFIG_EXPECT_KEY: u64 = 1
CONFIG_EXPECT_VAL_OR_OBJ: u64 = 2
CONFIG_EXPECT_STRING_VAL: u64 = 3
CONFIG_EXPECT_STRING_ESCAPE: u64 = 4
CONFIG_EXPECT_COMMA_OR_CLOSE: u64 = 5
CONFIG_EXPECT_COMMA_OR_KEY: u64 = 6
CONFIG_EXPECT_COMMA_OR_KEY_OR_CLOSE: u64 = 7
```

```text
pub struct ConfigContext {
    pub op: u8,                // CONFIG_OP_READ / CONFIG_OP_WRITE
    pub success: bool,
    pub src: Vec<u8>,          // READ: the text load_serial read
    pub pos: u64,              // READ: cursor into src
    pub out: Vec<u8>,          // WRITE: the text structure() produced
    pub rd_len: u64,           // tokenizer: bytes in rd_buf being accumulated
    pub rd_tok_len: u64,       // tokenizer: bytes of the finished token
    pub rd_mode: u64,          // CONFIG_EXPECT_*
    pub pending: u8,           // tokenizer: pushed-back byte, 0 = none
    pub rd_buf: [u8; 128],     // CONFIG_MAX_TOKEN_LEN
    pub keys: [str; 8],        // _keys[CONFIG_MAX_DEPTH][CONFIG_MAX_KEYLEN]
    pub first: bool,           // _first
    pub depth: i64,            // _depth
}

pub fn ConfigContext.new_read(move src: Vec<u8>) -> ConfigContext
pub fn ConfigContext.new_write() -> ConfigContext
pub fn ConfigContext.op_of(c: ConfigContext) -> u8
pub fn ConfigContext.get_depth(c: ConfigContext) -> i64
pub fn ConfigContext.get_token(c: ConfigContext) -> str
pub fn ConfigContext.key_match(c: ConfigContext, depth: i64, key: str) -> bool
pub fn ConfigContext.set_key(mut c: ConfigContext, depth: u64, key: str)
pub fn ConfigContext.get_key(c: ConfigContext, depth: i64) -> str
pub fn ConfigContext.read_next(mut c: ConfigContext) -> i64

pub fn ConfigContext.def_blob(mut c: ConfigContext, key: str, mut value: [u8])
pub fn ConfigContext.def_str(mut c: ConfigContext, key: str, mut value: [u8])
pub fn ConfigContext.def_str_value(mut c: ConfigContext, key: str, value: str)
pub fn ConfigContext.def_i32(mut c: ConfigContext, key: str, mut value: i32)
pub fn ConfigContext.def_i16(mut c: ConfigContext, key: str, mut value: i16)
pub fn ConfigContext.def_i8(mut c: ConfigContext, key: str, mut value: i8)
pub fn ConfigContext.def_u32(mut c: ConfigContext, key: str, mut value: u32)
pub fn ConfigContext.def_u16(mut c: ConfigContext, key: str, mut value: u16)
pub fn ConfigContext.def_u8(mut c: ConfigContext, key: str, mut value: u8)
pub fn ConfigContext.def_bool(mut c: ConfigContext, key: str, mut value: bool)
pub fn ConfigContext.def_f64(mut c: ConfigContext, key: str, mut value: f64)
pub fn ConfigContext.def_f32(mut c: ConfigContext, key: str, mut value: f32)
pub fn ConfigContext.def_sub<H: ConfigSerializerHooks>(mut c: ConfigContext, key: str, mut sub: H)

pub trait ConfigSerializerHooks {
    fn structure(mut h: Self, mut c: ConfigContext);
    fn is_dirty(h: Self) -> bool;
    fn clear_dirty(mut h: Self);
    fn mark_dirty(mut h: Self);
}

pub struct ConfigSerializer<H: ConfigSerializerHooks> { pub hooks: H }
pub fn ConfigSerializer.new<H: ConfigSerializerHooks>(move hooks: H) -> ConfigSerializer<H>
pub fn ConfigSerializer.save_serial<H: ConfigSerializerHooks, S: Stream>(mut s: ConfigSerializer<H>, mut file: S) -> bool
pub fn ConfigSerializer.load_serial<H: ConfigSerializerHooks, S: Stream>(mut s: ConfigSerializer<H>, mut file: S) -> bool
pub fn ConfigSerializer.is_dirty<H: ConfigSerializerHooks>(s: ConfigSerializer<H>) -> bool
pub fn ConfigSerializer.clear_dirty<H: ConfigSerializerHooks>(mut s: ConfigSerializer<H>)
pub fn ConfigSerializer.mark_dirty<H: ConfigSerializerHooks>(mut s: ConfigSerializer<H>)

pub struct NoFallback {}
pub fn NoFallback.new() -> NoFallback
impl meshblood.core.KeyValueStore for NoFallback

pub struct DynamicConfigSerializer<F: KeyValueStore> { pub config: str, pub fallback: F, pub dirty: bool }
pub fn DynamicConfigSerializer.new<F: KeyValueStore>(move fallback: F) -> DynamicConfigSerializer<F>
pub fn DynamicConfigSerializer.set_by_key_prv<F: KeyValueStore>(mut s: DynamicConfigSerializer<F>, key: str, value: str) -> bool
pub fn DynamicConfigSerializer.get_by_key_prv<F: KeyValueStore>(mut s: DynamicConfigSerializer<F>, key: str, mut value: [u8]) -> bool
impl<F: KeyValueStore> meshblood.core.KeyValueStore for meshblood.core.DynamicConfigSerializer<F>
impl<F: KeyValueStore> meshblood.core.ConfigSerializerHooks for meshblood.core.DynamicConfigSerializer<F>
```

Private helpers: `config_is_whitespace`, `config_is_key_char`, `config_is_value_char`,
`config_find_byte` (strchr), `config_key_prefix_is` (`item[keylen]==':' && memcmp(item,key,
keylen)==0`), `config_atoi` (atoi/atol), `config_float_prefix_len` + `config_atof`
(strtod prefix), `config_write_comma`, `config_push_str/i64/u64/f64/f32`,
`config_write_quoted`.

## Hooks and call flow

- `save_serial`: new WRITE context (`first = true`), emit `{`, `hooks.structure(mut c)`, emit
  `}`, then one `file.write_bytes(c.out.view_of())`; result is `c.success && written ==
  c.out.len()`.
- `load_serial`: read the stream to EOF into a `Vec<u8>`, new READ context, then the upstream
  loop: `TOK_KEY` → `get_token()` + `set_key(sp, key)`; `TOK_VALUE` → `c.depth = 1;
  hooks.structure(mut c)`; `TOK_START_OBJ` → `sp += 1` unless `sp == CONFIG_MAX_DEPTH - 1`
  (then `success = false` and stop); `TOK_END_OBJ` → `sp -= 1` unless `sp == 0` (failure).
  After the loop `sp != 0 || next_tok == TOK_ERROR` fails.
- `def_*`: WRITE branch emits via `config_write_comma` + key + `:` + value; READ branch is
  guarded by `c.key_match(c.depth, key)`.
- `def_sub`: WRITE saves `c.first`, sets it true for the nested `structure()`, restores it and
  emits `}`; READ saves `c.depth`, adds 1, recurses, restores.
- `DynamicConfigSerializer.structure`: WRITE splits `config` on `|` (at most 8 parts), each
  part at its first `:` into `def_str_value(key, value)`; READ calls
  `set_by_key_prv(c.get_key(c.depth), c.get_token())` (upstream's `setByKeyPrv`, so a load does
  not mark dirty).
- `DynamicConfigSerializer` as `KeyValueStore`: `set_by_key` → `set_by_key_prv` + `mark_dirty`;
  `get_by_key` → `get_by_key_prv`.

Numeric parsing: `config_atoi` reproduces atoi/atol (optional sign, decimal digits, stop at
the first non-digit, 0 when nothing parses — "true"→0, "-6.123"→-6), saturating at
±i64.MAX. It is a hand-written prefix scan rather than `std.bytes.parse_i64` (the std prefix
parser, which fails `Overflow` where C's atoi/atol is undefined and a saturating result was
wanted). `config_atof` takes the longest prefix matching C's decimal float syntax and parses
it with **`std.num.parse_f64`** (correctly rounded, ties to even; `?? 0.0` when empty).
Float/double printing uses **`std.text.push_f64_ties_even` / `std.text.push_f32_ties_even`**
with the literal digit counts 6 and 4 (`requires decimals <= 18` discharged by the literal),
integers use **`std.text.push_i64` / `std.text.push_u64`**. Hex blobs use the existing
`meshblood.core.to_hex` / `from_hex` (slice 1). String building uses `std.text.push` /
`std.Vec.push_bytes`; `get_token`/`set_key` push bytes through `std.text.push_byte` with
`& 127u8` to discharge its `requires b < 128` (the `utils.blood` `to_hex` pattern).

## Deviations (also for the parity ledger)

1. **No inheritance.** `structure` is a trait method (`ConfigSerializerHooks`);
   `ConfigSerializer<H>` is the base object holding the hook value; `_dirty` is a
   `pub dirty: bool` field on every hook struct, reached through the trait's
   `is_dirty`/`clear_dirty`/`mark_dirty` (upstream's virtuals with a default body, and the
   protected `markDirty`). `isDirty` can still differ per subclass because the hook supplies
   it.
2. **Buffered writes.** `save_serial` builds the text in `ConfigContext.out` and writes it in
   one `write_bytes` call. The bytes are identical to upstream's stream of `print` calls; on a
   short write upstream leaves a prefix in the stream and sets `context.success = false` when
   its closing `}` print does not return 1, while this returns false when the stream accepted
   fewer bytes than the text. (`success` can only go false on the write check here.)
3. **Buffered reads.** `load_serial` reads the stream to EOF into `src` before parsing;
   upstream reads one byte per token and stops at the first error. Same parse result; the
   stream is always consumed to its end. A `read_bytes` returning 0 ends the read, like
   upstream's `available() == 0` test.
4. **`def_str` takes only the destination slice.** Its length plays upstream's `max_len`
   (upstream callers pass `sizeof(name)`). Read keeps `len - 1` bytes plus a NUL at `len - 1`
   (shorter tokens NUL-padded), NUL-terminated exactly as `strncpy` + `value[max_len-1] = 0`.
   A zero-length destination is accepted and writes nothing (upstream would write
   `value[max_len - 1]`).
5. **Overload names.** `def` overloads become `def_str` (char*), `def_blob` (void* + len),
   `def_i32/i16/i8/u32/u16/u8`, `def_bool`, `def_f32/f64`, `def_sub`. `def(key, void*, len)`
   uses the value slice length as `len`.
6. **`def_str_value`** is the WRITE branch of the string overload for an already-text value,
   needed by `DynamicConfigSerializer.structure` (upstream passes `eq + 1` with `max_len =
   MAX_DYNAMIC_CONFG/2`, which only the read side would use). A READ context ignores it.
7. **Tokenizer token length.** Upstream leaves the finished token NUL-terminated in `rd_buf`
   and zeroes `rd_len`; Blood records the length in `rd_tok_len` because a NUL-terminated
   `rd_buf` is a C-string trick (an embedded NUL would also terminate upstream's token).
   `get_token` returns an owned `str`, masking bytes >= 0x80 to 7 bits: a quoted string may
   hold any byte upstream, a `str` cannot. Keys and numeric tokens are ASCII by construction;
   `.byte()` access is used wherever raw bytes matter (`def_str`, hex decode).
8. **`key_match`/`set_key`/`get_key` bounds.** A depth outside `0..CONFIG_MAX_DEPTH` is false /
   ignored / `""`; upstream indexes `_keys[depth]` unchecked. A key longer than
   `CONFIG_MAX_KEYLEN - 1` passed to `set_key` by hand is truncated; the tokenizer already
   refuses a 16th key byte (`TOK_ERROR`), as upstream.
9. **atoi/atol/atof.** Same accepted syntax and stop-at-first-non-digit rule, but overflow
   saturates at ±i64.MAX (one short of i64.MIN in the negative direction) where C leaves it
   undefined. `atof` recognises decimal syntax only: hexadecimal floats, `inf` and `nan` give
   0.0 (a bare token cannot carry `x`, and `inf`/`nan` are not special-cased). A float token is
   parsed as `f64` and narrowed for `f32`, as `(float) atof(...)` does.
10. **Integer narrowing** on read uses `.to_i32()`/`.to_i16()`/`.to_i8()`/`.to_u32()`/`.to_u16()`/
    `.to_u8()`, which wrap: C's assignment of `atol`/`atoi` to these types on two's complement.
11. **Float formatting** uses ties-to-even rounding (`%.*f` as glibc/newlib printf do).
    Upstream's embedded `Print::print(double, int)` implementations vary (some use `dtostrf`).
12. **`_first`/`_depth` live on the per-call `ConfigContext`** instead of the serializer object;
    `def_sub` saves and restores them around the nested call, which is observationally the same
    as upstream's per-object fields. They are public because Blood has no `protected`.
13. **`DynamicConfigSerializer`.** Multiple inheritance becomes two trait impls on one type;
    `KeyValueStore* fallback = NULL` becomes a value parameter `F: KeyValueStore` with
    `NoFallback` (the empty store) as the default argument's stand-in. `_config[128]` becomes a
    `str` bounded by the same test: the new text is accepted when
    `len(new_config) + len(key) + len(value) + 2 < MAX_DYNAMIC_CONFG - 1` (<= 126 bytes).
    `get_by_key_prv` treats `value.len()` as the buffer size and keeps the last byte for the
    NUL (upstream's `strncpy(value, src, max_len); value[max_len] = 0` writes one past
    `max_len`, assuming a buffer of `max_len + 1`; this matches the `KeyValueStore` contract in
    `storage.blood`). Upstream's TODO (no escaping of `:` or `|` in keys/values) is kept.
    Parsing a part uses `config_key_prefix_is(item, key)` (upstream's
    `item[keylen] == ':' && memcmp(...)`, length-checked).

## Tests — `tests/unit/config_serializer_tests.blood`

Hook structs: `CfgTestStruct` (age i32, flags u8, name [u8; 16] = upstream `TestStruct`),
`CfgInner` (empty = upstream `TestNested::Inner`), `CfgNested` (age, name, inner =
upstream `TestNested`), `CfgWide` (f32, f64, bool, [u8;3] blob, i8, i16, u16, u32 — extra).
Each carries `dirty: bool`. Read side and write side both use
`meshblood.core.MemoryStream` (`input` fed by `cfg_reader`, `output` checked byte-for-byte by
`cfg_out_is`).

Upstream `TEST` → Blood `test "config_serializer: …"` (all 15):

| Upstream | Blood test name |
| --- | --- |
| `ConfigSerializer.SaveSerial_Basic` | `save_serial basic` |
| `ConfigSerializer.SaveSerial_EscChars` | `save_serial escapes quote and newline in a string` |
| `ConfigSerializer.LoadSerial_Basic` | `load_serial basic` |
| `ConfigSerializer.LoadSerial_HandleWhitespace` | `load_serial handles whitespace` |
| `ConfigSerializer.LoadSerial_EscChars` | `load_serial decodes escaped characters` |
| `ConfigSerializer.LoadSerial_UnmatchedBraces` | `load_serial unmatched braces fail` |
| `ConfigSerializer.LoadSerial_MissingCommas` | `load_serial missing commas fail` |
| `ConfigSerializer.LoadSerial_IgnoreUnknowns` | `load_serial ignores unknown keys` |
| `ConfigSerializer.LoadSerial_EmptyObject` | `load_serial reads properties after an empty object` |
| `ConfigSerializer.LoadSerial_EmptyObjectWithWhitespace` | `load_serial reads properties after an empty object with whitespace` |
| `DynamicConfigSerializer.GetSet_Basic` | `dynamic get and set basic` |
| `DynamicConfigSerializer.Set_Replaces` | `dynamic set replaces an existing key` |
| `DynamicConfigSerializer.GetUnknown_Fail` | `dynamic get of an unknown key fails` |
| `DynamicConfigSerializer.SaveCustom_Basic` | `dynamic save_serial writes quoted values` |
| `DynamicConfigSerializer.LoadCustom_Basic` | `dynamic load_serial stores the parsed values` |

Extra cases (not upstream):

| Blood test name | Covers |
| --- | --- |
| `save_serial writes every other def overload` | exact text for f32 (`-6.1230`), f64 (`12.123456`), bool, uppercase hex blob, i8/i16/u16/u32 |
| `load_serial reads back and re-serialises the same text` | parsing those fields and re-saving the identical text |
| `save_serial writes a nested empty object` | `{age:56,inner:{},name:"Scott"}` from `def_sub` |
| `dirty flag marks and clears on the hooks value` | `is_dirty`/`mark_dirty`/`clear_dirty`; `DynamicConfigSerializer.set_by_key` marks dirty and `load_serial` does not |

Test constants are upstream's: `age`/`flags` 56, name "Scott", escaped name `"Scott"` plus a
newline, dynamic values "11"/"Scott"/"333"/"56".

## Not expressible / deferred

- `protected` visibility: the tokenizer, `ConfigContext` fields and the constants are `pub`.
- `enum OP` as a typed enum: `ConfigContext.op` is a `u8` with `CONFIG_OP_*` constants (the
  repo's constant convention).
- `char rd_buf[...]` C-string semantics: replaced by `rd_len`/`rd_tok_len` byte lengths (see
  deviation 7); an embedded NUL inside a quoted string is now representable in the token
  buffer, though `get_token` still returns the whole token and `def_str` copies all of it.
- `dynamic_cast`-style fallback overrides: the fallback is a generic type parameter, not a
  pointer to any `KeyValueStore`.
- Nothing in these files needs the network, hardware or platform services; only `Stream`.

#### Slice 14 contract (folded from the worker draft, 2027-01-01; historical worker draft — the code, the controller integration notes below and docs/evidence logs are the verified contract, so the status lines inside this draft are superseded)

# Slice 14 — `src/core/node_prefs.blood` (CommonRadioPrefs, CommonGpsPrefs, CompanionNodePrefs)

Status: M3 slice 14 draft (2027-01-01). Pinned upstream is MeshCore
`0ec908371c9e3e6c9244edff323990cfcf794a88`. This draft fixes the Blood contract for the
companion/node preferences layer so the translation, its tests and the parity ledger agree.
It builds on slice 13 (`src/core/config_serializer.blood`, contract in
`docs/core-translation.md`, "Slice 13 — `src/core/config_serializer.blood`").

## Sources

Upstream at `0ec908371c9e3e6c9244edff323990cfcf794a88`:

- `src/helpers/CommonRadioPrefs.h` (64 lines) — abstract radio accessor interface, derives
  `ConfigSerializer` and `KeyValueStore`.
- `src/helpers/CommonGpsPrefs.h` (34 lines) — abstract GPS accessor interface, derives
  `ConfigSerializer`.
- `src/helpers/CompanionNodePrefs.h` (325 lines) — `NodePrefs` and its nested classes
  `RadioPrefs`, `GPSPrefs`, `RepeatPrefs`, `CompanionPrefs`, `WiFiPrefs`, `UI_Prefs`.
- `test/test_companion_node_prefs/test_companion_node_prefs.cpp` (83 lines) — one `#if 0`
  test (`RxGainSettingsRoundTripIndependently`), no active cases.
- `src/helpers/CommonRadioPrefs.cpp` (248) and `src/helpers/CommonGpsPrefs.cpp` (319) are
  **not** in this slice: they implement `handleCommand`, `setByKey`/`getByKey`, `apply`,
  `applyGuardReference`, `onClockSetManually` and the `SensorManager` setters, which need
  the CLI reply buffers, the radio driver, `SensorManager` and `LocationProvider` (none
  translated yet). See "Deferred".

Files:

- `src/core/node_prefs.blood` — production translation (namespace `meshblood.core`).
- `tests/unit/node_prefs_tests.blood` — 14 tests (13 written for this slice plus the
  disabled upstream rxgain case ported inside the radio accessor test).
- this draft.

## What upstream is

`NodePrefs` is a `ConfigSerializer` persisted to a file. Its `structure()` saves its own
fields `name`, `lat`, `lon` and then `def()`s seven nested `ConfigSerializer` objects:
`radio`, `gps`, `repeat`, `comp`, `custom`, `wifi`, `ui`. Each nested object holds a
`NodePrefs* _parent` and **owns no data**: its `structure()` calls `def("freq", _parent->freq)`
and its accessors read/write the parent's fields. `radio` (`RadioPrefs`) and `gps`
(`GPSPrefs`) implement the abstract interfaces `CommonRadioPrefs` and `CommonGpsPrefs`
(`virtual float getFreq() const`, `virtual void setFreq(float)`, ...), which boards and the
CLI use through a `CommonRadioPrefs*` / `CommonGpsPrefs*`. `RadioPrefs`, `GPSPrefs` and
`CompanionPrefs` are `private` nested classes; `RepeatPrefs`, `custom`, `WiFiPrefs` and
`UI_Prefs` are public members; `custom` is a `DynamicConfigSerializer` constructed with
`&radio` as its `KeyValueStore` fallback. `wifi` and `ui` are inside
`#ifdef ENABLE_WIFI_INTERFACE` / `#ifdef DISPLAY_CLASS`; `fence` and `guard` are inside
`#ifdef GPS_GUARD`.

`NodePrefs` overrides `isDirty()` and `clearDirty()`: the base flag ORs only `radio`,
`gps` and `custom`; `repeat`, `companion`, `wifi` and `ui` are not in the override.
`isRepeatEn()`/`setRepeatEn()` are `repeat.disable_fwd == 0` helpers; `getWifiSSID()`
returns the saved ssid or the compile-time `WIFI_SSID`.

## Wire format

Unchanged from slice 13 (there is no checksum or version): `{name:"",lat:0,lon:0,radio:{...},
gps:{...},repeat:{...},comp:{...},custom:{...},wifi:{...},ui:{...}}`. The text uses
slice 13's rules: `def_str` writes `key:"text"` (NUL-padded read keeps `len - 1` bytes),
`def_blob` writes `key:"HEX"` (uppercase), `def_f32` prints `%.4f`, `def_f64` `%.6f`, a zero
float/double prints `0`, integers print decimal (`-1` for a negative default).

Key order, top level: `name`, `lat`, `lon`, `radio`, `gps`, `repeat`, `comp`, `custom`,
`wifi`, `ui`. `custom:{}` when the dynamic config text is empty.

Default `NodePrefs.new()` text (607 bytes; verify against `save_serial` in the test):

```text
{name:"",lat:0,lon:0,radio:{freq:0,bw:0,sf:0,cr:0,cad:0,int_thr:0,rxgain:0,fem_rxgain:0,fem_txgain:0,tx:0,af:0,rxdelay:0,f_txdelay:0,d_txdelay:0,agc_int:0,hash_mode:0,multi_ack:0},gps:{en:0,int:0,period:0,adv_loc:0,ffix:-1,fence:-1,guard:1},repeat:{disable:1},comp:{auto_max:0,defs_nm:"",defs_key:"00000000000000000000000000000000",pin:0,ble_name:"",buzz_q:0,vibe_q:0,auto_add:0,man_add:0,tel_base:0,tel_loc:0,tel_env:0,tz_offset:0,adc_mult:0},custom:{},wifi:{ssid:"",pwd:"",enabled:1},ui:{show_clock:0,auto_off:15,bl_dly:5,bl_keys:1,bl_msgs:0,max_partial:0,off_blank:0,off_keep_msgs:1,nd_name:1,gps_act:0}}
```

There is no load-time clamp/validation in these headers: a read goes through the tokenizer
limits and each `def_*`, and `def_str` truncates to the member buffer size (see the
"strings truncate" test). The range checks upstream has are in `CommonRadioPrefs.cpp` /
`CommonGpsPrefs.cpp` `handleCommand` bodies (CLI), which are out of this slice.

## Blood shape

Blood has no inheritance, no `protected`, and no pointer to a parent object. The mapping:

| Upstream | Blood |
| --- | --- |
| `class NodePrefs : public ConfigSerializer` with fields `node_name`, `node_lat`, `node_lon` and nested objects | `pub struct NodePrefs` holding its own fields plus the seven nested objects as fields; `impl ConfigSerializerHooks` supplies `structure` and the dirty flag |
| `class RadioPrefs : public CommonRadioPrefs` (which is a `ConfigSerializer`) whose `def(...)` calls reach `_parent->freq` | `pub struct RadioPrefs` holds the radio fields (`freq`, `bw`, `sf`, ...) itself; `impl ConfigSerializerHooks for RadioPrefs` is its `structure()`; `impl CommonRadioPrefs for RadioPrefs` is the accessor interface. NodePrefs holds `radio: RadioPrefs` and `def_sub`s it under `"radio"` |
| `class GPSPrefs : public CommonGpsPrefs` | `pub struct GpsPrefs` holding the gps/advert fields; `ConfigSerializerHooks` + `CommonGpsPrefs` impls |
| `class RepeatPrefs : public ConfigSerializer`, `class CompanionPrefs : public ConfigSerializer`, `class WiFiPrefs : public ConfigSerializer`, `class UI_Prefs : public ConfigSerializer` | `pub struct RepeatPrefs`, `CompanionPrefs`, `WifiPrefs`, `UiPrefs`, each with a `ConfigSerializerHooks` impl |
| `DynamicConfigSerializer custom` (built with `custom(&radio)`) | `pub custom: DynamicConfigSerializer<RadioPrefsFallback>` (slice 13's type with a radio fallback, review-1 fix B1), `def_sub`ed under `"custom"`; the radio object is `custom.fallback.values` |
| `CommonRadioPrefs` / `CommonGpsPrefs` (abstract classes) | `pub trait CommonRadioPrefs` / `pub trait CommonGpsPrefs`; `RadioPrefs` / `GpsPrefs` implement them |
| `private` nested classes | public structs (Blood has no `protected`/`private` nested types) |
| `_dirty` in `ConfigSerializer` | `pub dirty: bool` on each prefs struct; `structure` + `is_dirty`/`clear_dirty`/`mark_dirty` in its hook impl |
| `NodePrefs::isDirty()` / `clearDirty()` overrides | `ConfigSerializerHooks` for `NodePrefs`: `is_dirty` is `dirty \|\| radio.dirty \|\| gps.dirty \|\| custom.dirty`; `clear_dirty` clears those four |
| `getRadioPrefs()` / `getGpsPrefs()` / `getCustom()` returning base pointers | not translated: the fields `NodePrefs.radio`, `.gps`, `.custom` are public and the traits give the interface methods (`p.radio.set_freq(...)`, `p.gps.get_gps_period()`, `p.custom.set_by_key(...)`) |
| `getWifiSSID()` | `WifiPrefs.get_wifi_ssid(w)` and the forwarder `NodePrefs.get_wifi_ssid(p)` |

A hook is written the slice 13 way; the nested objects are `def_sub` calls:

```blood
impl meshblood.core.ConfigSerializerHooks for NodePrefs {
    fn structure(mut h: Self, mut c: ConfigContext) {
        c.def_str("name", mut h.node_name)     // [u8; 32]
        c.def_f64("lat", mut h.node_lat)
        c.def_f64("lon", mut h.node_lon)
        c.def_sub("radio", mut h.radio)
        c.def_sub("gps", mut h.gps)
        c.def_sub("repeat", mut h.repeat)
        c.def_sub("comp", mut h.companion)
        c.def_sub("custom", mut h.custom)
        c.def_sub("wifi", mut h.wifi)
        c.def_sub("ui", mut h.ui)
    }
    ...
}
```

A prefs struct is saved/loaded through the slice 13 wrapper:
`let s: ConfigSerializer<NodePrefs> = ConfigSerializer.new(NodePrefs.new())`, then
`ConfigSerializer.save_serial(mut s, mut stream)` / `.load_serial(mut s, mut stream)` and
`s.hooks` is the `NodePrefs`.

## Constants

Upstream `#define`s of `CompanionNodePrefs.h`:

| Blood const | Value | Upstream |
| --- | --- | --- |
| `TELEM_MODE_DENY` | 0 | `TELEM_MODE_DENY` |
| `TELEM_MODE_ALLOW_FLAGS` | 1 | `TELEM_MODE_ALLOW_FLAGS` (use contact.flags) |
| `TELEM_MODE_ALLOW_ALL` | 2 | `TELEM_MODE_ALLOW_ALL` |
| `ADVERT_LOC_NONE` | 0 | `ADVERT_LOC_NONE` |
| `ADVERT_LOC_SHARE` | 1 | `ADVERT_LOC_SHARE` |

Member buffer sizes (upstream `sizeof`; used by the truncation test):

| Blood const | Value | Upstream member |
| --- | --- | --- |
| `NODE_NAME_MAX` | 32 | `char node_name[32]` |
| `SCOPE_NAME_MAX` | 31 | `char default_scope_name[31]` |
| `SCOPE_KEY_MAX` | 16 | `uint8_t default_scope_key[16]` |
| `BLE_NAME_MAX` | 32 | `char ble_name[32]` |
| `WIFI_SSID_MAX` | 33 | `char wifi_ssid[33]` |
| `WIFI_PWD_MAX` | 64 | `char wifi_pwd[64]` |

Build-flag defaults fixed by this translation (Blood has no preprocessor; these stand for
the `#ifndef` defaults of the header and for "flag not defined"):

| Blood const | Value | Upstream |
| --- | --- | --- |
| `NODE_PREFS_UI_SHOW_CLOCK` | 0 | `#ifndef UI_SHOW_CLOCK` default 0 |
| `NODE_PREFS_AUTO_OFF_MILLIS` | 15000 | `#ifndef AUTO_OFF_MILLIS` default 15000 (→ 15 s) |
| `NODE_PREFS_EINK_MAX_PARTIAL_REFRESH` | 0 | `#ifndef EINK_MAX_PARTIAL_REFRESH` default 0 |
| `NODE_PREFS_UI_BACKLIGHT_ON_KEYS` | 1 | `#else` of `#if defined(BACKLIGHT_BTN)` |
| `NODE_PREFS_UI_AUTO_OFF_BLANK` | 0 | `#else` of `#ifdef UI_SCREENOFF_BLANK` |
| `NODE_PREFS_UI_GPS_ACTION` | 0 | `#else` of `#ifdef PIN_GPS_SWITCH` |

## Structs and fields (name, type, default, serialised key)

`dirty: bool` (default `false`) is upstream's `ConfigSerializer::_dirty` member of that
object; it has no key. Wire keys are listed in `structure()` order. Every default is
upstream's in-class initialiser or constructor value.

### `RadioPrefs` — 18 fields, 17 keys, `@derive(Copy)` (36 bytes, C layout)

| Field | Type | Default | Key |
| --- | --- | --- | --- |
| `freq` | `f32` | 0 | `freq` |
| `bw` | `f32` | 0 | `bw` |
| `sf` | `u8` | 0 | `sf` |
| `cr` | `u8` | 0 | `cr` |
| `cad_enabled` | `u8` | 0 | `cad` |
| `interference_threshold` | `u8` | 0 | `int_thr` |
| `rx_boosted_gain` | `u8` | 0 | `rxgain` |
| `radio_fem_rxgain` | `u8` | 0 | `fem_rxgain` |
| `radio_fem_txgain` | `u8` | 0 | `fem_txgain` |
| `tx_power_dbm` | `i8` | 0 | `tx` |
| `airtime_factor` | `f32` | 0 | `af` |
| `rx_delay_base` | `f32` | 0 | `rxdelay` |
| `tx_delay_factor` | `f32` | 0 | `f_txdelay` |
| `direct_tx_delay_factor` | `f32` | 0 | `d_txdelay` |
| `agc_reset_interval` | `u8` | 0 | `agc_int` (secs / 4) |
| `path_hash_mode` | `u8` | 0 | `hash_mode` |
| `multi_acks` | `u8` | 0 | `multi_ack` |
| `dirty` | `bool` | false | — |

`def` types: `def_f32` (freq, bw, af, rxdelay, f_txdelay, d_txdelay), `def_u8` (sf, cr, cad,
int_thr, rxgain, fem_rxgain, fem_txgain, agc_int, hash_mode, multi_ack), `def_i8` (tx).

### `GpsPrefs` — 8 fields, 7 keys, `@derive(Copy)` (28 bytes, C layout)

| Field | Type | Default | Key |
| --- | --- | --- | --- |
| `gps_enabled` | `u8` | 0 | `en` |
| `gps_interval` | `u32` | 0 | `int` |
| `gps_period` | `u32` | 0 | `period` |
| `advert_loc_policy` | `u8` | 0 | `adv_loc` |
| `gps_first_fix` | `i32` | -1 | `ffix` |
| `gps_fence` | `i32` | -1 | `fence` |
| `gps_guard` | `u8` | 1 | `guard` |
| `dirty` | `bool` | false | — |

`def` types: `def_u8` (en, adv_loc, guard), `def_u32` (int, period), `def_i32` (ffix,
fence). `advert_loc_policy` lives here because upstream serialises it in the `gps` object.

### `RepeatPrefs` — 2 fields, 1 key, `@derive(Copy)` (2 bytes)

| Field | Type | Default | Key |
| --- | --- | --- | --- |
| `disable_fwd` | `u8` | 1 | `disable` |
| `dirty` | `bool` | false | — |

Upstream's commented-out `f_max`, `f_max_uns`, `f_max_adv`, `loop_detect` defs are not
translated (commented out upstream).

### `CompanionPrefs` — 15 fields, 14 keys, no `@derive(Copy)` (~104 bytes)

| Field | Type | Default | Key |
| --- | --- | --- | --- |
| `autoadd_max_hops` | `u8` | 0 | `auto_max` |
| `default_scope_name` | `[u8; 31]` | zeroed | `defs_nm` (`def_str`, max 30 chars) |
| `default_scope_key` | `[u8; 16]` | zeroed | `defs_key` (`def_blob`, 32 hex chars) |
| `ble_pin` | `u32` | 0 | `pin` |
| `ble_name` | `[u8; 32]` | zeroed | `ble_name` (`def_str`, max 31 chars) |
| `buzzer_quiet` | `u8` | 0 | `buzz_q` |
| `vibe_quiet` | `u8` | 0 | `vibe_q` |
| `autoadd_config` | `u8` | 0 | `auto_add` |
| `manual_add_contacts` | `u8` | 0 | `man_add` |
| `telemetry_mode_base` | `u8` | 0 | `tel_base` |
| `telemetry_mode_loc` | `u8` | 0 | `tel_loc` |
| `telemetry_mode_env` | `u8` | 0 | `tel_env` |
| `tz_offset` | `f32` | 0 | `tz_offset` |
| `adc_multiplier` | `f32` | 0 | `adc_mult` |
| `dirty` | `bool` | false | — |

### `WifiPrefs` — 4 fields, 3 keys, no `@derive(Copy)` (~99 bytes)

| Field | Type | Default | Key |
| --- | --- | --- | --- |
| `wifi_ssid` | `[u8; 33]` | zeroed | `ssid` (`def_str`, max 32 chars) |
| `wifi_pwd` | `[u8; 64]` | zeroed | `pwd` (`def_str`, max 63 chars) |
| `wifi_enabled` | `u8` | 1 | `enabled` |
| `dirty` | `bool` | false | — |

### `UiPrefs` — 11 fields, 10 keys, `@derive(Copy)` (20 bytes, C layout)

| Field | Type | Default | Key |
| --- | --- | --- | --- |
| `ui_show_clock` | `u8` | 0 | `show_clock` |
| `ui_auto_off_delay` | `u32` | 15 | `auto_off` |
| `ui_backlight_delay` | `i32` | 5 | `bl_dly` |
| `ui_backlight_on_keys` | `u8` | 1 | `bl_keys` |
| `ui_backlight_on_msgs` | `u8` | 0 | `bl_msgs` |
| `ui_auto_off_blank` | `u8` | 0 | `off_blank` |
| `ui_auto_off_keep_msgs` | `u8` | 1 | `off_keep_msgs` |
| `ui_max_partial` | `u8` | 0 | `max_partial` |
| `ui_nd_name` | `u8` | 1 | `nd_name` |
| `ui_gps_action` | `u8` | 0 | `gps_act` |
| `dirty` | `bool` | false | — |

`max_partial` is serialised between `bl_msgs` and `off_blank` (upstream order), not at the
end of the field list.

### `NodePrefs` — 12 fields, 10 keys (3 own + 7 sub-objects), no `@derive(Copy)` (~376 bytes)

| Field | Type | Default | Key |
| --- | --- | --- | --- |
| `node_name` | `[u8; 32]` | zeroed | `name` (`def_str`, max 31 chars) |
| `node_lat` | `f64` | 0 | `lat` |
| `node_lon` | `f64` | 0 | `lon` |
| `radio` | `RadioPrefs` | `RadioPrefs.new()` | `radio` (`def_sub`) |
| `gps` | `GpsPrefs` | `GpsPrefs.new()` | `gps` (`def_sub`) |
| `repeat` | `RepeatPrefs` | `RepeatPrefs.new()` | `repeat` (`def_sub`) |
| `companion` | `CompanionPrefs` | `CompanionPrefs.new()` | `comp` (`def_sub`) |
| `custom` | `DynamicConfigSerializer<RadioPrefsFallback>` | `DynamicConfigSerializer.new(RadioPrefsFallback.new())` | `custom` (`def_sub`); the fallback holds the `radio` object |
| `wifi` | `WifiPrefs` | `WifiPrefs.new()` | `wifi` (`def_sub`) |
| `ui` | `UiPrefs` | `UiPrefs.new()` | `ui` (`def_sub`) |
| `client_repeat` | `u8` | 0 | — (upstream `_client_repeat`, DEPRECATED, not serialised) |
| `dirty` | `bool` | false | — |

The upstream fields `freq`, `bw`, `sf`, `cr`, `multi_acks`, `bw`, `tx_power_dbm`,
`airtime_factor`, `rx_delay_base`, `tx_delay_factor`, `direct_tx_delay_factor`,
`cad_enabled`, `interference_threshold`, `agc_reset_interval`, `rx_boosted_gain`,
`radio_fem_rxgain`, `radio_fem_txgain`, `path_hash_mode` are `RadioPrefs` fields;
`advert_loc_policy`, `gps_enabled`, `gps_interval`, `gps_period`, `gps_fence`,
`gps_first_fix`, `gps_guard` are `GpsPrefs` fields; `autoadd_max_hops`,
`default_scope_name`, `default_scope_key`, `ble_pin`, `ble_name`, `buzzer_quiet`,
`vibe_quiet`, `autoadd_config`, `manual_add_contacts`, `telemetry_mode_base`,
`telemetry_mode_loc`, `telemetry_mode_env`, `tz_offset`, `adc_multiplier` are
`CompanionPrefs` fields; `wifi_ssid`, `wifi_pwd`, `wifi_enabled` are `WifiPrefs` fields;
`ui_*` are `UiPrefs` fields. Each name is upstream's name (except `_client_repeat`).

## Function signatures (exact)

```text
pub fn GuardReference.new(lat: f64, lon: f64) -> GuardReference
@derive(Copy) pub struct GuardReference { pub lat: f64, pub lon: f64 }

pub trait CommonRadioPrefs {
    fn get_freq(h: Self) -> f32;                    fn set_freq(mut h: Self, f: f32);
    fn get_bandwidth(h: Self) -> f32;               fn set_bandwidth(mut h: Self, bw: f32);
    fn get_spread_factor(h: Self) -> u8;            fn set_spread_factor(mut h: Self, sf: u8);
    fn get_coding_rate(h: Self) -> u8;              fn set_coding_rate(mut h: Self, cr: u8);
    fn get_airtime_factor(h: Self) -> f32;          fn set_airtime_factor(mut h: Self, af: f32);
    fn is_cad_enabled(h: Self) -> bool;             fn set_cad_enabled(mut h: Self, en: bool);
    fn get_int_thresh(h: Self) -> u8;               fn set_int_thresh(mut h: Self, t: u8);
    fn get_rx_gain(h: Self) -> u8;                  fn set_rx_gain(mut h: Self, g: u8);
    fn get_tx_power(h: Self) -> i8;                 fn set_tx_power(mut h: Self, dbm: i8);
    fn get_rx_delay(h: Self) -> f32;                fn set_rx_delay(mut h: Self, d: f32);
    fn get_agc_reset_int(h: Self) -> u16;           fn set_agc_reset_int(mut h: Self, secs: u16);
    fn get_hash_mode(h: Self) -> u8;                fn set_hash_mode(mut h: Self, m: u8);
    fn get_multi_acks(h: Self) -> u8;               fn set_multi_acks(mut h: Self, m: u8);
    fn get_flood_tx_delay(h: Self) -> f32;          fn set_flood_tx_delay(mut h: Self, d: f32);
    fn get_direct_tx_delay(h: Self) -> f32;         fn set_direct_tx_delay(mut h: Self, d: f32);
    fn get_fem_rx_gain(h: Self) -> u8;              fn set_fem_rx_gain(mut h: Self, g: u8);
    fn get_fem_tx_gain(h: Self) -> u8;              fn set_fem_tx_gain(mut h: Self, g: u8);
}

pub trait CommonGpsPrefs {
    fn is_gps_enabled(h: Self) -> bool;             fn set_gps_enabled(mut h: Self, enabled: bool);
    fn get_gps_period(h: Self) -> u32;              fn set_gps_period(mut h: Self, seconds: u32);
    fn get_first_fix_timeout(h: Self) -> Option<u32>;
    fn set_first_fix_timeout(mut h: Self, seconds: u32);
    fn get_guard_reference(h: Self) -> Option<GuardReference>;
    fn get_guard_fence(h: Self) -> Option<u32>;
    fn set_guard_fence(mut h: Self, metres: u32);
    fn get_guard_enabled(h: Self) -> Option<bool>;
    fn set_guard_enabled(mut h: Self, enabled: bool);
}

pub fn RadioPrefs.new() -> RadioPrefs
pub fn GpsPrefs.new() -> GpsPrefs
pub fn RepeatPrefs.new() -> RepeatPrefs
pub fn CompanionPrefs.new() -> CompanionPrefs
pub fn WifiPrefs.new() -> WifiPrefs
pub fn UiPrefs.new() -> UiPrefs
pub fn NodePrefs.new() -> NodePrefs

impl meshblood.core.ConfigSerializerHooks for RadioPrefs
impl meshblood.core.ConfigSerializerHooks for GpsPrefs
impl meshblood.core.ConfigSerializerHooks for RepeatPrefs
impl meshblood.core.ConfigSerializerHooks for CompanionPrefs
impl meshblood.core.ConfigSerializerHooks for WifiPrefs
impl meshblood.core.ConfigSerializerHooks for UiPrefs
impl meshblood.core.ConfigSerializerHooks for NodePrefs
impl meshblood.core.CommonRadioPrefs for RadioPrefs
impl meshblood.core.CommonGpsPrefs for GpsPrefs

pub fn WifiPrefs.get_wifi_ssid(w: WifiPrefs) -> str
pub fn NodePrefs.get_wifi_ssid(p: NodePrefs) -> str
pub fn NodePrefs.is_repeat_en(p: NodePrefs) -> bool
pub fn NodePrefs.set_repeat_en(mut p: NodePrefs, en: bool)

priv fn np_cstr(buf: [u8]) -> str          // NUL-terminated member buffer -> str
```

`get_wifi_ssid` returns the saved ssid or `""` (the compile-time `WIFI_SSID` default; no
build flag overrides it here).

## Hooks and call flow

- Each `ConfigSerializerHooks` impl's `structure` issues one `def_*` per key in upstream
  order (tables above); `def_sub` emits `key:{...}` and on a read recurses at depth + 1
  only when the key at depth matches. `is_dirty`/`clear_dirty`/`mark_dirty` are the base
  `_dirty` flag, except `NodePrefs`:
  - `NodePrefs::is_dirty`: `h.dirty || h.radio.dirty || h.gps.dirty || h.custom.dirty`
    (upstream's override; `repeat`, `companion`, `wifi`, `ui` are deliberately absent).
  - `NodePrefs::clear_dirty`: clears `h.dirty`, `h.radio.dirty`, `h.gps.dirty`,
    `h.custom.dirty` (upstream's override; `repeat.dirty` is left set).
  - `NodePrefs::mark_dirty`: sets `h.dirty` only (upstream's protected base `markDirty`).
- `RadioPrefs`/`GpsPrefs` accessors write the struct's own field and set its `dirty`; the
  getters read the field (`get_agc_reset_int` returns `agc_reset_interval * 4`,
  `set_agc_reset_int` stores `secs / 4`). `get_first_fix_timeout` / `get_guard_fence`
  answer `Option.None` for a negative saved value; `get_guard_enabled` answers
  `Option.Some(gps_guard != 0)`; `get_guard_reference` answers `Option.None` (upstream
  `GPSPrefs` does not override the base's `return false`).
- `set_repeat_en` assigns `repeat.disable_fwd` only (no dirty flag); `is_repeat_en` is
  `disable_fwd == 0`.
- `NodePrefs.new()` / `RadioPrefs.new()` / ... build upstream's defaults; `custom` is an
  empty `DynamicConfigSerializer<RadioPrefsFallback>` (`config ""`, `dirty false`, fallback radio at defaults).

## Deviations (also for the parity ledger)

1. **No inheritance; fields move into the nested struct.** Blood has no parent pointer, so
   the fields upstream keeps on `NodePrefs` and reaches as `_parent->field` are fields of
   the nested struct that serialises them (`p.freq` → `p.radio.freq`, `p.gps_period` →
   `p.gps.gps_period`, `p.ble_name` → `p.companion.ble_name`, `p.ui_show_clock` →
   `p.ui.ui_show_clock`, ...). `NodePrefs` itself holds only `node_name`, `node_lat`,
   `node_lon`, the seven sub-objects and `client_repeat`. Keys, order, types, defaults and
   the wire text are unchanged.
2. **Interfaces are traits; multiple inheritance is two trait impls.** `CommonRadioPrefs`
   and `CommonGpsPrefs` carry the pure-virtual accessors (upstream's default-bodied
   `CommonGpsPrefs` virtuals are implemented in `GpsPrefs` with the same answers, since a
   Blood trait has no default bodies). `RadioPrefs` implements `ConfigSerializerHooks` and
   `CommonRadioPrefs`; `GpsPrefs` implements `ConfigSerializerHooks` and `CommonGpsPrefs`
   (the slice 13 `DynamicConfigSerializer` shape). The non-virtual methods declared in the
   two headers (`handleCommand`, `setByKey`, `getByKey`, `setGpsEnabled(sensors, ...)`,
   `setGpsPeriod(sensors, ...)`, `apply`, `applyGuardReference`, `onClockSetManually`) are
   defined in the `.cpp` files and are deferred (item 9).
3. **Out-parameters become `Option`.** Blood has no reference out-parameters on a trait
   (a `mut` scalar would also carry a value, but `Option` expresses upstream's
   bool-return-plus-out-param "is it set" pair directly). `bool getFirstFixTimeout(uint32_t&)` →
   `get_first_fix_timeout() -> Option<u32>`; `bool getGuardFence(uint32_t&)` →
   `Option<u32>`; `bool getGuardEnabled(bool&)` → `Option<bool>`; `bool
   getGuardReference(double&, double&)` → `Option<GuardReference>` (a small `@derive(Copy)`
   struct). `None` is upstream's `false` ("not set").
4. **`getRadioPrefs()` / `getGpsPrefs()` / `getCustom()` are not translated.** A Blood
   function cannot return a reference to a field, so the fields `NodePrefs.radio`, `.gps`,
   `.custom` are public and callers use the trait methods or the field directly
   (`p.radio.set_freq(...)`, `p.gps.is_gps_enabled()`, `p.custom.set_by_key(...)`).
5. **`custom`'s fallback is the radio, held inside the fallback (review-1 fix B1).**
   Upstream builds `custom(&radio)`, so `custom.setByKey("fem_rxgain" | "fem_txgain", ...)`
   routes to the radio prefs and `getByKey` reads them; `custom.structure()` still only
   serialises its own `|`-separated text. Blood has no interior pointers, so `NodePrefs`
   does not hold a second `radio` field: the radio IS `custom.fallback.values`
   (`RadioPrefsFallback { values: RadioPrefs }` implements both `ConfigSerializerHooks`,
   delegating to `values`, and `KeyValueStore` via `common_radio_set_by_key` /
   `common_radio_get_by_key`). `NodePrefs.structure` writes `radio` from
   `h.custom.fallback` and `custom` from `h.custom`; `is_dirty`/`clear_dirty` use
   `custom.fallback.values.dirty`. Callers reach the radio through
   `NodePrefs.get_radio()` (copy) / `NodePrefs.set_radio()` or the
   `custom.fallback.values.*` paths. Loading a legacy `custom:{fem_rxgain:...}` text updates
   the radio and the key is not kept in the custom text on re-save (two tests).
6. **Build flags are fixed, conditionals always present.** Blood has no preprocessor:
   `wifi` (`ENABLE_WIFI_INTERFACE`) and `ui` (`DISPLAY_CLASS`) are always fields and always
   serialised, and `fence` / `guard` (`GPS_GUARD`) are always written. Defaults are the
   header's `#ifndef` values and the "flag not defined" branches: `show_clock` 0,
   `auto_off` 15 (`AUTO_OFF_MILLIS` 15000 / 1000), `bl_dly` 5, `bl_keys` 1 (no
   `BACKLIGHT_BTN`), `bl_msgs` 0, `max_partial` 0, `off_blank` 0 (no `UI_SCREENOFF_BLANK`),
   `off_keep_msgs` 1, `nd_name` 1, `gps_act` 0 (no `PIN_GPS_SWITCH`); `wifi_enabled` 1;
   `gps_fence` -1, `gps_guard` 1. A build that upstream would compile without these members
   writes extra keys here; no key is missing.
7. **Character arrays are fully zeroed.** Upstream's constructor sets only `node_name[0]`
   and `default_scope_name[0]` (and `memset`s `default_scope_key`); the rest of the two
   name buffers is left uninitialised until a load or a setter writes it. `NodePrefs.new()`
   zeroes every member buffer (`ble_name` and the wifi buffers are already `= {0}`
   upstream). `NodePrefs.new()` is a fresh default; no uninitialised bytes exist.
8. **`_client_repeat` → `client_repeat`.** A leading-underscore field name is avoided;
   the field keeps upstream's type, default 0 and "not serialised" status.
9. **Deferred (upstream `.cpp`, not in this slice).** `CommonRadioPrefs::handleCommand`,
   `setByKey`, `getByKey` (`fem_rxgain` / `fem_txgain` key/value access, `atoi` parse,
   `markDirty`); `CommonGpsPrefs::setGpsEnabled(sensors, ...)`, `setGpsPeriod(sensors, ...)`,
   `apply`, `applyGuardReference`, `onClockSetManually`, `handleCommand`. They need
   `SensorManager` / `LocationProvider` / `GpsGuard` / the radio driver / CLI reply
   buffers; the CLI bounds checks (`set radio` ranges, `set txdelay 0-2`, `gps firstfix`
   <= 86400, `gps fence` <= 20000000, ...) belong to those slices. No `.h` behaviour is
   lost: the accessors the `.cpp` calls are all here.
10. **`def_str` and the buffer limit.** `defs_nm` uses the 31-byte buffer (max 30 chars),
    `ble_name` 32 (31 chars), `name` 32 (31), `ssid` 33 (32), `pwd` 64 (63) — upstream
    `sizeof` and slice 13's `len - 1` + NUL rule.
11. **`get_wifi_ssid` masks bytes to 7 bits.** It builds a `str` from the NUL-terminated
    member buffer with `std.text.push_byte(b & 127u8)` (that function requires `b < 128`;
    the same treatment `ConfigContext.get_token` gives a token). The stored buffer keeps
    every byte; only the returned text is 7-bit. ASCII ssids are unaffected.
12. **`protected` and `private` are gone.** The structs, traits and `np_cstr` are public
    (only `np_cstr` is `priv`).

## Tests — `tests/unit/node_prefs_tests.blood`

Helpers: `np_bytes_eq`, `np_out_is` (exact bytes), `np_contains` (upstream
`find != npos`), `np_str_is` (NUL-terminated member buffer), `np_reader(text)`,
`np_reader_bytes(src)`, `np_serializer()` (a default `ConfigSerializer<NodePrefs>`), and
`np_sample()` (the full sample config: every key set to a non-default value).

| Blood test name | Covers |
| --- | --- |
| `node_prefs: default values match upstream initialisers` | every field default of all seven structs plus `custom.config == ""` and the dirty flags |
| `node_prefs: save_serial on a default NodePrefs writes the expected text` | the 607-byte default text byte-for-byte (key order, `0` for zero floats, `ffix:-1`, `fence:-1`, `guard:1`, `disable:1`, the 32-zero hex blob, `custom:{}`, ui defaults) |
| `node_prefs: load_serial of a full config sets every field` | `np_sample()` into a default prefs: every plain, nested, string, blob and float field; a load leaves the prefs clean |
| `node_prefs: save -> load -> save is byte-identical` | canonical text of the sample (`lat:51.500000`, `lon:-0.120000`, `freq:869.5000`, `adc_mult:2.7500`, uppercase `defs_key`), reload and re-save equal byte-for-byte |
| `node_prefs: load_serial ignores unknown keys at both depths` | unknown top-level and nested keys are skipped, untouched fields keep defaults |
| `node_prefs: load_serial restores only the nested objects present` | `radio`, `gps`, `ui`, `wifi` sub-objects restore; absent members keep defaults; not dirty |
| `node_prefs: load_serial rejects truncated and unterminated input` | unclosed `radio`, unclosed root, unterminated quoted string |
| `node_prefs: load_serial rejects a malformed token` | `!` inside a bare value and where a key/brace is required |
| `node_prefs: dirty flag ORs radio, gps and custom only` | `repeat.dirty` alone is not dirty; radio/gps/custom are; `clear_dirty` clears base+radio+gps+custom and leaves `repeat.dirty`; `mark_dirty` sets the base flag |
| `node_prefs: radio accessors write the parent fields and mark dirty` | every `CommonRadioPrefs` getter/setter (`agc` 1000 ↔ 250, `tx` -5), `dirty`; **ports upstream's disabled `RxGainSettingsRoundTripIndependently`** (`rxgain`, `fem_rxgain`, `fem_txgain` independent, save fragments `rxgain:0` / `fem_rxgain:1` / `fem_txgain:0`, load `{radio:{rxgain:1,fem_rxgain:0,fem_txgain:1}}`) |
| `node_prefs: gps accessors report unset values as none` | `get_first_fix_timeout` / `get_guard_fence` None at -1 and Some after set; `get_guard_enabled` Some(true) default; `get_guard_reference` None; `dirty` |
| `node_prefs: repeat enable toggles disable_fwd` | default 1 → `is_repeat_en()` false; `set_repeat_en(true/false)`; no dirty flag |
| `node_prefs: custom dynamic prefs round trip inside the custom object` | `{custom:{alpha:"1",beta:"two"}}` → `custom.config == "alpha:1|beta:two"`, not dirty, re-saves as `custom:{alpha:"1",beta:"two"}` |
| `node_prefs: strings truncate at the upstream buffer sizes` | 70-digit tokens: `name`/`ble_name` 31 chars, `defs_nm` 30, `ssid` 32, `pwd` 63, each NUL-terminated; `get_wifi_ssid` empty fallback and saved value |

Read/write use `meshblood.core.MemoryStream` (slice 10): `np_reader` fills `input`,
`save_serial` output is checked with `output.view_of()`.

## Not expressible / deferred

- `protected`/`private` visibility, enum `OP`, C-string semantics: as slice 13.
- Pointers to the parent prefs (`_parent`) and the interface pointers `getRadioPrefs()` /
  `getGpsPrefs()` / `getCustom()`: replaced by composition and the public fields (deviation 4).
- `custom(&radio)` `KeyValueStore` fallback: implemented with `RadioPrefsFallback` (see deviation 5 and review-1 fix B1).
- Preprocessor conditionals (`ENABLE_WIFI_INTERFACE`, `DISPLAY_CLASS`, `GPS_GUARD`,
  `BACKLIGHT_BTN`, `UI_SCREENOFF_BLANK`, `PIN_GPS_SWITCH`, `WIFI_SSID`, `UI_SHOW_CLOCK`,
  `AUTO_OFF_MILLIS`, `EINK_MAX_PARTIAL_REFRESH`): fixed to one build with the header's
  `#ifndef`/`#else` defaults; no per-target override mechanism exists.
- The `.cpp` bodies listed in deviation 9 (CLI commands, sensor application, `KeyValueStore`
  overrides) — their own slices.
- Nothing in `node_prefs.blood` needs the network, hardware or platform services; it uses
  only slice 13's `ConfigContext`, `ConfigSerializerHooks`, `DynamicConfigSerializer`,
  `NoFallback` and `std.text`/`std.num`.


#### Slice 15 contract (folded from the worker draft, 2027-01-01; historical worker draft — the code, the controller integration notes below and docs/evidence logs are the verified contract, so the status lines inside this draft are superseded)

# Slice 15 — M3 helper modules: ClientACL, ReplyEchoGuard, StatsFormatHelper, TransportKeyStore, RegionMap

Status: ported, unverified (the controller compiles and records the result). References are
to MeshCore pin `0ec908371c9e3e6c9244edff323990cfcf794a88` (read-only):
`src/helpers/ClientACL.h` (70 lines) + `ClientACL.cpp` (153), `ReplyEchoGuard.h` (36),
`StatsFormatHelper.h` (55), `TransportKeyStore.h` (31) + `TransportKeyStore.cpp` (92),
`RegionMap.h` (62) + `RegionMap.cpp` (349).

## Files

| File | Upstream | Tests |
| --- | --- | --- |
| `src/core/client_acl.blood` | `ClientACL.h`, `ClientACL.cpp` | 7 (`client_acl: …`) |
| `src/core/reply_echo_guard.blood` | `ReplyEchoGuard.h` | 3 (`reply_echo_guard: …`) |
| `src/core/stats_format_helper.blood` | `StatsFormatHelper.h` | 6 (`stats_format_helper: …`) |
| `src/core/transport_key_store.blood` | `TransportKeyStore.h`, `TransportKeyStore.cpp` | 5 (`transport_key_store: …`) |
| `src/core/region_map.blood` | `RegionMap.h`, `RegionMap.cpp` | 9 (`region_map: …`) |
| `tests/unit/helpers_extra_tests.blood` | — | 30 tests total |

All five modules are in `namespace meshblood.core`. No upstream file includes an external
library that std does not provide: the SHA-256 and HMAC-SHA-256 of `TransportKeyStore.cpp`
are `std.crypto.Sha256` / `std.crypto.HmacSha256`, the JSON text is built with
`std.text` (`push`, `push_u64`, `push_i64`, `push_f32_ties_even`), and the `RegionMap`
name handling is byte work on `[u8; 31]`. No base64, no `std.Map` (the upstream tables are
fixed-size arrays and stay `Vec`/fixed arrays here). The only std helper that is not an
exact byte tool is `std.text.from_utf8_lossy`, used only where a Blood `str` must be
returned from raw region-name bytes (see RegionMap deviations).

## Cross-cutting Blood substitutions

| Upstream C++ | Blood |
| --- | --- |
| `ClientInfo*` / `RegionEntry*` pointer returns and `NULL` | 0-based index or `-1` (`ClientACL`), region reference `i64`: index / `REGION_REF_NONE` (-1) / `REGION_REF_WILDCARD` (-2) (`RegionMap`); the entry arrays are public fields, so callers write through the index |
| `TransportKey& dest` out-parameter | returned `TransportKey` (`get_auto_key_for`) |
| `TransportKey keys[], int max_num` | `mut keys: [TransportKey]`, the slice length is `max_num` |
| `FILESYSTEM* _fs` stored in the object | `fs: F` (`F: FileStore`, slice 10) passed to `load`/`save`/`clear` |
| `bool (*filter)(ClientInfo*) = NULL` | `save` (no filter) + `save_filtered(fs, keep: |ClientInfo| -> bool)` |
| `union { room; sensor; }` | `ClientExtra { room, sensor }` (both members, both zeroed) |
| `char name[31]` C string | `[u8; 31]`; comparisons on raw bytes; text output is UTF-8 (lossy for non-UTF-8 bytes) |
| `sprintf(reply, …)` | returns an owned `str` |
| `unsigned long` (32-bit target) | `u32` |

---

## 1. `src/core/client_acl.blood` — ClientACL.h + ClientACL.cpp

### What upstream is

`ClientInfo` is one client of a companion / room server: identity, permission role, outbound
path, shared secret, per-client clock timestamps, a `shared_login` transient flag and a union
of `room` state (sync/push bookkeeping) and `sensor` state (subscription expiry/push scope and
two 14-byte LPP buffers). `ClientACL` holds `clients[MAX_CLIENTS]` + `int num_clients` + the
`FILESYSTEM* _fs` remembered by load/save. File `/s_contacts`, 136-byte records:
`pub_key(32) permissions(1) extra.room.sync_since(4 LE) unused(2) out_path_len(1)
out_path(64) shared_secret(32)`.

Permission roles: `PERM_ACL_ROLE_MASK` 3, `GUEST` 0, `READ_ONLY` 1, `READ_WRITE` 2,
`ADMIN` 3; `isAdmin()` is `(permissions & 3) == 3`. `OUT_PATH_UNKNOWN` is 0xFF
(ClientACL.h; already published by slice 11 in `base_chat_mesh.blood`).

### Blood API (exact)

```text
PERM_ACL_ROLE_MASK: u8 = 3
PERM_ACL_GUEST: u8 = 0
PERM_ACL_READ_ONLY: u8 = 1
PERM_ACL_READ_WRITE: u8 = 2
PERM_ACL_ADMIN: u8 = 3
MAX_CLIENTS: u64 = 32

@derive(Copy) pub struct ClientRoomExtra { sync_since: u32, pending_ack: u32,
    push_post_timestamp: u32, ack_timeout: u32, push_failures: u8 }
@derive(Copy) pub struct ClientSensorExtra { expiry_timestamp: u32, push_tag: u32,
    scope_region_id: u16, min_deltas_len: u8, min_deltas: [u8; 14], prev_telem: [u8; 14] }
@derive(Copy) pub struct ClientExtra { room: ClientRoomExtra, sensor: ClientSensorExtra }
@derive(Copy) pub struct ClientInfo { id: Identity, permissions: u8, out_path_len: u8,
    out_path: [u8; 64], shared_secret: [u8; 32], last_timestamp: u32,
    last_req_timestamp: u32, last_activity: u32, shared_login: bool, extra: ClientExtra }

pub fn ClientRoomExtra.new() -> ClientRoomExtra
pub fn ClientSensorExtra.new() -> ClientSensorExtra
pub fn ClientExtra.new() -> ClientExtra
pub fn ClientInfo.new() -> ClientInfo
pub fn ClientInfo.is_admin(c: ClientInfo) -> bool

pub struct ClientACL { pub clients: Vec<ClientInfo> }

pub fn ClientACL.new() -> ClientACL
pub fn ClientACL.load<F: FileStore>(mut a: ClientACL, mut fs: F, self_id: LocalIdentity)
pub fn ClientACL.save<F: FileStore>(a: ClientACL, mut fs: F)
pub fn ClientACL.save_filtered<F: FileStore>(a: ClientACL, mut fs: F, keep: |ClientInfo| -> bool)
pub fn ClientACL.clear<F: FileStore>(mut a: ClientACL, mut fs: F) -> bool
pub fn ClientACL.get_client_idx(a: ClientACL, pubkey: [u8]) -> i64
pub fn ClientACL.put_client(mut a: ClientACL, id: Identity, init_perms: u8, shared_login: bool = false) -> i64
pub fn ClientACL.apply_permissions(mut a: ClientACL, self_id: LocalIdentity, pubkey: [u8], perms: u8) -> bool
pub fn ClientACL.get_num_clients(a: ClientACL) -> i64
pub fn ClientACL.get_client_by_idx(a: ClientACL, idx: i64) -> ClientInfo
```

### Behaviour (kept from upstream)

- `load`: empties the table, then reads 136-byte records while the remaining bytes hold a
  whole record and the table is below `MAX_CLIENTS`; a short trailing record is ignored
  (upstream's per-field short read breaks the loop). Each record's `shared_secret` is
  recalculated as `self_id.calc_shared_secret(pub_key)` (the stored bytes are read and
  overwritten upstream).
- `save`: one pass; entries with `permissions == 0` (deleted), `shared_login` (transient)
  or rejected by `keep` (save_filtered) are skipped. Writes the file even when it ends up
  empty (upstream opens it with "w").
- `get_client_idx`: `memcmp(pubkey, id.pub_key, key_len)`; the slice length is `key_len`,
  so a partial path-hash key matches, an empty key matches the first client and a key
  longer than 32 bytes is compared over its first 32.
- `put_client`: existing identity (`Identity::matches`) returns its index unchanged;
  otherwise a new entry (`permissions = init_perms`, `shared_login`, `out_path_len =
  OUT_PATH_UNKNOWN`, rest zero) is appended while below `MAX_CLIENTS`, or a victim is
  chosen: the oldest non-admin entry with `permissions == 0 || shared_login`
  (`oldest_unsaved`), else (only when `shared_login == false`) the oldest non-admin entry
  by `last_activity`; admins are never evicted; nothing evictable → -1 (NULL). Both
  "oldest" scans use a strict `<` against `0xFFFFFFFF`, so an entry at `0xFFFFFFFF` is
  never selected. A `shared_login` put never evicts a saved entry.
- `apply_permissions`: guest role (`perms & 3 == 0`) looks the client up by the
  (possibly partial) key, deletes it and shifts the later entries down, or returns false
  when not found; every other role needs `key_len >= 32`, calls `put_client(id, 0)`, then
  sets `permissions`, clears `shared_login` and stores `self_id.calc_shared_secret(pubkey)`.
- `clear`: `exists("/s_contacts")` then truncates the file; the table is emptied and true
  is returned.

### Deviations

- `extra` is not a union: `ClientExtra` keeps `room` and `sensor` side by side. The file
  format is unchanged (the record carries `extra.room.sync_since`, the member upstream
  reads and writes).
- `_fs` is not stored: `load`/`save`/`save_filtered`/`clear` take the `F: FileStore` seam.
  `clear` therefore cannot return false for "no filesystem", and because `FileStore` has no
  `remove` it truncates `/s_contacts` to zero bytes instead of deleting it (a later load
  yields an empty table either way). `fs` is a generic parameter, so `ClientACL` is no
  longer a plain concrete type.
- Pointer results are indices (`-1` = NULL); `get_client_by_idx` returns a copy (assign it
  back into `clients[idx]` to commit changes) and yields a zeroed entry out of range.
- `save`'s NULL-able filter is split into `save` / `save_filtered`; the closure receives
  the entry by value.
- `load` reads at most `MAX_CLIENTS * 136 = 4352` bytes into a fixed buffer (a longer file
  is truncated at the same 32 records upstream stops at).
- `get_client_idx` compares at most 32 bytes (added bound: upstream `memcmp(pubkey,
  pub_key, key_len)` reads past the 32-byte field when `key_len > 32`).
- `ClientInfo`/`ClientExtra`/... are `@derive(Copy)` (upstream structs are plain values).
- `new()` constructors zero the value (upstream relies on `memset` at its two call sites
  and leaves a local `ClientInfo` uninitialised elsewhere).

### Tests — `client_acl:` (7)

Permission constants / `is_admin` role masking; `put_client` append + `OUT_PATH_UNKNOWN` +
full/partial/empty key lookup; full-table eviction of the oldest non-admin (admins never
evicted, `0xFFFFFFFF` never oldest); unsaved-before-saved eviction and shared-login refusal;
`apply_permissions` guest delete by partial key and full-key role change with secret
recompute; 136-byte record layout byte checks + load round trip + secret recomputation with
a second `self_id` + `save_filtered`; partial-record stop, 32-record cap, missing file,
`clear`.

---

## 2. `src/core/reply_echo_guard.blood` — ReplyEchoGuard.h

### What upstream is

A 16-slot ring of 32-bit FNV-1a hashes of the last CLI replies' plaintext (timestamp, flags,
text). `note(plain, len)` stores `hash(plain)` in the next slot; `matches(plain, len)` is true
when any slot holds that hash. The hash is forced non-zero (0 marks an empty slot).

### Blood API (exact)

```text
REPLY_ECHO_GUARD_SLOTS: u64 = 16
pub fn reply_echo_hash(plain: [u8]) -> u32        // upstream private static hash()
pub struct ReplyEchoGuard { pub hashes: [u32; 16], pub next: u64 }
pub fn ReplyEchoGuard.new() -> ReplyEchoGuard
pub fn ReplyEchoGuard.note(mut g: ReplyEchoGuard, plain: [u8])
pub fn ReplyEchoGuard.matches(g: ReplyEchoGuard, plain: [u8]) -> bool
```

### Behaviour

- FNV-1a: offset basis `2166136261`, prime `16777619`, 32-bit wrapping multiply
  (`@overflow(wrap)`), empty input → `0x811C9DC5`; a computed 0 is returned as 1.
- `note`: `hashes[next] = hash(plain); next = (next + 1) % 16`.
- `matches`: compares the computed hash against all 16 slots (empty slots are 0 and a
  stored hash is never 0, so empty slots cannot match).

### Deviations

- `hash` (`static`, private) is published as `reply_echo_hash` so the FNV-1a vectors can be
  tested; behaviour is unchanged.
- `SLOTS` (private `static const int`) is published as `REPLY_ECHO_GUARD_SLOTS` (u64).
- `_hash` / `_next` are `hashes` / `next`; `_next` is `u64` (it only ever holds 0..15).

### Tests — `reply_echo_guard:` (3)

FNV-1a KATs ("" / "a" / "hello" / "foobar"); note/matches and empty-guard behaviour plus the
empty plaintext; ring wrap around: 16 noted replies all match, a 17th evicts only the oldest.

---

## 3. `src/core/stats_format_helper.blood` — StatsFormatHelper.h

### What upstream is

A class of three static formatters that `sprintf` one-line JSON into `char* reply`:
`formatCoreStats(reply, board, ms, err_flags, mgr)`, `formatRadioStats<D>(reply, radio,
driver, total_air_time_ms, total_rx_air_time_ms)` and `formatPacketStats<D>(reply, driver,
n_sent_flood, n_sent_direct, n_recv_flood, n_recv_direct)`.

### Blood API (exact)

```text
pub trait StatsBoard { fn get_batt_milli_volts(b: Self) -> u16 }
pub trait OutboundTotal { fn get_outbound_total(m: Self) -> i64 }
pub trait RadioDriverStats {
    fn get_last_rssi(d: Self) -> f32
    fn get_last_snr(d: Self) -> f32
    fn get_packets_recv(d: Self) -> u32
    fn get_packets_sent(d: Self) -> u32
    fn get_packets_recv_errors(d: Self) -> u32
}
impl meshblood.core.OutboundTotal for StaticPoolPacketManager   // body = send_queue.count()

pub struct StatsFormatHelper {}
pub fn StatsFormatHelper.format_core_stats<B: StatsBoard, C: MillisecondClock, Q: OutboundTotal>(
    board: B, mut clock: C, err_flags: u16, mgr: Q) -> str
pub fn StatsFormatHelper.format_radio_stats<R: Radio, D: RadioDriverStats>(
    radio: R, driver: D, total_air_time_ms: u32, total_rx_air_time_ms: u32) -> str
pub fn StatsFormatHelper.format_packet_stats<D: RadioDriverStats>(
    driver: D, n_sent_flood: u32, n_sent_direct: u32, n_recv_flood: u32, n_recv_direct: u32) -> str
```

### Exact output formats

```text
core:   {"battery_mv":%u,"uptime_secs":%u,"errors":%u,"queue_len":%u}
radio:  {"noise_floor":%d,"last_rssi":%d,"last_snr":%.2f,"tx_air_secs":%u,"rx_air_secs":%u}
packet: {"recv":%u,"sent":%u,"flood_tx":%u,"direct_tx":%u,"flood_rx":%u,"direct_rx":%u,"recv_errors":%u}
```

- core: `board.getBattMilliVolts()`, `ms.getMillis() / 1000`, `err_flags`, `mgr->getOutboundTotal()`.
- radio: `(int16_t)radio->getNoiseFloor()` (`Radio.get_noise_floor() -> i64` truncated with
  `.to_i16()`), `(int16_t)driver.getLastRSSI()` (f32 truncated toward zero),
  `driver.getLastSNR()` at `%.2f` (`std.text.push_f32_ties_even`, i.e. the exact f32 widened
  to f64 and rounded half-to-even like glibc printf), `total_air_time_ms / 1000`,
  `total_rx_air_time_ms / 1000`.
- packet: driver recv/sent, the four counters in argument order, driver recv-errors.
- `%u` of `int getOutboundTotal()`: narrowed to `u32` then printed unsigned (a negative count
  prints 4294967295), matching C's `%u` reading of the int.

### Deviations

- The reply buffer is gone: each formatter returns an owned `str`.
- `mesh::MainBoard` and the templated `RadioDriverType` have no Blood counterpart yet.
  This slice declares the narrow traits it reads (`StatsBoard`, `OutboundTotal`,
  `RadioDriverStats`). `format_radio_stats` reuses `meshblood.core.Radio` (slice 3) for the
  noise floor, as upstream's parameter is `mesh::Radio&`. `OutboundTotal` exists because the
  dispatcher's `PacketManager` trait is the seven-method queue surface and has no
  role-facing `getOutboundTotal`; `impl OutboundTotal for StaticPoolPacketManager` (in this
  file) ties the existing inherent `get_outbound_total` to the trait so the real pool
  manager can be passed directly. M5's `MainBoard` should implement `StatsBoard` (or the
  two traits can merge).
- `MillisecondClock.get_millis() -> u64` (slice 3) is divided as u64; upstream divides its
  32-bit `getMillis()`. Same result for every millisecond count that fits 32 bits.
- Non-finite SNR and `-0.0` follow `std.text.push_f32_ties_even` ("NaN"/"inf"/"-0.00");
  glibc printf would print "nan"/"inf" (case differs). Out of scope for real SNR values.

### Tests — `stats_format_helper:` (6)

Exact core JSON; `%u` edges (65535, 4294967 s, queue_len -1 → 4294967295); core with a real
`StaticPoolPacketManager` (queue_outbound twice → `queue_len:2`); exact radio JSON with
`(int16_t)` truncation of a negative float RSSI and `%.2f`; int16 noise-floor wrap (70000 →
4464) plus ties-to-even SNR (0.125 → 0.12, -0.125 → -0.12); exact packet JSON and its
argument order.

---

## 4. `src/core/transport_key_store.blood` — TransportKeyStore.h + .cpp

### What upstream is

`TransportKey` is a 16-byte region key. `calcTransportCode(packet)` is
HMAC-SHA256(key, payload_type || payload) truncated to its first 2 bytes (read as a
little-endian u16), with 0000 reserved (→ 0001) and FFFF reserved (→ FFFE). `isNull()` is
all-zero. `TransportKeyStore` keeps a `MAX_TKS_ENTRIES` (16) cache of `(id, key)` entries:
`getAutoKeyFor` answers the first cached key for the id, else SHA-256(name) first 16 bytes,
and caches it; `loadKeysFor` returns all cached keys for an id (the "difficult-to-copy
keystore" behind it is a `TODO`, so a miss answers 0); `saveKeysFor` / `removeKeys` / `clear`
invalidate the cache and return false (the hardware keystore is `TODO`).

### Blood API (exact)

```text
MAX_TKS_ENTRIES: u64 = 16
@derive(Copy) pub struct TransportKey { pub key: [u8; 16] }
pub fn TransportKey.new() -> TransportKey
pub fn TransportKey.is_null(k: TransportKey) -> bool
pub fn TransportKey.calc_transport_code(k: TransportKey, packet: Packet) -> u16

pub struct TransportKeyStore { pub cache_ids: Vec<u16>, pub cache_keys: Vec<TransportKey> }
pub fn TransportKeyStore.new() -> TransportKeyStore
pub fn TransportKeyStore.get_auto_key_for(mut s: TransportKeyStore, id: u16, name: [u8]) -> TransportKey
pub fn TransportKeyStore.load_keys_for(s: TransportKeyStore, id: u16, mut keys: [TransportKey]) -> i64
pub fn TransportKeyStore.save_keys_for(mut s: TransportKeyStore, id: u16, keys: [TransportKey]) -> bool
pub fn TransportKeyStore.remove_keys(mut s: TransportKeyStore, id: u16) -> bool
pub fn TransportKeyStore.clear(mut s: TransportKeyStore) -> bool
```

### Behaviour

- `calc_transport_code`: message = one header-type byte (`Packet.payload_type()`) followed by
  `payload[0..payload_len]`; HMAC-SHA256 with the 16-byte key; `code = tag[0] | tag[1] << 8`;
  `0 → 1`, `0xFFFF → 0xFFFE`. Payload length is clamped to the 184-byte payload array.
- `get_auto_key_for`: linear cache scan by id (first match wins); on a miss SHA-256 over the
  name bytes, first 16 bytes, appended to the cache while `cache_ids.len() < 16` (a full
  cache drops the new entry, upstream's `// TODO: evict oldest cache entry`).
- `load_keys_for`: copies every cached key for `id` into `keys` up to `keys.len()`.
- `save_keys_for` / `remove_keys` / `clear`: empty the cache, return false.

### Deviations

- Cache arrays → two `Vec` columns; `num_cache` is `cache_ids.len()`.
- `getAutoKeyFor(..., TransportKey& dest)` returns the key; `name` is `[u8]` raw bytes
  (`const char*` is a byte string; a Blood `str` is UTF-8, so hashing bytes cannot be done
  through `str` for arbitrary names). A `str`'s bytes can be passed as a slice.
- `loadKeysFor(id, keys[], max_num)` → `load_keys_for(id, mut keys)`, `max_num` = `keys.len()`.
- `save_keys_for`'s `keys` / `remove_keys`' `id` are unused (as upstream, where they only
  reach the `TODO` hardware keystore).
- The dead cache-fill loop after `// TODO: retrieve from difficult-to-copy keystore` in
  `loadKeysFor` (it runs with `n == 0` because `n > 0` already returned) is not written out.

### Tests — `transport_key_store:` (5)

HMAC KAT `0x7B0F` for key 00..0F / TXT_MSG(2) / "hello", `0xB557` for GRP_TXT, `0xF5CB` for
an empty payload; reserved-code adjustment from HMAC inputs whose first two bytes are `0000`
→ `0001` and `FFFF` → `FFFE`; `is_null`; SHA-256 auto key KAT for "#testregion" +
cache-by-id + `load_keys_for`; cache capacity 16 (17th not cached) and cache invalidation by
`save_keys_for` / `remove_keys` / `clear`, all returning false.

---

## 5. `src/core/region_map.blood` — RegionMap.h + RegionMap.cpp

### What upstream is

`RegionEntry { uint16_t id, parent; uint8_t flags; char name[31]; }` — one region with its
parent in the hierarchy and name. `RegionMap` holds the `TransportKeyStore*`, `next_id`,
`home_id`, `default_id`, `num_regions`, `regions[MAX_REGION_ENTRIES]` and a separate
`wildcard` root (id/parent 0, flags 0, name "*"). It manages names (`is_name_char`,
`putRegion`, `findByName[Prefix]`, `findById`, home/default), removes/clears regions, matches
a packet to a region (`findMatch`), resolves a region's transport keys
(`getTransportKeysFor`), exports the hierarchy as text and names, and loads/saves `/regions2`
(10-byte header + 164-byte records: `id(2 LE) parent(2 LE) name(31) flags(1) pad(128)`).

### Blood API (exact)

```text
MAX_REGION_ENTRIES: u64 = 32
REGION_DENY_FLOOD: u8 = 0x01
REGION_DENY_DIRECT: u8 = 0x02
REGION_REF_NONE: i64 = -1        // NULL
REGION_REF_WILDCARD: i64 = -2    // &wildcard

@derive(Copy) pub struct RegionEntry { id: u16, parent: u16, flags: u8, name: [u8; 31] }
pub fn RegionEntry.new() -> RegionEntry
pub fn RegionEntry.is_wildcard(e: RegionEntry) -> bool
pub fn RegionEntry.name_len(e: RegionEntry) -> u64
pub fn RegionEntry.set_name(mut e: RegionEntry, s: str)
pub fn RegionEntry.name_is(e: RegionEntry, s: str) -> bool
pub fn RegionEntry.name_text(e: RegionEntry) -> str

pub struct RegionMap { store: TransportKeyStore, next_id: u16, home_id: u16, default_id: u16,
                       regions: Vec<RegionEntry>, wildcard: RegionEntry }
pub fn RegionMap.new(move store: TransportKeyStore) -> RegionMap
pub fn RegionMap.is_name_char(c: u8) -> bool
pub fn RegionMap.load<F: FileStore>(mut r: RegionMap, mut fs: F, path: str = "/regions2") -> bool
pub fn RegionMap.save<F: FileStore>(r: RegionMap, mut fs: F, path: str = "/regions2") -> bool
pub fn RegionMap.put_region(mut r: RegionMap, name: str, parent_id: u16, id: u16 = 0u16) -> i64
pub fn RegionMap.find_match(mut r: RegionMap, pkt: Packet, mask: u8) -> i64
pub fn RegionMap.get_transport_keys_for(mut r: RegionMap, src: RegionEntry, mut dest: [TransportKey]) -> i64
pub fn RegionMap.find_by_name(r: RegionMap, name: str) -> i64
pub fn RegionMap.find_by_name_prefix(r: RegionMap, prefix: str) -> i64
pub fn RegionMap.find_by_id(r: RegionMap, id: u16) -> i64
pub fn RegionMap.get_home_region(r: RegionMap) -> i64
pub fn RegionMap.set_home_region(mut r: RegionMap, home: i64)
pub fn RegionMap.get_default_region(r: RegionMap) -> i64
pub fn RegionMap.set_default_region(mut r: RegionMap, def: i64)
pub fn RegionMap.remove_region(mut r: RegionMap, region: RegionEntry) -> bool
pub fn RegionMap.clear(mut r: RegionMap) -> bool
pub fn RegionMap.reset_from(mut r: RegionMap, src: RegionMap)
pub fn RegionMap.get_count(r: RegionMap) -> i64
pub fn RegionMap.get_by_idx(r: RegionMap, i: i64) -> RegionEntry
pub fn RegionMap.get_root(r: RegionMap) -> RegionEntry
pub fn RegionMap.get_wildcard(r: RegionMap) -> RegionEntry
pub fn RegionMap.entry_of(r: RegionMap, region_ref: i64) -> RegionEntry
pub fn RegionMap.export_names_to(r: RegionMap, max_len: u64, mask: u8, invert: bool = false) -> str
pub fn RegionMap.export_to_stream<S: Stream>(r: RegionMap, mut s: S)
pub fn RegionMap.export_to(r: RegionMap, max_len: u64) -> str
```

### Behaviour (kept from upstream)

- `is_name_char`: `c == '-' || c == '$' || c == '#' || ('0'..'9') || c >= 'A'`.
- `put_region`: rejects any name byte failing `is_name_char`; an existing name (looked up
  through `find_by_name`, so "#x" and "x" are the same region and "*" is the wildcard) with
  `id == parent_id` is refused, else its `parent` is updated; a new region gets
  `REGION_DENY_FLOOD`, `id = id` or `next_id++` (u16 wrap), the `strncpy` name and the parent.
- `find_by_name` / `find_by_name_prefix`: "*" is the wildcard; a leading '#' on the query and
  on the stored name is ignored; prefix search returns a complete match at once, otherwise
  the **last** region whose name starts with the prefix (upstream overwrites `partial`).
- `find_by_id(0)` is the wildcard; `get_home_region` = `find_by_id(home_id)` (the wildcard
  when `home_id == 0`); `get_default_region` is NULL when `default_id == 0`.
- `remove_region`: false for id 0, for any parent with children, and when the id is absent;
  otherwise the first matching entry is removed by shifting the later entries down.
- `clear`: drops the regions, keeps `next_id`/home/default/wildcard, returns true.
  `reset_from(src)`: drops the regions and takes `src.next_id` only.
- `get_transport_keys_for`: '$' name → `store.load_keys_for(id, dest)`; '#' name →
  `store.get_auto_key_for(id, name)`; other names → `store.get_auto_key_for(id, "#" + name)`;
  the non-private branches write `dest[0]` and return 1.
- `find_match`: a packet with `transport_codes[0] == 0` answers the wildcard when
  `(wildcard.flags & mask) == 0`, else NULL; otherwise each region whose
  `(flags & mask) == 0` is tried with up to 4 transport keys from `get_transport_keys_for`,
  comparing `calc_transport_code(packet)` with `transport_codes[0]`.
- `export_to` / `export_to_stream`: recursive `printChildRegions` text — for each node,
  `indent` spaces (one space per level), `skip_hash(name)`, `"^"` when `id == home_id`,
  `" F"` unless `REGION_DENY_FLOOD`, then `"\n"` (LF only); children (regions whose `parent`
  is the node's id, in table order) follow one level deeper. The root line is the wildcard.
- `export_names_to`: wildcard first when its flags pass the mask test, then every region
  whose flags pass; names are comma-separated with the trailing comma dropped; a name is
  appended only when `written + name_len + 2 < max_len`.
- `load`: resets the table/next_id(1)/default_id/home_id(0); header fields read in order with
  short reads failing and skipping the rest (upstream's `&&` chain); records read until a
  clean EOF at a record boundary (true), a short header or record (false) or 32 records;
  `next_id` is raised to `id + 1` (u16 wrap) for any record whose id is `>= next_id`.
- `save`: 3 zero bytes, default_id, home_id, wildcard.flags, next_id, then each region id,
  parent, raw 31-byte name, flags and 128 zero bytes.

### Deviations

- **Region references instead of pointers**: every `RegionEntry*` result is an `i64`
  reference: `>= 0` index into `regions`, `REGION_REF_NONE` (-1) for NULL,
  `REGION_REF_WILDCARD` (-2) for `&wildcard`. `get_count` is `regions.len()`.
  `entry_of(ref)` returns a copy of the entry; `regions` and `wildcard` are public so a
  caller mutates in place (`let e = r.regions[i]; e.flags = …; r.regions[i] = e`).
  `set_home_region` / `set_default_region` take such a reference (NONE → id 0); a nonexistent
  or out-of-range reference contributes id 0. `remove_region` takes a `RegionEntry` value.
- **Store ownership**: upstream's `RegionMap(TransportKeyStore& store)` holds a pointer;
  here `RegionMap.new(move store)` owns the store (and its cache). The map's `store` field is
  public.
- **Names stay bytes**: `[u8; 31]`, NUL-terminated by convention, compared bytewise.
  Text results (`export_to`, `export_to_stream`, `export_names_to`, `name_text`) are Blood
  `str` (UTF-8): name bytes that are not valid UTF-8 become U+FFFD through
  `std.text.from_utf8_lossy`. ASCII names are byte-exact. A name field with no NUL in its 31
  bytes is treated as 31 bytes (upstream `strlen` would read past the array).
- **Buffer-taking exports return strings**: `exportNamesTo(dest, max_len, …)` returns the
  text; `max_len` is the upstream buffer size and the strict `written + len + 2 < max_len`
  fit test is kept. Upstream writes the wildcard "*," pair without checking `max_len`; here
  it is written only when `max_len > 2` (the two bytes plus terminator fit). `max_len == 0`
  returns "". `exportTo(dest, max_len)` reproduces the `BufStream` cap of `max_len - 1`
  characters and returns that prefix of the same text (0 → ""). `exportTo(Stream&)` became
  `export_to_stream`.
- **Added bounds** (upstream reads/writes past fixed arrays): `put_region` refuses a new
  region once 32 exist regardless of an explicit `id` (upstream only checks when `id == 0`);
  `find_by_name_prefix` requires the name to be at least as long as the prefix (upstream's
  `memcmp` reads past the terminator); `get_by_idx`/`entry_of` return a zeroed entry out of
  range; `get_transport_keys_for` writes `dest[0]` only when `dest` is non-empty (the count
  is still 1); `load`/`save` use the fixed maximum file buffer (10 + 32 × 164 = 5258 bytes)
  and a longer file reads its first 32 records.
- **`load` file access**: `FileStore` (slice 10) is whole-file; upstream streams the open
  `File`. The field-by-field short-read semantics are reproduced from the buffer length.
- `save` relies on `FileStore.write_file` replacing the file (upstream opens with "w", and
  some targets remove the file first).
- `RegionEntry.new()`, `name_len`, `set_name`, `name_is`, `name_text`, `is_wildcard` are
  Blood conveniences around the C string (upstream has only `isWildcard` plus free
  `strcmp`/`skip_hash` use). `set_name` zeroes the whole field before copying (upstream
  `strncpy` writes the terminator only; a new entry here starts zeroed anyway).
- `get_wildcard` / `get_root` both return a copy of the wildcard (upstream returns a
  reference; `r.wildcard` is public for mutation).

### Tests — `region_map:` (9)

`is_name_char` boundaries + constants; `put_region` ids/flags/names, '#' lookups, re-parent,
self-parent refusal, explicit id, "*" refusal, 32-entry cap; `find_by_name_prefix` preference
(order-dependent complete match, last partial); `find_by_id`/home/default/wildcard refs;
`remove_region` refusals + shifting, `clear`/`next_id`, `reset_from`; `find_match` wildcard
mask behaviour, auto hashtag key code `0x1227` for SHA-256("#test") + TXT_MSG "abc", mask
gating, `$` region with no key, store cache; `export_to` tree text `"* F\n alpha^\n  beta
F\n"` + max_len caps + Stream overload bytes; `export_names_to` mask/invert/max_len/trailing
comma; `/regions2` save byte layout (10-byte header + two 164-byte records) and load round
trip, missing file, header-only clean EOF, truncated record.

---

## Tests (all 30 names)

`tests/unit/helpers_extra_tests.blood`:

- `client_acl:` permission constants, table size and is_admin role mask
- `client_acl:` put_client appends with OUT_PATH_UNKNOWN and get_client_idx matches full, partial and empty keys
- `client_acl:` a full table evicts the oldest non-admin entry and refuses when every entry is an admin or at 0xFFFFFFFF
- `client_acl:` unsaved entries are evicted before saved ones and a shared login never evicts a saved entry
- `client_acl:` apply_permissions deletes guest entries with a partial key and needs the full key for other roles
- `client_acl:` save and load round-trip the 136-byte record layout and skip deleted or shared-login entries
- `client_acl:` load stops at a short record and at MAX_CLIENTS; clear empties the table and truncates the file
- `reply_echo_guard:` hash is FNV-1a 32-bit and never zero
- `reply_echo_guard:` a noted plaintext matches and an empty guard matches nothing
- `reply_echo_guard:` the 16-slot ring forgets the oldest reply first
- `transport_key_store:` calc_transport_code is HMAC-SHA256(key, type || payload) first two bytes little-endian
- `transport_key_store:` reserved transport codes 0000 and FFFF become 0001 and FFFE
- `transport_key_store:` is_null is true only for an all-zero key
- `transport_key_store:` get_auto_key_for is SHA-256 of the name, cached by id, and load_keys_for reads the cache
- `transport_key_store:` the cache holds 16 entries and save/remove/clear invalidate it and return false
- `stats_format_helper:` core stats JSON exact text
- `stats_format_helper:` core stats formats the %u readings at the 16- and 32-bit edges
- `stats_format_helper:` core stats accepts the real StaticPoolPacketManager through OutboundTotal
- `stats_format_helper:` radio stats JSON exact text with int16 casts and %.2f
- `stats_format_helper:` radio stats truncates the noise floor to int16 and rounds SNR ties to even
- `stats_format_helper:` packet stats JSON exact text in argument order
- `region_map:` is_name_char accepts letters, digits, '-', '$', '#' and every byte from 'A' up
- `region_map:` put_region allocates ids, denies flood by default and finds names with or without '#'
- `region_map:` find_by_name_prefix prefers a complete match, else the last prefix match
- `region_map:` find_by_id, the home marker and the default region
- `region_map:` remove_region refuses the wildcard and parents, then shifts; clear and reset_from
- `region_map:` find_match answers the wildcard for zero transport codes and a region key otherwise
- `region_map:` export_to renders the tree with the home marker and the F flag
- `region_map:` export_names_to filters by mask, inverts, honours max_len and drops the trailing comma
- `region_map:` save and load round-trip the /regions2 header and 164-byte records

KAT sources: FNV-1a vectors computed from the FNV-1a definition; HMAC/SHA-256 vectors
computed with hashlib (key 00..0F, payload type byte + payload, first two bytes LE; SHA-256
of "#testregion" / "#test"); the reserved-code payloads were searched for a first-two-byte
HMAC value of 0000 (payload `17 22 02 00`) and FFFF (payload `49 2B 00 00`) with key 00..0F
and type 2.

## Not expressible / deferred

- C unions (ClientInfo::extra) → two members kept side by side (`ClientExtra`).
- Returned pointers/references and NULL-able out-parameters → indices / region references /
  returned values; callers write back through the public arrays (`clients`, `regions`,
  `wildcard`).
- Raw `char*` region names as Blood text: `str` is UTF-8, so text exports of non-UTF-8 name
  bytes are lossy (U+FFFD). Byte comparisons and the stored format stay exact.
- `printf("%.2f")` NaN/inf spelling differs from `std.text.push_f32_ties_even` (case only).
- The hardware transport keystore behind `TransportKeyStore` (upstream `TODO`s) is absent by
  design: `save_keys_for`/`remove_keys`/`clear` invalidate the cache and return false,
  private (`$`) regions have no keys unless the auto-key cache happens to hold that id.
- `MainBoard` (battery mV) and the concrete radio driver counters are not in the tree yet;
  this slice declares the narrow `StatsBoard` / `RadioDriverStats` traits and wires
  `OutboundTotal` for `StaticPoolPacketManager`. M5 should implement the traits on the real
  board/driver (or fold `StatsBoard` into `MainBoard`).

### Slice 16 — command interface: CommonCLI, its NodePrefs, CommonRadioPrefs.cpp / CommonGpsPrefs.cpp, ftoa

Closes the M3 "supported application-facing command/event interfaces" line for the shared CLI
helpers. Upstream files: `helpers/CommonCLI.{h,cpp}` (another `NodePrefs` + `BridgePrefs`,
`GPSPrefs`, `PowerPrefs`, `RepeatPrefs`, `RoomPrefs`, `CommonCLICallbacks`, `CommonCLI` with
`loadPrefs`/`savePrefs`/`handleCommand`/`handleSetCmd`/`handleGetCmd`/`handleRegionCmd`/
`buildAdvertData`), `helpers/CommonRadioPrefs.cpp`, `helpers/CommonGpsPrefs.cpp`, and
`TxtDataHelpers::ftoa`/`ftoa3` (the custom STM32 float formatter — complete `txt_data_helpers`).

Blood shape (no inheritance, no pointers, no raw char*):
- `CommonCLICallbacks` becomes a trait carrying the upstream virtuals (status text returned as `str`,
  self identity passed/returned by value, `applyTempRadioParams(freq, bw, sf, cr, timeout_mins)`,
  region/bridge/rx-boost hooks with upstream defaults expressed on the implementing side).
- `CommonCLI<C: CommonCLICallbacks, ...>` owns its collaborators or takes them per call following
  the repo's aliasing rules: RTC time is the role's `rtc_now`-style value passed as an argument (or
  an `RtcClock` parameter), `RegionMap`/`ClientACL`/prefs by explicit `mut` parameters where
  upstream dereferences `_region_map`/`_acl`/`_prefs`, board/sensor readings via narrow traits where
  upstream calls `MainBoard`/`SensorManager` directly (declare the minimum trait, e.g.
  `CliBoard { get_battery_mv -> u16 }`, `CliSensors { ... }`, with the concrete MainBoard/SensorManager
  bindings in M5). Everything else is a faithful translation: the exact command words, replies,
  set/get key names, error strings ("Err..."), `ver`/`board`/`role`/`prefs` output, region commands,
  ACL commands, `buildAdvertData` (uses AdvertDataBuilder + the prefs), `ftoa` 6-decimal STM32 output
  reproduced bit-for-bit (port the `_ftoa` integer algorithm over the f32 bit pattern rather than
  using Rust-style formatting; `ftoa3` is the simple rounded `%d.%03d` trim).
- `TxtDataHelpers.ftoa/ftoa3`: extend `src/core/txt_data_helpers.blood` with `str_helper_ftoa(f: f32) -> str`
  and `str_helper_ftoa3(f: f32) -> str` matching upstream outputs for 0.0, negatives, small
  (<0.0000001 → "0"), large (>2147483520 → "0"), typical voltages.
- Tests: port the set/get/region/ACL/command behaviours with known-answer replies; ftoa/ftoa3 KATs
  generate first with a small C++ oracle (tools/oracle/txtdata_oracle.cpp linking the unmodified
  upstream TxtDataHelpers.cpp with an Arduino/itoa shim) and replay them in Blood (golden vectors
  under tests/golden/). Tests for CommonCLI itself: handleCommand covering every command word the
  file handles that does not need hardware (ver, board, role, prefs, set/get key cases, region
  cases, ACL cases, advert data length/type), prefs load/save round trip, buildAdvertData.

#### Slice 16 contract (folded from the worker draft, 2027-01-01; historical worker draft — the code, the controller integration notes below and docs/evidence logs are the verified contract, so the status lines inside this draft are superseded)

# Slice 16: CommonCLI, CLI prefs, radio/GPS commands, and float formatting

Upstream pin: `0ec908371c9e3e6c9244edff323990cfcf794a88`. This draft covers
`src/helpers/CommonCLI.{h,cpp}`, `CommonRadioPrefs.cpp`, `CommonGpsPrefs.cpp`,
and the remaining `TxtDataHelpers.cpp` methods. **Blood is ported-unverified:**
no Blood compile, tests, or hardware runs were performed by the author. The
separate C++ formatter oracle was built and run successfully.

## Shape and wire behavior

- This is the other upstream `NodePrefs`, **not** the companion `NodePrefs`
  from slice 14. `CliNodePrefs` and its CLI-prefixed subobjects avoid name
  collisions. `CliRadioPrefs` wraps slice 14's `RadioPrefs` (identical accessors
  and structure), and `CliGpsPrefs` reuses `GpsPrefs` for its data and most
  accessors, but always provides the configured coordinates as a reference.
- A lightweight `CommonCli` carries build choices; command calls borrow
  board, sensors, callbacks, regions, prefs and RTC as siblings. The callback
  `save_prefs` receives live prefs so it can call `CommonCli.save_prefs` using
  its own `FileStore`. On command saves only, local advert intervals under
  60 minutes are zeroed before the callback and the node dirty flags clear
  afterward. Dirty is the upstream union of base, radio, GPS, custom, not
  bridge/repeat/room/power. The board command hook may mutate prefs; radio
  commands have first refusal, board second, the dispatch chain third.
- Callers authenticate before dispatch. At this pin `CommonCLI` never uses its
  `_acl`; no `ClientACL` argument is needed. There is no generic `acl`,
  `setperm` or `prefs` command in these files. `setperm` is in the role
  implementations; role ACL and client authorization are outside this slice.
  The shared CLI still owns its upstream password settings, conflict checks,
  and serial-only gates (`get prv.key`, `set freq`, filesystem erase, bare log
  dump, and stats replies). The shared `set prv.key` remains role-gated, not
  serial-only. Key import/export calls the existing identity and hex helpers.
- Build choices are runtime values in the port: `gps_aliases` models
  `ENV_INCLUDE_GPS == 1` (`gps setloc`/`gps advert` only), `rs232_bridge` and
  `espnow_bridge` model `WITH_RS232_BRIDGE` and `WITH_ESPNOW_BRIDGE`; `nrf52`,
  `esp32`, `nrf52_power_management`, and `lr2021` gate their original branches.
  `CliGpsPrefs.guard_configured` models `GPS_GUARD` for serialization, guard
  dispatch, reference apply and manual clock notifications. Runtime provider
  and guard presence is distinct from the build switch. `get extra.sf` is
  unconditional upstream; `set extra.sf` is LR2021-only and uses commas at this pin.
- `load_prefs` prefers `/prefs.json` by existence. The 295-byte `/com_prefs`
  loader overlays available bytes at the pinned little-endian offsets, skips
  the original padding, then applies upstream's sanitizers. Successful
  legacy conversion is saved as `/prefs.json`, and the old file is kept.
  The scalar/array helper models even partial field reads; fields not read
  from the old stream retain their input value before clamps. Serial loading
  does not run legacy sanitizers. File save does not clear dirty state or
  adjust advert intervals.
- Config root keys in order: `name`, `pass`, `guest`, `ro_pass`, `owner`,
  `adv_int`, `f_adv_int`, `lat`, `lon`, `radio`, `bridge`, `gps`, `repeat`,
  `room`, `power`, `custom`. `gps` is `en`, `int`, `period`, `adv_loc`,
  `ffix`, plus `fence`, `guard` if enabled at build. `bridge` is `en`,
  `delay`, `src`, `baud`, `ch`, `secret`; `repeat` is `disable`, `f_max`,
  `f_max_uns`, `f_max_adv`, `loop`; `room` is `rd_only`; `power` is
  `adc_mult`, `pwr_sav_en`. `radio` reuses slice 14's full field order.
  `guard`, `discovery_mod_timestamp` and `extra_sf` are not serialized by
  upstream `structure()`. The radio lives at `p.custom.fallback.values`: the
  `radio` object and `custom`'s FEM-key fallback address one value, including
  on load. The configured coordinates live at `p.gps.node_lat/node_lon`, but
  remain root JSON keys. The custom config and all serial encoding use
  `ConfigSerializer`, `ConfigContext.def_sub`, and `DynamicConfigSerializer`.
- Region editing reuses `RegionMap` storage and export. `def` parses
  space-separated segments with `name|jump` / `name,jump`, puts a segment
  before resolving its jump, and keeps partial edits on error. `get/home`
  and default/flood commands use prefix lookup; removal uses exact names.
  Default changes clear deny flags before notifying and saving, including
  auto-create, and ignore the persistence result. Explicit `region save`
  timestamps prefs, saves those, then returns the region save result.
- `CommonCli.build_advert_data` uses `AdvertDataBuilder`: name only for
  `NONE`, sensor coordinates for `SHARE`, configured coordinates otherwise.
  Reply-specific formatting uses `str_helper_ftoa` for lat/lon and selected
  radio values, `str_helper_ftoa3` for bandwidth, and ties-to-even fixed
  formatting separately for the upstream `printf` ADC and GPS values.
- Radio/GPS helpers are reusable with the slice-14 traits. Radio FEM `get/set`
  is separate from the radio CLI, and uses the existing `KeyValueStore`
  buffer length/terminator contract. `ConfigSerializerHooks` is the extra
  bound for FEM setting because `setByKey` marks dirty explicitly. `tx` and
  `radio.rxgain` call callbacks instead of the global `radio_driver`; a
  refused RX-boost operation still stores the requested value and saves.
  GPS uses provider operations followed by prefs setters; guard reference,
  fence and enabled apply in order before first-fix timeout, period and GPS
  enable. `gps once` does not change the stored prefs; manual RTC changes
  invalidate the guard anchor except for `clkreboot`, as in the pin.

## Boundary differences

- Replies are owned UTF-8 `str`, with empty text where the C++ function does
  not write a reply (region load, returning board power actions). Input is
  not mutated. The top-level C string stops at embedded NUL; lengths and
  C buffer capacities are checked, and truncation backs up to a UTF-8 scalar
  boundary. Fixed prefs buffers are zero-initialized, including bytes the
  C++ constructor leaves unspecified. `cli_cstr` exposes only the valid UTF-8
  prefix of imported prefs bytes. Non-ASCII serialization inherits the
  existing ConfigSerializer's token-decoding limits. Where upstream used
  unbounded `sprintf`/`strcpy`, the port has no 160-byte output buffer to
  overrun; explicit caps/pagination are preserved.
- `FileStore` is whole-file I/O; a `MemoryStream` feeds ConfigSerializer.
  The adapter reads up to 8193 bytes and refuses `/prefs.json` over 8192,
  including if no longer input is representable by that adapter. There is
  no platform-specific remove/open/close, and the adapter cannot distinguish
  an open failure from an empty file. An empty legacy file therefore skips
  sanitization before the attempted migration save. `/prefs.json` presence
  never falls back to the legacy file, even when the first read fails.
- C decimal prefix parsing (including whitespace/sign/exponent where the
  original function did so), prefix-based command matching, target-width
  `strtoul`, narrowing (`atoi` low bits), and `_atoi` rollover are explicit.
  Hexadecimal C floats are not supported: a `0x...` input is read only through
  its decimal prefix. C `atoi` overflow is undefined; the port uses modulo
  32-bit accumulation. The `ftoa3` int32 cast out of range and the invalid
  duty-cycle result are undefined in C++; Blood chooses `"0"` and `"0.0%"`
  respectively. Region replies inherit bounds and the name behavior of
  slice 15's `RegionMap` instead of reproducing out-of-bounds C reads.
- RTC reads reuse `RtcClock`; `CliClock` adds writes. UTC output is Gregorian
  for the full unsigned epoch domain; some RTClib implementations only
  promise dates in 2000–2099. Status/location and guard diagnostics are
  platform bindings rather than direct board/driver calls. GPS status is a
  snapshot, not a sequence of potentially inconsistent hardware reads.
  M5 must bind the traits to actual MainBoard, SensorManager/LocationProvider,
  GpsGuard, radio driver, role and RTC services. Identity returned by
  `get_self_id` is an owned snapshot, and `save_identity` borrows a new identity.

## Formatter evidence

The request described a fixed six-decimal formatter, but the pinned C++
`_ftoa` instead extracts at most **seven** fractional digits from its 24-bit
accumulator, truncates (never rounds), and strips trailing zeroes down to
one digit. It returns `"0.0"` for either signed zero and `"0"` for exponent
underflow/overflow (including Inf/NaN). Examples observed from the oracle:
`0.1f → "0.0999999"`, `3.3f → "3.2999999"`, `4.2f → "4.1999998"`,
`12345.678f → "12345.6777343"`, `2147483520.0f → "2147483520.0"`.
The Blood code uses `f32.to_bits()` / `std.f32.from_bits`, not generic
float-to-text or a C union. `ftoa3` performs a binary32 multiply and signed
half bias, truncates to an integer, formats its signed whole and absolute
remainder, and trims. In particular `-0.125f → "0.125"` for `ftoa3` upstream.

Exact oracle commands from the repository root:

```sh
g++ -std=c++17 -O1 -ffp-contract=off -I tools/oracle -I /home/ben/meshblood-work/meshcore-upstream/test/mocks -I /home/ben/meshblood-work/meshcore-upstream/src tools/oracle/txtdata_oracle.cpp -o /home/ben/.hermes/cache/scratch/meshblood-txtdata-oracle
/home/ben/.hermes/cache/scratch/meshblood-txtdata-oracle
```

The test-only translation unit supplies base-10 `ltoa` and uses the upstream
Arduino and Stream mocks; it includes the unmodified
`TxtDataHelpers.cpp`. Both commands exited 0. The oracle emitted 20 bit-keyed
`ftoa` cases, 16 with defined `ftoa3` answers. `-` means no `ftoa3` oracle call
was made because the C++ cast would be undefined. `tests/golden/txtdata_vectors.blood`
contains the observed output; `tests/unit/txtdata_golden_tests.blood` compares
it and independently checks the portable out-of-range fallback.

`tests/unit/common_cli_tests.blood` exercises dispatch and guards, saves and
callbacks, general set/get and platform gates, radio and GPS, region state,
advert encode/parse, modern serial round-trip including the FEM fallback,
and old-file migration/precedence. These are authored tests, not evidence of
Blood execution. The pinned upstream `test/` had no reference to `CommonCLI`.

## Public signatures (`meshblood.core`)

The callbacks with upstream default bodies have same-purpose `default_*`
helpers below; implementers supply every method. The power, bridge, radio
and preference callbacks pass the data that C++ kept behind pointers, and
all reply handlers return owned strings. `CliBoard` combines each optional
hardware detector and reading into `Option<bool>`, and each reason number
and formatter into a single string query. `CliSensors` groups the
LocationProvider and guard operations used by `CommonGpsPrefs.cpp`.

```blood
pub trait CommonCliCallbacks {
    fn save_prefs(mut c: Self, mut prefs: CliNodePrefs);
    fn get_firmware_ver(mut c: Self) -> str;
    fn get_build_date(mut c: Self) -> str;
    fn get_role(mut c: Self) -> str;
    fn format_file_system(mut c: Self) -> bool;
    fn send_self_advertisement(mut c: Self, delay_millis: i32, flood: bool);
    fn update_advert_timer(mut c: Self, interval: u8);
    fn update_flood_advert_timer(mut c: Self, interval: u8);
    fn set_logging_on(mut c: Self, enable: bool);
    fn erase_log_file(mut c: Self);
    fn dump_log_file(mut c: Self);
    fn set_tx_power(mut c: Self, power_dbm: i8);
    fn format_neighbors_reply(mut c: Self) -> str;
    fn remove_neighbor(mut c: Self, pubkey: [u8]);
    fn format_stats_reply(mut c: Self) -> str;
    fn format_radio_stats_reply(mut c: Self) -> str;
    fn format_packet_stats_reply(mut c: Self) -> str;
    fn get_self_id(mut c: Self) -> LocalIdentity;
    fn save_identity(mut c: Self, new_id: LocalIdentity);
    fn clear_stats(mut c: Self);
    fn apply_temp_radio_params(mut c: Self, freq: f32, bw: f32, sf: u8, cr: u8, timeout_mins: i32);
    fn start_regions_load(mut c: Self);
    fn save_regions(mut c: Self, regions: RegionMap) -> bool;
    fn on_default_region_changed(mut c: Self, entry: Option<RegionEntry>);
    fn set_bridge_state(mut c: Self, enable: bool);
    fn restart_bridge(mut c: Self, bridge: CliBridgePrefs);
    fn set_rx_boosted_gain(mut c: Self, enable: bool) -> bool;
    fn config_side_detectors(mut c: Self, side_det_sfs: [u8], num: u8, bw: f32) -> bool;
}

pub trait CliBoard {
    fn handle_command(mut b: Self, command: str, sender_timestamp: u32, mut prefs: CliNodePrefs) -> Option<str>;
    fn power_off(mut b: Self);
    fn reboot(mut b: Self);
    fn start_ota_update(mut b: Self, name: str) -> Option<str>;
    fn get_manufacturer_name(b: Self) -> str;
    fn get_batt_millivolts(mut b: Self) -> u16;
    fn usb_power(b: Self) -> Option<bool>;
    fn solar_charger(b: Self) -> Option<bool>;
    fn is_external_powered(mut b: Self) -> bool;
    fn is_charger_active(mut b: Self) -> bool;
    fn get_bootloader_version(mut b: Self) -> Option<str>;
    fn set_adc_multiplier(mut b: Self, multiplier: f32) -> bool;
    fn get_adc_multiplier(b: Self) -> f32;
    fn get_reset_reason_string(mut b: Self) -> str;
    fn get_shutdown_reason_string(mut b: Self) -> str;
    fn get_boot_voltage(mut b: Self) -> u16;
}

pub trait CliClock {
    fn set_current_time(mut k: Self, epoch: u32);
}

pub trait CliSensors {
    fn location(s: Self) -> GuardReference;
    fn get_num_settings(s: Self) -> i32;
    fn get_setting_name(s: Self, idx: i32) -> Option<str>;
    fn get_setting_value(s: Self, idx: i32) -> Option<str>;
    fn set_setting_value(mut s: Self, key: str, value: str) -> bool;
    fn has_gps(s: Self) -> bool;
    fn gps_status(mut s: Self) -> CliGpsStatus;
    fn gps_set_on(mut s: Self, enabled: bool);
    fn gps_set_period(mut s: Self, seconds: u32);
    fn gps_get_first_fix_timeout(s: Self) -> u32;
    fn gps_set_first_fix_timeout(mut s: Self, seconds: u32);
    fn gps_sync_time(mut s: Self);
    fn gps_start_once(mut s: Self) -> bool;
    fn gps_fix_stats(s: Self) -> CliGpsFixStats;
    fn gps_diagnostics(mut s: Self) -> str;
    fn has_guard(s: Self) -> bool;
    fn gps_guard_set_reference(mut s: Self, reference: GuardReference);
    fn gps_guard_set_fence(mut s: Self, metres: u32);
    fn gps_guard_set_enabled(mut s: Self, enabled: bool);
    fn gps_guard_clock_set_manually(mut s: Self);
    fn gps_guard_status(mut s: Self) -> str;
    fn gps_guard_has_time_alert(s: Self) -> bool;
    fn gps_clock_offset(mut s: Self) -> Option<i32>;
    fn gps_timestamp(mut s: Self) -> u32;
    fn gps_guard_accept_alerted_time(mut s: Self, offset: i32, timestamp: u32) -> bool;
    fn gps_apply_time_now(mut s: Self) -> bool;
    fn gps_guard_fence(s: Self) -> u32;
    fn gps_guard_reference(s: Self) -> GuardReference;
}
```

```blood
pub fn CommonCli.new() -> CommonCli
pub fn default_remove_neighbor(pubkey: [u8])
pub fn default_start_regions_load()
pub fn default_save_regions(regions: RegionMap) -> bool
pub fn default_on_default_region_changed(entry: Option<RegionEntry>)
pub fn default_set_bridge_state(enable: bool)
pub fn default_restart_bridge(bridge: CliBridgePrefs)
pub fn default_set_rx_boosted_gain(enable: bool) -> bool
pub fn default_config_side_detectors(side_det_sfs: [u8], num: u8, bw: f32) -> bool
pub fn CliRadioPrefs.new() -> CliRadioPrefs
pub fn CliGpsPrefs.new(guard_configured: bool = false) -> CliGpsPrefs
pub fn CliNodePrefs.new(guard_configured: bool = false) -> CliNodePrefs
pub fn CliBridgePrefs.new() -> CliBridgePrefs
pub fn CliPowerPrefs.new() -> CliPowerPrefs
pub fn CliRepeatPrefs.new() -> CliRepeatPrefs
pub fn CliRoomPrefs.new() -> CliRoomPrefs
pub fn CommonCli.load_prefs<F: FileStore>(cli: CommonCli, mut p: CliNodePrefs, mut fs: F)
pub fn CommonCli.save_prefs<F: FileStore>(mut p: CliNodePrefs, mut fs: F) -> bool
pub fn CommonCli.load_prefs_int(cli: CommonCli, mut p: CliNodePrefs, data: [u8])
pub fn CommonCli.build_advert_data<S: CliSensors>(p: CliNodePrefs, sensors: S, node_type: u8, mut app_data: [u8]) -> u8
pub fn common_radio_set_by_key<P: CommonRadioPrefs + ConfigSerializerHooks>(mut p: P, key: str, value: str) -> bool
pub fn common_radio_get_by_key<P: CommonRadioPrefs>(p: P, key: str, mut value: [u8]) -> bool
pub fn common_radio_handle_command<P: CommonRadioPrefs, C: CommonCliCallbacks>(mut p: P, mut c: C, command: str, sender_timestamp: u32) -> Option<str>
pub fn common_gps_set_enabled<P: CommonGpsPrefs, S: CliSensors>(mut p: P, mut sensors: S, enabled: bool) -> bool
pub fn common_gps_set_period<P: CommonGpsPrefs, S: CliSensors>(mut p: P, mut sensors: S, seconds: u32) -> bool
pub fn common_gps_apply_guard_reference<P: CommonGpsPrefs, S: CliSensors>(p: P, mut sensors: S, guard_configured: bool)
pub fn common_gps_on_clock_set_manually<S: CliSensors>(mut sensors: S, guard_configured: bool)
pub fn common_gps_apply<P: CommonGpsPrefs, S: CliSensors>(p: P, mut sensors: S, guard_configured: bool) -> bool
pub fn common_gps_handle_command<P: CommonGpsPrefs, S: CliSensors>(mut p: P, mut sensors: S, command: str, guard_configured: bool) -> Option<str>
pub fn CommonCli.handle_set_cmd<C: CommonCliCallbacks, B: CliBoard, S: CliSensors>(cli: CommonCli, mut c: C, mut p: CliNodePrefs, mut b: B, mut sensors: S, sender_timestamp: u32, config: str) -> str
pub fn CommonCli.handle_get_cmd<C: CommonCliCallbacks, B: CliBoard>(cli: CommonCli, mut c: C, p: CliNodePrefs, mut b: B, sender_timestamp: u32, config: str) -> str
pub fn CommonCli.handle_region_cmd<C: CommonCliCallbacks, K: RtcClock>(mut c: C, mut p: CliNodePrefs, mut regions: RegionMap, mut rtc: K, command: str) -> str
pub fn CommonCli.handle_command<C: CommonCliCallbacks, B: CliBoard, S: CliSensors, K: RtcClock + CliClock>(cli: CommonCli, mut c: C, mut p: CliNodePrefs, mut b: B, mut sensors: S, mut regions: RegionMap, mut rtc: K, sender_timestamp: u32, command: str) -> str
pub fn str_helper_ftoa(f: f32) -> str
pub fn str_helper_ftoa3(f: f32) -> str
```

`CliNodePrefs`, `CliRadioPrefs`, `CliGpsPrefs`, `CliBridgePrefs`,
`CliRepeatPrefs`, `CliRoomPrefs` and `CliPowerPrefs` implement the existing
`ConfigSerializerHooks` methods `structure(mut h: Self, mut c: ConfigContext)`,
`is_dirty(h: Self) -> bool`, `clear_dirty(mut h: Self)` and
`mark_dirty(mut h: Self)`. `CliRadioPrefs` implements the existing
`KeyValueStore` (`set_by_key(mut h: Self, key: str, value: str) -> bool`,
`get_by_key(mut h: Self, key: str, mut value: [u8]) -> bool`); its `.values`
implements `CommonRadioPrefs` in slice 14. `CliGpsPrefs` implements the
existing `CommonGpsPrefs` trait from that slice. Already-defined
`ADVERT_LOC_NONE`/`ADVERT_LOC_SHARE` are reused; the new public constants
are `ADVERT_LOC_PREFS: u8 = 2` and `LOOP_DETECT_OFF`, `LOOP_DETECT_MINIMAL`,
`LOOP_DETECT_MODERATE`, `LOOP_DETECT_STRICT` (`u8`: 0, 1, 2, 3).

Public struct fields:

```blood
@derive(Copy)
pub struct CommonCli {
    pub gps_aliases: bool,
    pub rs232_bridge: bool,
    pub espnow_bridge: bool,
    pub bridge_max_baud: u32,
    pub nrf52: bool,
    pub esp32: bool,
    pub nrf52_power_management: bool,
    pub lr2021: bool,
}

pub struct CliNodePrefs {
    pub node_name: [u8; 32],
    pub password: [u8; 16],
    pub guest_password: [u8; 16],
    pub ro_password: [u8; 16],
    pub owner_info: [u8; 120],
    pub advert_interval: u8,
    pub flood_advert_interval: u8,
    // Both the radio serializer and the FEM key fallback use this same radio.
    pub custom: DynamicConfigSerializer<CliRadioPrefs>,
    pub bridge: CliBridgePrefs,
    pub gps: CliGpsPrefs,
    pub repeat: CliRepeatPrefs,
    pub room: CliRoomPrefs,
    pub power: CliPowerPrefs,
    pub discovery_mod_timestamp: u32,
    pub guard: u32,
    pub extra_sf: [u8; 4],
    pub dirty: bool,
}

@derive(Copy)
pub struct CliRadioPrefs {
    pub values: RadioPrefs,
}

@derive(Copy)
pub struct CliGpsPrefs {
    pub values: GpsPrefs,
    pub node_lat: f64,
    pub node_lon: f64,
    pub guard_configured: bool,
}

@derive(Copy)
pub struct CliBridgePrefs {
    pub bridge_enabled: u8,
    pub bridge_delay: u16,
    pub bridge_pkt_src: u8,
    pub bridge_baud: u32,
    pub bridge_channel: u8,
    pub bridge_secret: [u8; 16],
    pub dirty: bool,
}

@derive(Copy)
pub struct CliRepeatPrefs {
    pub disable_fwd: u8,
    pub flood_max: u8,
    pub flood_max_unscoped: u8,
    pub flood_max_advert: u8,
    pub loop_detect: u8,
    pub dirty: bool,
}

@derive(Copy)
pub struct CliRoomPrefs {
    pub allow_read_only: u8,
    pub dirty: bool,
}

@derive(Copy)
pub struct CliPowerPrefs {
    pub adc_multiplier: f32,
    pub powersaving_enabled: u8,
    pub dirty: bool,
}

@derive(Copy)
pub struct CliGpsStatus {
    pub on: bool,
    pub active: bool,
    pub hardware_enabled: Option<bool>,
    pub period: u32,
    pub has_valid_fix: bool,
    pub current_fix_valid: bool,
    pub lat_e6: i32,
    pub lon_e6: i32,
    pub satellites: i32,
    pub last_fix_age: u32,
    pub acquisition_age: u32,
}

@derive(Copy)
pub struct CliGpsFixStats {
    pub last_ttff_ms: u32,
    pub max_ttff_ms: u32,
    pub consecutive_fixes: u32,
    pub consecutive_misses: u32,
}
```

Test fixture API (`meshblood.golden`):

```blood
pub struct TxtDataVector { pub bits: u32, pub ftoa: str, pub ftoa3: str }
pub fn txtdata_vectors() -> Vec<TxtDataVector>
```

### Slice 17 — interface headers: MeshEventListener.h, BaseSerialInterface.h

- `src/core/mesh_event_listener.blood`: `MeshEventListener` trait (11 callbacks: `on_message_recv`,
  `on_channel_message_recv`, `on_queue_size_changed`, `on_discovered_contact`, `on_control_data_recv`,
  `on_channel_data_recv`, `on_ack_recv`, `on_unhandled_request`, `on_unhandled_response`, `on_trace_recv`,
  `on_raw_data_recv`). Blood traits have no default bodies: the eight upstream default-empty
  callbacks are implemented by each listener (upstream defaults return 0 / false for the two
  request hooks). `on_channel_message_recv` and `on_discovered_contact` take `mut`
  `channel_details` / `contact`, mirroring upstream's non-const `ChannelDetails&` /
  `ContactInfo&` (review-1 fix B2; listener changes reach the caller's object).
- `src/core/serial_interface.blood`: `BaseSerialInterface` trait (`enable`, `disable`, `is_enabled`,
  `is_connected`, `r#loop`, `is_write_busy`, `write_frame`, `check_recv_frame`) and
  `MAX_FRAME_SIZE = 176` (+4 transport-code bytes upstream note).
- Tests: `tests/unit/interfaces_tests.blood` 2 (dummy listener + dummy serial framing).

#### Slice 18 contract (folded from the worker draft, 2027-01-01; historical worker draft — the code, the controller integration notes below and docs/evidence logs are the verified contract, so the status lines inside this draft are superseded)

> Controller note: the modules live in namespace `meshblood.core` (the worker draft and its tests said `meshblood.roles`; renamed so core types resolve without qualification). Controller fixes: generic role structs declare `+ Discard` on their type parameters (struct headers do not get it implicitly); duplicate REQ_TYPE_*/RESP_SERVER_LOGIN_OK constants removed from repeater (reused from base_chat_mesh.blood); explicit `.clone()`s for moved values; `mut r` on format_neighbors_reply; RepeaterCliFlags struct replacing two bool params; test expectations corrected against upstream (path_len zero-hop encoding, rate limiter initial window [0, secs), CayenneLPP addVoltage truncation 4.2f*100=419, telemetry order voltage/sensors/temp, fromHex("zz")=zeros, "get acl" fallthrough to CommonCLI "??: acl", uptime from loop-accumulated uptime_millis, ACL 6-byte pubkey prefix bytes).

# Slice 18 draft — companion radio

Status: authored for controller integration; uncompiled and unverified. Pinned MeshCore: `0ec908371c9e3e6c9244edff323990cfcf794a88`. Scope is `examples/companion_radio/DataStore.{h,cpp}` and `MyMesh.{h,cpp}`, not Arduino `main.cpp`.

`meshblood.roles` owns the companion application, serial protocol, role-specific dispatcher policy and storage codecs. `BaseChatMesh` owns contacts/channels/peer secrets; the application must not keep a second authoritative table. `Mesh` and Dispatcher remain siblings of the hook host. The companion dispatcher adapter is required because the existing `MeshNodeHost` installs fixed dispatcher defaults; wiring the role into an unmodified `MeshNode` is useful for receive tests but does not install companion dispatcher policy. Receive-time sends use `BaseChatMesh.flush_pending` after dispatch.

The controller must run the host tests before folding this contract into the main translation document. The M5 crypto deployment gate in [crypto-assurance.md](../crypto-assurance.md) applies to signed adverts, signed serial data, encrypted chat/requests and transport scope codes. Do not deploy or claim security based on these host paths.

## Public surface

- `CompanionDataStore.new(identity_dir: str, packed_blob_records: u64)` selects per-blob files (`0`) or a fixed ARM record count (`20` or `100`). `begin`, `load_main_identity`/`save_main_identity`, `get_blob_by_key`/`put_blob_by_key`/`delete_blob_by_key`, and `migrate_secondary` use explicit generic storage parameters. `load_contacts`/`save_contacts`, `load_channels`/`save_channels`, `load_prefs`/`save_prefs` reuse `FileStore`; `CompanionFileOps` adds removal, format, and used/total KiB. The fourteen `DataStoreHost` methods (including `contact_capacity`, per-table pending-state/source queries, restore hooks and finish hooks) load or emit one contact/channel, report the selected capacity and expose recovery state. Standalone image codecs let an owning role read/write its own storage without passing that role beside a borrow of its `fs` field.
- `CompanionMesh<F,Q,L,P>.new(store, fs, serial, listener, platform)` implements `ChatMeshApp`. `prefs` is the canonical companion `NodePrefs`; the CLI drives shared radio/GPS helpers directly against it, not a second `CliNodePrefs`. `handle_cli` handles correlation prefixes; `add_offline` and `queue_message` implement the serial mailbox. `listen` allows suppressing the listener without moving it out of the app.
- `CompanionRole<G,C,M,A,F,Q,L,P>.new(id, rng, clock, mgr, airtime, app, channels)` owns `BaseChatMesh` and implements `MeshHooks`, `HostServices`, `DataStoreHost`. Hooks pass short-lived contact/channel context into `ChatMeshApp`, whose signatures only otherwise expose indexes or group keys. ACKs store the destination public key, not a pointer or a mutable roster index; role lookup remaps after contact removal. A direct ACK gets a multipart predecessor when `multi_acks != 0` because the base helper otherwise calls its own zero-count hook.
- `CompanionHost<…,T>` owns `role` and `Mesh<T>`. Its `DispatcherHost` override supplies airtime budget, receive delay, interference threshold, CAD, AGC, and raw RX logging. `CompanionNode<…,T,R>.new(role,tables,radio)` owns this host, Dispatcher, and radio. `begin(fallback_name)`, `start_interface`, `r#loop`, `has_pending_work`, `handle_cmd_frame(frame)`, `advance_contacts`, `create_self_advert`, and `poll_rescue` (originally `feed_rescue`; superseded — see the review 2 contract update) form the driver API. Hooks queue base pending sends; the driver flushes after the Dispatcher pass. The underlying `MeshNode` can drive `CompanionRole`, but its fixed dispatcher defaults omit companion logging and timing.
- `CompanionPlatform` binds manufacturer, TX limit, time set/read, location update, radio settings, battery/MCU temperature, sensor LPP, ADC setting, board CLI, power actions, radio counters, and rescue output. It also implements `CliSensors` and the subset of `CommonCliCallbacks` called by common radio commands. `BaseSerialInterface` is already framed; USB/BLE/Wi-Fi codecs, connection state, and I/O are not emulated by the role. `MeshEventListener` keeps mutable event arguments where the core contract permits it. The `Radio` and `AirtimeEstimator` bindings must share configuration.

## Persistence and wire details

- `/contacts3`: 152 bytes per record, no header: public key, 32-byte name, type, flags, reserved byte, LE32 `sync_since`, encoded path length, LE32 remote advert time, 64 path bytes, then LE32 `lastmod`, latitude and longitude. The companion filter omits type-zero entries. `/channels2`: 68 bytes per record, LE32 zero/reserved, 32 name bytes, 32 key bytes. Restore uses the base channel setter to recompute the hash. The on-wire set/get-channel commands accept/emit 16 key bytes, not 32.
- `/prefs.json` uses `ConfigSerializer<NodePrefs>`. When absent, `/new_prefs` overlays short little-endian reads on defaults and is retained after migration. Pinned `DataStore.cpp` reads the GPS interval using `sizeof(uint32_t)`, despite the stale offsets in comments for following fields. Legacy scope name begins at 93, scope key at 124, and the full read is 140 bytes. Identity files use pub32 then expanded-prv64, as in the upstream Stream API.
- ESP32/RP2040 blob filenames use up to eight key bytes uppercase hex. ARM `/adv_blobs` uses 180-byte stride: LE32 time, seven-byte prefix, size byte, 166 data bytes, two struct padding bytes. The first matching prefix replaces in place; otherwise the oldest timestamp wins. ARM delete returns true without modifying the store, matching upstream. The host port writes complete images; late partial writes and corrupt-data handling differ from pointer-based streaming. Migration preserves sources when the target write fails and does not overwrite an existing authoritative secondary data file.
- The constants match upstream's complete set of 59 commands, 30 replies, 17 pushes, six errors, and three stats subtypes. Valid command frames remain little-endian with v3 message framing selected by the v14 device-query request's target byte. Frames above 176 bytes, out-of-bounds offsets and malformed paths are rejected or bounded instead of reading stale buffer contents. Unused name padding is zero. Invalid UTF-8 at text-only API boundaries becomes empty rather than exposing an invalid `str`. The 16-slot offline mailbox evicts the oldest channel entry first and otherwise discards new arrivals; the waiting push still follows upstream even when the frame is dropped.
- Repeat defaults off; explicit repeat activation in set-radio requires an allowed frequency. RX delay uses the pinned configurable `pow(base, 0.85f - score)` expression; flood/direct retry sample `[0, 5 * truncate(airtime * factor)]` without adding transport code bytes to the estimated length. Flood timeout is `500 + 16 * airtime`; direct is `500 + (6 * airtime + 250) * ((path & 63) + 1)`. Dirty contacts wait 5 s with strict wrap-aware 32-bit expiry. Base `onSendTimeout` remains a no-op.

## Open parity and integration items

- ~~The existing BaseChatMesh allocator and advertised capacity are fixed to 32 permanent contacts (eight transient), not the upstream companion's default 100 or a board override.~~ **Superseded by the M4 review 1 contract update:** the capacity is runtime (`max_contacts`, default header `MAX_CONTACTS` 32); companion and secure chat call `BaseChatMesh.set_capacity(…, 100)` before loading, giving the upstream examples' 100 permanent + 8 anonymous slots, and the companion device query advertises 50.
- Upstream companion uses `ContactInfo.flags` for remote CLI/telemetry, not `ClientACL`. It uses a send override and default scope tuple, not a `RegionMap`. No unpinned `ClientACL`/`RegionMap` management CLI was invented. Tests cover the actual contact permission and the regional scope frames.
- Key export/import are translated for both default-enabled and selectable-disabled build configurations (review 1). Startup selects the first-boot identity through a mockable identity source with the upstream reserved-prefix retry policy (review 10). No device key or production ID appears in the tests. `Public`'s pinned, published interoperability PSK is not a private credential.
- ~~Optional Wi-Fi/display/buzzer commands, filesystem rescue `ls`/`cat`/`rm`, raw console echo, post-reset delay, boot-built default scope and board-specific radio/GPS startup defaults are either to be supplied by the M5 binding or not implemented. Shared radio/GPS helper behavior and own CLI command formatting need differential review, including TZ/ADC formatting.~~ **Superseded by the M4 review 1 and review 2 contract updates:** buzzer, Wi-Fi and UI preference commands, the full rescue CLI (echo, 80-byte polling buffer, `ls`/`cat`/`rm`/`rebuild`/`erase`), the boot-built default flood scope startup policy, ADC/TZ formatting and `attachDynamicPrefs` are implemented as host-testable role behaviour (see the sections at the end of this document). Physical Wi-Fi/display/buzzer peripheral operations, UART binding and Arduino integration remain M5 platform bindings.
- Historical draft note (superseded by the review-15 contract update): the host model now exposes primary and secondary volumes through `CompanionFileOps`, startup automatically runs `migrate_secondary` when a secondary volume is available, and identity/preferences stay primary while contacts/channels/packed blobs use the selected data volume. Physical mount/locking order and LittleFS traversal/stat reporting remain M5.
- Inherited core constraints still apply (known delivery/buffer behavior, pending replies flushed after Dispatcher, base imported-advert behavior). Contact-share command checks the blob and packet allocation before replying; the reply still does not attest RF transmission. Legacy priority/connection behavior and trace-path limits need controller differential checks.

## Evidence to collect

`tests/unit/companion_mesh_tests.blood` contains 17 source-derived tests, including a real `MeshNode` receive test, the companion Dispatcher adapter with a `StaticPoolPacketManager`, settings and mailbox frame bytes, storage restart/migration, advert fields, replay permission, scope, and separate timeout/retransmit cases. No Blood compiler, build, tests, oracle, RF, network, or hardware ran in the worker. Static comparison found no differences in the numeric wire constants. Controller should run the scoped unit file and the full suite, then add pinned differential traces for command responses, channel/offline frames, ACK sequence, and store interoperability before a parity sign-off.


#### Slice 19 contract (folded from the worker draft, 2027-01-01; historical worker draft — the code, the controller integration notes below and docs/evidence logs are the verified contract, so the status lines inside this draft are superseded)

> Controller note: the modules live in namespace `meshblood.core` (the worker draft and its tests said `meshblood.roles`; renamed so core types resolve without qualification). Controller fixes: generic role structs declare `+ Discard` on their type parameters (struct headers do not get it implicitly); duplicate REQ_TYPE_*/RESP_SERVER_LOGIN_OK constants removed from repeater (reused from base_chat_mesh.blood); explicit `.clone()`s for moved values; `mut r` on format_neighbors_reply; RepeaterCliFlags struct replacing two bool params; test expectations corrected against upstream (path_len zero-hop encoding, rate limiter initial window [0, secs), CayenneLPP addVoltage truncation 4.2f*100=419, telemetry order voltage/sensors/temp, fromHex("zz")=zeros, "get acl" fallthrough to CommonCLI "??: acl", uptime from loop-accumulated uptime_millis, ACL 6-byte pubkey prefix bytes).

# Slice 19 draft — simple_repeater application role

Status: authored for controller integration; uncompiled and unverified. Pinned MeshCore:
`0ec908371c9e3e6c9244edff323990cfcf794a88`. Scope is `examples/simple_repeater/MyMesh.{h,cpp}`
(271 + 1519 lines) and `examples/simple_repeater/RateLimiter.h` (22 lines). Arduino `main.cpp`
is M5 and out of scope.

Files:

- `src/roles/repeater_mesh.blood` — `meshblood.roles` production translation.
- `tests/unit/repeater_mesh_tests.blood` — 24 host tests with mock board/sensors/radio
  driver/filesystem, shared `MockClock`/`MockRng`/`MockManager`/`MockRadio`/`MockRtc`/
  `MeshTestHost`/`SimpleMeshTables`, and one full `MeshNode` + `MockRadio` loop test.

## What upstream is

`MyMesh : public mesh::Mesh, public CommonCLICallbacks` — the whole repeater: the Mesh hook
overrides (`allowPacketForward`, retransmit delays, `onRecvPacket` region selection, anon/peer
advert/path/control callbacks), the CommonCLI callback bodies (prefs save, adverts, stats,
identity, regions, neighbours, temp radio), the ACL (`setperm`, `get acl`, login), the region
load state machine, telemetry (CayenneLPP self entries + subscriber delta pushes), the packet
log, neighbour table and the `loop()` (advert timers, temp radio, sensor read, lazy ACL save,
uptime). `RateLimiter` is a 4-line window counter used for anonymous requests and discovery.

It does **not** use `BaseChatMesh`: peer lookups come from the ACL through
`searchPeersByHash`/`getPeerSharedSecret`, text messages are admin CLI commands, and the
inherited `onGroupDataRecv`/`onAckRecv`/`onTraceRecv`/... are the empty Mesh defaults.

## Blood shape

`meshblood.roles.RepeaterMesh<F, B, S, K, G, C, M, A, D>` owns its services and state and
implements `MeshHooks` + `HostServices`:

| Param | Seam | Source |
| --- | --- | --- |
| `F` | `meshblood.core.FileStore` + `RepeaterFileOps` | prefs/ACL/regions/identity/log files; `remove_file`/`format_filesystem` (FileStore has neither) |
| `B` | `RepeaterBoard` + `CliBoard` + `StatsBoard` | MainBoard: battery (both spellings), `get_mcu_temperature`, ADC multiplier, CLI board hooks |
| `S` | `RepeaterSensors` + `CliSensors` | SensorManager: `query_sensors(perm_mask, dest)` appends LPP entries; CLI sensor settings/GPS |
| `K` | `RtcClock` + `CliClock` | RTClib wall clock (read + set for the CLI) |
| `G` | `Rng` | platform RNG |
| `C` | `MillisecondClock` | uptime millis |
| `M` | `PacketManager` + `OutboundTotal` | static pool; `get_outbound_total` is the upstream `_mgr->getOutboundTotal()` |
| `A` | `AirtimeEstimator` | radio airtime for the retransmit delays |
| `D` | `RepeaterRadioDriver` + `RadioDriverStats` | `radio_driver`: params/tx power/RX gain/reset + RSSI/SNR/packet counters |

Two extra traits are declared next to the role: `RepeaterTables` (duplicate counters +
`reset_stats`, implemented for `SimpleMeshTables`; the role's stats/flush/loop require
`T: MeshTables + RepeaterTables`) and `RepeaterFileOps`. `RepeaterRadioSnapshot` is a
`Radio` implementation carrying the cached noise floor so `StatsFormatHelper.format_radio_stats`
can be called without the radio sibling; `RepeaterClock` is an `RtcClock` value snapshot used
for `Mesh.create_advert` (the role may not pass itself and its own `rtc` field together).

Storage layout is unchanged: identity `"${identity_dir}/_main.id"` (96 bytes, prv||pub through
`LocalIdentity.write_to_stream`), `/prefs.json` + legacy `/com_prefs` through
`CommonCli.load_prefs`/`save_prefs`, `/s_contacts` via `ClientACL`, `/regions2` via
`RegionMap`, `/packet_log` text.

## Public API (exact)

`RepeaterMesh.new(move self_id, move rng, move clock, move mgr, move airtime, move rtc,
move board, move sensors, move radio_driver, move fs)`;
`RepeaterMesh.new_with_options(..., neighbour_capacity: u64, identity_dir: str,
default_flood_scope_name: str)` (models `MAX_NEIGHBOURS`, the IdentityStore dir and the optional
`DEFAULT_FLOOD_SCOPE_NAME`). Defaults reproduce the upstream constructor: 915/250/10/5/20 dBm,
`airtime_factor` 1.0, `rx_delay_base` 0.0, `tx_delay_factor` 0.5, `direct_tx_delay_factor` 0.3,
`advert_interval` 1 (2 min), `flood_advert_interval` 47 h, `flood_max`/`flood_max_unscoped` 64,
`flood_max_advert` 8, `loop_detect` minimal, bridge defaults, name `"repeater"`, password
`"password"`, `advert_loc_policy` prefs, `rx_boosted_gain` 0 unless the build selects
SX1262/SX1268 (then `SX126X_RX_BOOSTED_GAIN` if defined else 1), FEM rx 1 / tx 0.

```
RepeaterMesh.begin(mut r)                                  // prefs, ACL, regions, default scope, radio params, timers, ADC
RepeaterMesh.load_identity / save_identity / new_identity / load_or_create_identity
RepeaterMesh.create_self_advert(mut r, mut m, mut d) -> Option<Packet>
RepeaterMesh.send_self_advertisement(mut r, delay_millis: i32, flood: bool)
RepeaterMesh.update_advert_timer / update_flood_advert_timer / is_hidden_node / has_pending_work
RepeaterMesh.allow_packet_forward(r, pkt) / is_looped(r, pkt, max_counters)
RepeaterMesh.get_retransmit_delay / get_direct_retransmit_delay / extra_ack_transmit_count / calc_rx_delay
RepeaterMesh.put_neighbour / format_neighbors_reply / remove_neighbor
RepeaterMesh.telem_reset / telem_add_voltage / telem_add_temperature / telem_query_sensors / telem_has_changed
RepeaterMesh.search_peers / peer_secret / recv_advert / recv_anon_data / recv_peer_data /
                recv_peer_path / recv_control_data
RepeaterMesh.handle_login_req / handle_anon_regions_req / handle_anon_owner_req / handle_anon_clock_req
RepeaterMesh.handle_request(mut r, client_idx, sender_timestamp, payload, recv_region, stats) -> Vec<u8>
RepeaterMesh.handle_command_core(mut r, sender_timestamp, command, stats) -> str
RepeaterMesh.handle_command(mut r, mut m, mut d, sender_timestamp, command) -> str   // answers, then flush
RepeaterMesh.apply_cli / apply_temp_radio_params / start_regions_load / discover_request
RepeaterMesh.flush(mut r, mut m, mut d)                    // ops -> requests -> sends
RepeaterMesh.r#loop(mut r, mut m, mut d)                   // advert timers, temp radio, telemetry, lazy ACL, uptime
RepeaterMesh.format_stats_reply / format_radio_stats_reply / format_packet_stats_reply
RepeaterMesh.clear_stats / sync_radio / log_rx / log_tx / log_tx_fail / log_packet_line / dump_log_file
RepeaterMesh.set_tx_power / set_rx_boosted_gain
repeater_dispatch_stats(d, role_err, direct_dups, flood_dups) -> RepeaterDispatchStats
repeater_make_cli(mut r, stats, regions_save_ok, rx_gain_ok) -> RepeaterCli
repeater_send_flood_scoped / repeater_send_flood_reply
repeater_recv_region / repeater_region_is_wildcard / repeater_cstr / repeater_log_date_time
repeater_airtime_budget_factor / repeater_interference_threshold / repeater_cad_enabled /
repeater_agc_reset_interval                     // prefs-driven DispatcherHost policy values
lpp_data_size / lpp_multiplier / lpp_is_signed / lpp_get_float / lpp_put_float / repeater_find_telem_value
RateLimiter.new(maximum, secs) / RateLimiter.allow(mut l, now)
```

Driver contract (M5): `MeshNode.begin`; each pass `MeshNode.r#loop` → `RepeaterMesh.r#loop` →
`RepeaterMesh.flush`; `RepeaterMesh.sync_radio(role, radio)` next to the loop (noise floor/RSSI/
SNR cache); local serial commands through `RepeaterMesh.handle_command` (timestamp 0);
`RepeaterMesh.begin` after `MeshNode.begin`; identity through
`load_or_create_identity` (the upstream `main.cpp` block) before `begin`.

## CLI composition

Blood rejects passing a struct together with its own fields, and `CommonCli.handle_command`
takes callbacks plus prefs/board/sensors/regions/rtc as siblings. The role therefore builds a
`RepeaterCli` snapshot per invocation (`repeater_make_cli`) implementing
`CommonCliCallbacks`: the synchronous answers are rendered by the role before the call
(stats-core/radio/packets, neighbours text, firmware strings, self id, pre-executed
`erase`/`region save` results; `set radio.rxgain` is parsed by `CommonCli`, then the role
calls the radio driver synchronously and persists preferences before echoing the driver
result) and every side effect is recorded as an intent that `RepeaterMesh.apply_cli`
applies afterwards. `RepeaterMesh.handle_command_core`
keeps the upstream `MyMesh::handleCommand` branches (region-load lines, `setperm`, `get acl`,
`discover.neighbors`, the optional 3-byte `xx|` companion prefix) and then calls
`CommonCli.handle_command`. Over-the-air admin CLI (`onPeerDataRecv` TXT) runs the same core
with zeroed dispatcher stats (stats-* commands are serial-only upstream, gated on
`sender_timestamp == 0`).

## Deviations (also for the parity ledger)

1. **Callbacks adapter.** `CommonCliCallbacks` is implemented by `RepeaterCli`, not by the
   role, because the callback bodies need the role's dispatcher/tables/radio and cannot be
   reached from a `c: Self` callback signature. Every upstream callback is present; effects
   happen after `CommonCli.handle_command` returns instead of inside the callback.
2. **Deferred send/ops intents.** Hooks cannot reach `Mesh<T>`/`Dispatcher`. Adverts, PATH
   returns, datagrams, ACKs, control packets and telemetry pushes are recorded in
   `pending_sends`; queued PEER REQs in `pending_requests` (served at flush so GET_STATUS sees
   live counters/tables); `clear stats` and a late region save in `pending_ops`. `flush` builds
   and sends them in the same pass, in order (ops → requests → sends). Upstream's NULL/short
   checks are preserved: a refused build consumes the intent without sending.
3. **`recv_pkt_region`.** `MyMesh::onRecvPacket` cannot be installed through the fixed
   `MeshNodeHost`. The identical value (`find_match(pkt, REGION_DENY_FLOOD)` for transport
   floods, wildcard unless denied for floods, NULL otherwise) is stored in
   `filter_recv_flood_packet` (mut receiver, called before any forwarding decision) and cleared
   on entry to the direct-packet hooks. Reply helpers take the region reference explicitly.
4. **Statistics sources.** `_err_flags` lives in `Dispatcher`: role-level bits (`ERR_EVENT_DIAG1`
   from a bad UTF-8 text) are kept in `role.err_events` and ORed with `d.err_flags` when the
   stats snapshot is built. GET_STATUS duplicate counters come from
   `RepeaterTables.repeater_*_dups()` (SimpleMeshTables). A `Dispatcher` snapshot
   (`RepeaterDispatchStats`) carries air times, sent/recv counters and error flags; PEER REQs
   are served at flush so those values are live.
5. **Radio access.** The role does not own the radio sibling. Noise floor (stats,
   `logRx`) comes from `sync_radio`'s cache; RSSI/SNR come from `RadioDriverStats` except the
   packet log, which uses the cache like upstream's `_radio->getLastSNR/RSSI`. Upstream's
   `_radio->getEstAirtimeFor` in the retransmit delays is `AirtimeEstimator`.
6. **`erase`, `set radio.rxgain`, `region save` results.** These replies depend on a
   synchronous result from storage/driver. `erase` and `region save` run the format /
   `RegionMap.save` before `CommonCli.handle_command` and `RepeaterCli` echoes the result
   (`format_file_system` itself returns false and is never reached). `set radio.rxgain` is
   parsed by `CommonCli` (which records the request), then the role calls the radio driver
   synchronously and the driver's bool determines `OK`/`Error: unsupported`; preferences are
   persisted after the driver call (review 10). For `region save` the map is unchanged by the
   command; the only difference is that the regions file is written before `prefs.json`
   (upstream writes `discovery_mod_timestamp` + prefs first).
7. **FileStore is whole-file.** `erase_log_file` uses `RepeaterFileOps.remove_file`; the packet
   log is read/extended/written back (8 KiB cap, upstream appends); `dump_log_file` and
   `get acl` append to `role.serial_log` (a `str`) for the platform serial instead of printing.
   `format_filesystem` uses the M5 filesystem binding. `ClientACL` truncation semantics are
   those of slice 15.
8. **Identity store.** `load_identity`/`save_identity` read/write
   `"${identity_dir}/_main.id"` directly through the role's `FileStore` (value filesystems
   cannot hand ownership to `IdentityStore.new`, which consumes the store). Layout is the
   `write_to_stream` 96-byte prv||pub order. `load_or_create_identity` reproduces main.cpp's
   10-retry reserved-prefix loop using `Rng` seeds (`LocalIdentity.from_seed`).
9. **CayenneLPP.** The external library is replaced by a 180-byte buffer with the same
   `[channel, type, big-endian value]` records for `addVoltage` (0.01 V, LPP 116) and
   `addTemperature` (0.1 C, LPP 103); `LPPDataHelpers` `getDataSize`/`getMultiplier`/`isSigned`/
   `getFloat`/`putFloat` are ported for `telemHasChanged`/`findTelemValue`. `endianness` and
   integer truncations match the upstream helpers. `querySensors` is the `RepeaterSensors` seam
   (the sensor manager writes into the tail of the same buffer).
10. **`MAX_NEIGHBOURS` / `DEFAULT_FLOOD_SCOPE_NAME` / `firmware` constants** are runtime role
    options (capacity 50 default, as on heltec_v4; 0 disables the table) and module constants.
    `neighbours` ordering uses stable selection/insertion sorts (upstream `std::sort` tie order
    is unspecified). GET_NEIGHBOURS result buffer is 130 bytes, reply entries `prefix + 4 + 1`.
11. **`isLooped` bounds.** A path window that would exceed the 64-byte path stops counting
    instead of reading past the array (upstream reads `path` while `hash_count` says so).
12. **`calc_rx_delay`** uses binary64 `pow` (upstream `pow(float,float)`) before truncation;
    `rx_delay_base <= 0` returns 0 as upstream.
13. **No `onRawDataRecv`/group/ack work** — upstream MyMesh leaves them as Mesh defaults; the
    same six empty hooks are implemented.
14. **`_logging` hooks.** `log_rx/log_tx/log_tx_fail/log_rx_raw` exist on the role with the
    upstream line formats, but the fixed `MeshNodeHost` installs empty log hooks, so the packet
    log is only reachable from a role-aware DispatcherHost adapter (M5 wiring note).

## Guarded / out-of-scope regions

- `WITH_RS232_BRIDGE` / `WITH_ESPNOW_BRIDGE` (`RS232Bridge`, `ESPNowBridge`, `bridge.*` calls in
  `begin`/`loop`/`logRx`/`logTx`, `setBridgeState`, `restartBridge`, bridge capability bits in
  the anon clock reply): **not translated**; `RepeaterCli` records `bridge_state`/`restart_bridge`
  and the role ignores them; feature bits stay clear. CLI bridge prefs/commands still work
  through `CommonCli` (build options are runtime `CommonCli` fields).
- `USE_LR2021` `configSideDetectors`: not translated; callback records and returns false.
- `ENV_INCLUDE_GPS == 1` `applyGpsPrefs()` and the GPS CLI aliases: host-tested startup policy —
  `RepeaterMesh.begin` (flag `env_include_gps`) writes the legacy `gps_interval` setting when the
  sensor exposes a value for it (including zero), then `common_gps_apply`; the role CLI derives
  `gps_aliases` from the same flag. Physical sensor registry/GPS driver calls are M5.
- `board.attachDynamicPrefs(_prefs.getCustom())`: M5 board binding.
- Arduino/SPIFFS/LittleFS/InternalFS specifics, `Serial`, display and `main.cpp`: M5.
- `MESH_DEBUG*` prints: omitted, as elsewhere in the translation.

## Tests (`tests/unit/repeater_mesh_tests.blood`, 24) — historical count 20 in the worker draft; controller run has 24

`repeater:` RateLimiter window; advert bytes (type/name/lat-lon, pubkey prefix, allocation);
constructor defaults + ver/role/board CLI; allow_packet_forward (scope NULL, disable_fwd, hop
limit 64, loop detect minimal/strict/off); retransmit/direct delays (bounds, RNG draw,
factor 0), extra acks, calc_rx_delay; setperm + get acl + serial-only gate; lazy ACL save on
timer; region CLI (put/save/default/list/remove/def) and disk write; region load indented lines
(flags 'F'); stats-core/radio/packets strings; REQ_TYPE_GET_STATUS 60-byte reply fields;
telemetry reply (voltage, temperature, guest mask, sensor entry); login (13 bytes, admin,
replay, wrong password); anon clock/owner + 4-per-window limiter + disable_fwd bit; peer REQ
queued → flush PATH return (priority 1, 300 ms, last_req_timestamp); admin CLI over the air
(CLI_DATA datagram, 600 ms, echo guard, plain-text ACK 200 ms); non-admin ignored, bad UTF-8
sets ERR_EVENT_DIAG1; control DISCOVER_REQ → zero-hop response with widened delay, hidden node
refusal; neighbours (record/format/GET_NEIGHBOURS/remove); advert reception rules (zero-hop,
1-hop, chat type); loop local advert timer; advert.zerohop/advert CLI; prefs + identity
persistence across `begin`; MeshNode + MockRadio end-to-end (flood advert → neighbour, forward
queued with self hash). All inputs are synthetic seeds and mock services. None was compiled or
executed by the author.

#### Slice 20 contract (folded from the worker draft, 2027-01-01; historical worker draft — the code, the controller integration notes below and docs/evidence logs are the verified contract, so the status lines inside this draft are superseded)

# Slice 20 draft — simple_room_server application role

Status: authored for controller integration; uncompiled and unverified. Pinned MeshCore:
`0ec908371c9e3e6c9244edff323990cfcf794a88`. Scope is
`examples/simple_room_server/MyMesh.{h,cpp}` (239 + 1092 lines). Arduino `main.cpp`
(identity boot loop, serial console, display/Ethernet, initial advert) is M5 and out of
scope.

Files:

- `src/roles/room_mesh.blood` — `meshblood.core` production translation.
- `tests/unit/room_mesh_tests.blood` — 16 host tests with local board/sensors/radio
  driver/filesystem/RTC doubles and the shared `MockClock`/`MockRng`/`MockManager`/
  `SimpleMeshTables`; one full `Mesh` + `Dispatcher` flush and one loop/flush push.
- This contract.

The room server has no explicit history request at this pin: history is the per-post
push queue (a post newer than the client's `sync_since`, delayed `POST_SYNC_DELAY_SECS`,
and never pushed back to its author), and the unsynced count is the trailing byte on a
direct keep-alive ACK. `getUnsyncedCount` is exposed as `RoomMesh.get_unsynced_count`.

The role uses SHA-256 for ACK hashes and post pushes and `Mesh.create_*` for signed
adverts, encrypted datagrams/requests and transport scope codes. The M5 crypto
deployment gate in `docs/crypto-assurance.md` applies. Nothing here was built, executed,
or run on hardware; do not treat the host paths as security evidence.

## What upstream is

`MyMesh : public mesh::Mesh, public CommonCLICallbacks` — the whole room server: the Mesh
hook overrides (`allowPacketForward`, `onRecvPacket` region selection,
`onAnonDataRecv` login, `searchPeersByHash`/`getPeerSharedSecret`, `onPeerDataRecv` TXT
CLI/posts and REQ handling, `onPeerPathRecv`, `onAckRecv`), the CommonCLI callback bodies
(prefs save, adverts, stats, identity, regions, logging, temp radio), the ACL
(`setperm`, `get acl`, login), the region load state machine, a cyclic post queue with
round-robin push/ACK tracking, the room packet log and the `loop()` (push scheduling,
advert timers, temp radio, lazy ACL save, uptime). It does **not** use `BaseChatMesh`:
peer lookup comes from the ACL through `searchPeersByHash`/`getPeerSharedSecret`, and
text messages are admin CLI commands or posts.

## Blood shape

`RoomMesh<F, B, S, K, G, C, M, A, D>` owns its services and state and implements
`MeshHooks` + `HostServices`, following the slice-19 repeater split:

| Param | Seam | Source |
| --- | --- | --- |
| `F` | `FileStore` + `RoomFileOps` | prefs/ACL/regions/identity/log files; `remove_file`/`format_filesystem` |
| `B` | `RoomBoard` + `CliBoard` + `StatsBoard` | MainBoard: battery, MCU temperature, ADC multiplier, CLI board hooks |
| `S` | `RoomSensors` + `CliSensors` | SensorManager: `query_sensors(perm_mask, dest)` appends LPP entries; CLI sensor settings/GPS |
| `K` | `RtcClock` + `CliClock` | RTClib wall clock (read + set for the CLI) |
| `G` | `Rng` | platform RNG |
| `C` | `MillisecondClock` | uptime millis |
| `M` | `PacketManager` + `OutboundTotal` | static pool; `get_outbound_total` is `_mgr->getOutboundTotal()` |
| `A` | `AirtimeEstimator` | radio airtime for retransmit delays |
| `D` | `RoomRadioDriver` + `RadioDriverStats` | params/tx power/RX gain/reset + RSSI/SNR/packet counters |

`RoomTables` (duplicate counters + reset, implemented for `SimpleMeshTables`) lets the
role's stats/flush/loop stay generic over `MeshTables`. `RoomRadioSnapshot` is a
`Radio` value carrying the cached noise floor for `StatsFormatHelper.format_radio_stats`;
`RoomClock` is an `RtcClock` snapshot for `Mesh.create_advert` (the role may not pass
itself and its own `rtc` field to one call).

Storage layout is unchanged: identity `"${identity_dir}/_main.id"` (96-byte
prv||pub through `LocalIdentity.write_to_stream`), `/prefs.json` + legacy `/com_prefs`
through `CommonCli.load_prefs`/`save_prefs`, `/s_contacts` via `ClientACL`,
`/regions2` via `RegionMap`, `/packet_log` text. Defaults reproduce the upstream
constructor: 915/250/10/5/20 dBm, `airtime_factor` 1.0, `rx_delay_base` 0.0,
`tx_delay_factor` 0.5, `direct_tx_delay_factor` 0.2, `advert_interval` 1 (2 min),
`flood_advert_interval` 47 h, `flood_max`/`flood_max_unscoped` 64, `flood_max_advert` 8,
`disable_fwd` **1**, name `"Test BBS"`, admin password `"password"`, guest password empty
unless supplied, `advert_loc_policy` prefs, `rx_boosted_gain` 0 unless the build selects
SX1262/SX1268 (then `SX126X_RX_BOOSTED_GAIN` if defined else 1), FEM rx 1 / tx 0.
`MAX_UNSYNCED_POSTS` defaults to 32 (role option); `ROOM_MAX_POST_TEXT_LEN` is 151 and
the per-post text buffer is 152 bytes, matching `PostInfo`.

## Public API (exact)

`RoomMesh.new(move self_id, move rng, move clock, move mgr, move airtime, move rtc,
move board, move sensors, move radio_driver, move fs)`;
`RoomMesh.new_with_options(..., max_unsynced_posts: u64, identity_dir: str,
guest_password: str, default_flood_scope_name: str)` (models `MAX_UNSYNCED_POSTS`, the
IdentityStore dir, the optional `ROOM_PASSWORD` and `DEFAULT_FLOOD_SCOPE_NAME` defines).

```
RoomMesh.begin(mut r)                                  // prefs, ACL, regions, default scope, radio params, timers, ADC
RoomMesh.load_identity / save_identity / new_identity / load_or_create_identity
RoomMesh.create_self_advert(mut r, mut m, mut d) -> Option<Packet>
RoomMesh.send_self_advertisement(mut r, delay_millis: i32, flood: bool)
RoomMesh.update_advert_timer / update_flood_advert_timer / is_hidden_node / has_pending_work
RoomMesh.allow_packet_forward(r, pkt)
RoomMesh.get_retransmit_delay / get_direct_retransmit_delay / extra_ack_transmit_count / calc_rx_delay
RoomMesh.store_post(mut r, author, post) / add_system_post(mut r, post) /
          get_unsynced_count(r, client_idx)
RoomMesh.search_peers / peer_secret
RoomMesh.recv_anon_data(mut r, mut pkt, secret, sender, data)
RoomMesh.recv_peer_data(mut r, mut pkt, typ, sender_idx, secret, data)
RoomMesh.recv_peer_path(mut r, mut pkt, sender_idx, secret, path, path_len, extra_type, extra) -> bool
RoomMesh.recv_ack(mut r, mut pkt, ack_crc) / process_ack(mut r, data) -> bool
RoomMesh.handle_request(mut r, client_idx, sender_timestamp, payload, stats) -> Vec<u8>
RoomMesh.handle_command_core(mut r, sender_timestamp, command, stats) -> str
RoomMesh.handle_command(mut r, mut m, mut d, sender_timestamp, command) -> str   // answers, then flush
RoomMesh.apply_cli / apply_temp_radio_params / start_regions_load
RoomMesh.flush(mut r, mut m, mut d)                    // ops -> requests -> sends
RoomMesh.r#loop(mut r, mut m, mut d)                   // pushes, advert timers, temp radio, lazy ACL, uptime
RoomMesh.format_stats_reply / format_radio_stats_reply / format_packet_stats_reply
RoomMesh.clear_stats / sync_radio / log_rx / log_tx / log_tx_fail / log_packet_line / dump_log_file
RoomMesh.set_tx_power / set_rx_boosted_gain
room_dispatch_stats(d, role_err, direct_dups, flood_dups) -> RoomDispatchStats
room_make_cli(mut r, stats, flags) -> RoomCli
room_send_flood_scoped / room_send_flood_reply
room_recv_region / room_region_is_wildcard / room_cstr / room_log_date_time
room_airtime_budget_factor / room_interference_threshold / room_cad_enabled /
room_agc_reset_interval                              // prefs-driven DispatcherHost policy values
RoomCli / RoomCliFlags / RoomAdvertRequest / RoomTempRadio / RoomDispatchStats /
RoomRadioSnapshot / RoomClock / RoomSend / RoomSendKind / RoomRoute / RoomRequest /
RoomStats / PostInfo / RoomTables
```
`RoomStats` is the 52-byte `ServerStats` (batt u16, queue u16, noise i16, rssi i16,
recv/sent u32, air/up secs u32, sent/recv flood/direct u32, err u16, last_snr i16,
direct/flood dups u16, posted/post_push u16). `RoomMesh.handle_request` returns the
sender-timestamp tag followed by the reply body, or an empty Vec for an unknown/refused
request. `handle_command_core` is the serial/over-the-air core; `handle_command` is the
serial driver entry and flushes intents.

Driver contract (M5): `MeshNode.begin`; each pass `MeshNode.r#loop` → `RoomMesh.r#loop` →
`RoomMesh.flush`; `RoomMesh.sync_radio(role, radio)` next to the loop; local serial
commands through `RoomMesh.handle_command` (timestamp 0); `RoomMesh.begin` after
`MeshNode.begin`; identity through `load_or_create_identity` (the upstream `main.cpp`
block) before `begin`.

## CLI composition

Blood rejects passing a struct together with its own fields, and
`CommonCli.handle_command` takes callbacks plus prefs/board/sensors/regions/rtc as
siblings. Per invocation the role builds a `RoomCli` snapshot implementing
`CommonCliCallbacks`: synchronous answers are rendered before the call (stats-core/radio/
packets, `"not supported"` neighbours, firmware strings, self id, pre-executed
`erase`/`region save` results; `set radio.rxgain` is parsed by `CommonCli`, then the role
calls the radio driver synchronously and persists preferences before echoing the driver
result) and every side effect is recorded as an intent that `RoomMesh.apply_cli` applies
afterwards. `handle_command_core` keeps the
upstream `MyMesh::handleCommand` branches (region-load lines, `setperm`, serial-only
`get acl`, `room.post`, the deprecated `set repeat on` reply, the optional 3-byte `xx|`
companion prefix), then calls `CommonCli.handle_command`. Over-the-air admin TXT CLI runs
the same core with zeroed dispatcher stats (stats-* commands are serial-only upstream).

## Deviations (also for the parity ledger)

1. **Callbacks adapter.** `CommonCliCallbacks` is implemented by `RoomCli`, not the role,
   because the callback bodies need the role's state and cannot be reached from a
   `c: Self` callback signature. Every upstream callback is present; effects happen after
   `CommonCli.handle_command` returns instead of inside the callback. `removeNeighbor`,
   bridge and side-detector callbacks are no-ops (MyMesh does not override them).
2. **Deferred send/ops intents.** Hooks cannot reach `Mesh<T>`/`Dispatcher`. Replies,
   PATH returns, datagrams, ACKs/multi-ACKs, control/CLI replies and post pushes are
   recorded in `pending_sends`; queued PEER REQs in `pending_requests` (served at flush so
   GET_STATUS sees live counters/tables); `clear stats` and a late region save in
   `pending_ops`. `flush` builds and sends them in the same pass, in order
   (ops → requests → sends). Refused builds consume the intent without sending.
3. **PushPost timing.** `pushPostToClient` computes the data, ACK hash, pending ACK and
   `push_post_timestamp` at push time, but the datagram build is deferred to `flush`.
   `flush` arms the ACK timeout and increments `_num_post_pushes` only after
   `createDatagram` succeeds, and clears `pending_ack` on failure, matching upstream's
   success checks. `next_push` is scheduled by the loop.
4. **`recv_pkt_region`.** `MyMesh::onRecvPacket` cannot be installed through the fixed
   `MeshNodeHost`. The identical value (`find_match(pkt, REGION_DENY_FLOOD)` for transport
   floods, wildcard unless denied for floods, NULL otherwise) is stored in
   `filter_recv_flood_packet` (mut receiver, called before any forwarding decision) and
   cleared on entry to the direct-packet hooks. Reply helpers take the region reference
   explicitly.
5. **Statistics sources.** `_err_flags` lives in `Dispatcher`; role-level bits
   (`ERR_EVENT_DIAG1` from bad UTF-8 text) are kept in `role.err_events` and ORed with
   `d.err_flags` when the snapshot is built. GET_STATUS duplicate counters come from
   `RoomTables.room_*_dups()` (SimpleMeshTables). A `Dispatcher` snapshot
   (`RoomDispatchStats`) carries air times, sent/recv counters, errors and duplicate counts.
   `ServerStats` is encoded little-endian at 52 bytes (natural C layout at the pin).
6. **Radio access.** The role does not own the radio sibling. Noise floor (stats,
   `log_rx`) comes from `sync_radio`'s cache; RSSI/SNR come from `RadioDriverStats` except
   the packet log, which uses the cache like upstream's `_radio->getLastSNR/RSSI`.
   Upstream's `_radio->getEstAirtimeFor` in retransmit delays is `AirtimeEstimator`.
7. **`erase`, `set radio.rxgain`, `region save` results.** These replies depend on a
   synchronous result from storage/driver. `erase` and `region save` run the format /
   `RegionMap.save` before `CommonCli.handle_command` and `RoomCli` echoes the result
   (`format_file_system` itself returns false and is never reached). `set radio.rxgain` is
   parsed by `CommonCli` (which records the request), then the role calls the radio driver
   synchronously and the driver's bool determines `OK`/`Error: unsupported`; preferences are
   persisted after the driver call (review 10). For `region save` the map is unchanged by the
   command; the only ordering difference is that the regions file is written before
   `prefs.json`.
8. **FileStore is whole-file.** `erase_log_file` uses `RoomFileOps.remove_file`; the packet
   log is read/extended/written back (8 KiB cap, upstream appends); `dump_log_file` and
   `get acl` append to `role.serial_log` (a `str`) for the platform serial instead of
   printing. `format_filesystem` uses the M5 filesystem binding. `ClientACL` truncation
   semantics are those of slice 15.
9. **Identity store.** `load_identity`/`save_identity` read/write
   `"${identity_dir}/_main.id"` directly through the role's `FileStore` (value filesystems
   cannot hand ownership to `IdentityStore.new`, which consumes the store). The layout is
   the `write_to_stream` 96-byte prv||pub order. `load_or_create_identity` reproduces
   main.cpp's 10-retry reserved-prefix loop using `Rng` seeds (`LocalIdentity.from_seed`).
10. **CayenneLPP.** The external library is replaced by a 180-byte buffer with the same
    `[channel, type, big-endian value]` records for `addVoltage` (0.01 V, LPP 116) and
    `addTemperature` (0.1 C, LPP 103); `querySensors` is the `RoomSensors` seam (the sensor
    manager writes into the tail of the same buffer). Float double-to-integer truncations
    match the upstream helpers (4200 mV -> 4.2f*100 -> 419).
11. **`MAX_UNSYNCED_POSTS` / option values.** The queue capacity is a role option
    (default 32, zero disables posting); the post buffer is fixed at 152 bytes with the
    upstream `StrHelper::strncpy(...,151)` truncation (150 chars + NUL). `ROOM_PASSWORD`
    is the `guest_password` option; empty default preserves the upstream quirk that an
    empty guest password matches a blank supplied password. `DEFAULT_FLOOD_SCOPE_NAME`
    auto-creates the default region with flood allowed. `ADVERT_NAME`, `ADMIN_PASSWORD`,
    firmware/version and radio defaults remain module constants (build defaults).
12. **Input guards and bytewise passwords.** An ANON_REQ payload shorter than 9 bytes is
    ignored instead of reading past the buffer. Login passwords are compared bytewise
    against the fixed pref buffers (C `strcmp` semantics), so invalid UTF-8 cannot fold to
    an empty string and match an empty guest password. GET_ACCESS_LIST requires payload
    length >= 3; a missing telemetry reserved byte is treated as 0; a status request with no
    payload returns empty. Payload log `[%02X -> %02X]` bytes are zero when shorter than the
    read offsets. These guards cannot change valid upstream frames.
13. **REQ serving point.** Non-keep-alive PEER REQs are queued and served by `flush` in the
    same loop pass; upstream called `handleRequest` inside `onPeerDataRecv`. This is what
    lets GET_STATUS report dispatcher counters/tables. Keep-alive requests, which need no
    counters, are handled in the hook.
14. **Room-specific methods.** `set_repeat on` is intercepted before CommonCli and returns
    the upstream deprecation string; `room.post` is matched as a 9-byte prefix; `get acl`
    prints only entries with permissions != 0 (admins and read-write) exactly as upstream.
    No repeater discovery/neighbour command is invented.
15. **`calc_rx_delay`** uses binary64 `pow` (upstream `pow(float,float)`) before truncation;
    `rx_delay_base <= 0` returns 0 as upstream.
16. **No `onRawDataRecv`/group/ack/trace work** — upstream MyMesh leaves them as Mesh
    defaults; the same empty hooks are implemented. The room's `onAckRecv` processes ACK
    CRCs and marks the packet do-not-retransmit.

## Guarded / out-of-scope regions

- `examples/simple_room_server/main.cpp`: identity boot block (represented by the role's
  identity helpers), `radio_init`, filesystem mount/IdentityStore, `sensors.begin`,
  serial command loop, `ENABLE_ADVERT_ON_BOOT`, Ethernet command path, `ui_task`/display,
  external watchdog, `board.onBootComplete`, RTC tick. **M5.**
- `board.attachDynamicPrefs(_prefs.getCustom())`: **M5 board binding** (omitted in `begin`).
- `ENV_INCLUDE_GPS == 1` `applyGpsPrefs()` and GPS CLI aliases: host-tested startup policy —
  `RoomMesh.begin` (flag `env_include_gps`) writes the legacy `gps_interval` setting when the
  sensor exposes a value for it (including zero), then `common_gps_apply`; the role CLI derives
  `gps_aliases` from the same flag. Physical sensor registry/GPS driver calls are M5.
- `MESH_DEBUG*` prints and `MESH_PACKET_LOGGING` (`logRxRaw`): omitted.
- Arduino `File::open(...,"a")` platform branches: replaced by whole-file read/write.
- WiFi/BLE/display/buzzer/serial console specifics: **M5**.
- `LPPDataHelpers` table helpers for telemetry subscription deltas are not used by the
  room; only the two self entries and the sensor query seam are translated.

## Tests (`tests/unit/room_mesh_tests.blood`, 16)

1. constructor defaults and `ver`/`get role`/`board` CLI;
2. self advert type/name/lat-lon and allocation;
3. anonymous admin login: 13-byte reply, ACL fields, shared secret, dirty expiry,
   path-return intent, replay and wrong-password refusal;
4. login password mapping (admin, guest_password read-write, allow_read_only guest) and
   blank-password ACL membership;
5. post queue cyclic storage, unique timestamps, wrap, `room.post` CLI and empty message,
   deprecated `set repeat on`;
6. loop round-robin push, push payload flags/pubkey/text, pending ACK hash, `next_push`
   and flush success (`num_post_pushes`, ACK timeout);
7. `process_ack` clears pending ACK and advances sync_since; expired ACK timeout increments
   `push_failures`;
8. direct keep-alive ACK appends the unsynced count and force-updates sync_since;
9. GET_STATUS 56-byte reply (tag + 52-byte ServerStats) field bytes and unknown request;
10. telemetry reply (voltage/temperature, guest mask, sensor entry) and admin-only
    access-list reply with 6-byte pubkey prefixes;
11. peer TXT plain post + ACK flood intent + retry semantics + guest ignored;
12. admin CLI over the air (`CLI_DATA` head + `ver` reply) and invalid UTF-8 DIAG1;
13. `setperm`, `get acl` serial print, bad-parameter errors and lazy ACL save on the loop;
14. region load lines/blank terminator and `region save` to `/regions2`;
15. prefs round-trip across `begin` and identity save/load;
16. forwarding policy (disable_fwd, hop limit), peer path storage and encoded ACK clearing.

All inputs are synthetic seeds and mock services. None was compiled or executed by the
author.

## Open parity and integration items

- The room server has no transport/scope filtering in `allowPacketForward` (unlike the
  repeater): only `disable_fwd` and flood hop limits, as upstream. `recv_pkt_region` is
  still maintained for reply scopes.
- M5 must bind `MeshNode`/`Dispatcher`/radio and provide a role-aware `DispatcherHost`
  adapter for the packet log hooks (`log_rx`/`log_tx`/`log_tx_fail`), as slice 19 noted.
- `format_stats_reply` and `format_radio_stats_reply` depend on dispatcher snapshots; the
  serial driver must pass a live snapshot (the role's `handle_command` does).
- `str_helper_ftoa`/stats formatting and shared CommonCli behavior need differential
  review with the pinned C++ as in slice 16; the room's own `get acl`/`stats-*` outputs
  have known-answer tests here.
- Identity boot is a main.cpp concern; the role exposes `load_identity` /
  `save_identity` / `load_or_create_identity` for the M5 driver but does not load the
  identity in `begin` (matching upstream `begin`, which only loads prefs/ACL/regions).
- `ENABLE_ADVERT_ON_BOOT` initial `sendSelfAdvertisement(16000,false)` is a main.cpp
  action; callers must invoke it if required.
- No Blood compiler, tests, oracle, RF, network, or hardware ran in the worker.


#### Slice 21 contract (folded from the worker draft, 2027-01-01; historical worker draft — the code, the controller integration notes below and docs/evidence logs are the verified contract, so the status lines inside this draft are superseded)

# Slice 21 contract — kiss_modem application role

Status: authored for controller integration; uncompiled and unverified. Pinned MeshCore:
`0ec908371c9e3e6c9244edff323990cfcf794a88`. Scope is `examples/kiss_modem/KissModem.h` (287 lines)
and `KissModem.cpp` (960 lines). `examples/kiss_modem/main.cpp` is the M5 platform binding and is
out of scope.

Files:

- `src/roles/kiss_modem.blood` — `meshblood.core` production translation.
- `tests/unit/kiss_modem_tests.blood` — 16 source-derived host tests with local serial, board,
  sensor, radio, RNG, clock and filesystem doubles.

## What upstream is

`KissModem` is a KISS TNC over an Arduino `Stream`: it parses and emits KISS frames (FEND/FESC
escaping), runs a two-slot encoded-frame output queue with non-blocking flushes, implements the
p-persistent CSMA transmit state machine (TXDELAY, P, SLOTTIME, TXTAIL, FULLDUPLEX), and exposes
MeshCore's SetHardware (0x06) command surface: identity, random, Ed25519 sign/verify, AES-128 +
HMAC encrypt/decrypt, X25519 key exchange, SHA-256, radio/tx-power configuration, statistics,
battery, MCU temperature, sensor LPP data, device name, ping, reboot, signal-report toggle,
capabilities, AGC reset interval, FEM RX/TX gain and radio RX boosted gain.

It is not a Mesh or Dispatcher subclass. `main.cpp` registers radio-driver callbacks, polls
`radio_driver.recvRaw()` into `onPacketReceived`, calibrates the noise floor every 2 s, runs the
board and drives `modem->loop()`. `KissModem` itself holds references to the serial, identity,
RNG, radio, board and sensor manager.

The protocol is documented in `docs/kiss_modem_protocol.md` at the same pin. There are no
KISS `CONFIG`/`NAME` text commands and no `PUSH_CODE` protocol in this upstream; the command set is
the standard KISS control bytes plus SetHardware 0x06. Radio parameters, signal-report state, AGC
interval and FEM/RX-gain state are volatile by upstream design. Only the identity is persisted
(by `main.cpp`'s `loadOrCreateIdentity()` through `IdentityStore`).

## Blood shape

`meshblood.core.KissModem<S, B, E, R, G, C, F>` owns its services and all state:

| Param | Seam | Upstream |
| --- | --- | --- |
| `S` | `KissSerial` | `Stream& _serial` (raw byte stream of Serial/Serial1) |
| `B` | `KissBoard` | `mesh::MainBoard& _board` (battery, MCU temp, reboot, board CLI, delay) |
| `E` | `KissSensors` | `SensorManager& _sensors` (querySensors into a CayenneLPP buffer) |
| `R` | `KissRadio` | `mesh::Radio& _radio` plus the radio_driver callbacks main.cpp registers |
| `G` | `meshblood.core.Rng` | `mesh::RNG& _rng` |
| `C` | `meshblood.core.MillisecondClock` | Arduino `millis()` (32-bit word at the target) |
| `F` | `meshblood.core.FileStore` | `IdentityStore` filesystem used by main.cpp's identity block |

The struct header declares `+ Discard` on every type parameter; function and impl headers do not.

`KissSerial` exists because the role needs upstream's byte-stream operations
(`available`, `read`, `availableForWrite`, `write`, `flush`). `BaseSerialInterface` is the framed
companion/repeater host contract and has none of those operations, so a KISS UART binding
implements `KissSerial` instead. KISS framing is entirely role logic.

`KissRadio` folds the upstream `mesh::Radio` methods and every `SetRadioCallback` style function
pointer into one trait. Presence of an optional callback (the null-pointer checks in
`handleSetRadio`, `handleSetTxPower`, `handleGetCurrentRssi`, `handleGetStats`) is reported by
`has_set_radio`, `has_set_tx_power`, `has_get_current_rssi` and `has_get_stats`;
`rx_boosted_gain_supported` mirrors `radio_driver.supportsRxBoostedGain()` (main.cpp registers the
set/get boosted-gain callbacks only when it is true). `pollRadioRx` is implemented in the role as
`KissModem.poll_radio_rx` using `KissRadio.recv_raw`, `get_last_snr` and `get_last_rssi`.

Constants keep the upstream names and values: `KISS_FEND` 0xC0, `KISS_FESC` 0xDB, `KISS_TFEND`
0xDC, `KISS_TFESC` 0xDD; frame caps 512/255/1030/2060; defaults TXDELAY 50, P 63, SLOTTIME 10,
TXTAIL/FullDuplex 0; all `HW_CMD_*`, `HW_RESP_*`, `HW_ERR_*`, `HW_CAP_*`, `HW_FEM_*`, AGC limits
and `KISS_FIRMWARE_VERSION` 2. `kiss_hw_resp(cmd)` is upstream `HW_RESP(cmd)` = `cmd | 0x80`.

State mirrors the class fields: RX parser (`rx_buf[512]`, `rx_len`, `rx_escaped`, `rx_active`),
pending data (`pending_tx[255]`, `pending_tx_len`, `has_pending_tx`), KISS parameters (`txdelay`,
`persistence`, `slottime`, `txtail`, `fullduplex`), TX state (`tx_state` enum + `tx_timer`),
cached `KissRadioConfig` (`freq_hz`, `bw_hz`, `sf`, `cr`, `tx_power`), AGC state, four-slot
`fem_ops` queue, two-slot `tx_frame_buf` (flat 2060 bytes), per-slot lengths/written cursors and
head/tail/count, busy/done flags. The upstream `_tx_hw_payload` scratch is a stack local in
`queue_hardware_frame`.

Identity: role-owned `self_id: LocalIdentity` and `identity_dir: str` default `"/identity"`.
`load_identity`/`save_identity`/`new_identity`/`load_or_create_identity` reproduce main.cpp's
`IdentityStore` block: file `"${identity_dir}/_main.id"`, 96 bytes in the Stream order
(pub 32 then expanded prv 64), generated from `Rng` seeds, retry while the public key starts
0x00/0xFF (initial draw plus at most 10 retries = 11 candidates total; if all are reserved the
11th is saved; upstream loops unboundedly).

## Public API (meshblood.core)

Roles/functions use the upstream names in snake_case:

```
KissModem.new(move self_id, move rng, move clock, move serial, move radio, move board, move sensors, move fs)
KissModem.begin(mut k)
KissModem.r#loop(mut k)
KissModem.on_packet_received(mut k, snr: i8, rssi: i8, packet: [u8])
KissModem.poll_radio_rx(mut k)                        // main.cpp pollRadioRx
KissModem.is_tx_busy(k) -> bool
KissModem.is_actually_transmitting(k) -> bool
KissModem.is_host_output_backed_up(k) -> bool
KissModem.load_identity / save_identity / new_identity / load_or_create_identity
KissModem.reset_output_queue / pop_tx_frame / try_flush_frames / queue_frame
KissModem.queue_hardware_frame / queue_pending_busy_error / queue_pending_tx_done
KissModem.set_tx_done_pending / write_hardware_frame / write_hardware_error
KissModem.process_frame / handle_hardware_command
KissModem.handle_get_identity / handle_get_random / handle_verify_signature / handle_sign_data
KissModem.handle_encrypt_data / handle_decrypt_data / handle_key_exchange / handle_hash
KissModem.handle_set_radio / handle_set_tx_power / handle_get_radio / handle_get_tx_power
KissModem.handle_get_version / handle_get_current_rssi / handle_is_channel_busy
KissModem.handle_get_airtime / handle_get_noise_floor / handle_get_stats / handle_get_battery
KissModem.handle_ping / handle_get_sensors / handle_get_mcu_temp / handle_reboot
KissModem.handle_get_device_name / handle_set_signal_report / handle_get_signal_report
KissModem.handle_get_capabilities / handle_set_agc_reset_interval / handle_get_agc_reset_interval
KissModem.handle_set_fem_state / handle_get_fem_state / handle_set_rx_boosted_gain
KissModem.handle_get_rx_boosted_gain
KissModem.query_fem_gain(mut k, bit) -> Option<bool>
KissModem.set_fem_gain(mut k, bit, enable) -> bool
KissModem.read_fem_state(mut k) -> (u8, u8)
KissModem.queue_fem_reply / apply_fem_state / enqueue_fem_op / process_fem_ops
KissModem.process_tx / maybe_reset_agc
kiss_encode_frame(type, data, mut dest) -> u64
kiss_hw_resp(cmd) -> u8
```

Traits: `KissSerial`, `KissBoard`, `KissSensors`, `KissRadio`. Value types: `KissRadioConfig`,
`KissFemOp`, `KissTxState` (`Idle`, `WaitClear`, `SlotWait`, `Delay`, `Sending`,
`DonePending`), `KissFemOpKind` (`Set`, `Get`, `Error`).

A `MeshHooks` implementation exists on the role with the upstream `mesh::Mesh` defaults
(forward false, zero delays, no peer/channel matches, all receive hooks empty). Upstream
KissModem is not a Mesh subclass and overrides none of them; they are provided only so the role
satisfies a MeshHooks-aware host. The role is not driven through `MeshNode` (it owns no packet
manager and sends raw radio frames).

## Behaviour reproduced

- **KISS framing/parser:** FEND starts/ends frames; a frame is processed on the next FEND only
  when `rx_active && rx_len > 0`; FESC sets the escape flag; TFEND/TFESC unescape, any other byte
  after FESC is discarded; a 512-byte frame without FEND resets the parser. A single byte after
  FEND is a type byte (port high nibble, command low nibble); nonzero port and 0xFF Return are
  ignored. Data frames carry a 1..255-byte packet and are refused with `Error/TxBusy` when a
  packet is already pending. TXDELAY/PERSISTENCE/SLOTTIME/TXTAIL/FULLDUPLEX take their first
  payload byte when present. SetHardware needs a sub-command byte; the rest is dispatch.
- **Encoding/queue:** `kiss_encode_frame` writes FEND, escaped type, escaped data, FEND; FEND ->
  FESC TFEND, FESC -> FESC TFESC; it returns 0 unless the whole frame fits. Two 1030-byte encoded
  slots; a full queue first tries to flush, then remembers a pending `Error/TxBusy` (unless the
  caller suppresses it) and returns false. `try_flush_frames` writes at most what
  `availableForWrite` grants, never blocks, keeps a per-slot written cursor for partial writes,
  and pops complete frames. `queue_hardware_frame` refuses data longer than 512 bytes and queues
  SetHardware (0x06) + sub-command + data.
- **Loop:** flush at entry; drain `serial.available()` bytes; then `process_tx`,
  `process_fem_ops`, `maybe_reset_agc`, flush again, `queue_pending_busy_error`.
- **CSMA/TX:** Idle + pending enters WaitClear (half duplex) or Delay (full duplex);
  WaitClear generates one RNG byte and goes Delay when `rand <= persistence`, else SlotWait;
  if the radio is receiving it waits for airtime(255)*3/2 then Delay. SlotWait waits
  `slottime * 10` ms then retries WaitClear. Delay waits `txdelay * 10` ms then starts
  `send_raw`; failure sets TxDone 0. Sending completes on `is_send_complete` (TxDone 1) or after
  `airtime(pending_len) * 3/2` ms (on_send_finished + TxDone 0). DonePending queues TxDone
  without dropping it under backpressure, then clears the pending packet and returns Idle.
  `txtail` is stored from KISS but unused upstream (`KissModem.cpp` never reads it); preserved.
- **Rx path:** `on_packet_received` queues a Data frame; if that succeeds and signal reports are
  enabled, it queues RxMeta (0xF9) with SNR and RSSI bytes. `poll_radio_rx` reads one `recvRaw`
  packet, computes `snr = (last_snr * 4) as i8`, `rssi = last_rssi as i8`, and calls
  `on_packet_received`.
- **Hardware commands:** every command in the header table is implemented with the upstream
  length/parameter checks and error codes. VerifySignature needs 32+64+1 bytes and returns 1/0;
  SignData needs 1 byte and signs with the role identity; EncryptData needs 32+1 and returns
  MAC+ciphertext via `encrypt_then_mac`; DecryptData needs 32+2+1 and returns plaintext via
  `mac_then_decrypt` or `MacFailed`; KeyExchange needs 32 and returns the ECDH secret; Hash needs
  1 and returns SHA-256 over the data; SetRadio needs 10 bytes and a set-radio callback, caches
  freq/bw/sf/cr, calls the callback with Hz/1e6, Hz/1e3, sf, cr and replies OK; SetTxPower needs 1
  byte and a callback; GetStats/GetCurrentRssi report NoCallback when absent; GetBattery is u16
  LE; MCUTemp is `temp*10` as i16 LE, NaN -> NoCallback; GetSensors returns the sensor seam's LPP
  bytes (empty reply when it emits nothing); GetDeviceName returns the board name bytes; Ping
  returns an empty response; Reboot replies OK then flushes serial, waits 50 ms and calls
  `board.reboot()`; SetSignalReport replies with the GetSignalReport response carrying the new
  state; GetCapabilities always sets AGC bit 0, FEM bits from the board's `radio.fem.*` CLI
  probes, and RX-boost bit from the radio trait; SetAgcResetInterval rounds down to a 4 s
  multiple, rejects >1020 with InvalidParam, restarts the timer, and replies with the effective
  value.
- **FEM:** `query_fem_gain` issues `get radio.fem.rxgain`/`txgain` through the board CLI and only
  accepts exact `"> on"` / `"> off"`; `set_fem_gain` issues `set radio.fem.* on/off` and then
  reads back. `read_fem_state` returns capability and value masks. `SetFemState` is all-or-nothing
  over controllable bits; requests are queued (4 slots, overflow replies `TxBusy`), answered
  strictly in arrival order, and a Set waits while `tx_state` is Sending or DonePending so its
  reply follows TxDone. A request whose apply mask includes an uncontrollable bit becomes
  `Unsupported`; `GetFemState` and `SetFemState` replies are retained (not dropped) until the
  queue has room.
- **RX boosted gain:** unsupported -> `Unsupported` for both set/get; otherwise a Set is refused
  with `TxBusy` during Sending or when host output is backed up, drains completed RX through
  `poll_radio_rx`, flushes, refuses with `TxBusy` if the queue is still full, applies the mode,
  and always replies with the read-back state.
- **AGC:** default 32 s; while idle and host output not backed up, `now - next >= 0` (signed
  32-bit difference) calls `reset_agc` and advances by `interval * 1000` ms. Interval 0
  disables.

## Deviations (also for the parity ledger)

1. **Serial seam.** `KissSerial` (available/read/availableForWrite/write/flush) replaces Arduino
   `Stream`. `BaseSerialInterface` cannot represent the KISS UART: it is the framed
   companion/repeater host contract. The role still owns all KISS framing and escaping; the M5
   binding supplies a byte-stream UART.
2. **Callbacks are trait methods.** Function-pointer callbacks become `KissRadio` methods;
   individual registration setters are gone. Absent callbacks are expressed by `has_*` false and
   `rx_boosted_gain_supported` false. `pollRadioRx` is `KissModem.poll_radio_rx` rather than a
   callback, so the RX-boosted-gain drain path uses the role's own radio trait.
3. **Identity persistence.** `main.cpp`/`IdentityStore` is folded into role helpers with a
   `FileStore` parameter. File name, 96-byte layout and reserved-prefix retry match; the retry is
   bounded to the initial draw plus at most 10 retries (11 candidates total; the 11th reserved
   candidate is saved if all are reserved; upstream's `while` is unbounded), and `load_or_create_identity` returns
   whether the save succeeded (upstream main is `void`). `identity_dir` is a runtime field
   (`"/identity"` default; nRF52/STM32 builds upstream use `""`).
4. **No CONFIG/NAME/PUSH_CODE layer.** At this pin the firmware has none: standard KISS commands
   plus SetHardware only, and no name/radio-parameter persistence. The contract's earlier mention
   of CONFIG/NAME/PUSH_CODE does not apply to the pinned source. Radio config, signal-report,
   AGC, FEM and RX-gain state are volatile exactly as upstream.
5. **`_tx_hw_payload` is stack-local** in `queue_hardware_frame`; bytes and capacity (513) are
   unchanged.
6. **One clock read per step.** `process_tx`, `maybe_reset_agc`, `begin` and
   `handle_set_agc_reset_interval` read the millisecond clock once and use that value, where
   upstream calls `millis()` at several points inside the same function. All comparisons use
   upstream's 32-bit unsigned/signed-difference rules and `wrapping_*` arithmetic.
7. **32-bit time.** `next_agc_reset_ms` and `tx_timer` are u32 words (Arduino `millis()` target
   width); `clock.get_millis().to_u32()` truncates 64-bit clocks as slice 9 established.
8. **MeshHooks default implementation.** Upstream has no Mesh base; the impl returns the Mesh
   defaults and is inert. No `HostServices` is implemented (the role does not own a
   `PacketManager`), so it is not a `MeshNode` role.
9. **Sensors.** The CayenneLPP library is not ported here; `KissSensors` writes the LPP payload
   into a caller buffer and returns its byte count. Upstream's false branch and an empty true
   payload both produce the empty Sensors response. The count is clamped to the 255-byte buffer.
10. **Board CLI.** `KissBoard.handle_command` returns `Option<str>` instead of writing into a
    160-byte `char*` reply buffer; `None` models an unhandled command. Only the exact `"> on"` /
    `"> off"` probes are accepted, as upstream.
11. **Reboot delay.** `delay(50)` is `KissBoard.delay_ms(50)` so M5 can bind the platform delay;
    `serial.flush()` and `board.reboot()` are called in upstream order.
12. **Crypto.** `Identity.from_bytes`, `Identity.verify`, `LocalIdentity.sign`,
    `LocalIdentity.calc_shared_secret`, `sha256`, `encrypt_then_mac` and `mac_then_decrypt` from
    core are used (the same primitives and padding rules as upstream's Utils).
13. **Parser buffer scope.** `process_frame` copies the received payload into a local buffer
    before dispatch because Blood forbids passing `mut k` and a view into `k.rx_buf` in one call.
    The RX buffer and bytes are otherwise identical.
14. **`get_est_airtime_for` width.** The trait takes `len_bytes: u16`, matching upstream
    `Radio::getEstAirtimeFor(uint16_t)`; `KISS_MAX_PACKET_SIZE` is passed as 255 for the
    WaitClear timeout and `pending_tx_len` for the Sending timeout.

## Guarded / out-of-scope regions

- `examples/kiss_modem/main.cpp`: board/radio setup, `radio_init`, `Serial`/`Serial1` pins and
  115200 baud, USB CDC timeout/buffer settings, `rng.begin(radio_driver.getRngSeed())`,
  `sensors.begin()`, `board.begin()` / `onBootComplete()` / `board.loop()`, the 2-second
  noise-floor calibration timer, and the main-loop `pollRadioRx` schedule. M5 wires these around
  the role (`poll_radio_rx` is provided for the schedule).
- `IdentityStore`'s filesystem begin/load/save implementation is M5; the role uses `FileStore`
  and the existing 96-byte Stream layout.
- Radio driver selection, `supportsRxBoostedGain()` registration, `setParams`/`setTxPower`
  implementation and the noise-floor/RSSI/SNR functions are M5; the role sees `KissRadio`.
- `MESH_DEBUG_PRINTLN` and any logging are omitted.
- `KissModem.h` callback typedefs and `KissModem.h`'s private helpers are replaced by traits and
  functions above; no other build-flag-gated branches exist in this example.
- The CayenneLPP encoder itself is outside the role (sensor manager binding).

## Tests (`tests/unit/kiss_modem_tests.blood`, 16)

All use synthetic identities (fixed seeds) and local mocks; no radio, network, board or
filesystem hardware. They are authored against upstream and the contract and were not compiled or
run by the author.

1. `frame encoder escapes FEND and FESC and rejects undersized destinations` — exact encoded
   bytes, escaped type byte, `dest` too small.
2. `serial loop decodes escaped data frames and escapes received packets` — escaped data frame
   into `pending_tx`; `on_packet_received` Data + RxMeta bytes.
3. `CSMA honours full duplex, persistence, slot time and the KISS parameter commands` — full
   duplex bypass, P/SLOT/TXDELAY/TXTAIL frames, persistence failure -> SlotWait -> WaitClear.
4. `TX finish queues TxDone and timeout reports failure` — completion TxDone 01, 1.5x airtime
   timeout TxDone 00, pending cleared.
5. `host output backpressure queues frames, reports TxBusy and keeps framing` — blocked serial,
   two-slot queue, dropped third frame and deferred TxBusy, exact drain order; partial write
   chunk still forms one frame.
6. `identity, version, ping, device name and signal report hardware replies` — version 2/0,
   Ping, GetIdentity pubkey, device name text, signal report on/off and RxMeta suppression.
7. `radio and tx-power commands call the callbacks and cache the config` — SetRadio/GetRadio
   LE fields, SetTxPower/GetTxPower, missing-callback `NoCallback` and unchanged config.
8. `hash and random hardware commands` — random 4 bytes and bounds errors, SHA-256("abc")
   known-answer, empty hash rejection.
9. `sign and verify hardware commands` — SignData response, VerifySignature valid/invalid,
   short verify, empty sign.
10. `encrypt, decrypt and key exchange hardware commands` — EncryptData MAC+ciphertext,
    DecryptData pads to the 16-byte block, bad MAC -> MacFailed, short requests, KeyExchange
    shared secret equals the identity calculation.
11. `board, sensor, stats, status and reboot hardware replies` — stats/battery/MCU temp/noise
    floor/airtime/sensor LPP/channel busy/RSSI/unknown command/short requests/no-callback paths,
    reboot reply + flush + 50 ms delay + reboot call.
12. `AGC interval control and idle resets` — default 32 s schedule at 31.999/32 s, rounding 10
    -> 8, 1020 accepted, 1021 rejected, short payload, zero disables, 4 s restart deadline.
13. `FEM capability and set readback follow the board CLI` — bare board AGC-only capabilities,
    unsupported SetFemState, full/partial capability probes, RX-only set leaves TX untouched,
    read-back after a non-sticking set.
14. `FEM requests are answered in order and deferred until TxDone` — requests queued during TX,
    responses in arrival order after TxDone, unsupported and invalid-length errors, one applied
    set.
15. `RX boosted gain capability, readback, TX refusal and RX drain` — unsupported both
    commands, capability bit, set/get readback, TX-busy refusal, completed RX drained and RxMeta
    queued before the gain reply.
16. `identity is created and persisted across roles` — generated identity saved at
    `/identity/_main.id`, 96 bytes, reload produces the same public key, empty fs generates again.

## M5 wiring contract

Construct the role with the platform services (identity may start zeroed), call
`load_or_create_identity` before `begin` (main.cpp's `loadOrCreateIdentity` order),
`KissModem.begin` once after board/radio/sensors setup, then each loop pass:
`KissModem.r#loop`, and when `!is_actually_transmitting && !is_host_output_backed_up`,
`poll_radio_rx` (main.cpp's pollRadioRx). The board/radio driver must implement the
`KissBoard`/`KissRadio` callbacks; the serial binding must implement `KissSerial` over the KISS
UART. Set the radio's RX-boost callback capability (`rx_boosted_gain_supported`) from
`radio_driver.supportsRxBoostedGain()` and implement the host CLI probes for
`radio.fem.rxgain`/`radio.fem.txgain` in `KissBoard.handle_command`.

#### Controller integration notes for slices 20+21

- room_mesh.blood: compile fix `(TXT_TYPE_SIGNED_PLAIN << 2) | byte` is already u8 (dropped `.to_u8()`); test expectations corrected against upstream: telemetry layout is voltage, sensors, temperature (sensor at bytes 8..11); `setperm zz 3` -> `Err - invalid params` (upstream fromHex yields zero bytes, 1-byte key cannot hold admin); blank-password ACL login skips the putClient block, so `last_timestamp` is NOT updated (upstream MyMesh.cpp 336-378).
- kiss_modem_tests.blood: `200i8` is out of i8 range; upstream passes int8_t rssi (-56 == byte 0xC8).
- Ledger: role MyMesh entries for companion/repeater/room stay `inventoried` (destination, tests and evidence filled) because optional build-flag/board regions are deferred (listed in each entry's notes); only files translated in full take `host verified`.

#### Slice 22 contract (folded from the worker draft, 2027-01-01; historical worker draft — the code, the controller integration notes below and docs/evidence logs are the verified contract, so the status lines inside this draft are superseded)

# Slice 22 contract — simple_sensor application role

Status: authored for controller integration; uncompiled and unverified. Pinned MeshCore:
`0ec908371c9e3e6c9244edff323990cfcf794a88`. Scope is
`examples/simple_sensor/SensorMesh.h` (184 lines), `SensorMesh.cpp` (1217 lines),
`TimeSeriesData.h` (29 lines) and `TimeSeriesData.cpp` (45 lines). Arduino
`examples/simple_sensor/main.cpp` (identity boot, serial console, `sensors.begin`,
display, `ENABLE_ADVERT_ON_BOOT`, RTC tick) is the M5 platform binding and out of scope.

Files:

- `src/roles/sensor_mesh.blood` — `meshblood.core` production translation (TimeSeriesData
  lives in the same file).
- `tests/unit/sensor_mesh_tests.blood` — 18 host tests with local board / sensors / radio
  driver / RTC / filesystem doubles and the shared `MockClock`/`MockRng`/`MockManager`/
  `SimpleMeshTables`.
- This contract.

The sensor has no packet log and its `clearStats()` body is empty: the role has no
logging hooks, no `clear stats` op and no duplicate counters. `GET_STATUS` is not handled
by `SensorMesh::handleRequest` at all (unlike the repeater and room servers).

The role uses SHA-256 for alert ACK hashes and `Mesh.create_*` for signed adverts,
encrypted datagrams/requests and transport scope codes. The M5 crypto deployment gate in
`docs/crypto-assurance.md` applies. Nothing here was built, executed, or run on hardware;
do not treat the host paths as security evidence.

## What upstream is

`MyMesh : public SensorMesh : public mesh::Mesh, public CommonCLICallbacks` (the sample
subclass in `main.cpp` is `SensorMesh` plus two `Trigger` members, `battery_data`,
`onSensorDataRead`, `querySeriesData` and `handleCustomCommand`). SensorMesh itself is:

- the Mesh hook overrides (`allowPacketForward`, `calcRxDelay`, the two retransmit delays,
  `getAirtimeBudgetFactor`/`getInterferenceThreshold`/`getCADEnabled`/`getAGCResetInterval`,
  `onRecvPacket` region selection, `onAnonDataRecv` login, `searchPeersByHash`/
  `getPeerSharedSecret`, `onPeerDataRecv` REQ/TXT, `onPeerPathRecv`, `onControlDataRecv`
  DISCOVER_REQ, `onAckRecv` alert ACK matching);
- the CommonCLI callback bodies (prefs save, adverts, stats, identity, regions, temp
  radio, neighbours "not supported", empty logging/clear-stats bodies);
- the ACL (`setperm`, `get acl`, login), the region-load state machine, the `io` GPIO
  command and the custom-command hook;
- telemetry: a CayenneLPP buffer with self voltage/temperature plus sensor entries,
  `telemHasChanged` (min-delta comparison with an LPP_GPS distance special case) and
  subscriber delta pushes;
- the alert queue (`Trigger`, `alertIf`, `sendAlert`, ACK-driven advance through ACL
  contacts) and the `loop()` (advert timers, temp radio, 60 s sensor poll, alert queue,
  lazy full ACL save).
- `TimeSeriesData` ring buffers and `MinMaxAvg` for `GET_AVG_MIN_MAX`.

It does **not** use `BaseChatMesh`: peer lookups come from the ACL through
`searchPeersByHash`/`getPeerSharedSecret`, and an admin plain-text TXT is dropped
because `handleIncomingMsg` (the virtual the sample subclass does not override) returns
false.

## Blood shape

`SensorMesh<F, B, S, K, G, C, M, A, D>` owns its services and state and implements
`MeshHooks` + `HostServices`, following the slice-19/20 split:

| Param | Seam | Source |
| --- | --- | --- |
| `F` | `FileStore` + `SensorFileOps` | prefs/ACL/regions/identity files; `format_filesystem` (`FileStore` has no format) |
| `B` | `SensorBoard` + `CliBoard` + `StatsBoard` | MainBoard: battery, MCU temperature, GPIO (`get_gpio`/`set_gpio` for `io`), ADC multiplier, CLI board hooks |
| `S` | `SensorSensors` + `CliSensors` | SensorManager: `query_sensors(perm_mask, dest)` appends LPP entries, `gps_lat`/`gps_lon`/`gps_alt` expose `node_lat`/`node_lon`/`node_altitude` for `get_gps` |
| `K` | `RtcClock` + `CliClock` | RTClib wall clock (read + set for the CLI) |
| `G` | `Rng` | platform RNG |
| `C` | `MillisecondClock` | uptime millis |
| `M` | `PacketManager` + `OutboundTotal` | static pool; `get_outbound_total` for the stats JSON |
| `A` | `AirtimeEstimator` | radio airtime for the retransmit delays |
| `D` | `SensorRadioDriver` + `RadioDriverStats` | params/tx power + RSSI/SNR/packet counters |

`SensorRadioSnapshot` is a `Radio` value carrying the cached noise floor so
`StatsFormatHelper.format_radio_stats` can be called without the radio sibling;
`SensorClock` is an `RtcClock` value snapshot used for `Mesh.create_advert` (the role may
not pass itself and its own `rtc` field to one call). The LPPDataHelpers port from slice
19 (`lpp_data_size`, `lpp_multiplier`, `lpp_is_signed`, `lpp_get_float`, `lpp_put_float`)
is reused for the CayenneLPP records.

Storage layout is unchanged: identity `"${identity_dir}/_main.id"` (96-byte
prv||pub through `LocalIdentity.write_to_stream`), `/prefs.json` + legacy `/com_prefs`
through `CommonCli.load_prefs`/`save_prefs`, `/s_contacts` via `ClientACL`,
`/regions2` via `RegionMap`. Defaults reproduce the upstream constructor: 915/250/10/5/20
dBm, `airtime_factor` 1.0, `rx_delay_base` 0.0, `tx_delay_factor` 0.5,
`direct_tx_delay_factor` 0.2, `advert_interval` 1 (2 min), `flood_advert_interval` 0
(disabled), `disable_fwd` **1**, `flood_max` 64, `interference_threshold` 0,
`cad_enabled` 0, `gps_enabled` 0, `gps_interval` 0, `advert_loc_policy` prefs, FEM rx 1 /
tx 0, name `"sensor"`, admin password `"password"`. `SENSOR_READ_INTERVAL_SECS` is 60 and
`MAX_SEARCH_RESULTS` is 24 (fixed array lengths).

## Public API (exact)

`SensorMesh.new(move self_id, move rng, move clock, move mgr, move airtime, move rtc,
move board, move sensors, move radio_driver, move fs)`;
`SensorMesh.new_with_options(..., identity_dir: str, default_flood_scope_name: str)`
(models the IdentityStore dir and the optional `DEFAULT_FLOOD_SCOPE_NAME`).

```
SensorMesh.begin(mut r)                                  // prefs, ACL, regions, default scope, radio params, timers, ADC
SensorMesh.load_identity / save_identity / new_identity / load_or_create_identity
SensorMesh.create_self_advert(mut r, mut m, mut d) -> Option<Packet>
SensorMesh.send_self_advertisement(mut r, delay_millis: i32, flood: bool)
SensorMesh.update_advert_timer / update_flood_advert_timer / has_pending_work
SensorMesh.allow_packet_forward(r, pkt) / calc_rx_delay(r, score, air_time)
SensorMesh.get_retransmit_delay / get_direct_retransmit_delay / extra_ack_transmit_count
SensorMesh.start_regions_load(mut r) / save_regions(r) -> bool
SensorMesh.telem_reset / telem_add_voltage / telem_add_temperature / telem_query_sensors
SensorMesh.get_telem_value(r, channel, type) / get_voltage(r, channel) / get_temperature(r, channel)
SensorMesh.get_gps(r, channel) -> SensorGps
SensorMesh.telem_has_changed(r, mut c) -> bool
SensorMesh.search_peers / peer_secret
SensorMesh.handle_login_req(mut r, sender, secret, sender_timestamp, data, is_flood) -> Vec<u8>
SensorMesh.recv_anon_data(mut r, mut pkt, secret, sender, data)
SensorMesh.recv_peer_data(mut r, mut pkt, typ, sender_idx, secret, data)
SensorMesh.recv_peer_path(mut r, mut pkt, sender_idx, secret, path, path_len, extra_type, extra) -> bool
SensorMesh.recv_control_data(mut r, mut pkt)
SensorMesh.recv_ack(mut r, mut pkt, ack_crc)
SensorMesh.handle_request(mut r, client_idx, sender_timestamp, req_type, payload, recv_region) -> Vec<u8>
SensorMesh.query_series_data(mut r, start_secs_ago, end_secs_ago, max_num) -> Vec<MinMaxAvg>
SensorMesh.add_series(mut r, num_slots, interval_secs, channel, lpp_type) -> i64
SensorMesh.record_series(mut r, series_idx, value)
SensorMesh.new_trigger(mut r) -> i64 / trigger_active(r, idx) -> bool
SensorMesh.alert_if(mut r, trigger_idx, condition, pri, text)
SensorMesh.process_alerts(mut r)                         // the loop's alert-queue block (also callable by the driver)
SensorMesh.add_custom_command(mut r, name, reply)
SensorMesh.handle_command_core(mut r, sender_timestamp, command, stats) -> str
SensorMesh.handle_command(mut r, mut m, mut d, sender_timestamp, command) -> str   // answers, then flush
SensorMesh.apply_cli / apply_temp_radio_params
SensorMesh.flush(mut r, mut m, mut d)                    // ops -> sends
SensorMesh.r#loop(mut r, mut m, mut d) -> bool           // true == the poll ran (onSensorDataRead call point)
SensorMesh.format_stats_reply / format_radio_stats_reply / format_packet_stats_reply
SensorMesh.sync_radio(role, radio) / set_tx_power
sensor_dispatch_stats(d, role_err) -> SensorDispatchStats
sensor_make_cli(mut r, stats, flags) -> SensorCli
sensor_send_flood_scoped / sensor_send_flood_reply / sensor_recv_region / sensor_region_is_wildcard
sensor_airtime_budget_factor / sensor_interference_threshold / sensor_cad_enabled /
sensor_agc_reset_interval                              // prefs-driven DispatcherHost policy values
sensor_cstr / sensor_read_gps / sensor_calc_great_arc_meters / sensor_find_telem_raw /
sensor_find_telem_value / sensor_copy_telem_without_gps / sensor_has_gps_delta
MinMaxAvg / TimeSeriesData (.new, .record_data(now, value), .calc_min_max_avg(now, ...))
Trigger (.new, .is_triggered) / SensorSend / SensorSendKind / SensorRoute / SensorCli /
SensorCliFlags / SensorAdvertRequest / SensorTempRadio / SensorDispatchStats /
SensorRadioSnapshot / SensorClock / SensorGps / SeriesChannel / SensorCustomCommand /
SensorBoard / SensorSensors / SensorRadioDriver / SensorFileOps
```

`handle_request` takes the request type separately from its payload, exactly upstream's
`handleRequest(from, ts, req_type, &payload[1], len-5)`: `req_type` is `data[4]` and
`payload` is `data[5..]`. It returns the sender-timestamp tag followed by the reply body,
or an empty Vec for an unknown/refused request. `handle_command_core` is the
serial/over-the-air core; `handle_command` is the serial driver entry and flushes intents.

Driver contract (M5): `MeshNode.begin`; each pass `MeshNode.r#loop` → `SensorMesh.r#loop`
→ (when it returns true, run the app's `onSensorDataRead` equivalent: `get_voltage` /
`record_series` / `alert_if`, then `SensorMesh.process_alerts`) → `SensorMesh.flush`;
`SensorMesh.sync_radio(role, radio)` next to the loop; local serial commands through
`SensorMesh.handle_command` (timestamp 0); `SensorMesh.begin` after `MeshNode.begin`;
identity through `load_or_create_identity` (the `main.cpp` block) before `begin`.

## CLI composition

Blood rejects passing a struct together with its own fields, and `CommonCli.handle_command`
takes callbacks plus prefs/board/sensors/regions/rtc as siblings. Per invocation the role
builds a `SensorCli` snapshot implementing `CommonCliCallbacks` (`sensor_make_cli`):
synchronous answers are rendered before the call (stats-core/radio/packets, `"not
supported"` neighbours, firmware strings, self id, the pre-executed `erase` / `region
save` results) and every side effect is an intent `SensorMesh.apply_cli` applies
afterwards. `handle_command_core` keeps the upstream `SensorMesh::handleCommand`
branches (region-load lines, the optional 3-byte `xx|` companion prefix, the custom
command table, `setperm`, serial-only `get acl`, `io`), then calls
`CommonCli.handle_command`. Over-the-air admin TXT CLI runs the same core with zeroed
dispatcher stats (stats-* commands are serial-only upstream).

## Deviations (also for the parity ledger)

1. **Callbacks adapter.** `CommonCliCallbacks` is implemented by `SensorCli`, not the
   role, because the callback bodies need the role's state and cannot be reached from a
   `c: Self` callback signature. Every upstream callback is present; `set_logging_on`,
   `erase_log_file`, `dump_log_file` and `clear_stats` are no-ops exactly as
   `SensorMesh`'s empty bodies; `set_rx_boosted_gain` records the request and returns false so
   `CommonCli` leaves its default unsupported reply, then `SensorMesh.handle_command` calls the
   radio driver's `set_rx_boosted_gain_mode(enabled)` seam and replies `OK` only if the driver
   accepts (review 10); `remove_neighbor` is a no-op.
2. **Deferred send/ops intents.** Hooks cannot reach `Mesh<T>`/`Dispatcher`. Adverts,
   PATH returns, datagrams, ACKs, control responses, alert datagrams and telemetry
   pushes are recorded in `pending_sends`; a late `region save` in `pending_ops`. `flush`
   builds and sends them in the same pass. Refused builds (pool exhausted, invalid type)
   consume the intent without sending, as upstream's NULL checks do. Unlike slices
   19/20 there are **no queued PEER REQs**: the sensor's `handleRequest` has no dispatcher
   dependency, so REQ replies are built inline in `recv_peer_data` (upstream order).
3. **`recv_pkt_region`.** `SensorMesh::onRecvPacket` cannot be installed through the
   fixed `MeshNodeHost`. The identical value (`find_match(pkt, REGION_DENY_FLOOD)` for
   transport floods, wildcard unless denied for floods, NULL otherwise) is stored in
   `filter_recv_flood_packet` (mut receiver) and cleared on entry to the direct-packet
   hooks. `sensor_recv_region` is the shared helper.
4. **Application virtuals become role state.**
   - `onSensorDataRead` (app): the role's `r#loop` returns true when the poll ran; the
     driver runs its own callback there (upstream calls it inside `loop`). `last_read_time`
     is updated inside `r#loop` regardless. `alert_if`/`record_series`/`get_voltage` are
     the helpers the app uses.
   - `querySeriesData` (app): the role owns `series: Vec<SeriesChannel>` (a
     `TimeSeriesData` plus its LPP channel/type) added with `add_series`; `GET_AVG_MIN_MAX`
     answers from `query_series_data` (one `MinMaxAvg` per series, capped at 8). The sample
     `MyMesh::querySeriesData` (one battery series) is `add_series(..) + record_series`.
   - `handleCustomCommand` (app): a role-owned equality-matched table
     (`add_custom_command`), checked after the `xx|` prefix strip like upstream.
   - The two `Trigger` members and the `alert_tasks` pointer array: `triggers:
     Vec<Trigger>` plus `alert_tasks: Vec<i64>` indices (`new_trigger`, `alert_if`,
     `trigger_active`); `Trigger` is 184-byte text + fields (no Copy).
5. **Trigger queue semantics.** `alert_if` arms only when the trigger's text is empty and
   the queue holds fewer than 4 tasks; cancelling clears text[0] and removes the first
   queue entry for that index. A task that exhausts the ACL is dequeued but its text is
   left set (upstream). `sendAlert` computes the ACK hash into
   `expected_acks[attempt]` (LE u32), advances `attempt`, sets the 8 s expiry in all cases
   (even if the datagram build later refuses), and sends direct when `out_path` is known
   else scoped-flooded with `default_scope`.
6. **`getRetransmitDelay` input length.** Upstream uses
   `getPathByteLen() + payload_len + 2` (no transport-code bytes); `AirtimeEstimator`
   gets exactly that sum. The RNG draw is `rng_next_int(0, 6) * t` (0..=5 times t), as
   upstream, and the DISCOVER_RESP delay is that value times 4.
7. **Statistics sources.** `_err_flags` lives in `Dispatcher`; role-level bits
   (`ERR_EVENT_DIAG1` from a bad UTF-8 admin TXT) are kept in `role.err_events` and ORed
   in `sensor_dispatch_stats`. `format_stats_reply` renders `err_flags` into the core
   JSON; there is no GET_STATUS/ServerStats record in the sensor (upstream has none).
8. **Radio access.** The role does not own the radio sibling: noise floor for the stats
   reply comes from `sync_radio`'s cache; RSSI/SNR come from `RadioDriverStats`.
9. **FileStore is whole-file.** `erase` formats through `SensorFileOps.format_filesystem`
   (M5 binding). `get acl` appends `"ACL:\n"` + `"%02X "` + 64 uppercase hex + `"\n"` per
   non-zero-permission client to `role.serial_log` instead of printing. `formatFileSystem`
   platform branches (InternalFS/LittleFS/SPIFFS) are the seam.
10. **Identity store.** `load_identity`/`save_identity` read/write
    `"${identity_dir}/_main.id"` directly through the role's `FileStore` (value
    filesystems cannot hand ownership to `IdentityStore.new`). Layout is the
    `write_to_stream` 96-byte prv||pub order. `load_or_create_identity` reproduces
    `main.cpp`'s 10-retry reserved-prefix loop using `Rng` seeds (`LocalIdentity.from_seed`).
11. **CayenneLPP.** A 180-byte buffer (`MAX_PACKET_PAYLOAD - 4`) with the same
    `[channel, type, big-endian value]` records for `addVoltage` (0.01 V, LPP 116) and
    `addTemperature` (0.1 C, LPP 103); truncation matches upstream (4200 mV -> 4.2f*100
    -> 419 = 0x01A3). `querySensors` is the `SensorSensors` seam. `telem_has_changed`
    ports `findTelemValue`, `findTelemValueRaw`, `LPPData::getFloat/putFloat` and the
    LPP_GPS distance special case (min_delta read as a 4-byte LPP_DISTANCE, great-arc
    metres compared through `sensor_calc_great_arc_meters`, float subtraction then
    double haversine).
12. **Bounds guards (cannot change valid frames).** `min_deltas` scanning breaks when an
    entry would exceed the 14-byte `prev_telem`/`min_deltas` slot (upstream reads past it
    for a GPS entry followed by more data); `sensor_has_gps_delta` bounds at the slice
    length; a SUBSCRIBE payload shorter than `8 + min_deltas_len` is zero-padded into the
    14-byte slot instead of reading past `payload_len`; a telemetry/AVG_MIN_MAX/access
    list reply stops at 180 bytes; `find_telem_value` requires the value bytes inside the
    buffer; `handle_request` requires the payload bytes each branch reads; ANON_REQ/REQ
    payloads shorter than 4/5 bytes are ignored.
13. **Passwords.** Byte-wise C `strcmp` against the fixed pref buffers (`sensor_password_eq`),
    so invalid UTF-8 cannot fold to an empty string. Blank password means ACL membership
    only (no permission/secret/timestamp change). `ro_password`/`guest_password` must be
    non-empty to match; an empty `guest_password` is disabled upstream.
14. **`setperm`/`get acl`/`set name` behaviour** is the CommonCli/ClientACL behaviour of
    slices 15/16: `setperm` replies `OK`, `Err - bad params` (no separator),
    `Err - bad pubkey` (fromHex length mismatch) or `Err - invalid params`
    (applyPermissions false, including a 1-byte key decoded from non-hex text); a
    successful setperm arms `dirty_contacts_expiry` 5 s ahead and the loop saves the whole
    ACL (`ClientACL.save`, not the admin-filtered variant).
15. **`io` command.** `SensorBoard.get_gpio`/`set_gpio` model MainBoard::getGpio/setGpio.
    `%x` parsing implements C sscanf semantics (leading space/sign, optional 0x, digits)
    and returns `Err - bad params` when no digit converts; the reply is lowercase hex
    without leading zeros. For `r`/`s`/`t` the parsed mask is combined with the old value
    as upstream (`g & ~mask`, `mask | g`, `mask ^ g`).
16. **`calc_rx_delay`** uses binary64 `pow` before truncation; `rx_delay_base <= 0` returns
    0. **`allow_packet_forward`** uses only `disable_fwd` and `path_hash_count >=
    flood_max` (no unscoped/advert limit, no loop detect, no scope check — SensorMesh
    overrides no such checks).
17. **No `onAdvertRecv`/group/ack/trace work** — upstream SensorMesh leaves them as Mesh
    defaults; the same empty hooks are implemented (`on_ack_recv` handles alert ACKs).
    `getExtraAckTransmitCount` is Mesh's 0 (SensorMesh does not override it), so the
    `send_ack_to` multi-ACK branch is unreachable.
18. **Alert ACK loop bound.** `recv_ack` scans `i < attempt` with an `i < 4` guard against
    `expected_acks[4]`; attempts are 0..3 when an alert was sent.
19. **`SENSOR_MAX_SEARCH_RESULTS`** is the fixed 24-entry `matching_peer_indexes` array
    (upstream `MAX_SEARCH_RESULTS 24`).

## Guarded / out-of-scope regions

- `examples/simple_sensor/main.cpp` — identity boot block (represented by the role's
  identity helpers), `radio_init`, filesystem mount/IdentityStore, `sensors.begin`, the
  serial command loop, `ENABLE_ADVERT_ON_BOOT`, `ui_task`/display, external watchdog,
  `sensors.loop()`, `rtc_clock.tick()`: **M5**.
- `ENV_INCLUDE_GPS == 1` `applyGpsPrefs()` (`sensors.setSettingValue("gps_interval", ..)`,
  `_prefs.getGpsPrefs()->apply(sensors)`) and the GPS CLI aliases: host-tested startup policy —
  `SensorMesh.begin` (flag `env_include_gps`) writes the legacy `gps_interval` setting when the
  sensor exposes a value for it (including zero), then `common_gps_apply`; the role CLI derives
  `gps_aliases` from the same flag. Physical sensor registry/GPS driver calls are M5. GPS
  telemetry itself only arrives through `SensorSensors.query_sensors` / `gps_lat|lon|alt`.
- `board.attachDynamicPrefs(_prefs.getCustom())`: **M5 board binding** (omitted in
  `begin`).
- `Serial` prints (`get acl` output) and `MESH_DEBUG*` prints: omitted / collected in
  `serial_log`.
- Arduino `File::open(..., "a")` platform branches, SPIFFS/LittleFS/InternalFS, display,
  BLE/WiFi and platform power save: **M5**.
- `MyMesh::onSensorDataRead` body (battery sample + `alertIf` thresholds), `magic` custom
  command text, `battery_data` size (12*24 slots, 5 min interval) are the sample app; the
  role exposes the helpers and the table.
- `handleIncomingMsg` (the virtual sensor hook for admin plain text) is not translateable
  as an app override; the sample returns false, so admin PLAIN TXTs are dropped with no
  ACK and no timestamp change (documented).
- `LPPReader`/`LPPWriter` classes (only used by sensor managers) and the CayenneLPP
  library itself are not translated; only the subsets the role calls.

## Tests (`tests/unit/sensor_mesh_tests.blood`, 18)

1. constructor defaults and `ver`/`get role`/`board` CLI;
2. self advert type/name/lat-lon and allocation;
3. anonymous admin login: 13-byte reply, ACL fields (0xC3), shared secret, dirty expiry,
   path-return intent, replay and wrong-password refusal;
4. login password mapping (read-only, guest, blank ACL member, disabled empty guest);
5. REQ GET_TELEMETRY_DATA: voltage/sensors/temperature order, 4.2 V -> 419, guest mask,
   shared-login location bit (GPS entry stripped);
6. TimeSeriesData ring buffer (interval gating, wrap, window filtering, min/max/avg, NaN);
7. REQ GET_AVG_MIN_MAX aggregate reply bytes, non-zero reserved query bytes, guest denial;
8. REQ SUBSCRIBE/UNSUBSCRIBE: scope name, stored fields, min-delta length error, shared
   login GPS delta rejection, 10-byte unsubscribe suffix;
9. REQ GET_ACCESS_LIST admin-only 6-byte prefixes (deleted entries skipped);
10. peer REQ telemetry served inline: PATH-return intent, timestamps, replay, direct
    datagram when an out_path is known;
11. admin CLI over the air: `CLI_DATA` reply at 1000 ms, echo guard, invalid UTF-8 DIAG1,
    plain text ignored, non-admin ignored;
12. alerts: arm, first send (expected ACK, attempt, expiry), ACK advance + do-not-
    retransmit, cancel, low-priority attempt 3, ACL exhaustion;
13. control DISCOVER_REQ: 38/14-byte zero-hop sensor response, widened delay, filter and
    `since` gates;
14. loop telemetry delta push (scoped datagram payload, snapshot refresh) and shared-login
    GPS stripping; flush builds the datagrams;
15. loop timers: local advert, temp radio apply/revert, lazy ACL save, 60 s poll interval;
16. setperm/get acl/io/erase/region load+save/custom command and prefix reflection;
17. prefs round-trip across `begin` and identity save/load;
18. forwarding policy, 24-entry peer search cap, peer path storage, retransmit delays,
    `calc_rx_delay`, recv-region selection and direct-packet clearing.

All inputs are synthetic seeds and mock services. None was compiled or executed by the
author.

## Open parity and integration items

- The role does not own `Mesh<T>`/`Dispatcher`/radio; M5 must bind `MeshNode` and call
  `r#loop` → app `onSensorDataRead` equivalent (when true) → `process_alerts` → `flush`,
  and `sync_radio` for the stats noise floor.
- `SensorMesh.get_telem_value` covers every header wrapper through the exported
  `SENSOR_LPP_*` ids; only `get_voltage`/`get_temperature` have named wrappers.
- `handle_request` replies are built inline in `recv_peer_data`, so `flush` does not serve
  REQs; the CLI stats snapshot in `handle_command` still uses the live Dispatcher.
- `sensor` advert/control/flood delays depend on `AirtimeEstimator` and the RNG draw
  order; differential review against the pinned C++ is still open, as for slices 19/20.
- `SENSOR_DEFAULT_FLOOD_SCOPE_NAME` auto-creates the default region (flood allowed) when
  no default exists, like upstream's `DEFAULT_FLOOD_SCOPE_NAME` branch.
- No Blood compiler, tests, oracle, RF, network, or hardware ran in the worker.


#### Slice 23 contract (folded from the worker draft, 2027-01-01; historical worker draft — the code, the controller integration notes below and docs/evidence logs are the verified contract, so the status lines inside this draft are superseded)

# Slice 23 contract draft — `simple_secure_chat` application role

Status: **drafted by the slice author, NOT compiled or run** (controller compiles/tests).
Upstream source: `examples/simple_secure_chat/main.cpp` (613 lines) at pin
`0ec908371c9e3e6c9244edff323990cfcf794a88` (read-only).
Blood files:

- `src/roles/secure_chat.blood` — namespace `meshblood.core`
- `tests/unit/secure_chat_tests.blood` — 14 host tests

## 1. What upstream contains

`main.cpp` is the complete terminal chat application:

| upstream block | lines | summary |
|---|---|---|
| config defines | 20–59 | LoRa defaults, `FIRMWARE_VER_TEXT`, `MAX_CONTACTS 100`, send-timeout constants, `PUBLIC_GROUP_PSK`, `SEND_TIMEOUT_*`/`DIRECT_SEND_*` |
| `_atoi` | 42–52 | digits-only u32 parse of `&command[5]` for `time` |
| `NodePrefs` | 64–71 | 64-byte raw struct persisted at `/node_prefs` |
| `class MyMesh : BaseChatMesh, ContactVisitor` | 73–560 | prefs, expected ACK CRC, `_public` channel, `last_msg_sent`, `curr_recipient`, `command[522]`, `tmp_buf[256]`, `hex_buf[512]`; `loadContacts`/`saveContacts`/`savePrefs`/`setClock`/`importCard`/`begin`/`showWelcome`/`sendSelfAdvert`/`onContactVisit`/`handleCommand`; `getAirtimeBudgetFactor`, `calcRxDelay`, `allowPacketForward`; `onDiscoveredContact`, `onContactPathUpdated`, `processAck`, `onMessageRecv`, `onCommandDataRecv`, `onCLICommandRecv`, `onSignedMessageRecv`, `onChannelMessageRecv`, `onContactRequest`, `onContactResponse`, `calcFloodTimeoutMillisFor`, `calcDirectTimeoutMillisFor`, `onSendTimeout`; the `loop()` serial reader |
| globals | 562–568 | `StdRNG fast_rng`, `SimpleMeshTables tables`, `MyMesh the_mesh(radio, rng, rtc, tables)`, `halt()` |
| `setup()` | 570–605 | Serial/board/watchdog/radio init, RNG seed, FS mount, `the_mesh.begin(fs)`, radio params from prefs, `showWelcome`, `ENABLE_ADVERT_ON_BOOT` advert |
| `loop()` | 607–613 | `the_mesh.loop(); rtc_clock.tick();` + watchdog |

The role logic (chat state machine, contact discovery via adverts, message send/receive/
ACK/path handling, CLI, persistence, device prefs) is translated here. Board, display,
keys, radio driver init, filesystem mount, serial port, watchdog, RTC ticking and the
RTClib dependency are the M5 board/UI binding (section 8).

## 2. Composition (no inheritance)

Blood has no inheritance and rejects passing a struct with its own fields to one call, so
`MyMesh` is split exactly like slice 18 (companion):

```
SecureChatNode<G,C,M,A,F,K,Q,T,R>      driver: Dispatcher + host + radio
  d:  Dispatcher
  radio: R
  host: SecureChatHost<...,T>           DispatcherHost (Mesh virtuals) + HostServices
          role: SecureChatRole<G,C,M,A,F,K,Q>     MeshHooks + HostServices
            chat: BaseChatMesh<G,C,M,A,SecureChatMesh<F,K,Q>>   (existing core, slice 12b)
              app: SecureChatMesh<F,K,Q>                  ChatMeshApp callbacks
          mesh: Mesh<T>
```

- `SecureChatMesh` is the `ChatMeshApp`: every callback `MyMesh` overrides, the
  `NodePrefs`-shaped `SecureChatPrefs`, `expected_ack_crc`, `recipient_idx`
  (`curr_recipient`), `last_msg_sent`, `now_ms`, the serial line buffer `cmd_buf[522]`
  (`command`), and the terminal output (`console`). Inside a callback it can only touch
  what it owns, so the `FileStore`, the RTC (`SecureChatClock`) and the console
  (`SecureChatConsole`) also live there.
- `SecureChatRole` owns `BaseChatMesh<...>` and holds `identity_dir` and `public_idx`
  (`_public`). It implements `MeshHooks` + `HostServices` and the `MyMesh` methods that
  need the sibling `Mesh<T>`/`Dispatcher` take them as parameters (`handle_command`,
  `import_card`, `create_self_advert`, `send_self_advert`, `begin`, `r#loop`).
- `SecureChatHost` implements `DispatcherHost` (the `Mesh` virtual policy) and
  `HostServices`; `SecureChatNode` is the `main.cpp` driver (`setup`/`loop`).
- The fixed `MeshNodeHost` defaults are **not** reused because `MyMesh` overrides
  `getAirtimeBudgetFactor` (→ `prefs.airtime_factor`), `calcRxDelay` (→ 0), and
  `allowPacketForward` (→ true). `SecureChatHost` installs them.

## 3. Constants (`pub const` in `meshblood.core`)

| name | value | upstream |
|---|---|---|
| `SECURE_CHAT_FIRMWARE_VER_TEXT` | `"v2 (build: 4 Feb 2025)"` | `FIRMWARE_VER_TEXT` |
| `SECURE_CHAT_LORA_FREQ` | `915.0f32` | `LORA_FREQ 915.0` |
| `SECURE_CHAT_LORA_BW` | `250.0f32` | `LORA_BW 250` |
| `SECURE_CHAT_LORA_SF` | `10u8` | `LORA_SF 10` |
| `SECURE_CHAT_LORA_CR` | `5u8` | `LORA_CR 5` |
| `SECURE_CHAT_LORA_TX_POWER` | `20i8` | `LORA_TX_POWER 20` |
| `SECURE_CHAT_MAX_CONTACTS` | `100u64` | `MAX_CONTACTS 100` (applied via `BaseChatMesh.set_capacity`; see the M4 review 1 contract update) |
| `SECURE_CHAT_SEND_TIMEOUT_BASE_MILLIS` | `500u32` | `SEND_TIMEOUT_BASE_MILLIS 500` |
| `SECURE_CHAT_FLOOD_SEND_TIMEOUT_FACTOR` | `16.0f32` | `FLOOD_SEND_TIMEOUT_FACTOR` |
| `SECURE_CHAT_DIRECT_SEND_PERHOP_FACTOR` | `6.0f32` | `DIRECT_SEND_PERHOP_FACTOR` |
| `SECURE_CHAT_DIRECT_SEND_PERHOP_EXTRA_MILLIS` | `250u32` | `DIRECT_SEND_PERHOP_EXTRA_MILLIS` |
| `SECURE_CHAT_PUBLIC_GROUP_PSK` | `"izOH6cXN6mrJ5e26oRXNcg=="` | `PUBLIC_GROUP_PSK` (published MeshCore Public channel PSK, not a secret) |
| `SECURE_CHAT_COMMAND_CAPACITY` | `522u64` | `sizeof(command) = 512+10` |
| `SECURE_CHAT_PREFS_FILE` | `"/node_prefs"` | path |
| `SECURE_CHAT_CONTACTS_FILE` | `"/contacts"` | path |
| `SECURE_CHAT_DEFAULT_IDENTITY_DIR` | `"/identity"` | RP2040/ESP32 `IdentityStore(fs, "/identity")`; NRF52 uses `""` via `new_with_options` |
| `SECURE_CHAT_PREFS_BYTES` | `64u64` | `sizeof(NodePrefs)` for the LE 4-byte-aligned ABI |
| `SECURE_CHAT_CONTACT_BYTES` | `140u64` | record size in `saveContacts`/`loadContacts` |

## 4. Traits and structs

```blood
pub trait SecureChatConsole { fn available(c: Self) -> u64; fn read(mut c: Self) -> u8; fn write_byte(mut c: Self, b: u8); }
pub trait SecureChatClock   { fn get_current_time(c: Self) -> u32; fn set_current_time(mut c: Self, time: u32); }
@derive(Copy) pub struct SecureChatEpoch { pub now: u32 }        // impl RtcClock for create_self_advert_at
pub struct SecureChatPrefs { pub airtime_factor: f32, pub node_name: [u8; 32],
    pub node_lat: f64, pub node_lon: f64, pub freq: f32, pub tx_power_dbm: i8 }
pub struct SecureChatMesh<F: FileStore, K: SecureChatClock, Q: SecureChatConsole> {   // ChatMeshApp
    pub fs, pub rtc, pub console, pub prefs,
    pub expected_ack_crc: u32, pub last_msg_sent: u32, pub recipient_idx: i64,
    pub now_ms: u32, pub contacts_dirty: bool, pub cmd_buf: [u8; 522],
    pub callback_contact: ContactInfo, pub callback_path_len: u8 }
pub struct SecureChatRole<G,C,M,A,F,K,Q> {           // MeshHooks + HostServices
    pub chat: BaseChatMesh<G,C,M,A,SecureChatMesh<F,K,Q>>, pub identity_dir: str, pub public_idx: i64 }
pub struct SecureChatHost<G,C,M,A,F,K,Q,T> { pub role: …, pub mesh: Mesh<T> }     // DispatcherHost + HostServices
pub struct SecureChatNode<G,C,M,A,F,K,Q,T,R> { pub host: …, pub d: Dispatcher, pub radio: R }
```

Struct headers carry `+ Discard` on every role/app generic parameter (struct header only),
matching slice 18's `CompanionMesh`/`CompanionRole`/`CompanionHost` (the host's `T` has no
`Discard`, same as `CompanionHost`).

## 5. API summary

### Free helpers (pub unless noted)

| function | behaviour (upstream) |
|---|---|
| `secure_u32_le(b, off) -> u32` | LE u32 read |
| `secure_chat_text([u8]) -> str` | C string in bytes before first NUL → valid UTF-8 str or `""` |
| `secure_c_len_str(str)`, `secure_c_len_bytes([u8])` | strlen / c_byte_len (stop at first NUL) |
| `secure_c_str(str) -> str` | str cut at first NUL (C-string value of a command) |
| `secure_ltrim(str) -> str` | `while (*command == ' ') command++;` |
| `secure_is_hex(u8) -> bool` | `isHexChar` set |
| `secure_atoi_prefix(str) -> i64` | C `atoi` (leading spaces, optional sign, digits) for `list`, `set tx` |
| `secure_uint_atoi_prefix(str) -> u32` | the file's own `_atoi` for `time `: digits from index 0 only, u32 wrap; `" 1700"` → 0 |
| `secure_atof(str) -> f64` | C `atof` numeric prefix (spaces, sign, digits, optional `.`, optional exponent) |
| `secure_chat_relative_time(i32) -> str` | `AdvertTimeHelper::formatRelativeTimeDiff(dest, secs, false)` (`"%d secs/mins/hours/days"` + `" ago"`/`" from now"`) |
| `secure_chat_type_name(u8) -> str` | `getTypeName`: Chat / Repeater / Room / `??` |
| `secure_chat_utc_text(u32) -> str` | RTClib `DateTime(now)` as `"%02d:%02d - %d/%d/%d UTC"` (subtracts 946684800 in u32, 2000-based leap rules) |
| `secure_chat_prefs_image(SecureChatPrefs) -> Vec<u8>` | 64-byte raw struct image (`/node_prefs`) |
| `secure_chat_load_prefs_bytes(mut SecureChatPrefs, [u8])` | partial raw-struct read (later fields keep prior values) |
| `secure_chat_contacts_image(BaseChatMesh) -> Vec<u8>` | 140-byte records for every contact from `startContactsIterator` |
| `SecureChatPrefs.new()` | ctor defaults: airtime_factor 1.0, name `"NONAME"`, freq 915.0, tx 20 |
| `SecureChatMesh.new(move fs, move rtc, move console)` | zeroes fields, allocates the Public channel entry left empty until `add_channel` |

### `SecureChatMesh` (ChatMeshApp)

- `set_clock(timestamp)` — `MyMesh::setClock`: forward only, prints `   (OK - clock set!)`
  or `   (ERR: clock cannot go backwards)`.
- `on_discovered_contact` prints `ADVERT from -> name`, `  type: <type>`,
  `   public key: <hex>` and marks contacts dirty (upstream `saveContacts()`).
- `process_ack(data)` compares `data[0..4]` to `expected_ack_crc`; on match prints
  `   Got ACK! (round trip: N millis)`, resets the CRC to 0, and returns `-1` (upstream
  returns `NULL`, so `BaseChatMesh` does not cancel the text timeout). Non-match returns
  `-1` silently. `N = now_ms - last_msg_sent` (u32 wrap, printed as i32).
- `on_contact_path_updated` prints `PATH to: name, path_len=N` and marks contacts dirty.
- `on_contact_path_recv` → `Option.None` (BaseChatMesh default path handling).
- `on_message_recv` prints `(DIRECT|FLOOD) MSG -> from <name>` then `   <text>`; text
  exactly `"clock sync"` → `set_clock(sender_timestamp + 1)`.
- Empty: `on_command_data_recv`, `on_cli_command_recv` (0), `on_signed_message_recv`,
  `on_channel_data_recv`, `on_contact_response`, `enter_cli_rescue`,
  `on_contacts_full`, `on_contact_overwrite`, `enter_cli_rescue`.
- `on_channel_message_recv`: `PUBLIC CHANNEL MSG -> (Direct!)` or
  `PUBLIC CHANNEL MSG -> (Flood) hops <path_len>`, then `   <text>`.
- `on_contact_request` → 0 (`unknown`); `on_contact_response` empty.
- `calc_flood_timeout_millis_for(air) = (500 + 16*air)` in f32 → u32;
  `calc_direct_timeout_millis_for(air, path_len) = (500 + (air*6 + 250) * ((path_len&63)+1))` in f32 → u32.
- `on_send_timeout` prints `   ERROR: timed out, no ACK.`
- `handle_return_path_retry` → false; `send_flood_scoped[_channel]` → default
  `ChatFloodScope` (hash size 1, no codes); `get_blob_by_key` → 0;
  `put_blob_by_key` → false; `is_auto_add_enabled`/`should_auto_add_contact_type` → true;
  `should_overwrite_when_full` → false; `get_auto_add_max_hops` → 0.
- `save_prefs` writes the 64-byte image to `/node_prefs`.

### `SecureChatRole`

| function | summary |
|---|---|
| `new(move id, move rng, move clock, move mgr, move airtime, move app)` | `identity_dir = SECURE_CHAT_DEFAULT_IDENTITY_DIR` |
| `new_with_options(..., identity_dir)` | NRF52 passes `""` |
| `get_freq_pref()`, `get_tx_power_pref()` | prefs for `radio_driver.setParams/setTxPower` |
| `sync(mut h)` | refresh `chat.rtc_now` from `app.rtc` and `app.now_ms` from `chat.clock` |
| `load_identity(mut h) -> bool` | 96-byte pub||prv header; a longer file supplies up to 32 name bytes into `prefs.node_name`; `node_name[31] = 0` |
| `save_identity(mut h, id) -> bool` | 96 bytes to `<identity_dir>/_main.id` (no name trailer) |
| `new_identity(mut h) -> LocalIdentity` | `LocalIdentity.from_seed(rng.random(32))` |
| `load_or_create_identity(mut h)` | load; else prompt `Press ENTER to generate key:`, block on `'\n'`, draw, retry ≤10 while `pub_key[0]` is 0x00/0xFF, save |
| `load_prefs(mut h)` | read `/node_prefs` (≤64 bytes) over defaults |
| `load_contacts(mut h)` | read `/contacts` in 140-byte records until short read or `add_contact` failure; `gps_lat=gps_lon=0`, `lastmod=0`; `ContactInfo.new()` zeroes the fields upstream leaves uninitialised |
| `save_contacts(mut h) -> bool` | rewrite `/contacts` from the contacts iterator |
| `save_prefs(mut h) -> bool` | rewrite `/node_prefs` |
| `begin(mut h)` | role half of `MyMesh::begin`: mkdir identity dir if absolute, identity, prefs, contacts, `add_channel("Public", PUBLIC_GROUP_PSK)` → `public_idx` |
| `show_welcome(mut h)` | `===== MeshCore Chat Terminal =====`, blank, `WELCOME  <name>`, hex pubkey (followed by exactly one newline, no extra blank line), `   (enter 'help' for basic commands)`, blank |
| `create_self_advert(mut h, mut m, mut d) -> Option<Packet>` | `createSelfAdvert(node_name, node_lat, node_lon)` via `BaseChatMesh.create_self_advert_at` |
| `send_self_advert(mut h, mut m, mut d, delay)` | create + `Mesh.send_flood(..., delay, 1)` |
| `import_card(mut h, mut m, mut d, rest)` | `importCard`: skip spaces, require `meshcore://`, trim trailing junk to last hex char, even length ≤512, `fromHex` into the 256-byte scratch, `import_contact`, then the pending-loopback step (`Mesh.on_recv_packet` + `flush_pending`); otherwise `   error: invalid format` |
| `handle_command(mut h, mut m, mut d, command)` | `handleCommand` in upstream order (section 6) |
| `poll_console(mut h, mut m, mut d)` | serial line assembly (section 6) |
| `r#loop(mut h, mut m, mut d)` | sync, `flush_pending`, `check_loop`, `poll_console`, save dirty contacts |
| `SecureChatNode.new(move role, move tables, move radio)` | builds `Mesh`, sets `mesh.self_id` from `role.chat.self_id` |
| `SecureChatNode.begin(mut n)` | `Dispatcher.begin` → `SecureChatRole.begin` → set `mesh.self_id` → sync |
| `SecureChatNode.sync(mut n)` | role sync + `mesh.self_id` refresh |
| `SecureChatNode.r#loop(mut n)` | sync → `Dispatcher.r#loop` → `SecureChatRole.r#loop` |
| `SecureChatNode.handle_command(mut n, command)` | driver convenience over `SecureChatRole.handle_command` |

`MeshHooks for SecureChatRole`: `allow_packet_forward → true`; `get_retransmit_delay`,
`get_direct_retransmit_delay`, `get_extra_ack_transmit_count`,
`filter_recv_flood_packet`, `search_peers_by_hash`, `get_peer_shared_secret`,
`on_peer_data_recv`, `on_peer_path_recv`, `on_advert_recv`, `search_channels_by_hash`,
`on_group_data_recv`, `on_ack_recv` delegate to the same-named `BaseChatMesh` members;
`on_trace_recv`, `on_anon_data_recv`, `on_path_recv`, `on_control_data_recv`,
`on_raw_data_recv` are empty (BaseChatMesh defaults). `on_peer_data_recv`,
`on_peer_path_recv` stage the sender contact (section 7) and `on_advert_recv` /
`on_peer_path_recv` flush dirty contacts.

`HostServices for SecureChatRole` and for `SecureChatHost`: forward `now_ms`,
`rng_next_int`, `rng_random`, `pkt_alloc`, `pkt_free`, `pkt_queue_outbound`,
`pkt_next_outbound`, `pkt_outbound_count`, `pkt_queue_inbound`, `pkt_next_inbound`
(the host delegates to the role, exactly like `MeshNodeHost` at slice 12a).

`DispatcherHost for SecureChatHost`:
`on_recv_packet → Mesh.on_recv_packet(mut h.mesh, mut h.role, mut d, mut pkt)`;
`log_rx_raw/log_rx/log_tx/log_tx_fail` empty; `get_airtime_budget_factor →
h.role.chat.app.prefs.airtime_factor`; `calc_rx_delay → 0`;
`get_cad_fail_retry_delay → h.role.rng_next_int(1,4) * 120`;
`get_cad_fail_max_duration`, `get_interference_threshold`, `get_cad_enabled`,
`get_agc_reset_interval`, `get_duty_cycle_window_ms` → the `default_*` helpers (pod
overrides none of them). `get_duty_cycle_window_ms` comes from `Monitor`/CC1101 upstream
as well (same default as `MeshNodeHost`).

## 6. Command contract (`handle_command`)

Leading spaces are skipped; comparisons follow upstream's `memcmp`/`strcmp` widths.

| command | condition | output / effect |
|---|---|---|
| `send <text>` | `memcmp "send "` | recipient unset → `   ERROR: no recipient selected (use 'to' cmd).`; text C-length > 160 → `   ERROR: unable to send.` with `expected_ack_crc` left unchanged (upstream `composeMsgPacket` NULL before computing ACK); else `BaseChatMesh.send_message(chat, m, d, idx, rtc epoch, 0, text)`; set `expected_ack_crc = ack`; `MSG_SEND_FAILED` → `   ERROR: unable to send.`; else `last_msg_sent = app.now_ms = clock.get_millis()`, `   (message sent - FLOOD|DIRECT)` |
| `public <text>` | `memcmp "public "` | `<node_name>: <text>` (C-string, text cut at NUL) with 4-byte timestamp + 0 flags as group data via `BaseChatMesh.send_group_message` on the Public channel; ok → `   Sent.`, else `   ERROR: unable to send` |
| `list [N]` | `memcmp "list"` | `N` from `atoi(&command[5])` when `command[4]==' '` (0 = all, negative = none); `recent_contact_indexes` then per index `   <name> - <relative time>` using `last_advert_timestamp - rtc.get_current_time()` |
| `clock` | `strcmp` | `secret_chat_utc_text(rtc.get_current_time())` + newline |
| `time <epoch>` | `memcmp "time "` | `secure_uint_atoi_prefix(&command[5])` → `set_clock` |
| `to <prefix>` | `memcmp "to "` | `BaseChatMesh.search_contacts_by_prefix` → `recipient_idx`; found → `   Recipient <name> now selected.`, else `   Error: Name prefix not found.` |
| `to` | `strcmp` | set → `   Current: <name>`, else `   Err: no recipient selected` |
| `advert` | `strcmp` | `create_self_advert`; Some → `Mesh.send_zero_hop(pkt, 0)` + `   (advert sent, zero hop).`; None → `   ERR: unable to send` |
| `reset path` | `strcmp` | recipient set → `BaseChatMesh.reset_path_to` + `save_contacts` + `   Done.`; unset → silent |
| `card` | `memcmp "card"` | `Hello <name>`, `create_self_advert`, `pkt.write_to` into a 256-byte scratch, release the packet, `Your MeshCore biz card:`, `meshcore://<hex>`, blank line; None → `  Error` |
| `import <card>` | `memcmp "import "` | `import_card(&command[7])` |
| `set af / name / lat / lon / tx / freq` | `memcmp` on `&command[4]` | assign (atof/atoi/strncpy semantics), `savePrefs`, `  OK` (af/name/lat/lon) or `  OK - reboot to apply` (tx/freq); otherwise `  ERROR: unknown config: <config>` |
| `ver` | `memcmp 3` | `v2 (build: 4 Feb 2025)` |
| `help` | `memcmp 4` | `Commands:` and the 12 help lines verbatim |
| anything else | | `   ERROR: unknown command: <command>` |

`set name` uses `StrHelper::strncpy` (NUL-padded 32 bytes); the value is the C string of
the remainder.

### Serial line assembly (`poll_console`)

- `len = strlen(command)` over the 522-byte buffer; if `len >= 522` the buffer is cleared
  to 0 and `len = 0` (upstream clamp).
- while `console.available() > 0` and `len < 521`: read one byte; if it is not `'\n'`,
  store at `command[len++]` and NUL-terminate at `command[len]`; every byte is echoed via
  `write_byte` (newline included).
- `len == 521` (buffer full): `command[520] = '\r'`, `command[521] = 0` — the byte just
  read is kept in the echo but replaced in the buffer, so a line of 521+ bytes is handled
  as 520 bytes plus the implicit CR.
- `len > 0 && command[len-1] == '\r'`: replace with NUL, call `handle_command` on the
  0..len-1 bytes, then `command[0] = 0`.

This is byte-for-byte the `loop()` tail of `main.cpp` including LF being echoed but
ignored, partial lines persisting across passes, and CR-only termination.

## 7. State mapping

| upstream global / member | Blood field |
|---|---|
| `MyMesh::_prefs` | `app.prefs` (`SecureChatPrefs`) |
| `MyMesh::_fs` | `app.fs` (`FileStore`) |
| `MyMesh::expected_ack_crc` | `app.expected_ack_crc` |
| `MyMesh::_public` | `role.public_idx` (index; looked up with `BaseChatMesh.get_channel`) |
| `MyMesh::last_msg_sent` | `app.last_msg_sent` (u32 like `unsigned long` on 32-bit targets) |
| `MyMesh::curr_recipient` | `app.recipient_idx` (-1 = NULL) |
| `MyMesh::command[522]` | `app.cmd_buf` |
| `MyMesh::tmp_buf[256]` / `hex_buf[512]` | local scratch / `to_hex` result |
| `_ms` (`ArduinoMillis`) for `_ms->getMillis()` | `app.now_ms`, refreshed by `SecureChatRole.sync` and at send time |
| `rtc_clock` (`mesh::RTCClock`) | `app.rtc` (`SecureChatClock`; `SecureChatEpoch` adapts read access to `RtcClock`) |
| `IdentityStore` dir (`""` / `"/identity"`) | `role.identity_dir` (`new_with_options`) |
| `Serial` | `app.console` (`SecureChatConsole`) |
| `fast_rng` | `chat.rng` (`G: Rng`), passed into `BaseChatMesh.new` |
| `tables` | `node.host.mesh.tables` (parameter of `SecureChatNode.new`) |

Callbacks that upstream passes a `ContactInfo*` to and Blood passes only the index are
served by staging: the role's `on_peer_data_recv` / `on_peer_path_recv` hooks copy
`contacts[matching_peer_indexes[peer]]` into `app.callback_contact`
(`on_peer_path_recv` also sets `app.callback_path_len = path_len`, which equals the
`out_path_len` the base stores because `Packet.copy_path` returns the same encoding) and
clear both after the base call. This mirrors slice 18's companion staging.

`contacts_dirty` stands in for `saveContacts()` being called inside the two callbacks: the
callback can only see itself, so it sets the flag and the role hook writes the file
immediately after the `BaseChatMesh` call returns (so the file is already updated before
`Mesh.on_recv_packet` returns, as upstream).

## 8. M5 hardware / UI binding (not role logic)

| upstream | bound through |
|---|---|
| `Serial.begin(115200)`, UART/USB text console | M5 driver; the role only needs `SecureChatConsole` (`available/read/write_byte`) |
| `board.begin()`, display, keyboard, trackball/LED | M5 board binding; not modelled by this role (upstream main.cpp's `board.begin()` only) |
| `external_watchdog.begin()/loop()` | M5 |
| `radio_init()`, `radio_driver` | M5 `Radio` impl; `Dispatcher`/`Mesh` already own the radio seam |
| `radio_driver.setParams(getFreqPref(), LORA_BW, LORA_SF, LORA_CR)` and `radio_driver.setTxPower(getTxPowerPref())` | M5 binds `SecureChatAppPlatform.apply_radio(config)`: apply the five supplied effective values (freq/bw/sf/cr/tx_power produced by `SecureChatNode.begin`'s build-selected + saved-pref overlay) **once inside `begin`, before the advert**. Do not use `SECURE_CHAT_LORA_*` fallback constants and do not add standalone post-begin radio setters; no second application. |
| `fast_rng.begin(radio_driver.getRngSeed())` | M5 RNG binding (`Rng` has no `begin`) |
| `InternalFS/LittleFS/SPIFFS.begin(); the_mesh.begin(fs)` | M5 mounts the `FileStore`; `identity_dir` is `""` for NRF52, `"/identity"` otherwise |
| `StdRNG::begin(millis())` before the `ENTER` identity draw | M5 RNG binding (see D7) |
| `rtc_clock.tick()` in `loop()` | M5 RTC binding (`SecureChatClock` is the RTClib-equivalent clock; `tick()`/RTClib itself is outside the pinned tree) |
| `ENABLE_ADVERT_ON_BOOT == 1`: `the_mesh.sendSelfAdvert(1200)` | Handled by `SecureChatNode.begin`: when `role.advert_on_boot` (default true) it creates the advert and queues it flood at 1200 ms against the startup clock. M5 must NOT call `send_self_advert` separately (that would double-send). |
| `setup()` order | M5 driver: Serial/board/watchdog/radio/RNG/FS → `SecureChatNode.begin(mut node)` (applies the effective radio configuration once — build-selected BW/SF/CR overlaid with saved frequency/TX power — then includes the boot advert when `advert_on_boot`) → `SecureChatRole.show_welcome(mut role)`; `loop()` → `SecureChatNode.app_step(mut node)` (mesh step → RTC tick → watchdog when `has_external_watchdog`). No second radio application: upstream applies radio params, prints showWelcome, then queues the advert (main.cpp:596-603); Blood queues the advert inside `begin` and prints the welcome immediately after, the only remaining ordering difference. |

## 9. Deviations from upstream (all documented at the site)

- **D1 — no inheritance / `ContactVisitor`.** `MyMesh` is split into `SecureChatMesh`
  (`ChatMeshApp`) + `SecureChatRole` (`BaseChatMesh` owner, `MeshHooks`, `HostServices`)
  + `SecureChatHost`/`SecureChatNode` (driver). `onContactVisit` becomes the explicit
  per-contact print in the `list` branch (`   <name> - <relative>`); `scanRecentContacts`
  order comes from `BaseChatMesh.recent_contact_indexes` (already signed off).
- **D2 — `loadContacts` stack `ContactInfo`.** Upstream's local `ContactInfo c` leaves
  `sync_since` and `shared_secret_valid` uninitialised; `ContactInfo.new()` zeroes them.
  `lastmod = 0`, `gps_lat = gps_lon = 0` are set as upstream. Records are read while a
  full 140-byte record is available (equivalent to the chained `file.read(...) == N`
  short-read break); the first `addContact` failure stops the loop (table full).
- **D3 — `saveContacts` during adverts / path updates.** The `ChatMeshApp` callback sets
  `contacts_dirty`; the role hook performs the write immediately after the
  `BaseChatMesh` call and clears the flag. `BaseChatMesh.on_advert_recv` therefore
  finishes and the file is written before the enclosing `Mesh.on_recv_packet` returns.
- **D4 — `from.name` / `contact.name` in callbacks.** `onMessageRecv` and
  `onContactPathUpdated` read the staged `callback_contact`; `PATH to: ..., path_len=N`
  prints `callback_path_len` (the inbound path encoding, equal to the stored
  `out_path_len` for valid paths). If a callback were ever invoked without the role hook
  (not reachable from `Mesh.on_recv_packet`), the staged contact would be empty.
- **D5 — ACK round-trip milli boundary.** Upstream reads `_ms->getMillis()` inside
  `processAck`; the app callback caches `now_ms` from the role's `sync` (loop entry,
  before `Dispatcher.r#loop`) and from the send path. Direct calls to the role hook
  without `sync` use the last synced value. ACK matching, `expected_ack_crc` reset and
  the timeout behaviour are identical.
- **D6 — `import` loopback.** Upstream sets `_pendingLoopback` in `importContact` and
  `BaseChatMesh::loop()` processes it on the next pass. Here `import_card` runs the
  pending-loopback step synchronously (`Mesh.on_recv_packet` through the role/host, then
  `flush_pending`), so the advert is processed and printed during the same command.
  `fromHex` failure, odd length, short hex, bad prefix and >256 decoded bytes (impossible
  through the 520-byte console line; direct API callers) print `   error: invalid format`
  rather than overflowing `tmp_buf` as upstream would.
- **D7 — RNG reseed.** `StdRNG::begin(millis())` before the identity draw and
  `fast_rng.begin(radio_driver.getRngSeed())` in setup are M5: `Rng` has `random` only.
  `new_identity` draws 32 bytes and calls `LocalIdentity.from_seed`.
- **D8 — `attiny`/RTClib.** `DateTime(uint32_t)` is reimplemented in
  `secure_chat_utc_text` (u32 wrap around 946684800, 2000-based Gregorian leap rules; for
  all reachable years ≥ 2000 this equals RTClib's offset-based `isLeapYear(yOff)`).
  `rtc_clock.tick()` is M5.
- **D9 — defensive recipient/channel guards.** Upstream dereferences
  `curr_recipient`/`_public` without checking. `send` checks `recipient_idx >= 0 &&
  < num_contacts` (so a stale index prints the same "no recipient" text as NULL);
  `to`/`reset path` print the "selected/current" text only when the index is valid;
  `public` prints `   ERROR: unable to send` when the Public channel is absent instead of
  crashing. After `begin` these guards are inert.
- **D10 — `send` text length pre-check.** Upstream lets `composeMsgPacket` return NULL
  before the expected ACK is computed. Blood's `BaseChatMesh.send_message` would return
  `(MSG_SEND_FAILED, 0, 0)` for that case, which would clear `expected_ack_crc` if
  assigned; the role pre-checks `c_strlen(text) > MAX_TEXT_LEN` and prints the same
  `   ERROR: unable to send.` without touching the ACK or calling `send_message`. The
  other failure path (datagram allocation) still assigns the computed ACK before the
  error, matching upstream's ordering inside `composeMsgPacket`.
- **D11 — text vs bytes.** Commands and stored names keep C-string semantics (str may
  contain embedded NULs, so truncation happens in `secure_c_str`/`secure_c_len_*`).
  Terminal text (received `text`, advert `name`, sender name) is rendered through UTF-8
  (`std.text.from_utf8_slice(...) ?? ""`); non-UTF-8 bytes show nothing where upstream
  would print raw bytes. Packet bytes, hashes, HEX card output and file images are
  byte-exact.
- **D12 — `atof` fidelity.** `secure_atof` matches C `atof` prefix/sign/decimal/exponent
  behaviour and the exact values used by the CLI (`af`, `lat`, `lon`, `freq`); it is not a
  bit-exact `strtod` for arbitrary 17-digit inputs (documented limitation).
- **D13 — `NodePrefs` ABI.** The 64-byte image assumes the little-endian 4-byte-aligned
  layout: float 0, char[32] 4, 4 bytes padding at 36, double 40, double 48, float 56,
  int8 60, unused[3] 61. All supported boards are LE ARM/RISC-V with that ABI;
  `sizeof(NodePrefs)` is echoed as `SECURE_CHAT_PREFS_BYTES`.
- **D14 — `saveContacts` write failures.** Upstream checks each field write and stops
  mid-record; `FileStore.write_file` is all-or-nothing, so a failed write is reported as
  a false return (upstream ignores later records too). `mkdir`/file-create failures are
  ignored as upstream ignores `File` validity.
- **D15 — contact capacity (superseded by the M4 review 1 fix).** Originally the example's
  `#define MAX_CONTACTS 100` was treated as an informational constant and the shared
  `BaseChatMesh` stayed at 8 anonymous + 32 permanent slots. It is now a runtime capacity:
  `BaseChatMesh.max_contacts` + `set_capacity()`; companion and secure chat use the
  build-selected capacity (default 100; heltec_v4/station_g2 companion 350; heltec_v4 terminal
  chat 350) before loading, and secure chat's `/contacts` loader uses a capacity-sized heap
  buffer (140 × capacity: 14,000 bytes at 100, 49,000 at 350); companion supports 350
  permanent records (152 bytes each = 53,200 bytes). Tests cover >32, 100 and 350 boundaries;
  see the contract update at the end of this document.
- **D16 — `public` body assembly.** `BaseChatMesh.send_group_message` performs the
  upstream `sprintf("%s: %s")` + `temp[5 + MAX_TEXT_LEN] = 0` truncation exactly
  (`name_len + 2 + min(text_len, 160 - name_len - 2)` bytes) and sends with
  `send_flood_scoped_channel` (default scope → `sendFlood(pkt)` path hash size 1). The
  only difference is a name longer than 158 characters (impossible through the 31-byte
  `node_name`): the core helper returns false instead of cutting the name mid-way.
- **D17 — boot advert & setup.** `ENABLE_ADVERT_ON_BOOT` is a build define from
  `examples/*/main.cpp` modelled by `advert_on_boot` (default true); `SecureChatNode.begin`
  schedules the one 1200 ms flood boot advert against the startup clock when enabled. M5 must not
  schedule another advert after `begin`; `send_self_advert(..., 1200)` remains the runtime API.
- **D18 — `IdentityStore::load` edge cases.** Upstream reads the 32-byte name trailer
  unconditionally after `id.readFrom(file)` (partial reads leave the old `node_name`
  bytes) and sets `display_name[31] = 0` even when the identity read failed. Here the
  trailer and the `[31] = 0` clamp run only when the 96-byte identity was present and
  valid; a missing trailer leaves the previous `node_name` bytes exactly like Arduino's
  `File.read` (verified by the "FromId" reload test and the "NONAME" no-trailer case).
  A short/corrupt `_main.id` therefore leaves `node_name` at its prior value instead of
  the partially overwritten upstream buffer.
- **D19 — `save_identity` / `load_identity` I/O mode.** `IdentityStore` uses
  `remove`+create on NRF52 and `"w"` elsewhere; `FileStore.write_file` replaces the
  file. `IdentityStore::save("_main", self_id)` writes the 96-byte
  `pub_key||prv_key` via `LocalIdentity.write_to_stream`.

## 10. Not expressible / left to M5

- RTClib (`DateTime`, `rtc_clock.tick()`, RTC hardware) is outside the pinned tree; the
  epoch→UTC arithmetic is translated but no clock-chip driver is provided.
- Arduino `File`/`FILESYSTEM` semantics (open modes, `FILE_O_WRITE`, truncate, remove on
  NRF52) collapse to the `FileStore` trait; NRF52's "remove then create" in
  `saveContacts`/`savePrefs` is the binding's `write_file` behaviour.
- `Serial.print/printf` formatting (`%02d`, `%s`, `printHex`) is rendered by
  `secure_println` and the `list`/`card` string builders; the console transport is M5.
- `board.begin()`, display/keys/UI (the user message about UI state transitions: this
  upstream build has no display or keyboard API — its only UI is the serial terminal and
  the boolean recipient/channel/ACK state exposed as fields), external watchdog, `halt()`
  and the radio init/RNG seeding/setParams calls are M5 as listed in section 8.

## 11. Tests (`tests/unit/secure_chat_tests.blood`, 14 tests)

Local doubles: `ScFs` (`FileStore`), `ScRtc` (`SecureChatClock`), `ScConsole`
(`SecureChatConsole`), `ScAirtime` (2 µs/byte), plus the shared `MockRng`, `MockClock`,
`MockManager`, `MockRadio`, `MockRtc`, `SimpleMeshTables`.

1. defaults, `formatRelativeTimeDiff` text, RTClib UTC text (incl. pre-2000 wrap),
   `atof`/`atoi`/`_atoi` prefix rules, 64-byte prefs image + partial read.
2. `begin`: ENTER prompt, reserved-prefix retry (MockRng 7 → second draw), 96-byte
   identity save, Public channel (hash/secret bytes), name unchanged without trailer;
   prefs save + reload in a second role.
3. `set` commands (`af/name/lat/lon/tx/freq`), atof prefix, `(int8_t)300`,
   `set name` / unknown config / bare `set` messages, `/node_prefs` round trip + reload.
4. help text shape, `ver`/`version`, unknown command, `clock` UTC text, `time` forward /
   backwards / leading-space `_atoi` quirk.
5. `to`/`to` show, send FLOOD (priority/sched, expected ACK from sha256_two, flood
   timeout formula), unknown prefix, no-recipient error, overlong 161-byte text leaves
   ACK and queue untouched, DIRECT send with zero-hop path, direct timeout formula.
6. matching ACK round trip / CRC reset / timeout left armed; non-matching ACK silent;
   text timeout boundary (1600 no, 1601 fires and clears).
7. received peer TXT: flood `(FLOOD)` + staged name + `clock sync` → RTC 502 + lastmod +
   pending PATH ACK flushed at priority 2 / now+200; DIRECT text prints `(DIRECT)` and
   queues direct ACK; CLI data silent; staged contact cleared.
8. adverts: prints name/type/hex, auto-add to slot 8 with `OUT_PATH_UNKNOWN`/lastmod,
   `/contacts` 140-byte record fields, replay ignored, newer advert updates name/type in
   place and file timestamp.
9. `advert` zero-hop packet (direct, path_len 0, priority 0), `card` text and valid
   packet hex, `import meshcore://<hex>` loopback adds and saves the contact; odd-hex and
   missing-prefix errors; all-junk body silent.
10. `list N` ordering/relative times, `list` all 10 lines (incl. 8 anon slots) with length,
    `list 0`, `list -1`, `listx` (memcmp 4 with no param) all.
11. `reset path` updates `out_path_len` and writes `/contacts`; reload zeroes
    `lastmod`/gps; identity file with 32-byte name trailer fills `prefs.node_name`.
12. `public` group datagram: priority/sched, channel hash byte, decrypts to
    `timestamp + flags + "NONAME: hello all"`; received group TXT prints Flood/hops and
    Direct forms.
13. serial assembly: LF echoed but not terminating, CR completes pending line, partial
    line persists, 521-byte input handled as 520 chars with 521 echoed, buffer reset,
    next command works.
14. `SecureChatNode`: begin adopts role identity into mesh; host `airtime_factor` drives
    `Dispatcher.begin` budget (1200000 for 2.0) and `calc_rx_delay` = 0; a signed advert
    built by a remote role and delivered through `MockRadio` reaches the role hook, adds
    the contact, saves `/contacts` and prints the advert line.

## 12. Verification status

**Unverified.** Not compiled, not run, no execute/git/network per the slice-author rules.
The controller compiles the crate and runs the unit suite; expected evidence path
`docs/evidence/m4-slice23-tests.log`. Known risk spots for the compiler pass:
- method-syntax calls into trait-only methods (`rig.role.on_ack_recv`,
  `rig.role.on_peer_data_recv`, `rig.role.on_advert_recv`, `rig.role.on_group_data_recv`,
  `h.chat.get_retransmit_delay`, the generic `sc_host_*` helpers);
- `"?`/interpolation edge cases (`${mag.to_u32()}`, `${plen.to_u32()}`,
  `${pkt.path_len.to_u32()}`);
- `assert(false)` in the test-only `sc_require_packet` helper (patterned on
  `base_chat_mesh_tests.blood`'s `assert false`).

#### Controller integration notes for slices 22+23

- sensor_mesh.blood: `sensor_calc_great_arc_meters` returns f32 (converts the f64 body); `save_regions` takes `mut r`; `process_alerts` clones the trigger before storing it and reloads the client; SUBSCRIBE now stores `push_tag` before the validity check (upstream memcpy order, kept on the error path); test fixes: `region` is a keyword (renamed `rgn`), second MockRng draw gives multiplier 5 (direct retransmit delay 1200).
- secure_chat_tests.blood: send/direct timeout expectations derive from the composed packet's raw length while route bits are still 0 (TRANSPORT_FLOOD, hasTransportCodes adds 4 -> raw 26, air 52, est 1332/1062); AdvertTimeHelper prints minutes from 60 s ("1 mins ago", "10 mins ago", anon "- 18 mins ago"); the decrypted group plaintext is padded to the 16-byte block (32 bytes, text NUL-terminated at 22); secure_atof masks digit bytes `& 127` to satisfy the unsafe_text_push_byte lint.
## Controller contract update — M4 review 1 fixes (authoritative over the folded drafts)

Where this section contradicts a folded worker draft (slice 18 deviation list, slice 19 guarded
regions, slice 21/22/23 deviation lists, secure-chat D15, the sensor main.cpp notes), **this
section wins**; the drafts are historical documents kept for provenance.

### Shared BaseChatMesh contact capacity (src/core/base_chat_mesh.blood)

Upstream `MAX_CONTACTS` is a preprocessor macro: `BaseChatMesh.h` defaults it to 32, but both chat
examples define `MAX_CONTACTS 100` **before** including `BaseChatMesh.h` (companion
`MyMesh.h:57-69`, secure chat `main.cpp:39-43`). Blood has no preprocessor, so the capacity is a
runtime field:

- `BaseChatMesh.max_contacts: u64` (public; constructor default `MAX_CONTACTS` = 32, the header
  default, so upstream header-default unit tests are unchanged).
- `BaseChatMesh.set_capacity(mut b: BaseChatMesh<G, C, M, A, P>, capacity: u64)` resets the slot
  table to `MAX_ANON_CONTACTS + capacity` zeroed slots with `num_contacts = MAX_ANON_CONTACTS` and
  records `max_contacts`.
- `reset_contacts`, `allocate_contact_slot` and `add_contact` use `m.max_contacts` (anon slots stay
  `MAX_ANON_CONTACTS` = 8). `base_chat_mesh_tests.blood` adds a capacity-100 test (108 slots, 100
  permanent contacts, 101st rejected, iterator over 100, shrink back to 40).

### companion_radio (src/roles/companion_data_store.blood, companion_mesh.blood)

- `COMPANION_MAX_CONTACTS: u64 = 100`; `CompanionRole` calls `BaseChatMesh.set_capacity(…, 100)`
  before prefs/contacts/channels load. `RESP_CODE_DEVICE_INFO` advertises capacity
  `max_contacts / 2` = **50** (upstream `MAX_CONTACTS / 2` of 100).
- `CompanionPlatform.get_adc_multiplier(p: Self) -> f32` returns the effective board multiplier;
  `get adc.multiplier` replies `Error: unsupported` for 0.0 else `> %.3f` (ties-to-even 3dp via
  `std.text.push_f32_ties_even`); `set adc.multiplier` success replies `OK - using default board
  multiplier` for 0, else `OK - multiplier set to %.3f`, failure `Error: unsupported`; bounds
  `Error, must be from 0 to 10`. `get tz.offset` reproduces upstream
  `(q == (int)q && ((int)q & 1)) ? "> %.2f" : "> %.1f"` with `q = tz*4`.
- `CompanionPlatform.attach_dynamic_prefs(mut p: Self, prefs: str) -> bool` is called at the
  upstream begin site after radio parameters with the serialized custom prefs text.
- Rescue CLI (originally `CompanionNode.feed_rescue`; **superseded by the review 2 section —
  now `poll_rescue`**) mirrors upstream `checkCLIRescueCmd`: an
  `[u8; 80]` line buffer (`rescue_line`, 78 characters max: the 79th byte is replaced by the CR),
  echo of every consumed byte via `rescue_write([u8])`, LF ignored, CR or a full buffer completes
  the line. Dispatch order: app CLI (with upstream `xx|` correlation-prefix reflection; a handled
  command prints `  <prefix><reply>` and suppresses filesystem builtins) -> `rebuild` / `erase`
  (`format_filesystem`, rebuild re-saves identity/prefs/contacts/channels) -> `ls` -> `cat` ->
  `rm` -> the CLI reboot tier (via the CLI dispatch's platform reboot) -> `  Error: unknown command`.
  `ls`/`cat` match by upstream `memcmp` prefixes (2/3 bytes); `rm` requires `rm `. `ls` and `rm`
  accept an unqualified path (primary volume); only `cat` requires a `UserData/` or `ExtraFS/`
  prefix (`Invalid path provided, must start with UserData/ or ExtraFS/`); `rm` rejects empty or
  `/` with `Invalid path provided`; listing lines are `Listing files in %s\n`,
  `[dir]  UserData%s/%s\n` / `[file] UserData%s/%s (%d bytes)\n` (and `ExtraFS` for the secondary
  volume, which `ls` also lists when the path is empty or `/`); `cat` prints uppercase hex + `\n`;
  `rm` replies `File removed` / `Failed to remove file`. `CompanionFileOps` gains
  `list_dir(path, secondary) -> Vec<CompanionDirEntry>` (name, is_dir, size),
  `read_whole_file(path, secondary) -> Option<Vec<u8>>` and `remove_file(path, secondary) -> bool`.
- Supersedes: slice 18 "32 vs 100" parity gap, "rescue incomplete", ADC/TZ unresolved differential
  notes, and the `CompanionFileOps` method list in the folded draft.

### simple_repeater (src/roles/repeater_mesh.blood) and room server (src/roles/room_mesh.blood)

- `RepeaterBridge` trait (`begin`, `end`, `send_packet(pkt: Packet)`, `r#loop`, `is_running`) plus
  `NullBridge`; `RepeaterMesh.new_with_bridge(…, bridge, bridge_kind)` injects a transport and the
  compile-time bridge kind (`REPEATER_BRIDGE_UART = 0x01`, `REPEATER_BRIDGE_ESPNOW = 0x03`; kind 0
  = no bridge compiled in). Wiring follows upstream: `begin` starts the bridge when
  `bridge_enabled`; `RepeaterHost.r#loop` runs the bridge loop before dispatch; `log_rx` forwards
  to the bridge when `bridge_pkt_src == 1`, `log_tx` when `bridge_pkt_src == 0`; `has_pending_work`
  is true while the bridge is running; the anon clock feature byte ORs `bridge_kind` (0x01/0x03)
  and `0x80` when `disable_fwd`. `RepeaterCli` records `bridge_state: Option<bool>` /
  `restart_bridge`; `apply_cli` applies them (no-op when the state already matches; restart = end
  then begin).
- `RepeaterRadioDriver.config_side_detectors(mut d, sfs: [u8], num: u8, bw: f32) -> bool`: the
  `set extra.sf` callback args are recorded by `RepeaterCli` and applied in `apply_cli`; only a
  true result updates `prefs.extra_sf` (upstream CommonCLI rule) and marks prefs dirty.
- `RepeaterBoard.attach_dynamic_prefs(mut b: Self, prefs: str) -> bool` and
  `RoomBoard.attach_dynamic_prefs` are called in `begin` with the serialized custom prefs text.
- Physical RS232/ESP-NOW transports, LR2021 side-detector hardware drivers and board dynamic-prefs
  behaviour remain M6/M5 platform bindings; the role-side behaviour is now exercised through mocks.

### simple_sensor (src/roles/sensor_mesh.blood, sensor_app.blood)

- `SensorMesh` gains a generic app type `P: SensorApp` (struct header `+ Discard`). `SensorApp`
  trait: `on_sensor_data_read(mut a, battery_voltage: f32, now: u32, mut alerts: SensorAlerts)`,
  `query_series_data(a, now, start_secs_ago, end_secs_ago, mut dest: [MinMaxAvg]) -> u64`,
  `handle_custom_command(mut a, sender_timestamp, command) -> Option<str>`; `NoSensorApp` is the
  no-op default for mechanism-only tests. `SensorAlerts` owns trigger handles (`new_trigger`,
  `trigger_active`, `alert_if`, `process_alerts`) so the app never borrows the role.
- Loop order matches upstream `SensorMesh.cpp:1171-1179`: subscriber delta pushes ->
  `app.on_sensor_data_read(...)` -> `process_alerts` once per pass. `GET_AVG_MIN_MAX` calls
  `app.query_series_data`; custom commands call `app.handle_custom_command`.
- `sensor_app.blood` (`SensorAppState`) is the upstream `simple_sensor/main.cpp` `MyMesh` subclass:
  `TimeSeriesData(12*24, 5*60)` battery series sampled at each poll; `alert_if` critical
  (`batt < 3.4`, HIGH, "Battery is critical!") then low (`batt < 3.6`, LOW, "Battery is low");
  `query_series_data` returns one entry (`TELEM_CHANNEL_SELF`, `LPP_VOLTAGE`); custom command
  `magic` -> `**Magic now done**`. `SensorConsole` provides the upstream 160-byte serial framing
  (LF ignored, CR terminates, buffer-full replaces byte 158 with CR) with `format_reply` (`  -> `).
  UART/board bindings stay M5.
- Supersedes: slice 22 "driver runs onSensorDataRead after r#loop" and "main.cpp is M5 board only"
  statements.

### Architecture wording (M4 review N1)

Companion, repeater, room, sensor and secure-chat roles implement `MeshHooks + HostServices`; KISS
implements the default `MeshHooks` only (standalone modem, no `HostServices`). Pending intents are
flushed by the driver, not inside `r#loop`: `RepeaterHost.r#loop` runs
`poll_bridge -> sync_radio -> Dispatcher.r#loop -> loop_after_dispatch -> flush`; `RoomMesh.r#loop`
and `SensorMesh.r#loop` are followed by an explicit `flush` call from the driver; companion and
secure-chat drivers flush inside their node loops (see their driver functions).
## Controller contract update — M4 review 2 fixes (supersedes earlier statements where they conflict)

Astra M4 review 2 (on `366084b`) returned FAIL with B1 (companion rescue polling semantics), B2
(companion optional configuration policy), B3 (repeater/room console and Ethernet routing) and
non-blocking N1–N3. This section records the resulting contract; it wins over the folded drafts
and over the M4 review 1 section where they differ.

### companion_radio — rescue console is a per-poll drain (B1)

- `CompanionNode.poll_rescue(input: [u8]) -> CompanionRescuePoll { consumed: u64, command:
  Option<str> }` reproduces upstream `checkCLIRescueCmd` (`MyMesh.cpp:2392-2418`) one loop pass at
  a time. It is active when `rescue` is true OR `companion_rescue_dual_interface(features)` is true
  (derived: `wifi_interface && wifi_rp2040 && !usb_interface`, upstream `MyMesh.cpp:2598-2606`);
  otherwise it consumes nothing. A poll: (1) if `strlen(rescue_line) >= 80` reset the buffer (upstream guard);
  (2) while `consumed < input.len()` and `len < 79`: take a byte, **echo every consumed byte**
  (including LF) through `platform.rescue_write([u8])`, store bytes other than LF; (3) if `len ==
  79`, set `rescue_line[78] = CR`, `[79] = 0`; (4) **only if** `len > 0` and the final stored byte
  is CR: strip that CR, dispatch exactly **one** command (text may contain an embedded CR — CRs
  inside a batch are not split), reset `rescue_line[0] = 0`; return. Bytes beyond the buffer limit
  are left unconsumed for the next poll (`consumed` count). Result: CRLF echoes the LF before the
  reply; two CR-terminated lines in one batch do not dispatch twice; mid-CR input waits until the
  final stored byte is CR or the buffer fills.
- `CompanionNode.r#loop(rescue_input: [u8]) -> CompanionRescuePoll` feeds one rescue poll per
  pass. With `rescue == false` and `companion_rescue_dual_interface(features)` true (derived from
  `wifi_interface && wifi_rp2040 && !usb_interface`, upstream `MyMesh.cpp:2598-2606`) the
  framed serial path and the rescue poll both run in the same pass; with `rescue == true` the
  framed path is suspended and only the rescue poll runs.
- The old per-byte `feed_rescue` dispatch and the "160 bytes / 158 characters" comment are gone;
  the capacity is upstream's `cli_command[80]` (78 characters + forced CR at index 78 when full).

### companion_radio — feature-selected configuration commands (B2)

- `@derive(Copy) CompanionFeatures { pin_buzzer, wifi_interface, display_class, ... }` (public
  field `features` on `CompanionMesh`, default all false — the upstream compile flags
  `PIN_BUZZER`, `ENABLE_WIFI_INTERFACE`, `DISPLAY_CLASS`; headless dual-interface rescue is
  derived by `companion_rescue_dual_interface(features)`, not a stored field) gates the command
  groups below. Disabled commands are not handled (`Unknown command`).
- Buzzer (`PIN_BUZZER`, `MyMesh.cpp:2121-2136`): `get buzzer` -> `> on|off`;
  `set buzzer on|off` -> set `buzzer_quiet`, save prefs, `OK`; else
  `Error: state must be on or off`.
- Wi-Fi (`ENABLE_WIFI_INTERFACE`, `MyMesh.cpp:2169-2219`): `set wifi.ssid `, `set wifi.pwd `,
  `get wifi.pwd`, `set wifi.clear`, `get wifi.ssid` (saved ssid or build default via
  `WifiPrefs.get_wifi_ssid`, else `(not set)`), `set wifi.enabled ` (atoi != 0 -> 1),
  `get wifi.enabled`, `get wifi.status`, `get wifi.ip` with the exact upstream replies and
  `save_prefs()`. Hardware state comes from two new `CompanionPlatform` seams:
  `wifi_connected(p) -> bool` and `wifi_ip(p) -> str`; only those two handlers call them.
- UI (`DISPLAY_CLASS`, `MyMesh.cpp:2274-2387`): `set`/`get` for `ui.show_clock`,
  `ui.auto_off_delay`, `ui.backlight_delay` (three reply variants: `> now N seconds`,
  `> now always on (-1)`, `> now disabled (<-1)`; getters without the leading `now`),  
  `ui.backlight_on_keys`, `ui.backlight_on_msgs`, `ui.auto_off_blank`, `ui.auto_off_keep_msgs`,
  `ui.max_partial` (`> now N (applied at next screen wakeup)`), `ui.nd_name`
  (`> ui.nd_name is now N`), and `ui.gps_action` (leading spaces skipped; prefix `once`/`trigger`
  or first char `1` -> once, anything else -> toggle; reply `> now once|toggle`, getter
  `> once|toggle`). Every setter saves prefs.
- Build default flood scope (`DEFAULT_FLOOD_SCOPE_NAME`, `MyMesh.cpp:955-964`): public field
  `default_flood_scope_name: str` on `CompanionMesh` (default empty). In `CompanionNode.begin`,
  **before** loading persisted prefs: when non-empty, copy it into the companion
  `default_scope_name` (30 chars + NUL) and derive `default_scope_key` with
  `TransportKeyStore.get_auto_key_for(0, "#<name>")`; then the normal `load_prefs` runs, so a
  persisted scope/key overrides the build default. Tested for set-with-empty-fs, persisted
  override, and unset.

### simple_repeater and simple_room_server — console and Ethernet CLI routing (B3)

Both applications' `main.cpp` loop policy is translated into host-testable console structs and
routing functions in the role modules (`RepeaterConsole`, `RoomConsole`) with mockable transports;
only pin/peripheral setup (Serial.begin, W5100S/SPI/DHCP task, board) remains M5/M6.

- **`RepeaterConsole`** (`repeater_mesh.blood`): `command[160]`, `ethernet_command[160]`,
  `ethernet_enabled: bool` (default false, upstream `ETHERNET_ENABLED`), `ethernet_port: u16`
  (default 23, upstream `ETHERNET_TCP_PORT`). `read(mut c, input) -> RoleConsoleRead { consumed,
  echo, command }` reproduces the repeater serial loop: drain while input remains and `len < 159`;
  a byte other than LF is stored and echoed, LF is consumed **without echo**, a CR stops reading
  immediately (trailing input left unread via `consumed`); if `len == 159`, `command[158] = CR`,
  `[159] = 0`; when the final stored byte is CR, the echo gains a LF (upstream `Serial.print('\n')`
  before dispatch), the CR is stripped and one command is returned. `poll_serial(...)` writes the
  echo, routes the command, and writes `  -> <reply>\r\n` when the reply is non-empty.
- **`RoomConsole`** (`room_mesh.blood`): `command[152]`, `ethernet_command[152]` (upstream
  `MAX_POST_TEXT_LEN + 1`, `MAX_POST_TEXT_LEN = 160 - 9 = 151`). Serial `read` drains while input
  remains and `len < 151`, echoes **every** consumed byte including LF, does not stop at CR; if
  `len == 151`, `[150] = CR`, `[151] = 0`; dispatch on final stored CR with no extra newline; the
  `  -> <reply>\r\n` line is written only for a non-empty reply.
- **Routing / precedence (both, `route_command`)**: when `ethernet_enabled`, `eth.status` is
  answered locally by the reimplemented `EthernetCLI.h` handler (`ETH: not connected` when the
  link is down, else `ETH: a.b.c.d:<port>`), and every other line falls through to the role's mesh
  CLI at `sender_timestamp = 0` (`RepeaterMesh.handle_command` / `RoomMesh.handle_command`), so
  intent flushing stays intact. Reply text is bounded like the upstream `reply[160]` buffer
  (159-byte payload, stops at the first NUL). With Ethernet disabled nothing is handled locally
  and no Ethernet polling happens.
- **Ethernet client transport seam** (`RoleConsoleEthernet` trait, same shape in both modules):
  `ethernet_running()`, `local_ip() -> [u8; 4]`, `accept_client() -> Option<[u8; 4]>` (returns the
  pending client's peer IP without touching the current client; the CLI stops the old client and
  activates the accepted one, then prints the banner `MeshCore Repeater CLI` /
  `MeshCore Room Server CLI`), `has_client()`, `stop_client()`, `use_accepted_client()`,
  `maintain_dhcp()`, `client_connected()`, `client_available()`, `client_read() -> u8`,
  `client_write(bytes)`, plus the configured `ethernet_port`. `poll_ethernet` runs
  maintain/accept, reads one line with upstream `ethernet_read_line` semantics (leading LF
  ignored at line start; CR **or** LF terminates, consuming up to the terminator and leaving the
  rest unread; full buffer follows upstream's off-by-one quirk — the forced CR lands at
  `buf_size-1` while the check reads `buf_size-2`, so a full unterminated line does not dispatch;
  the next poll resets the buffer instead of reading out of bounds), prints a blank line
  (`\r\n`) on line completion, routes the command with the same precedence, and sends
  `  -> <reply>\r\n` to the Ethernet client only when the reply is non-empty. Empty replies send
  nothing.
- `HELP-0074` (`src/helpers/nrf52/EthernetCLI.h`) host policy (eth.status, client acceptance and
  banner, line framing, reply printer) is covered here; SPI/W5100S/DHCP/pin hardware stays M5/M6.
- Blood deviation recorded: a console line that is not valid UTF-8 is framed and echoed as bytes
  by both roles, but it is not passed to the text-only mesh CLI (the upstream `char*` would pass
  it through); valid UTF-8 commands behave identically.

### Non-blocking items (N1–N3)

- **N1**: evidence logs now record the Blood-ESP32 compiler source revision
  (`a50bcc8e6e3685474cfc1a17a38cfe1538bc4e7b`) alongside the compiler binary hash/version, and
  `docs/evidence/m4-review1-fixes.log` carries a provenance correction noting that its tested
  commit `1fe3dda` is a sibling of the reviewed `366084b` (both children of `d8d9b36`, identical
  source/test tree `dd9f6709…`).
- **N2**: `docs/ASTRA-SIGNOFFS.md` now records M4 review 1 and review 2; the stale capacity/rescue
  statements in this document were struck through or rewritten in place; the stale rescue-buffer
  comment in `companion_mesh.blood` was removed; `docs/PARITY.md`'s legend no longer says
  `inventoried` means "no translated code yet" (the generator was fixed).
- **N3**: the repeater bridge seam deliberately does not pass a settings snapshot into `begin()`
  yet; when M6 binds the real RS232/ESP-NOW bridge, `begin()`/`restart_bridge` must hand the
  bridge its current preferences (as upstream bridges read `_prefs`) and tests must assert the
  effective settings the bridge received. This is recorded as an M6 integration obligation.
## Controller contract update — M4 review 3 fixes (supersedes earlier statements where they conflict)

Astra M4 review 3 (on `b70cfba`) returned FAIL with B1 (companion identity import/export
disabled-only), B2 (companion startup/connection policy classified as hardware-only, missing
build-default Wi-Fi fallback), B3 (KISS ordinary receive loop deferred) and non-blocking N1–N3.
This section records the resulting contract and corrects the stale statements it supersedes.

### companion_radio — feature-selected identity export/import (B1)

- `CompanionFeatures` gains `private_key_import: bool` and `private_key_export: bool`, **both
  default `true`** to match the upstream `arduino_base` build (`platformio.ini:27-33`, also
  `variants/xiao_c6/platformio.ini:52-61`), which enables `ENABLE_PRIVATE_KEY_IMPORT` and
  `ENABLE_PRIVATE_KEY_EXPORT`. Upstream's disabled branch remains available by clearing the flags.
- `CMD_EXPORT_PRIVATE_KEY`: enabled → 65-byte frame `[RESP_CODE_PRIVATE_KEY, self_id 64-byte
  write_to]`; disabled → `RESP_CODE_DISABLED` frame.
- `CMD_IMPORT_PRIVATE_KEY` with `len >= 65`: disabled → disabled frame; enabled →
  `LocalIdentity.validate_private_key` failure → `ERR_CODE_ILLEGAL_ARG`; else identity read from
  the 64 bytes, `save_main_identity` failure → `ERR_CODE_FILE_IO_ERROR`; on success the live
  `self_id` (role and mesh) is replaced, OK frame is written, then contacts are reloaded
  (`reload_contacts`) so cached ECDH shared secrets are invalidated (channels and RTC are not
  reset). Short frames keep the existing unsupported-command fallthrough.
- Tests use synthetic fixed identities only (export bytes, disabled variants, round-trip import
  with cache invalidation, invalid key, save failure, short frame). The module header records the
  `docs/crypto-assurance.md` deployment gate: private key handling is host-conformance only and
  does not make the firmware crypto vetted.
- Supersedes: the earlier review-1/review-2 notes and `docs/core-translation.md:3353` statement
  that only the disabled branch exists.

### companion_radio — startup, Wi-Fi, BLE and mDNS policy (B2)

All host-testable policy from `examples/companion_radio/main.cpp` is now represented as role
functions with mockable platform seams; only the physical peripheral calls remain M5/M6.

- **Build-level companion configuration** (public fields on `CompanionMesh`, defaults matching
  upstream header defaults): `build_wifi_ssid: str`, `build_wifi_pwd: str`,
  `ble_pin_defined: bool` (false), `ble_pin_code: u32` (123456), `ble_name_prefix: str` (see
  `BLE_NAME_PREFIX`), `build_firmware_version`, `build_date`, `build_time`, `mdns_tcp_port: u16`,
  `wifi_retry_interval_ms: u32` (30000).
- **Effective Wi-Fi SSID**: `companion_effective_wifi_ssid(app)` returns the saved
  `prefs.wifi.wifi_ssid` when non-empty, else `build_wifi_ssid`. `get wifi.ssid` now uses the
  effective value: `> <ssid>` when non-empty, else `> (not set)` (upstream `MyMesh.cpp:2193-2195`
  via `CompanionNodePrefs.h:59-66`). `WifiPrefs.get_wifi_ssid` itself stays the upstream header-
  default accessor (build macros default to `""` in the core); the build fallback lives in the
  role's `build_wifi_ssid`, which is what the model sets. Corrects the earlier claim at
  `docs/core-translation.md:5170-5175`.
- **BLE selection** (`companion_ble_setup`): if `ble_pin_defined` and `prefs.ble_pin == 0`, then
  `features.display_class && ble_pin_code == 123456` → random six-digit pin drawn from the role RNG
  in upstream `nextInt(100000, 999999)` bounds (exclusive upper bound per upstream; deterministic
  with the mock RNG); otherwise the static `ble_pin_code`. A stored non-zero `prefs.ble_pin` always
  wins; without `ble_pin_defined` the pin is 0. Name: `ble_name_prefix` + `node_name`, unless
  `prefs.ble_name` is non-empty (then no prefix and the stored name). Result is returned as
  `CompanionBleSetup { pin, name_prefix, name }` and reflected in `active_ble_pin`.
- **Wi-Fi start plan** (`companion_wifi_start_plan`): if the saved ssid is non-empty use saved
  ssid+pwd, otherwise the build defaults; enabled = `prefs.wifi.wifi_enabled`; started iff enabled
  and effective ssid non-empty; when started it calls the new `CompanionPlatform.wifi_start(ssid,
  pwd)` seam. Returns `CompanionWifiStartPlan { ssid, pwd, enabled, started }`.
- **Link state and retry** (`companion_wifi_loop`): for `features.wifi_interface` with Wi-Fi
  started, polls `platform.wifi_connected()`; link loss/restore updates `wifi_needs_reconnect` and
  `wifi_was_connected` and records a link event string; while reconnect is needed and
  `now - last_wifi_reconnect_attempt_ms > wifi_retry_interval_ms` (wrapping arithmetic) it calls
  `CompanionPlatform.wifi_reconnect(ssid, pwd)` and updates the attempt timestamp. The
  `CompanionPlatform` gain `wifi_start`/`wifi_reconnect`; existing `wifi_connected`/`wifi_ip`
  report state. `CompanionNode.begin` calls `companion_ble_setup` and `companion_wifi_start_plan`
  at the upstream startup point (the `begin` pass receives the current millis); `companion_wifi_loop`
  runs each outer pass from `CompanionNode.app_step` (via `r#loop`), not from an M5 interface
  binding — see the review 5 contract update, which supersedes this sentence.
- **mDNS plan** (`companion_mdns_name`, `companion_mdns_plan`): gated by derived
  `companion_has_esp_mdns(features)` = `wifi_interface && esp_mdns` (source flags
  `ENABLE_WIFI_INTERFACE`/`ENABLE_ESP_MDNS`; no live `has_esp_mdns` field, upstream
  `HAS_ESP_MDNS`). Name is `"meshcore_"` + `node_name` with only
  `[A-Za-z0-9_-]` kept, capped at 63 characters total; metadata fields: `node-name`, `firmware-
  version`, `protocol-version` (decimal ver code), `build-date`, `build-time`, service `meshcore`
  tcp on `mdns_tcp_port` (upstream `TCP_PORT`). The plan is a pure host function for the M5
  interface-start binding; no DNS calls are made.
- Tests cover saved/default/cleared Wi-Fi credentials, get wifi.ssid with build fallback, start
  plan variants, link loss/restore and retry timing across rollover, BLE pin/name variants
  (saved, zero + display + 123456 → random, static, no-BLE, ble_name override), mDNS
  sanitisation/cap and disabled variant.

### kiss_modem — production application loop (B3)

- `KissModem.app_step(mut k)` is the production host driver step reproducing
  `examples/kiss_modem/main.cpp:155-169` in order: (1) `KissModem.r#loop` (modem loop); (2) if
  `!is_actually_transmitting()` and `!is_host_output_backed_up()` then `poll_radio_rx` (ordinary
  receive scheduling); (3) `board.board_loop()`; (4) if `now.wrapping_sub(next_noise_floor_calib_ms)
  >= 2000` then `radio.trigger_noise_floor_calibrate(0)` and resample the clock into
  `next_noise_floor_calib_ms` (upstream samples `millis()` again after the trigger); (5)
  `radio.radio_loop()`. `next_noise_floor_calib_ms` starts at 0 on the modem.
- `KissBoard` gains `board_loop(mut b)`; `KissRadio` gains `trigger_noise_floor_calibrate(mut r,
  threshold: i64)` and `radio_loop(mut r)`; the test mocks implement them and record call order.
- Tests cover ordinary receive through the app step (mock radio `recv_raw` → `on_packet_received`
  → framed serial output + stats), suppression while transmitting and while host output is backed
  up (including pending TxDone/TxBusy), resumption, calibration at 2000 ms / not before / late
  step / clock rollover, and exact call ordering.
- Supersedes the earlier statements (`docs/core-translation.md:4119-4123,4181-4185` and the old
  comment at `kiss_modem.blood:1365-1366`) that ordinary receive scheduling is M5. Remaining M5
  bindings: the physical UART/USB serial driver, `board.loop()` body and radio driver `loop()`/
  calibration implementation behind the seam; calibration *policy* (schedule and trigger call) is
  now role-owned.

### Review 3 non-blocking items (N1–N3)

- **N1**: stale "31 companion tests" ledger notes updated to the real count; the review-1 contract
  bullet now marks `feed_rescue` as superseded by `poll_rescue`; `CompanionRole.begin` →
  `CompanionNode.begin`; the gate sentence about tests not writing the scope key is narrowed to
  the new startup tests (one pre-existing routing test still writes it); `docs/ASTRA-SIGNOFFS.md`
  records review 3.
- **N2**: `build_flags` populated for every `ROLE-*` entry and `HELP-0074` from the actual
  `#if`/`#ifdef` tokens in each pinned upstream file (`["all"]` when a file is unconditional).
- **N3**: the next evidence log preserves the raw output of the test, check, lint and ledger-check
  commands (not just summaries).
## Controller contract update — M4 review 4 fixes (supersedes earlier statements where they conflict)

Astra M4 review 4 (on `5c8a07d`) returned FAIL with two remaining B2 items and three non-blocking
notes; B1 (identity export/import), B3 (KISS application loop) and N3 (raw evidence) were verified
fixed. This section records the resulting contract.

### companion_radio — separate ESP32 and RP2040 Wi-Fi retry policies (B2a)

- `CompanionFeatures.wifi_rp2040: bool` (default false = ESP32) models `RP2040_PLATFORM`. Retry
  interval defaults follow the upstream macro: 30000 ms for RP2040, 10000 ms otherwise;
  `CompanionMesh.wifi_retry_interval_ms: Option<u32>` is the `WIFI_RETRY_INTERVAL` build override
  (including an explicit zero). `COMPANION_WIFI_RETRY_TIMEOUT_MS = 5000` is the RP2040 join cap.
  `wifi_boot_plan: Option<CompanionWifiStartPlan>` retains the effective boot credential pair and
  enable flag so retries use boot preferences, not live CLI edits.
- **Start plan** (`companion_wifi_start_plan`): computed as before (saved pair else build pair;
  enabled = pref; started = feature && enabled && ssid non-empty). ESP32: calls
  `platform.wifi_start(ssid, pwd)` and leaves `last_wifi_reconnect_attempt_ms = 0` (event-driven).
  RP2040: calls `platform.wifi_begin_no_block(ssid, pwd)` (`WiFi.beginNoBlock`) and then samples
  `platform.wifi_now_ms()` **after** the join into `last_wifi_reconnect_attempt_ms`. The boot plan
  is stored in every case, even when not started (upstream keeps the enable flag with a blank
  SSID).
- **New `CompanionPlatform` seams** (all mockable; every impl updated): `display_ready()`,
  `wifi_now_ms()`, `wifi_next_event()` (drains one ESP32 event: 0 none / 1 disconnected /
  2 got_ip), `wifi_disconnect()`, `wifi_reconnect()`, `wifi_begin_no_block(ssid, pwd)`,
  `wifi_set_timeout(ms)`; existing `wifi_start`, `wifi_connected`, `wifi_ip`, `wifi_reconnect`
  names are adjusted as above.
- **Loop** (`companion_wifi_loop`): returns unless `features.wifi_interface` and the boot plan is
  enabled (upstream's `if (wifi_enabled)` guard on the prefs flag). ESP32: returns early unless the
  plan started (no event handler registered), drains all pending events (disconnected sets
  `wifi_needs_reconnect = true` and records `"WiFi disconnected. Flagging for reconnect..."`
  — the upstream log includes the platform disconnect reason name, which is not modelled; got_ip
  clears the flag and records `"WiFi connected successfully!"`), then retries when
  `now - last_attempt > interval` (strict, wrapping): `wifi_disconnect()`, `wifi_reconnect()`,
  timestamp sampled with `wifi_now_ms()` **after** the calls. RP2040: polls
  `wifi_connected()`, sets `wifi_needs_reconnect = !connected`, replicates the upstream link-change
  condition `if (wifi_was_connected == wifi_needs_reconnect)` with the
  `"connected, listening on <ip>:<port>"` / `"link lost"` events, and retries after >30 s with
  `wifi_set_timeout(5000)` + `wifi_begin_no_block(ssid, pwd)` and a post-call timestamp.
- **Blank-SSID quirk accounted for**: with `wifi_enabled` set and a blank effective SSID,
  nothing starts; ESP32 has no event source so it never reconnects, while RP2040 still runs its
  poll and may retry with the empty boot credentials because upstream never clears `wifi_enabled`
  in the `else` branch. Tested explicitly.
- The earlier review-3 note that the retry interval is a single 30000 ms polling model is
  superseded; tests now cover both variants, strict thresholds, rollover, post-call timestamps
  (mock joins advance the clock), initial association, disconnect/recovery events and the
  blank-SSID case.

### companion_radio — BLE random PIN requires a ready display (B2b)

- `companion_ble_setup` selects the random PIN only when `features.display_class &&
  platform.display_ready() && ble_pin_code == 123456` (upstream: `disp != NULL && BLE_PIN_CODE ==
  123456`, where `disp` is non-null only after a successful `display.begin()`). A failed display
  initialisation falls back to the static `ble_pin_code` and consumes no RNG. Tests go through
  `CompanionNode.begin`: ready display → random pin in [100000, 999999) with the mock RNG consumed;
  failed display → static code with RNG untouched; `display_class` false → static; a saved
  non-zero pin still wins in both.

### Non-blocking items from review 4 (N1–N3)

- **N1**: `docs/ASTRA-SIGNOFFS.md` now resolves review 3 to `5c8a07d` and records review 4;
  `docs/core-translation.md:3338` lists `poll_rescue` as the driver API (noting `feed_rescue` is
  superseded); the gate's main.cpp paragraph no longer implies a sensor status exception.
- **N2**: `build_flags` for every `ROLE-*` entry and `HELP-0074` are extracted from **every
  identifier in `#if`/`#ifdef`/`#ifndef`/`#elif` expressions** of the pinned upstream file
  (`#elif` branches included; `["all"]` when unconditional). This adds operands that the earlier
  first-identifier scan missed (e.g. companion main `ENABLE_ESP_MDNS`/`STM32_PLATFORM`, KISS main
  `KISS_UART_TX`/`ARDUINO_USB_CDC_ON_BOOT`, companion `USE_SX1268`/`RP2040_PLATFORM`/
  `ENABLE_USB_INTERFACE`, `HELP-0074` `ETHERNET_CLI_BANNER`/`ETHERNET_TCP_PORT`).
- **N3**: the gate distinguishes the tested source/test tree commit from the final ledger revision
  (the final commit differs only in `parity-manifest.json`, `docs/PARITY.md` and the evidence log).
## Controller contract update — M4 review 5 fixes (supersedes earlier statements where they conflict)

Astra M4 review 5 (on `862cde6`, source tree of `a4d3cfc`) returned FAIL on two companion
omissions and two non-blocking notes. This section records the resulting contract.

### MultiSerialInterface multiplexer and companion interface registration (help 0035)

- New production module `src/core/multi_serial_interface.blood` translates
  `src/helpers/MultiSerialInterface.h`: `MAX_INTERFACES = 4`, the six `InterfaceType` tags
  (`INTERFACE_NONE` 0, `INTERFACE_BLUETOOTH` 1, `INTERFACE_USB` 2, `INTERFACE_WIFI` 3,
  `INTERFACE_ETHERNET` 4, `INTERFACE_HARDWARE_SERIAL` 5), `RegisteredInterface<E>` and
  `MultiSerialInterface<E>`. `add_interface(kind, Option<E>)` refuses `Option.None` ("null"
  endpoint), takes the first free slot (a removal leaves a reusable hole, iteration stays in
  slot order) and returns `Option<u64>` (the stable slot handle; `None` when the table is full);
  Blood has no pointers, so `remove_interface(slot)` removes by that handle instead of by
  pointer identity. `interface_type(slot)` reads the tag.
- `enable_bluetooth()` / `disable_bluetooth()` call `enable()`/`disable()` on **every**
  registered Bluetooth entry (upstream iterates all matching entries), while
  `is_bluetooth_enabled()` returns the **first** Bluetooth entry's state (upstream early
  return), false when none.
- `impl BaseSerialInterface for MultiSerialInterface<E>`: `enable`/`disable` set the manager flag
  then forward to every registered entry (regardless of child state); `is_enabled` is the
  manager flag; `is_connected` is false while disabled else true if any entry reports connected
  (child enable state is deliberately ignored, as upstream); `r#loop` loops every entry;
  `is_write_busy` is false while disabled else true if any entry that is enabled is busy;
  `write_frame` returns 0 when disabled or empty, writes to every enabled entry (a short or
  failed write clears the all-success flag but the remaining entries are **still** written) and
  returns `len` only if all enabled entries returned `len`; `check_recv_frame` returns 0 when
  disabled else scans slots in order and returns the first non-zero size from an enabled entry.
  `loop_with(after)` is a test/observation helper calling `after(entry)` after each entry loop.
- **Companion registration policy** (`companion_mesh.blood`): `CompanionSerialEndpoint::begin`
  is the hardware/transport `begin()` seam (M5 adapters; mocks record the setup);
  `CompanionLinkEndpoints<E> { bluetooth, wifi, usb, ethernet, hardware_serial }` holds the
  optionally available adapters. `companion_begin_multi(node, fallback_name, move links)`
  registers in upstream setup order — Bluetooth iff `ble_pin_defined` (with the
  `companion_ble_setup` prefix/name/pin), Wi-Fi iff `features.wifi_interface` and the boot start
  plan actually started (with `mdns_tcp_port`), USB iff `features.usb_interface`, Ethernet iff
  `features.ethernet_interface`, HardwareSerial iff `features.hardware_serial`. Each present
  endpoint receives `begin(setup)` then is added; a missing endpoint (null) or a full table
  clears the returned `ok` flag, while later links and `start_interface` still run. The function
  ends with `CompanionNode.start_interface` (sets the role's serial interface and enables the
  manager). New features: `usb_interface`, `ethernet_interface`, `hardware_serial` (all default
  false, matching the base builds). A function-pointer `open_link` parameter was rejected by the
  compiler (a fn pointer returning a generic `E` makes `E` possibly borrow-carrying, refusing
  mutation); the owned `CompanionLinkEndpoints<E>` value replaces it.
- Driver-level tests route a command queued on the second endpoint through `r#loop`, broadcast
  the reply to all enabled endpoints, honour `disable_bluetooth`, and cover disabled features,
  the no-started-Wi-Fi case and fifth-link rejection.

### Companion loopCore, outer step and guarded e-ink refresh (main.cpp:324-401)

- `CompanionNode.core_step(rescue_input)` is the host-testable `loopCore()`: the mesh step
  (companion sync, `Dispatcher.r#loop`, pending flush, `check_loop`, then **after** that the
  serial receive: `serial.check_recv_frame` + `handle_cmd_frame` or contacts-iterator advance
  when not rescue, rescue poll per mode, dirty-contacts save), then the interface-manager loop
  (`serial.r#loop()`, i.e. every registered endpoint), then the sensors loop
  (`platform.sensors_loop()`). This fixes the earlier order that looped the serial interface
  before receiving frames and only outside rescue mode.
- `CompanionNode.app_step(rescue_input)` is the outer `loop()` application step:
  `core_step` → `ui_loop` (only when `features.display_class`) → `rtc_tick` → `board_loop` →
  `watchdog_loop` (only when `features.has_external_watchdog`) → `board_sleep(0)` when
  `!has_pending_work()` and `features.nrf52_platform` → **last** the Wi-Fi retry
  (`companion_wifi_loop`). Wi-Fi retry moved out of the mesh step into `app_step`, so the
  refresh-only path never runs it. `CompanionNode.r#loop` is `app_step` (driver entry).
- New `CompanionPlatform` seams `sensors_loop`, `ui_loop`, `rtc_tick`, `board_loop`,
  `watchdog_loop`, `board_sleep`; new features `eink_refresh_loop`, `has_external_watchdog`,
  `nrf52_platform` (default false). `has_pending_work()` mirrors upstream
  (`outbound total > 0 || dirty_contacts_expiry != 0`).
- **Guarded refresh**: `companion_display_hook` sets `display_busy_hook_installed` iff
  `features.display_class && features.eink_refresh_loop && platform.display_ready()` (the M5
  display binding installs its busy hook when this flag is set);
  `refresh_step_with(rescue_input, on_complete)` returns immediately when the hook is not
  installed or `eink_refresh_active` is already set; otherwise sets the guard, runs **only**
  `core_step` (no UI, RTC, board, watchdog, sleep or Wi-Fi retry), invokes `on_complete` while
  the guard is still held, then clears it. `refresh_step(rescue_input)` is the no-callback
  form. Tests prove core order with ordered mock traces, normal/rescue servicing, hook gating
  (display flag, failed display init, e-ink flag), nested callback suppression (core runs
  once), and that a due Wi-Fi retry does not run during refresh.
- **N1**: `CompanionMesh.wifi_retry_timeout_ms: Option<u32>` is the `WIFI_RETRY_TIMEOUT`
  override (None → 5000 ms), used for the RP2040 `setTimeout` before `begin_no_block`; the
  override and default are tested. **N2**: `companion_wifi_loop` is called from `app_step`
  (through `r#loop`), not deferred to the M5 interface binding; the gate wording that said
  otherwise is corrected.
## Controller contract update — M4 review 6 fixes (supersedes earlier statements where they conflict)

Astra M4 review 6 (on `8ad5807`, source tree of `8423e45`) returned FAIL on two missing
application-policy families (repeater loop, boot adverts) plus four non-blocking notes. This
section records the resulting contract.

### Repeater application step (`RepeaterHost.app_step`, main.cpp:157-212)

- `examples/simple_repeater/main.cpp` loop policy is now production host-tested code:
  `RepeaterHost.app_step(host, d, platform, console, serial)` runs in upstream order —
  `platform.board_loop()`; Ethernet maintain/line-read when `role.ethernet_interface` (via
  `RepeaterConsole.poll_ethernet` with the `RoleConsoleEthernet` platform); the feature-gated
  user-button state machine; the existing mesh step (`RepeaterHost.r#loop`: bridge poll, radio
  sync, `Dispatcher.r#loop`, post-dispatch work, flush); `platform.sensors_loop()`;
  `platform.ui_loop()` only when `role.display_class`; `platform.rtc_tick()`;
  `platform.watchdog_loop()` only when `role.has_external_watchdog`; and the power-saving
  decision.
- **User button** (`role.user_button`, upstream `PIN_USER_BTN && _SEEED_SENSECAP_SOLAR_H_ &&
  !DISPLAY_CLASS`, default false): `REPEATER_USER_BTN_HOLD_OFF_MILLIS = 1500`; reads
  `platform.button_pressed()` (active LOW); first pressed pass stores `role.user_btn_down_at`
  (0 sentinel); while held, `now - down >= 1500` (32-bit wrap) writes `"Powering off...\r\n"` to
  the console and calls `platform.power_off()` and returns (hardware never returns); a release
  pass resets the timestamp. The step is skipped entirely when `display_class` is set. Tests
  cover press/record, the 1499/1500 boundary, a 1501 ms first poll firing `power_off`, a
  returning mock repeating the call on later held passes (upstream assumes hardware never
  returns and has no latch), release-reset, the t=0 sentinel quirk (a press at millis zero is
  re-recorded on the next nonzero sample, restarting the hold window), wrap (down
  `0xFFFFFF00`, now `0x000004DC` = 1500 ms — the brief's example was 988 ms and corrected), and
  the disabled flag.
- **Power saving**: when `prefs.power.powersaving_enabled` and `!RepeaterMesh.has_pending_work()`,
  `role.nrf52_platform` calls `board_sleep(0)` unconditionally; otherwise the strict upstream
  check `millisHasNowPassed(firstsleep_secs * 1000)` (`(long)(now - deadline) > 0`) calls
  `board_sleep(30)`. `role.powersaving_firstsleep_secs` defaults to 120 (upstream
  `POWERSAVING_FIRSTSLEEP_SECS`). Tests: disabled pref, pending work (queued outbound/pending
  send/bridge), 119999/120000/120001 deadline boundaries, NRF52 immediate sleep(0), wrap.
- **Seams**: `RepeaterAppPlatform { board_loop, button_pressed, power_off, sensors_loop, ui_loop,
  rtc_tick, watchdog_loop, board_sleep }`; the app_step platform parameter is additionally
  `RoleConsoleEthernet + Radio` (the radio is a Dispatcher sibling) and the console transport is
  `RoleConsoleSerial`. New role flags/fields on `RepeaterMesh`: `advert_on_boot`, `display_class`,
  `ethernet_interface`, `has_external_watchdog`, `nrf52_platform`, `user_button`,
  `powersaving_firstsleep_secs`, `user_btn_down_at`. Serial CLI line assembly/dispatch remains the
  existing `RepeaterConsole` API, called before `app_step` at the M5 loop site (upstream runs it
  before `board.loop()`); the role does not duplicate console logic.

### Default-enabled boot advertisements (ENABLE_ADVERT_ON_BOOT=1, platformio.ini:31)

- `advert_on_boot: bool` (default **true**) on `RepeaterMesh`, `RoomMesh`, `SensorMesh` and
  `SecureChatRole`. Each role schedules exactly one boot advertisement at its production startup
  point when enabled, and none when disabled:
  - `RepeaterHost.begin` → `create_self_advert` + `Mesh.send_zero_hop(…, 16000)` immediately at
    startup (zero-hop, 16 s delay; anchored to the startup clock);
  - `RoomMesh.start` and `SensorMesh.start` → `MeshNode.begin` + role `begin` + immediate
    `create_self_advert` + `Mesh.send_zero_hop(…, 16000)` (zero-hop);
  - `SecureChatNode.begin` (after identity load/sync) → `SecureChatRole.send_self_advert(1200)`
    = `create_self_advert` + `Mesh.send_flood(1200, path hash size 1)` (flood).
- Host tests assert the scheduled delay and routing (non-flood vs flood) on the pending/outbound
  queues, exactly-once across subsequent loops, and no advert when the flag is false. Tests never
  transmit RF.

### Companion review-6 non-blocking fixes

- **Headless dual-interface derived flag**: the stored `CompanionFeatures.rescue_dual_interface`
  field is removed; `companion_rescue_dual_interface(f)` returns `wifi_interface && wifi_rp2040
  && !usb_interface` (upstream `MyMesh.cpp:2601-2605` guard `ENABLE_WIFI_INTERFACE && RP2040_PLATFORM &&
  !ENABLE_USB_INTERFACE`). `poll_rescue` and the remaining reads use the helper; an exhaustive
  truth-table test covers all eight combinations and the old hand-built test now selects the
  underlying flags.
- **Ordering evidence**: the serial mock can hold `pending_rx` released only by its `r#loop()`; a
  frame queued before a `core_step` is not consumed by the first mesh step but is consumed by the
  next pass (causal proof of mesh-step-before-interface-loop and next-pass receipt). The
  queued-outbound NRF52 sleep-suppression test proves `app_step` skips `board_sleep(0)` while
  pending work exists and resumes once drained. The misleading `"mesh;"` trace marker is renamed
  `"epoch;"` (it is emitted by `get_epoch`, not Dispatcher completion); separate serial/platform
  traces establish invocation counts and the reviewed code order rather than a cross-struct trace.
- **Ledger**: `HELP-0035` metadata populated (`requirement`, `behaviour`, `symbols`, `roles`,
  `platforms`, `build_flags: ["MAX_INTERFACES"]` with the pinned `#ifndef` default 4 noted);
  `ROLE-REPEATER-0004`, `ROLE-ROOM-0003`, `ROLE-SENSOR-0005`, `ROLE-CHAT-0001` and
  `ROLE-COMPANION-0005` updated; the four main.cpp entries stay `inventoried` for the remaining
  hardware bring-up (board/radio/display/UI/RTC/watchdog binding and physical sleep/power-off).
- **Docs**: the old Wi-Fi-loop M5 sentence in `docs/core-translation.md` and the ambiguous gate
  wording are rewritten in place; the gate verification block labels the 935/53 ledger line as the
  pre-promotion evidence snapshot and states the final 934/54 manifest counts.
## Controller contract update — M4 review 6 sweep: room, sensor and secure-chat application steps

Following the same class of review-6 finding (example `main.cpp` loop policy), the remaining
role loops are now production host-tested code:

- **Room server** (`RoomMesh.app_step`, `examples/simple_room_server/main.cpp:101-164`):
  `console.ethernet_enabled = role.ethernet_interface`; when `ethernet_interface`, Ethernet
  maintain/line-read via `RoomConsole.poll_ethernet` (the console platform is the
  `RoleConsoleEthernet` parameter); radio sync; `MeshNode.r#loop` (Dispatcher + dispatcher-side
  node work); `RoomMesh.r#loop`; `RoomMesh.flush`; `platform.sensors_loop()`; UI loop only when
  `display_class`; `platform.rtc_tick()`; `platform.board_loop()`; watchdog loop only when
  `has_external_watchdog`. Note room's board loop runs after the RTC tick. Serial CLI line
  assembly/dispatch remains the existing `RoomConsole` API called before `app_step` at the M5
  loop site. Feature flags on `RoomMesh` (default false): `ethernet_interface`, `display_class`,
  `has_external_watchdog`; seam trait `RoomAppPlatform { sensors_loop, ui_loop, rtc_tick,
  board_loop, watchdog_loop }` combined with `Radio` on the platform parameter.
- **Sensor** (`SensorMesh.app_step`, `examples/simple_sensor/main.cpp:118-161`):
  `platform.board_loop()` first, then radio sync, `MeshNode.r#loop` + `SensorMesh.r#loop` +
  flush, `sensors_loop`, UI loop only when `display_class`, `rtc_tick`, watchdog loop only when
  `has_external_watchdog`. Note sensor's board loop runs before the mesh step. Serial CLI handling
  stays the existing `SensorConsole` API called before `app_step`. Feature flags on `SensorMesh`
  (default false): `display_class`, `has_external_watchdog`; seam trait `SensorAppPlatform
  { board_loop, sensors_loop, ui_loop, rtc_tick, watchdog_loop }`.
- **Secure chat** (`SecureChatNode.app_step`, `examples/simple_secure_chat/main.cpp:607-613`):
  the mesh step (`SecureChatNode.r#loop`: sync, `Dispatcher.r#loop`, `SecureChatRole.r#loop`,
  which already handles the mesh console input) → `platform.rtc_tick()` → `platform.watchdog_loop()`
  only when `role.has_external_watchdog` (new default-false flag). Upstream's outer loop has no
  UI, board or sensor calls. Seam trait `SecureChatAppPlatform { rtc_tick, watchdog_loop }` is
  implemented by the RTC/platform type (`SecureChatClock + SecureChatAppPlatform` bound on
  `SecureChatNode.app_step`); serial command handling stays `SecureChatNode.handle_command` /
  `poll_console` inside the mesh step and is not polled twice.
- **M5 platform-ownership obligation**: room and sensor attach their peripheral loop methods
  (`sensors_loop`, `ui_loop`, `rtc_tick`, `board_loop`, `watchdog_loop`) to the radio/platform
  adapter parameter while the role separately owns board, sensor and clock services. M5 must bind
  both views to the same underlying devices/state; the host mock traces establish call order, not
  that shared-state property.
- Tests: one ordered-trace test per role (`room app: ...`, `sensor app: ...`,
  `secure_chat: app_step ...` / `default app_step ...`) proving the full order, independent
  feature gates (UI/Ethernet/watchdog skipped when disabled), and that repeated passes do not
  duplicate the single boot advert created at startup.

## Controller contract update — M4 review 7 fixes (supersedes earlier statements where they conflict)

- **Boot advert creation boundary**: `RepeaterMesh.begin` / `RoomMesh.begin` / `SensorMesh.begin`
  no longer record a delayed advert intent. Boot adverts are created and queued at the composed
  production startup boundary — `RepeaterHost.begin` (16,000 ms zero-hop), `RoomMesh.start` and
  `SensorMesh.start` (`MeshNode.begin` + role `begin` + `create_self_advert` +
  `Mesh.send_zero_hop(…, 16000)`) — matching upstream `createSelfAdvert()` + `sendZeroHop(pkt,
  16000)` during setup. The advert payload timestamp is the startup RTC time and the dispatcher
  deadline is startup clock + 16,000 ms (32-bit wrap); a delayed first application pass does not
  move it. `SecureChatNode.begin` already creates/queues its 1,200 ms flood advert immediately
  after identity sync. Tests cover immediate queueing, startup timestamp bytes, zero-hop routing,
  delayed first pass, no duplication, dispatch after the deadline, disabled flag and wrap
  (`0xFFFFF000` → `0x00002E80`). `send_self_advertisement` remains the runtime/CLI API.
- **Repeater button upstream quirks**: a press first observed at millis zero is re-recorded on
  the next nonzero sample (0 sentinel), so its hold window restarts; at/after the 1500 ms hold
  the production code calls `power_off()` on each held pass (upstream assumes the call never
  returns and has no latch) — both behaviours are pinned by tests, production unchanged.
- **Secure-chat welcome**: the public-key hex is followed by exactly one newline (upstream
  `printHex` + `println`); an exact host byte-sequence welcome test asserts the full output. The
  host console seam emits LF only (`secure_println` → LF); upstream Arduino `Serial.println()`
  would emit CRLF while `printf("WELCOME  %s\n")` emits LF. The host output preserves the
  logical lines and spacing with project-wide LF normalization — byte parity against an Arduino
  UART (mixed CRLF/LF) is a deliberate documented deviation, to be mapped by the M5 transport
  binding if exact Serial bytes are required.
- **Naming/boundaries**: the secure-chat app-step bound is `SecureChatClock + SecureChatAppPlatform`;
  the room/sensor seam traits live on the platform parameter while roles separately own board,
  sensor and clock services — M5 must bind both views to the same underlying devices/state.
- **Docs/ledger**: stale manifest counts and "boot advert deferred to M5" text corrected; removed
  field references cleaned; setup/D17 instructions no longer tell M5 to schedule a separate
  secure-chat advert.
## Controller contract update — M4 review 8 fixes (supersedes earlier statements where they conflict)

- **GPS startup preference application (`ENV_INCLUDE_GPS == 1`)**: all four roles now implement
  the host-testable startup policy; physical sensor registry/GPS driver calls remain M5.
  - Feature flag `env_include_gps: bool` (default **false**; root upstream `platformio.ini`
    defines `-D ENV_INCLUDE_GPS=1` only in `[sensor_base]`, undefined elsewhere = 0; board
    variants may additionally define it, e.g. `variants/heltec_v4` sets 1).
  - **Companion** (`examples/companion_radio/main.cpp:317-325`, `MyMesh.h:180-188`):
    `companion_apply_gps_prefs` runs once per node from `CompanionNode.start_interface` after
    serial enable (the point M5 binds after interface registration and `sensors.begin()`, before
    display setup). It writes the legacy `gps_interval` sensor setting **only when
    `prefs.gps.gps_interval > 0` and the sensor exposes it** (decimal string), then calls
    `common_gps_apply` with the platform guard state. With `env_include_gps` set, single-link
    `CompanionNode.begin` defers the display busy-hook installation until `start_interface`;
    multi-link `companion_begin_multi` finishes with `start_interface`. Tests: default-off no
    sensor calls; enabled multi-startup writes saved interval then guard/fix/period/on once;
    zero interval preserves the legacy setting (no write) but still applies GPS; missing legacy
    setting does not suppress apply; unsupported GPS still gets the clamped legacy interval
    before apply stops; single-link GPS build defers GPS and display hook until interface start;
    repeated startup does not reapply (`gps_startup_applied` latch).
  - **Repeater / room / sensor** (`simple_repeater/MyMesh.h:164-173`, `simple_room_server/
    MyMesh.h:170-179`, `simple_sensor/SensorMesh.h:175-182`, called at the end of their
    `MyMesh::begin()`): at the end of `RepeaterMesh.begin` / `RoomMesh.begin` / `SensorMesh.begin`
    when `env_include_gps` is true, scan the sensor settings for `gps_interval` and write the
    persisted decimal interval **whenever the setting exists, including zero**, then call
    `common_gps_apply(prefs.gps, sensors, prefs.gps.guard_configured)`. Tests for each role:
    disabled by default makes no sensor calls; enabled writes saved interval then guard/fix
    settings (exact order); zero interval writes `"0"` and still applies; missing legacy setting
    still applies; GPS hardware absent still writes the legacy interval before apply stops.
- **Companion mDNS feature derivation** (`main.cpp:5-7`): `HAS_ESP_MDNS` is derived from both
  `ENABLE_WIFI_INTERFACE` and `ENABLE_ESP_MDNS`. The independently settable `has_esp_mdns` field
  is replaced by source flag `esp_mdns` (default false); `companion_has_esp_mdns(features)`
  returns `features.wifi_interface && features.esp_mdns`, independent of connection state.
  `companion_mdns_plan` uses the derived helper. Tests cover all four combinations and assert
  the plan at the startup boundary; physical mDNS calls remain M5.
- **Boot-advert wrap coverage**: added a production `StaticPoolPacketManager` test for the
  repeater boot advert with distinct RTC (`1000`) and millisecond clock (`0xFFFFF000`), proving
  the RTC-stamped payload and wrapping queue deadline (`0x00002E80`) hold eligibility across the
  wrap boundary: passes before wrap do not dispatch early, the pass at `0x00002E81` does.
- **Welcome newline normalization**: the host console emits LF only; upstream Arduino
  `Serial.println()` emits CRLF while `printf("…\n")` emits LF. Logical welcome lines/spacing
  match upstream with project-wide LF normalization — exact Arduino UART byte parity is a
  documented deviation for the M5 transport binding.
- **Docs residue**: obsolete `rescue_dual_interface` field references, bare-`begin` boot advert
  instructions and the old secure-chat setup recipe (`r#loop` + tick) are rewritten in place;
  duplicate CHANGELOG headings removed; provenance wording includes the gate paragraph change.
## Controller contract update — M4 review 9 fixes (supersedes earlier statements where they conflict)

- **Setting-value presence** (`SensorManager::getSettingByKey` returns `getSettingValue(i)`, and the
  role headers require it non-null): new shared production helper
  `common_setting_present(sensors, key) -> bool` in `src/core/common_cli.blood` scans settings and
  returns true only when the **first matching name** has a `Some` value (`Some("")` counts
  present; a matching name whose value is absent is treated as a missing key, and later duplicates
  after an absent first match do not resurrect it). `companion_apply_gps_prefs` and the
  repeater/room/sensor `begin` GPS blocks use the helper before writing the legacy `gps_interval`
  setting; GPS preference application still runs when the legacy write is skipped. Tests cover
  absent value, empty present value, missing name, duplicate-after-absent, positive and zero
  intervals.
- **Companion `CMD_SET_CUSTOM_VAR` with `ENV_INCLUDE_GPS`** (`MyMesh.cpp:1858-1877`): the sensor
  setter is always called and success still replies OK (failure replies `ERR_CODE_ILLEGAL_ARG`),
  but GPS preference mutation and persistence happen **only when `features.env_include_gps`**:
  `gps` sets `gps_enabled` from `value[0] == '1'` (empty → 0); `gps_interval` uses a C-`atoi`-
  compatible parse (`companion_interval_seconds`: skip ASCII whitespace, optional sign, decimal
  digits until first non-digit, saturate 32-bit signed range, cast to `u32`, clamp to 86,400; so
  `"-5"` → 86400, `"86401"` → 86400, `" 42xyz"` → 42, `"+7"` → 7, `"abc"`/empty → 0), then
  `save_prefs`. Tests drive the actual command frame path with `/prefs.json` persistence checks
  and conversion cases, feature on/off, unrelated names and setter failures.
- **`ENV_INCLUDE_GPS` CLI aliases**: upstream `CommonCLI.cpp:364-390` gates `gps setloc` and
  `gps advert` behind the same flag. Repeater, room and sensor command dispatchers now derive
  `cli.gps_aliases = role.env_include_gps` on every `CommonCli.handle_command` call (the stored
  `CommonCli.gps_aliases` field is not trusted by roles). Tests exercise both aliases through
  each role's `handle_command` with the feature enabled and disabled (deliberately conflicting
  stored option), including guard-reference save and `advert` policy persistence.
- **Ledger/contract deferral removed**: the six repeater/room/sensor `MyMesh`/`SensorMesh`
  entries and the three contract passages no longer say `ENV_INCLUDE_GPS` apply is deferred to
  M5; host startup policy and CLI alias derivation are host-tested, while the physical sensor
  registry/GPS driver calls remain the M5 binding.
- **Board configurations**: `env_include_gps` defaults false when `ENV_INCLUDE_GPS` is undefined
  (root `platformio.ini` defines it only in `[sensor_base]`), but board variants that inherit
  sensor flags and define `ENV_INCLUDE_GPS=1` (e.g. `variants/heltec_v4/platformio.ini`) select
  the enabled policy — per-board effective configuration is an M5 binding input.
- **Secure-chat startup ordering (documented deviation)**: upstream setup applies radio
  parameters, prints `showWelcome()`, then queues the boot advert (main.cpp:596-603).
  `SecureChatNode.begin` applies the effective radio configuration **once** (build-selected
  BW/SF/CR overlaid with saved frequency/TX power) and then creates and queues the 1,200 ms
  flood boot advert. The advert payload is built from identity/name/lat/lon preferences (not
  radio parameters). `show_welcome` remains a caller/M5 call immediately after `begin`, so the
  only remaining difference is that the welcome prints after the advert was queued rather than
  before it; M5 must NOT apply radio parameters again.
- **M5 adapter obligations**: companion's `platform.has_guard()` is the effective GPS-guard
  capability and must include both compile-time availability (`GPS_GUARD`) and runtime provider
  presence, matching `guard_configured` in the other roles. Repeated `CompanionNode.start_interface`
  calls recompute the display busy-hook boolean even though GPS application is latched; the M5
  display binding must make hook installation idempotent.
- **Documentation residue**: `features.has_esp_mdns` live-field wording, the old welcome blank-line
  table row, the unqualified welcome byte-parity note and the review-8 provenance overstatement are
  rewritten in place.
## Controller contract update — M4 review 10 fixes (supersedes earlier statements where they conflict)

- **NRF52 platform selector**: upstream `NRF52_PLATFORM` is one compile condition for the
  repeater sleep branch, `powersaving on` and `get bootloader.ver`. Repeater command dispatch
  now derives `cli.nrf52 = role.nrf52_platform` (the same canonical selector used by
  `RepeaterHost.app_step` sleep); the stored CLI boolean never overrides it. Bridge kind still
  derives from the role bridge mode, and ESP32/bridge combinations follow upstream (`Bridge not
  supported` / `Board not supported`). Room and sensor define no separate `nrf52_platform`, so
  their CLI flags remain canonical. Tests drive `powersaving on/off` and `get bootloader.ver`
  through `RepeaterMesh.handle_command` with conflicting stored CLI flags, both selector states,
  ESP32 non-bridge and bridge cases and bootloader callback outcomes.
- **RX boosted gain (`set radio.rxgain`)**: upstream `CommonRadioPrefs.cpp:142-150` accepts any
  command starting `set radio.rxgain `, sets `enabled` on the exact two-byte comparison with
  `"on"` (`"only"` → true; `"off"`, `"o"`, short/empty suffix → false, treated safely),
  stores the preference always, calls the radio driver always, and replies `OK` or
  `Error: unsupported` from the driver's synchronous bool. `CommonCli` computes the enabled
  value; all three roles record that parsed value, call `set_rx_boosted_gain_mode(enabled)`
  synchronously (including false/short suffix), save the preference regardless of driver
  result, and replace the reply with `OK` only when the driver accepts. `SensorRadioDriver`
  now has `set_rx_boosted_gain_mode`; the sensor `SensorCli.set_rx_boosted_gain` records the
  request and returns false so `CommonCli` leaves its default reply until the role calls the
  driver. Tests cover on/off/only/o/empty/garbage, driver accept/reject, call counts, persisted
  preference and readback through each role's dispatch.
- **Companion first-boot identity** (`MyMesh.cpp:935-943`): new `CompanionPlatform.radio_new_identity()`
  seam and `companion_select_identity()` helper. On load failure, draw an initial candidate then
  retry while the first public-key byte is `0x00`/`0xFF` up to 10 retries (max 11 candidates);
  the 11th reserved candidate is saved if all are reserved; save exactly once; set both role and
  mesh `self_id`. A stored identity is reused with no generation or save. Physical RNG binding
  stays M5. Tests cover existing reuse, first-valid, reserved→valid, 10-retry exhaustion
  (11 draws, saved 11th), both reserved prefixes, persistence and identity copies.
- **Companion build-selected radio defaults** (`MyMesh.cpp:900-935`):
  `CompanionPlatform.radio_build() -> CompanionRadioBuild` (use_sx1262, use_sx1268, optional
  `sx126x_rx_boosted_gain`, optional `radio_fem_txgain`) and `companion_build_prefs()` apply the
  constructor defaults before persisted preferences load: `radio_fem_rxgain = 1`,
  `radio_fem_txgain = RADIO_FEM_TXGAIN` when defined else 0, and `rx_boosted_gain =
  SX126X_RX_BOOSTED_GAIN` when defined else 1 for `USE_SX1262`/`USE_SX1268` builds (neither
  radio type leaves the existing default). `load_prefs` then overrides with saved values and the
  existing sanitisation/snapshot runs. Tests cover SX1262/SX1268 default 1, explicit override 0,
  no-radio-type default, txgain default/override, fem_rxgain 1, saved-preference precedence and
  legacy pref byte 92. Physical radio setup stays M5.
- **Ledger metadata**: all 21 `ROLE-*` entries now carry requirement, behaviour, Blood symbols,
  role and platform scope (`all`, with per-file `build_flags` retained), without changing any
  status or promoting deferred files. GPS startup notes are removed from unrelated RateLimiter
  and TimeSeriesData entries; the secure-chat entry no longer carries companion guard/display
  obligations.
- **KISS identity retry deviation** (`examples/kiss_modem/main.cpp:49-54`): documented precisely
  as the initial draw plus at most 10 retries (11 candidates; the 11th reserved candidate is
  saved if exhausted) versus upstream's unbounded loop. Two tests cover reserved→valid stop and
  all-reserved exhaustion (11 draws, saved reserved candidate) with a sequence RNG.
- **Residue**: role `env_include_gps` comments now say `ENV_INCLUDE_GPS=1` comes from root
  `platformio.ini [sensor_base]` and board variants may also define it; the superseded companion
  open-item sentence about disabled-only key import/export and fallback identity is rewritten.
## Controller contract update — M4 review 11 fixes (supersedes earlier statements where they conflict)

- **Repeater/room build-selected RX boost** (`examples/simple_repeater/MyMesh.cpp:1065-1071`,
  `examples/simple_room_server/MyMesh.cpp:688-694`): new `RepeaterRadioBuild` and
  `RoomRadioBuild` (`use_sx1262`, `use_sx1268`, `sx126x_rx_boosted_gain: Option<u8>`; default
  all false/None) with `new_with_radio_build` constructors; existing constructors default to
  neither radio selected. Fresh defaults are seeded before saved preferences load:
  `rx_boosted_gain = 0` unless `use_sx1262 || use_sx1268`, in which case it is
  `SX126X_RX_BOOSTED_GAIN` when provided else 1; `radio_fem_rxgain` stays 1. Saved preferences
  then override the build default, and the final value is applied to the driver once at startup
  and reported by `get radio.rxgain`. Tests cover neither radio, SX1262/SX1268 default 1,
  explicit 0 (station_g2) and explicit 1, both saved-override directions, driver call value and
  CLI readback for both roles.
- **Role ledger metadata corrections** (all 21 `ROLE-*` rows rechecked, statuses unchanged):
  `ROLE-REPEATER-0003` now describes upstream's single-counter limiter measured in RTC seconds
  with wrapping `start_timestamp + secs` addition (not per-key, not milliseconds, not a
  wrap-safe elapsed comparison); `ROLE-ROOM-0003` destination names the shared
  `src/roles/repeater_mesh.blood` declaration of `RoleConsoleEthernet`; `ROLE-SENSOR-0005`
  destination names `src/roles/sensor_app.blood` for `SensorAppState`/`SensorConsole`;
  `ROLE-KISS-0003` no longer claims a boot advert (KISS `main.cpp` has none); the companion
  constructor radio defaults and first-boot identity selection are attributed to
  `ROLE-COMPANION-0003` (`MyMesh.cpp:903-943`) and removed from `ROLE-COMPANION-0005`
  (`main.cpp`). Stale ledger counts fixed (historical count at review 11: `companion_mesh.blood`
  2721 lines; current counts are in the gate table; KISS 24 tests).
- **KISS sequence tests strengthened**: the exhaustion test reloads the persisted identity and
  verifies it equals the eleventh candidate with zero further draws; the reserved→valid test
  stores the valid seed at index 3 (the fourth draw slot) and compares that same seed.
- **Contract wording**: the repeater and room deviation sections now state that
  `set radio.rxgain` is parsed by `CommonCli`, then the role calls the radio driver
  synchronously and persists preferences after the driver call (not before
  `CommonCli.handle_command`); the review-8 GPS feature-flag note qualifies root
  `platformio.ini [sensor_base]` plus board variants; repeater/room/sensor identity helper
  comments describe the initial draw plus at most 10 retries (11 candidates, 11th saved).
## Controller contract update — M4 review 12 fixes (supersedes earlier statements where they conflict)

- **Build-supplied radio parameters (all five firmware roles)** — `platformio.ini [env]`
  supplies `LORA_FREQ=869.618`, `LORA_BW=62.5`, `LORA_SF=8`; `LORA_CR=5` and `LORA_TX_POWER=20`
  are the per-file C++ fallbacks when undefined; `MAX_LORA_TX_POWER` defaults to the selected
  TX power (companion `MyMesh.h:53-54`). Variants override: `station_g2` TX power 7 / max 19,
  `heltec_v4` TX power 10 / max 22. Each role now takes build inputs and applies them as
  constructor/pref defaults **before** saved preferences load, preserving the C++ fallbacks when
  inputs are absent:
  - **Companion**: `CompanionRadioBuild` extended with frequency, bandwidth, SF, CR, TX power and
    optional maximum power (absent maximum inherits the selected TX power); saved preferences
    override build defaults and sanitisation clamps TX power to the effective maximum; startup,
    self-info and TX commands share that maximum; the independent
    `CompanionPlatform.max_tx_power()` method was removed.
  - **Secure chat**: `SecureChatRadioBuild`, `SecureChatMesh.new_with_radio` and
    `SecureChatAppPlatform.apply_radio`; startup applies the saved frequency and TX power
    alongside build-selected BW/SF/CR before the boot advert; `SecureChatNode` startup requires
    the `SecureChatAppPlatform` seam.
  - **Repeater / room / sensor**: `RepeaterRadioBuild` and `RoomRadioBuild` extended with
    frequency, bandwidth, SF, CR, TX power, advert name, latitude, longitude, admin password
    (room also optional guest password via `ROOM_PASSWORD` while preserving the legacy guest
    argument); `SensorRadioBuild` and `SensorMesh.new_with_radio_build` added with the same
    surface. Saved preferences override every field. No role-level `MAX_LORA_TX_POWER` clamp is
    added because the pinned simple roles do not reference it.
  - Tests cover the C++ fallback profile, the PlatformIO profile, `station_g2`, `heltec_v4`,
    saved overrides, effective startup driver arguments/snapshots and decoded first-boot advert
    identity for the production roles.
- **ROLE ledger metadata** — `ROLE-REPEATER-0001` now lists `RepeaterRadioBuild` and
  `RepeaterMesh.new_with_radio_build` (the room structs had been attached by mistake);
  `ROLE-SENSOR-0002` lists the actual `SensorApp` trait instead of `SensorAppState` (declared in
  `sensor_app.blood`); `ROLE-ROOM-0001` lists `RoomRadioBuild`/`RoomMesh.new_with_radio_build`;
  `ROLE-SENSOR-0001` lists `SensorRadioBuild`/`SensorMesh.new_with_radio_build`; `ROLE-CHAT-0001`
  lists `SecureChatRadioBuild`/`SecureChatMesh.new_with_radio`. Further attribution residue
  removed: companion DataStore rows no longer claim the MyMesh flood-scope startup policy;
  companion `main.cpp` notes no longer include `CMD_SET_CUSTOM_VAR` (recorded under
  `ROLE-COMPANION-0003`, MyMesh.cpp:1858-1867); KISS notes say physical drivers are M5 and the
  application loop is `KissModem.app_step`; TimeSeriesData rows describe only sample recording
  and min/max/average (telemetry encoding belongs to `SensorMesh.cpp:232-262`).
- **Contract prose** — repeater/room constructor summaries now say RX boost defaults to 0 unless
  the build selects SX1262/SX1268; the CLI adapter descriptions say `set radio.rxgain` is parsed
  by `CommonCli`, then the role calls the radio driver synchronously and persists preferences
  before echoing the result (no longer listed as pre-executed before `CommonCli`).
- **Evidence hygiene** — evidence logs record the worktree state at validation time; manifest and
  `PARITY.md` updates made after the source commit may appear uncommitted during the test run and
  are committed separately, while all Blood source/tests/evidence correspond to the recorded
  tested source commit. The lint command in the evidence log lists each changed file once.

## Controller contract update — M4 review 13 fixes (supersedes earlier statements where they conflict)

- **Companion `OFFLINE_QUEUE_SIZE`** (`MyMesh.h:61-62,253-254`; `MyMesh.cpp:225-245`): build input
  `offline_queue_size` in `CompanionRadioBuild` (default 16; heltec_v4 and station_g2 BLE/Wi-Fi
  companion envs select 256; USB variants keep 16). Queue storage is heap-reserved for the selected
  capacity; behaviour matches upstream: append until full; at capacity evict the oldest channel
  message (shifting later frames) and append the new frame; if no channel message exists drop the
  new frame without changing the queue; FIFO order preserved by get-from-queue. Tests cover
  capacities 16/128/256, first over-capacity frame, oldest-channel eviction (mixed direct/channel),
  all-direct rejection and retrieval order.
- **Companion `MAX_CONTACTS`** (`MyMesh.h:57-58`; variants heltec_v4/station_g2 select 350):
  `CompanionRadioBuild.max_contacts` (default 100) propagates to `BaseChatMesh` capacity,
  `CompanionDataStore` contact limit/read/save/migration via `DataStoreHost.contact_capacity()`
  and `CompanionDataStore.new_with_build()`, contact allocation and device-query reply
  (`MAX_CONTACTS / 2`: 50 default, 175 at 350). Contact reads/saves/migration support 350
  permanent records (53,200 bytes at 152 bytes/record), excluding transient contacts. Tests cover
  device query bytes, 100/350 full-roster save→restart→load order, overflow at 101/351 and legacy
  migration.
- **Companion TX power wire coverage**: command-frame tests assert the self-info maximum TX power
  byte at 19/20/22 dBm (station_g2/default/heltec_v4) and `CMD_SET_RADIO_TX_POWER` acceptance at
  the ceiling and rejection above it, using the same shared effective maximum as startup.
- **Secure-chat capacities**: `SecureChatRadioBuild.max_contacts` (default 100; heltec_v4 terminal
  chat selects 350) and `max_group_channels` (default fallback 40; heltec_v4 terminal chat selects
  1) propagate to `BaseChatMesh` at construction, allocation, list/query and contacts persistence.
  Contacts records are 140 bytes upstream: reads/saves now use capacity-sized heap buffers
  (14,000 bytes at 100, 49,000 bytes at 350) instead of a fixed 16 KiB read. Tests cover 350
  ordered restart, overflow at 351, re-save, preference preservation, smaller-build loading,
  list/query and 40-vs-1 channel behaviour (Public recreated at boot as upstream does).
- **Secure-chat startup (single radio application)**: `SecureChatNode.begin` applies the effective
  radio configuration once (build-selected BW/SF/CR overlaid with saved frequency/TX power) and
  then queues the 1,200 ms flood boot advert. The old "apply radio params after begin before
  welcome" setup recipe is retired everywhere (contract table and deviation section, gate,
  ledger); `show_welcome` remains a caller/M5 call immediately after `begin`, so the only
  remaining upstream ordering difference is welcome output after the advert was queued rather
  than before it (upstream main.cpp:596-603 params→welcome→advert). M5 must NOT apply radio
  parameters again.
- **Build-input empty strings**: repeater/room/sensor constructors now copy the build
  `advert_name`/`admin_password` strings verbatim (empty string is a valid explicit value, as
  upstream macro copy does); `Build.new()` carries the role fallback defaults.
- **Fallback-only constants**: upstream timing/firmware strings (`SERVER_RESPONSE_DELAY`,
  `TXT_ACK_DELAY`, sensor read intervals, firmware version/date, etc.) are not active variant
  overrides in the pinned tree; they remain hard-coded to the pinned C++ fallback values and are
  explicitly fallback-only, not build-selectable inputs. `MAX_NEIGHBOURS` is **not** in this
  list: variants override it (e.g. `variants/heltec_v4/platformio.ini:96` = 50,
  `variants/thinknode_m2/platformio.ini:51` = 8) and Blood already accepts a constructor-selected
  neighbour capacity (`repeater_mesh.blood` constructor capacity; see the repeater contract
  slice).
- **Metadata and residue**: stale counts fixed (companion mesh 2746 lines after this revision,
  secure chat 25 tests); attribution separated between role files and `main.cpp` composition
  (companion mDNS policy in main.cpp; repeater/room console/Ethernet routing and boot scheduling
  in main.cpp; sensor GPS startup preference application in SensorMesh.cpp:965); contract RX
  boost defaults and rxgain ordering prose already corrected; evidence hygiene wording updated;
  Heltec V4 repeater profile test resets the build RX boost override to 1 and asserts the driver
  value.

## Controller contract update — M4 review 14 fixes (supersedes earlier statements where they conflict)

- **Companion cross-build contact loading**: `load_contacts` now separates source-image length
  from destination roster capacity (upstream `DataStore.cpp:259-285`). The complete `/contacts3`
  image is read using the listed file size plus one probe byte with a 128 KiB safety ceiling
  (bounded memory) and every complete record is fed through the production
  `onContactLoaded`/allocator path until refusal or EOF. Loading 350 permanent non-favourite
  records under a 100-contact build with overwrite enabled (`autoadd_config & 1`) now retains
  the newest 100; overwrite disabled retains the first 100 (prefix); favourites are preserved
  and an all-favourite roster refuses further records; partial/EOF records are ignored; normal
  boot and identity-import reload share the same reader and policy. Transient contacts remain
  excluded on save. `load_contacts` requires `CompanionFileOps` alongside `FileStore` for size
  discovery.
- **Secondary-volume migration**: `migrate_secondary` copies the complete existing contacts
  and channels images via whole-image read/write independent of the selected roster capacity
  (upstream `DataStore.cpp:416-430` uses 64-byte chunks; Blood allocates listed size + one
  probe byte, accepts exactly 131,072 bytes and rejects larger before allocation, requires one
  read matching the listed size and one all-or-nothing write before source removal, keeps the
  source on failed writes; zero-length listing cannot distinguish empty from failed zero read;
  allocation-failure handling not evidenced), preserving destination no-clobber rules and
  rejecting incomplete reads. A 350-record/53,200-byte source migrates byte-identically under
  a 100-contact build; subsequent loading applies the selected overwrite/prefix policy. See the
  review 15 contract update for startup wiring and data-volume selection.
- **Secure-chat M5 radio binding**: the remaining binding rows now require
  `SecureChatAppPlatform.apply_radio(config)` — apply the five supplied effective values
  (freq/bw/sf/cr/tx_power from `SecureChatNode.begin`'s build-selected + saved-pref overlay)
  once inside `begin`, before the advert. Standalone post-begin `set_params`/`set_tx_power`
  calls and `SECURE_CHAT_LORA_*` fallback constants are forbidden; no second application.
  Caller-side `show_welcome` ordering remains the sole documented deviation.
- **`MAX_NEIGHBOURS`**: removed from the fallback-only list; it is build-selectable (pinned
  variants contain 159 active `=50` and four `=8` definitions, e.g.
  `variants/heltec_v4/platformio.ini:96`, `variants/thinknode_m2/platformio.ini:51`) and
  Blood's repeater constructor already accepts a selected capacity.
- **Metadata and docs**: secure-chat ledger/notes replace the fixed 16,384-byte loader wording
  with the capacity-sized heap loader (14,000/49,000 bytes); gate live capacity summaries use
  build-selected 100/350 contacts, 40/1 channels and 16/256 queue, and the review-1 capacity
  paragraph is labelled historical. Ownership-specific ledger symbols/notes moved/rewritten:
  `companion_mdns_plan` belongs to companion main.cpp (ROLE-COMPANION-0005); repeater/room
  console/Ethernet routing belongs to their main.cpp rows; sensor GPS apply and
  `SensorMesh.begin` belong to ROLE-SENSOR-0001, not the sensor main.cpp row. `DataStoreHost`
  now has fourteen methods (including `contact_capacity`, per-table pending-state/source
  queries, restore hooks and finish hooks). Gate lint provenance records eleven lint targets
  covering all six Blood files changed by the PR.
- **Tests**: companion device-query/channel-boundary tests at 40 and 8 channels (Heltec V4 /
  Heltec V2 profiles); Heltec repeater RX-boost test asserts both the effective preference and
  driver against the independent expected value (1); explicit empty-string build
  `advert_name`/`admin_password` constructor tests for repeater, room and sensor prove
  verbatim copies. Suite totals: 664 tests, 315 role tests (companion 112, repeater 68,
  room 45, KISS 24, sensor 36 + sensor app 5, secure chat 25) plus 5 helper tests.

## Controller contract update — M4 review 15 fixes (supersedes earlier statements where they conflict)

- **Secondary-volume startup migration and data-volume selection**: `CompanionFileOps` now
  exposes explicit secondary-volume availability and secondary `exists`/`read`/`write`/
  `list`/`remove`/whole-file operations (required trait methods implemented by every storage
  binding and test fixture; existing constructors unchanged). `CompanionDataStore.begin` initializes its directories and packed
  blob preallocation, then automatically runs `migrate_secondary` whenever a secondary volume is
  available (upstream `DataStore.cpp:49-59` `migrateToSecondaryFS` startup order), and
  `companion_mesh.blood` initializes the store before mesh initialization (upstream
  `main.cpp:175-187`). Identity, preferences and `/bl` stay on the primary volume; contacts,
  channels and packed advert blobs use the selected data volume (secondary when present).
  Migration moves `/contacts3`, `/channels2` and packed `/adv_blobs` outward to the secondary
  volume and moves `/_main.id` and `/new_prefs` back to primary, replacing primary copies; an
  existing secondary table wins and stale primary tables are removed. Upstream checks and
  preallocates `/adv_blobs` before migration, so successful preallocation wins over an old
  cache; tests cover this order and the twenty-record copy when preallocation leaves no
  destination. Tests use a real two-volume fixture for startup, save/reload, identity
  import/recovery, unavailable-secondary, no-clobber, failed-write/retry and single-volume
  paths without manual relocation.
- **Whole-image persistence adaptation (no chunking claim)**: table migration uses whole-image
  read/write: it allocates the listed size plus one probe byte, accepts exactly 131,072 bytes
  (128 KiB) and rejects larger images before allocation. One read must match the listed size;
  one all-or-nothing destination write must succeed before source removal; failed writes
  preserve the source. A zero-length listing cannot distinguish a successful empty read from a
  failed zero read under the current `FileStore` API. Allocation-failure handling is not
  evidenced. This differs from upstream's 64-byte buffer copying and is documented as such;
  no streaming/chunked memory behaviour is claimed. Injected short-read tests cover the
  incomplete-read rejection branch, with exact-ceiling and ceiling+1 tests.
- **Secure-chat malformed-image policy deviation**: the `/contacts` loader caps input at
  permanent capacity × 140 bytes and decodes that prefix, whereas upstream
  (`main.cpp:100-121`) stops on allocator refusal. A transient record inside the prefix can
  therefore leave a permanent slot unfilled even when another complete record follows. Normal
  upstream-produced permanent-only images are unaffected; documented as a known deviation.
- **Metadata/tests**: `RepeaterConsole` moved exclusively to the repeater main.cpp row;
  `RoomMesh.start`/`RoomConsole` moved exclusively to the room main.cpp row; companion
  main.cpp-only mDNS/Wi-Fi/BLE helpers removed from the companion MyMesh row; sensor main.cpp
  notes rewritten with GPS application attributed only to ROLE-SENSOR-0001; room/sensor notes
  counts corrected (45/36). Gate lint provenance now says eleven lint targets covering all six
  Blood files changed by the PR. Suite totals: 671 tests, 322 role tests (companion 119,
  repeater 68, room 45, KISS 24, sensor 36 + sensor app 5, secure chat 25) plus 5 helper tests.

## Controller contract update — M4 review 16 fixes (supersedes earlier statements where they conflict)

- **Rescue secondary availability**: every secondary rescue operation (`ls`, `cat`, `rm` and any
  write) is gated on `CompanionFileOps.secondary_available()`; with no secondary volume the
  rescue shell reports the absent path without calling a secondary method or mutating anything,
  matching upstream `MyMesh.cpp:2471-2485`. Test fixtures enforce mount state in every
  secondary method and count accesses; two-volume rescue tests explicitly mount the secondary
  volume, and absent-secondary tests prove zero secondary access/mutation.
- **Migration failure recovery**: outward migration stages a destination image before
  publication through the required atomic, no-clobber `CompanionFileOps.publish_secondary`;
  a failed copy/publication never removes the primary source and leaves that table's normal
  reads and saves on the primary volume (so ordinary saves cannot create a competing secondary
  table). A published (or genuinely pre-existing) secondary table is authoritative and stale
  primary copies are removed as upstream does. Recovery markers are best-effort when the primary
  storage itself cannot be written. Reverse migration (`/_main.id`, `/new_prefs`): a successful
  primary copy is written before removing the secondary source; while an unresolved stale
  secondary copy remains, identity imports are rejected rather than being replayed over on
  restart, and saved JSON preferences take precedence over legacy `/new_prefs`. Tests cover
  failed outward migration → ordinary contact/channel save → restart retry with latest data,
  failed source-removal retry, failed reverse-source removal → identity import → restart
  preserving the imported identity, preferences precedence, and existing no-clobber/
  single-volume cases.
- **Packed adv_blob migration extent**: migrating `/adv_blobs` writes only the complete legacy
  records copied by upstream (`DataStore.cpp:395-413`: at most 20 records × 180 bytes =
  3,600 bytes) with no zero padding to configured capacity. A missing packed file is still
  preallocated to full configured capacity before migration (successful preallocation wins over
  a stale primary cache); an existing short file keeps its actual extent. `put_blob_by_key`
  scans the actual extent and overwrites a matching 7-byte key record or the oldest-timestamp
  record (upstream `DataStore.cpp:518-550`), never growing a short file that contains at least one
  complete record (an existing file with no complete record grows to one 180-byte record on
  put, as upstream writes at position 0); get/read bounds follow
  the actual extent. Tests cover 20-record migration → 3,600 bytes, next distinct insert
  evicting the oldest of twenty with size unchanged, shorter existing images, and the
  preallocation-first case.
- **Test coverage**: oversized `/contacts3` direct-load test now places the oversized image on
  the mounted secondary volume; fixture storage used/total values differ per volume and tests
  assert selected-volume reporting. Suite totals: 679 tests, 330 role tests (companion 127,
  repeater 68, room 45, KISS 24, sensor 36 + sensor app 5, secure chat 25) plus 5 helper tests.
- **Metadata/tests cleanup**: sensor startup/app-step symbols only on the sensor main.cpp row
  with its startup/loop tests linked; `KissModem.app_step` only on the KISS main.cpp row;
  repeater/room main.cpp destinations no longer list role GPS/CLI policy; room note count 45;
  contract `CompanionFileOps` methods are required (no default implementations); historical
  single-filesystem draft note superseded; `MAX_GROUP_CHANNELS` attribution corrected
  (build fallback, not `MeshCore.h`); historical review-1 16,384-byte loader labelled
  historical; secure-chat malformed-image deviation names `/contacts`.

## Controller contract update — M4 review 17 fixes (supersedes earlier statements where they conflict)

- **Distinct failed-load state for existing tables**: both the companion contacts and channels
  loaders distinguish a missing file and a legitimately empty file from a failed, short or
  oversized read. A failed restore of an existing table sets an independent recovery flag and
  never commits a replacement derived from an empty or incomplete roster. Mutations (add
  contact, set channel and related commands) and direct saves retry a complete restore first;
  when the underlying read fault has cleared, the restore succeeds and the accepted update is
  applied to the restored records (staged additions preserved across retries), then saved so
  original records survive alongside the update. While recovery remains unresolved, mutations
  return file-I/O errors / saves are deferred without writing and existing file bytes stay
  unchanged. Missing and legitimately empty tables remain writable. Rescue rebuild refuses to
  format unresolved tables. Tests cover production startup → failed restore → ordinary mutation → save → restart for
  contacts (short read, oversized image; delayed ordinary save at the five-second write) and
  channels (short read; synchronous set-channel save as upstream MyMesh.cpp:1767), original
  records plus accepted update surviving, identity reload (which intentionally discards
  unsaved RAM-only edits as upstream does), missing/empty tables, and no destructive write
  while the fault persists.
- **Recovery-marker fault coverage**: fixtures inject failed marker creation, failed marker
  deletion and staging-cleanup failures, with tests for marker lifecycle, retry and abandoned
  `.moving` staging cleanup. Documented limitation: if writing `/_main.id.pending` itself
  fails (primary storage unwritable), a subsequent primary-only boot cannot enforce the
  stale-identity import guard; marker writes/cleanup remain best-effort.
- **Access-count wording**: `secondary_exists` now takes a mutable receiver and is counted by
  the fixture; documentation says all secondary file operations are counted, excluding
  availability and storage-reporting queries.
- **Packed extent wording**: existing packed files with at least one complete record do not
  grow on put; an existing file with no complete record grows to one 180-byte record.
- Suite totals: 688 tests, 339 role tests (companion 136, repeater 68, room 45, KISS 24,
  sensor 36 + sensor app 5, secure chat 25) plus 5 helper tests.
- **Ledger metadata**: repeater/room main.cpp notes no longer carry GPS start-up/CLI alias/RX
  gain clauses (moved to their MyMesh.cpp rows); `companion_interval_seconds` removed from the
  companion main.cpp row and recorded on the MyMesh.cpp row (called from the
  `CMD_SET_CUSTOM_VAR gps_interval` handler, `MyMesh.cpp:1871-1873`).

## Controller contract update — M4 review 18 fixes (supersedes earlier statements where they conflict)

- **Recovery-safe public DataStore API**: `CompanionDataStore.load_contacts` and `load_channels`
  now return `Option<u64>`: `None` on a failed/short/oversized read of an existing table,
  `Some(0)` for a missing or legitimately empty table, otherwise the loaded count. Both the
  direct public API and the composed role API share recovery flags and staged-record recovery
  through `DataStoreHost`; a failed load marks the table unresolved, and the public
  `save_contacts`/`save_channels` refuse to write a replacement while that state is unresolved.
  A successful complete load clears it; missing/empty tables remain writable. Direct-API
  regressions cover both tables: failed load → mutation → refused save with bytes unchanged →
  repair → successful load → save → restart with originals plus accepted addition; oversized
  image save refusal; missing/empty direct saves. Contacts' ordinary save runs on the delayed
  five-second path, channels save synchronously in the set-channel command as upstream
  (`MyMesh.cpp:1767`); identity reload intentionally discards unsaved RAM-only edits as
  upstream does.
- **Rescue rebuild offline-identity guard**: rescue `rebuild` refuses to format primary
  storage when `/_main.id.pending` exists and the secondary volume (ExtraFS) is offline,
  preserving the stale-identity import guard across the offline period. Explicit destructive
  `erase` semantics are unchanged. Production regression covers failed reverse-source removal
  → primary-only boot → import refused → rebuild refused with marker/primary intact → remount
  and restart still protected.
- Suite totals: 690 tests, 341 role tests (companion 138, repeater 68, room 45, KISS 24,
  sensor 36 + sensor app 5, secure chat 25) plus 5 helper tests.

## Controller contract update — M4 review 19 fixes (supersedes earlier statements where they conflict)

- **Recovery bound to authoritative storage source**: `CompanionFileOps` gains
  `storage_source_id(fs, secondary) -> u64` (stable across moves and remounts of the same
  volume, distinct across unrelated filesystems and replacement media; never a mount-slot ID;
  every filesystem adapter must supply stable distinct IDs). Table reads carry a
  `CompanionTableSource { id, secondary }`; a failed direct or composed read latches the
  per-table save barrier with the failed volume's source ID and primary/secondary designation.
  Only a complete restore from the SAME source (including staged edits) releases the barrier:
  a missing/empty file on a different filesystem or after secondary removal/replacement cannot
  discharge it, and saves against a wrong source are refused/deferred. Same-source legitimate
  missing/empty tables remain writable; when a failed secondary volume remounts with the same
  stable source ID, restore succeeds and clears the barrier. Tests cover both tables: direct
  failure on source A → composed save on source B → direct save/load on A (A bytes survive) →
  repair A → successful load/save with originals plus addition; secondary removal/replacement/
  remount; same-source missing/empty recovery.
- **Rescue `rm` protects the internal offline-identity marker**: ordinary rescue `rm` refuses
  `/_main.id.pending` and `UserData/_main.id.pending` in both path forms while the marker is
  present (migration cleanup and explicit destructive `erase` remain the only paths that remove
  it). Tests drive `poll_rescue` with both path forms, verify the removal is refused and the
  marker stays, then confirm import is still refused and remount protection holds.
- **Populated-host recovery provenance**: on first failure the role snapshots its persisted RAM
  contact/channel fields. A successful restore overlays only contacts/channels added or changed
  after the failure; unchanged baseline/default entries and cached secrets are replaced by the
  repaired image rather than re-applied. Tests with a populated host and different repaired
  records verify repaired entries win where unchanged and actual post-failure edits survive.
- **Contract metadata**: `DataStoreHost` declared nine methods at review 19 (later eleven, including pending-source queries; see review-21 section). At review 19: gate wording about the
  historical five-method count is labelled historical. Companion GPS helper
  (`companion_apply_gps_prefs`, upstream `MyMesh.h:180` `applyGpsPrefs`) ownership sits on
  ROLE-COMPANION-0004.
- Suite totals: 693 tests, 344 role tests (companion 141, repeater 68, room 45, KISS 24,
  sensor 36 + sensor app 5, secure chat 25) plus 5 helper tests.

## Controller contract update — M4 review 20 fixes (supersedes earlier statements where they conflict)

- **Per-source recovery queues**: each table keeps independent, deduplicated pending
  recovery entries keyed by `(storage source id, secondary designation)`. A failing read from
  source B latches B even while A is pending and vice versa; restoring A clears only A's entry
  and never B's. Recovery proceeds in failure order, and saves to a table remain blocked until
  that table's queue is clear; a source handoff cannot authorize replacing an independently
  unreadable table. Tests both tables with distinct A/B originals: fail A then B, repair/reload
  A only, saves to B refused with B bytes intact, then B recovery and successful saves/restart;
  equal numeric IDs with opposite primary/secondary designations remain distinct.
- **Startup migration and pending recovery**: `begin` passes the role's pending flags into a
  migration guard (`CompanionDataStore.begin_guarded`). When a table has pending recovery,
  startup restores the original primary first and commits staged changes; migration of that
  table is deferred until a subsequent `begin` after recovery is complete. Existing secondary
  tables retain precedence after recovery. Tests repeat production `begin` with a failed
  primary, staged additions, repaired primary and mounted secondary, with and without an
  existing secondary table, through restart.
- **Identity marker bound to unresolved secondary source**: `/_main.id.pending` now carries the
  pending byte plus the 8-byte little-endian `storage_source_id(true)` of the secondary whose
  identity could not be retired. Cleanup/import/non-destructive rebuild only treat the marker as
  cleared when the mounted secondary's source ID matches; replacement media, malformed markers
  and legacy short markers fail closed. Tests: A removal failure → unrelated B replacement →
  import/rebuild refused and marker retained → A remount (same ID) → retirement succeeds/marker
  cleared → import succeeds → restart; explicit destructive `erase` unchanged.
- **Fixture/adapters**: test storage source IDs are explicit and unique per independent volume;
  filesystem adapters must provide stable distinct IDs across remounts (never mount-slot IDs).
  Rescue marker path matching requires canonical paths (no aliases, dot segments, case folding
  or alternate spellings); the requirement is documented at the protection point for future
  bindings.
- Suite totals: 699 tests, 350 role tests (companion 147, repeater 68, room 45, KISS 24,
  sensor 36 + sensor app 5, secure chat 25) plus 5 helper tests.

## Controller contract update — M4 review 21 fixes (supersedes earlier statements where they conflict)

- **Staged edits across multi-source recovery**: `CompanionTableRead` carries `origin` and
  `destination` sources. Intermediate restores (when another pending source or a different
  authoritative destination remains) preserve the staged RAM edits and their original
  baseline; only the final authoritative restore commits the staged delta to the table.
  Failed commits retain staging and keep the barrier active, so retries cannot lose edits.
  Tests cover both tables through the combined sequence: failed primary A, staged new
  contact/channel, mounted existing unreadable secondary B, role saves latching B, refused
  saves, repair of both, repeated production `begin` until recovery completes, final save and
  restart, plus failed-commit retry and secondary detachment.
- **Pending-source resolution before ordinary selection**: recovery resolves the pending
  volume by its stable source ID and primary/secondary designation before normal table
  selection, including legitimate absence on that mounted source. A different authoritative
  destination receives its own restore before writes resume; absence on another source cannot
  discharge the barrier. Tests cover pending primary removed with secondary mounted and pending
  secondary removed with primary present, both tables, staged edits and restart.
- **API adaptation notes**: `DataStoreHost` declared eleven methods at review 21 (two pending-source
  queries added; later thirteen — see review-22 section). Standalone `CompanionDataStore.begin`/`migrate_secondary` document the
  precondition that no host with unresolved table recovery may call them; composed startup
  uses `begin_guarded` with the host barriers. Recovery queues are volatile in-process vectors
  with linear deduplication/front removal — a host adaptation, not durable recovery across
  restart or arbitrary source changes.
- Suite totals: 703 tests, 354 role tests (companion 151, repeater 68, room 45, KISS 24,
  sensor 36 + sensor app 5, secure chat 25) plus 5 helper tests. Companion lines 644 + 3039 =
  3683.

## Controller contract update — M4 review 22 fixes (supersedes earlier statements where they conflict)

- **Public channel bootstrap survives intermediate restores**: the boot-default Public channel
  obligation stays pending until the authoritative recovery succeeds, including no-edit
  handoffs. Tests cover missing and zero-length authoritative destinations with no staged
  edits, verify Public name and key in RAM immediately after recovery, then save and restart.
- **Public DataStore recovery commits before releasing**: both direct and composed recovery
  publish staged edits to the supplied, source-checked filesystem before clearing recovery
  state/barriers. A failed write restores staged RAM and retains recovery state; repeated
  direct loads or a production `begin` retry, then save and restart. Tests cover failed direct
  save → repeated direct load/composed `begin` → retry → restart for both tables, including a
  destination handoff.
- **Deferred overwrite effects**: speculative contact decoding/overwrite callbacks queue
  eviction keys instead of applying them. Intermediate restores and failed commits discard
  the queue; only a successful authoritative restore replays evictions (advert-blob deletion,
  contact-deleted serial notification). Tests use an overwrite-enabled intermediate large
  roster and an injected failed final write with identifiable advert blobs and serial output,
  asserting neither changes prematurely.
- **Known boundary — direct contact deletion**: direct `remove_contact` after a failed load is
  not represented as a staged tombstone; the recovery delta covers additions and changes.
  The guarded removal path is the binary `CMD_REMOVE_CONTACT` command path (guard and removal
  in `CompanionNode.handle_contact_cmd`; `companion_mesh.blood` lines 2565–2569 and
  2652–2657 at `1c7b8a1`), not rescue `rm` (`companion_rescue_file_command`, `:3088–3092` at
  that revision); the boundary is documented at the staging point.
- **API/adaptation**: `DataStoreHost` declared thirteen methods at review 22 (two finish hooks
  plus revised restore signatures; pending-source queries included; later fourteen). Queue coverage adds three
  distinct failed sources, edits between successive advancements, and a failed commit followed
  by another destination change. Deletion boundary and volatile queue adaptation remain as
  documented in the review-21 section.
- Suite totals: 708 tests, 359 role tests (companion 156, repeater 68, room 45, KISS 24,
  sensor 36 + sensor app 5, secure chat 25) plus 5 helper tests. Companion lines 686 + 3101 =
  3787.

## Controller contract update — M4 review 23 fixes (supersedes earlier statements where they conflict)

- **Public bootstrap established by composed startup**: composed `begin` sets the Public
  boot-default obligation even when an earlier direct failed load already set the channel
  recovery barrier, without clearing staged RAM. Tests cover direct failure → composed
  `begin` → empty/missing authoritative destination, same-source and destination handoff,
  with and without an unrelated staged channel edit; Public name/key verified in RAM before
  saving and after restart.
- **Eviction replay targets the authoritative filesystem**: accepted contact-overwrite
  effects route blob removal through the filesystem that supplied the authoritative restore
  (packed-store deletion semantics preserved); serial contact-deleted notifications stay on
  the host. Duplicate evictions and keys that survive the accepted merge are suppressed (one
  notification per absent key in first-eviction order). Tests use distinct embedded/supplied
  stores with matching per-key blobs, failed publication, retry, successful publication and
  exactly one notification; plus duplicate/reintroduced-key and packed-blob cases.
- **Staged edits protected through final merge**: staged permanent additions/changes are
  protected during allocation and checked against the merged persisted image before
  publication. An unsatisfiable merge is rejected atomically, retaining staged RAM, the
  recovery barrier and original bytes with no eviction effects. Tests cover capacity pressure
  with multiple staged additions and a changed existing contact followed by an addition.
- **API/adaptation**: `DataStoreHost` now declares fourteen methods
  (`finish_contact_overwrites` added; thirteen at review 22). Earlier historical counts remain
  qualified in their review sections.
- Suite totals: 713 tests, 364 role tests (companion 161, repeater 68, room 45, KISS 24,
  sensor 36 + sensor app 5, secure chat 25) plus 5 helper tests. Companion lines 696 + 3148 =
  3844.

## Controller contract update — M4 review 24 fixes (supersedes earlier statements where they conflict)

- **Transient/permanent same-key recovery**: recovery clears matching transient aliases on
  the speculative roster, pins existing permanent edits, and routes staged permanent
  promotions through the permanent allocator rather than replacing an anonymous slot. Failed
  merges restore staged RAM, retain the recovery barrier and discard deferred eviction
  effects. Publication verifies permanent-slot membership and capacity, not merely serialized
  record presence. Tests cover transient/permanent same-key with full favourite roster,
  replaceable roster, spare capacity and hidden permanent matches, with restart using the
  same constrained build; the binary `CMD_REMOVE_CONTACT` regression exercises refusal while
  recovery is pending and successful removal afterward.
- **Datastore serialization note**: the serialization comment is clarified without changing
  the public API.
- Suite totals: 715 tests, 366 role tests (companion 163, repeater 68, room 45, KISS 24,
  sensor 36 + sensor app 5, secure chat 25) plus 5 helper tests. Companion lines 697 + 3173 =
  3870.

## Controller contract update — M4 review 25 fixes (supersedes earlier statements where they conflict)

- **Transient alias elimination forces normalized publication**: clearing a matching transient
  alias during recovery now requests publication of the normalized permanent image even when
  the filtered before/after permanent images are byte-identical. Failed publication restores
  the complete prior roster and retains the recovery barrier. Tests cover identical permanent
  matches, multiple aliases, failed publication, retry and same-capacity restart through
  direct and composed/handoff recovery, plus binary removal and delayed persistence.
- **Full speculative roster reset**: every speculative recovery snapshots and resets the
  complete roster regardless of permanent count, including transient-only populated hosts;
  rejection restores that snapshot and only the documented permanent delta carries forward.
  Tests cover transient-only populated hosts and no-delta handoffs, checking lookup indices,
  binary removal and persistence.
- **Room/sensor startup identity helper evidence**: direct production-helper tests cover
  `RoomMesh.load_or_create_identity` and `SensorMesh.load_or_create_identity` — stored
  identity loaded without RNG draws or writes, valid initial draw stopping retries, both
  reserved prefixes (0x00/0xFF), exhaustion saving the distinct eleventh candidate and
  reloading it from a fresh store. Comments at the helpers and `start` seam state that
  caller-side application startup owns identity selection before `start` until M5 wiring; no
  production behavior changed. These tests are linked to the respective `main.cpp` rows.
- Suite totals: 723 tests, 374 role tests (companion 165, repeater 68, room 48, KISS 24,
  sensor 39 + sensor app 5, secure chat 25) plus 5 helper tests. Module lines: companion
  698 + 3178 = 3876; room 3014; sensor 3324 + sensor app 109 = 3433.

## M5 companion display UI (companion-new UITask) and RTC binding

The upstream `helpers/ui/companion-new/UITask.{h,cpp}` task is translated for the Heltec V4
companion builds (USB, Wi-Fi, BLE) on top of the existing `DisplayDriver` trait and
`MomentaryButton` state machine. New/changed Blood modules:

- `src/core/display_text.blood` (158 lines): `DisplayDriver` base body helpers as free functions
  (`translate_utf8_to_blocks`, `draw_text_left_align`, `draw_text_right_align`,
  `draw_text_ellipsized`, `print_word_wrap_default`), C printf float/int shapes
  (`ui_fmt_f32`/`ui_fmt_f64` zero-pad including a sign, `ui_pad_u32`), and
  `ui_datetime_from_epoch` (RTClib `DateTime(unix_seconds)` civil UTC fields).
- `src/platform/companion_ui.blood` (1262 lines): the `CompanionUi` state machine,
  `CompanionUiInputs` (per-pass snapshot), `CompanionUiRequests` (shell intents) and the
  `CompanionUiListener` `MeshEventListener` adapter that records raw mesh callbacks into an
  event queue drained at the UI loop point. `companion_ui_step` is the `UITask::loop` body;
  `companion_ui_handle_key` is `HomeScreen`/`MsgPreviewScreen::handleInput`; splash, home
  (FIRST/RECENT/RADIO/BLUETOOTH/ADVERT/GPS/DISCOVERY/SHUTDOWN), message preview and alert
  popup render through `DisplayDriver`; `companion_ui_drain_events` applies the five upstream
  listener callbacks; `companion_ui_begin`/`show_alert`/`advert_result`/`gps_toggle_result`/
  `discover_start`/`discover_sent`/`gps_setting_present`/`gps_setting_on` complete the surface.
- `src/platform/companion_ui_icons.blood` (91 lines): the nine `companion-new/icons.h` XBM
  bitmaps byte-for-byte (meshcore_logo 128x13, bluetooth_on/off 32x32, power_icon,
  advert_icon, muted/lock/charging/plug 8x8).
- `src/platform/ui_frame_hash.blood` (86 lines): host entry `meshblood.platform.main`
  (`blood run meshblood.platform.main -- splash | home ...`) recomputing the device
  `MB:UI frame fb=` FNV-1a 64 hashes through the same renderer; golden values in the unit suite.
- Shell wiring (`firmware.blood`, `companion_wifi_firmware.blood`, `companion_ble_firmware.blood`):
  SSD1306 init + upstream "Loading..." splash before radio init, `companion_ui_begin` after
  `start_interface`/`companion_begin_multi`, `companion_ui_step` after `app_step` (mirroring
  `loopCore()` then `ui_task.loop()`), GPIO0 `MomentaryButton`, `MB:UI frame fb=... oled_errs=`
  markers on every distinct frame, `companion_ui_drain_events` + discovered-contact name lookup
  (`CompanionNode.ui_discover_contact_name`), advert (create_self_advert + send_zero_hop),
  GPS toggle/trigger via the `CliSensors` seam, discovery frame creation with the role RNG tag,
  BLE enable/disable through `MultiSerialInterface.enable_bluetooth/disable_bluetooth`, and
  deep-sleep entry for the hibernate and low-battery paths.

Adaptations and deviations (authoritative):

- **CP437 blocks**: upstream `translateUTF8ToBlocks` writes the CP437 full-block byte 0xDB.
  Blood `str` is UTF-8 (`push_byte` requires < 128), so `translate_utf8_to_blocks` writes `?`
  per non-ASCII run (same run collapsing, continuation bytes skipped, control bytes dropped).
- **DisplayDriver defaults**: the trait keeps its 16 pure methods; the virtuals with base
  bodies are free helpers over the trait. `SSD1306Display` overrides none of `isEink`,
  `forceFullRefresh`, `printWordWrap`, `turnOn(max_partial)` or `turnOff(blank)`, so the UI
  calls the plain methods and the e-ink branches collapse for this panel (e-ink driver work
  belongs to the e-ink display slice). `setBusyHook` stays deferred.
- **Effect boundary**: the UI is pure state; anything touching the role, display bus, prefs or
  clock is returned in `CompanionUiRequests` and applied by the shell. The mesh listener
  records events (`CompanionUiEvent`) inside the mesh loop; the shell drains them in order at
  the UI step point before rendering, preserving upstream's callback-before-loop ordering.
- **UI_SENSORS_PAGE / CayenneLPP**: undefined in the pinned Heltec V4 envs; the sensors page
  and LPP reader are deferred to the sensors slice.
- **Compile-guarded branches absent on Heltec V4** (not in the module): `PIN_BUZZER`,
  `PIN_VIBRATION`, `PIN_STATUS_LED`, `PIN_USER_BTN_ANA`, `BACKLIGHT_BTN`/`DISP_BACKLIGHT`/
  `EXP_PIN_BACKLIGHT`, `UI_HAS_JOYSTICK`, `UI_HAS_ROTARY_INPUT`, `UI_HAS_NAV_INPUT`,
  `KEEP_DISPLAY_ON_USB`, `EINK_REFRESH_LOOP`, `UI_DISCOVER_SCREEN=0`, `UI_NO_HIBERNATE`.
  `notify()` has an empty body on V4 (no buzzer/vibration); `toggleBuzzer` is a no-op.
- **GPS page data**: upstream reads `LocationProvider`; here the page reads `CliSensors`
  (`has_gps`, `gps_status`, `gps_start_once`) plus a shell-supplied altitude (CliGpsStatus has
  no altitude field). The Heltec V4 platform's CliSensors is still the stub (has_gps false,
  no settings), so the device renders `gps off` / `Can't access GPS`, whereas upstream
  instantiates the NMEA provider on Serial1. The NMEA/EnvironmentSensorManager translation is
  the M6 sensors boundary.
- **Low battery / hibernate**: `AUTO_SHUTDOWN_MILLIVOLTS` is 3400 only in the BLE env
  (`CompanionUiFlags.auto_shutdown_millivolts`); the UI draws the warning and returns
  `low_battery`; the shell delays 3 s and enters deep sleep. Hibernate arms on ENTER and fires
  once the button is released. Both call the new `DeviceAbi.power_off` (`mb_power_off` in
  every firmware `main.c`): PA rail low + `rtc_gpio_hold_en`, `esp_sleep_disable_wakeup_source`
  and `esp_deep_sleep_start` (HeltecV4Board plus ESP32Board behaviour; the SX1262 sleep call
  and display OFF are not part of the shim - the shell turns the display off first). Neither
  path was triggered physically on the board.
- **RTC binding (companion shells)**: the companion shells previously fed uptime seconds to
  `platform.now`; they now use `DeviceAbi.rtc_begin/rtc_get/rtc_set/rtc_tick` with the
  upstream NOINIT backup and 1 Mar 2026 seed (`mb_rtc_*` added to the three companion C shims).
  `HeltecV4Platform.set_epoch` records the epoch and raises `time_set_requested`; the shell
  persists it next pass. `CMD_GET_DEVICE_TIME` therefore returns the RTC epoch.
- **I2C bus retry**: a flush that starts while the ESP-IDF I2C master still reports busy logs
  a driver timeout; `ssd1306_bus_flush` retries a failed chunk once (5 ms) and counts failures
  in `Ssd1306.flush_errors` (`oled_errs=` in the marker); the C shim already resets the bus and
  retries, and its transmit timeout was raised 100 -> 500 ms. Upstream Adafruit ignores Wire
  errors, which loses a 16-pixel strip. The M5 final pass saw one boot (pre-self-heal binary)
  where one splash chunk stayed failed after the retries (`oled_errs=1`), so
  `ssd1306_bus_service` now re-dirties the frame when `flush_errors > 0`: the next loop pass
  re-sends the whole buffer instead of keeping the strip stale until the next render
  (`docs/evidence/m5-final-pass.log`; every frame in the final pass shows `oled_errs=0`).
- Verified host suite: 864 tests (companion_ui 44, heltec_v4 10); `blood check` ok; device
  evidence `docs/evidence/m5-companion-ui.log` (three final binaries, frame hashes equal the host
  renderer, dynamic BLE PIN pairing, saved PIN, Wi-Fi join and TCP query with the UI live).

## M5 final pass — all nine shells rebuilt and re-flashed at one revision

After the companion UI slice every shared module was frozen and the whole chain was rebuilt
from the pin: Blood-ESP32 `9a22c500a` (PR #18, Xtensa movemask lowering, squash of the branch
carried as `1c8f0842b` + PR #18 during the earlier slices) with a compiler built from that
commit, the nine staticlibs and nine ESP-IDF apps, then each app flashed in turn and probed
(`docs/evidence/m5-final-pass.log`: binaries and md5s, boot markers, USB/TCP/KISS/console
probes for the companion, KISS modem, terminal chat, repeater, room server, sensor and
ESP-NOW bridge repeater shells). 864/864 host tests pass with both the slice compiler and a
compiler rebuilt from the pinned commit, and the repeater staticlib is byte-identical between
them. Scope limits of the pass are stated in the log: intermittent boot I2C timeouts (all
recovered), the shared `/prefs.json` being per role family (wifi prefs are re-written over the
BLE companion CLI before the Wi-Fi boot), and the paths not exercised on the board (physical
button, deep sleep, RF transmit, mDNS, GPS/sensor drivers, TFT/R8 displays, expansion-kit
sensor bus).
