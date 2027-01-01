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
