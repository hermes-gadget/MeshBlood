# Cryptography assurance boundary

MeshBlood is an experimental research translation. This page states exactly what cryptographic
code exists, where it came from, what evidence supports it, and what is **not** established.
It exists because goal §6 requires vetted, compatible cryptography and forbids claiming
security from language choice; a later gate review (M3 review 1, finding B3) found the
previous wording "vetted crypto use" overstated the evidence.

## What is implemented, and its provenance

| Primitive | Where | Implementation origin |
| --- | --- | --- |
| SHA-256, SHA-512, HMAC-SHA256 | `src/core/utils.blood`, `src/core/transport_key_store.blood`, `src/core/ed25519_expanded.blood` | delegated to the pinned Blood `std.crypto` (`std.crypto.Sha256`, `sha512`, `HmacSha256`) |
| Ed25519 verification | `src/core/identity.blood` (`Identity.verify`) | delegated to `std.crypto.ed25519_verify_bytes` |
| X25519 scalar multiplication | `src/core/ed25519_expanded.blood` (`ed25519_key_exchange`) | delegated to `std.crypto.x25519` |
| AES-128 ECB block cipher | `src/core/aes128.blood` | **project-authored Blood** (table-driven FIPS 197 translation) because `std.crypto` exposes AES only through AEAD; upstream MeshCore uses the Arduino `rweather/Crypto` AES128 block API |
| Ed25519 public-key derivation, expanded-key signing, key exchange glue | `src/core/ed25519_expanded.blood` | **project-authored Blood** over `std.bigint.BigInt` + `std.crypto.sha512`/`x25519`, because `std.crypto.ed25519` accepts only a 32-byte seed while MeshCore stores the 64-byte expanded key (`prv = SHA-512(seed)` clamped) |
| Randomness | not owned here | the `Rng` seam (`mesh_hooks.blood`): production platforms must supply secure entropy (ESP32-S3 hardware RNG in M5); tests use deterministic mocks |

Algorithmic semantics follow the pinned upstream MeshCore (`0ec90837…`) and its bundled
components: Nightcracker's Ed25519 (`lib/ed25519`, zlib licence, see `THIRD_PARTY_NOTICES.md`)
and the Arduino `rweather/Crypto` AES-128/SHA-256. No scheme is invented and no cipher,
mode or key size differs from upstream.

## What the evidence establishes — and what it does not

Established (functional conformance only):

- Known-answer vectors generated from the unmodified upstream C++ sources/the pinned
  algorithm definitions: 29 identity vectors (KEY/PUB/SIGN over Nightcracker Ed25519),
  22 crypto KATs (FIPS-197 AES-128 ECB blocks and `encrypt_then_mac`/`mac_then_decrypt`
  composition via a Python model using `cryptography`), packet/transport-code HMAC KATs,
  advert oracle lines, and the full unit suite (`docs/evidence/`).
- Byte-for-byte agreement with upstream on every tested input; malformed/short inputs
  fail closed where upstream does (`utils.blood`, `mac_then_decrypt`).

NOT established:

- **No independent audit** of MeshBlood's Blood code, and none of the pinned Blood
  `std.crypto` either: its own README states `std.crypto` is "early pre-alpha and
  unaudited. Do not use it in production" and that its automated checks (BINSEC/Rel,
  ctgrind, Wycheproof) "are not an independent audit".
- **No side-channel/constant-time review** of `aes128.blood` (S-box table lookups are
  data-dependent memory accesses) or `ed25519_expanded.blood` (BigInt arithmetic).
- **No secure-entropy implementation**: the `Rng` seam is a host interface in M3; a
  platform RNG is required at M5.
- No claim, explicit or implied, that MeshBlood is secure or production-ready.

## Deployment gating (goal §6)

Because the project-authored primitives (`aes128.blood`, `ed25519_expanded.blood`) and the
pinned `std.crypto` have not been independently vetted, any path that uses them for real
security **stays gated**:

- M3 is host-only. No firmware, radio or over-the-air use is claimed; RF stays disabled
  by default and the RF test policy (`docs/legacy-rf-test-policy.md`) is unchanged.
- Before the M5 (Heltec V4 firmware) gate can be signed off, either (a) vetted platform
  primitives are bound through Blood-ESP32 for the ESP32-S3 target — ESP-IDF mbedTLS for
  AES-128 ECB (`mbedtls_aes_crypt_ecb`), SHA-256/HMAC and Ed25519 verification, plus a
  reviewed expanded-key signing route (e.g. libsodium `crypto_core_ed25519_*` +
  `crypto_hash_sha512`) and `esp_fill_random` for the `Rng` seam — or (b) these modules
  receive an independent implementation review/audit. Until one of those is evidenced,
  the firmware/role build stays gated and no security or deployment claim is made.
- M7 (public release) reviews this document and the gating evidence again.

## Revision history

- 2027-01-01 — initial assurance boundary after M3 review 1 (B3).
