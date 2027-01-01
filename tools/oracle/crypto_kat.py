#!/usr/bin/env python3
"""Known-answer vectors for MeshCore's crypto composition (Utils.cpp).

Models the pinned upstream MeshCore `src/Utils.cpp` (commit
0ec908371c9e3e6c9244edff323990cfcf794a88):

  encrypt(secret, src)           AES-128-ECB, key secret[0:16]: every full 16-byte
                                 block, then one zero-padded final block if bytes remain
  decrypt(secret, src)           AES-128-ECB decrypt of full blocks only
                                 (src[:len(src)//16*16])
  encrypt_then_mac(secret, src)  HMAC-SHA256(key=secret[0:32], msg=ciphertext)[:2]
                                 prepended to the ciphertext
  mac_then_decrypt(secret, src)  0 if len(src) <= 2 or (len(src) - 2) % 16 != 0;
                                 otherwise verify HMAC-SHA256(secret[0:32], src[2:])[:2]
                                 against src[:2] and decrypt src[2:], else 0

Output (stdout): one vector per line, lowercase hex, no spaces inside values, fields
`key=value` separated by single spaces:

  AES128 key=<hex key> pt=<hex block> ct=<hex block>
  ETM secret=<hex 32-byte secret> src=<hex plaintext> out=<hex output>
  MTD secret=<hex secret> src=<hex ETM output> out=<hex result>
  MTDBAD secret=<hex secret> src=<hex tampered input> out=0

A final stdout comment line `# vectors: N` reports the number of vector lines (it
does not count itself). A zero-length MTD result prints as `out=` with an empty hex
value; in this vector set that is the empty-plaintext case, whose ETM output is the
2-byte MAC alone and whose mac_then_decrypt result is empty (length 0).

The shared secret for the ETM/MTD/MTDBAD vectors is bytes(range(32)), i.e.
000102...1f. The ETM/MTD plaintexts use src[i] = (i * 7 + 3) & 0xFF for lengths
0, 1, 15, 16, 17, 31, 32 and 64. The first AES128 vector is the FIPS-197 block
vector, and the script aborts (nonzero exit, message on stderr) if the installed
cryptography library disagrees with the published ciphertext.

Requires Python 3 with the `cryptography` package (AES-128-ECB). Deterministic: no
randomness, no clock, no network, no filesystem writes.
"""

import hashlib
import hmac
import sys

try:
    from cryptography.hazmat.primitives.ciphers import Cipher, algorithms, modes
except ImportError as exc:  # pragma: no cover - environment guard
    sys.stderr.write(
        "crypto_kat.py: the 'cryptography' package is required for AES-128-ECB "
        "(import failed: %s)\n" % (exc,)
    )
    raise SystemExit(2)

CIPHER_KEY_SIZE = 16
CIPHER_BLOCK_SIZE = 16
CIPHER_MAC_SIZE = 2
PUB_KEY_SIZE = 32

# FIPS-197 Appendix C.1 AES-128 example.
FIPS_KEY = bytes.fromhex("000102030405060708090a0b0c0d0e0f")
FIPS_PT = bytes.fromhex("00112233445566778899aabbccddeeff")
FIPS_CT = bytes.fromhex("69c4e0d86a7b0430d8cdb78070b4c55a")

ZERO_KEY = bytes(CIPHER_KEY_SIZE)
ZERO_BLOCK = bytes(CIPHER_BLOCK_SIZE)

SECRET = bytes(range(32))
SRC_LENGTHS = (0, 1, 15, 16, 17, 31, 32, 64)


def _abort(message):
    sys.stderr.write("crypto_kat.py: %s\n" % (message,))
    raise SystemExit(1)


def _encrypt_block(key, block):
    if len(key) != CIPHER_KEY_SIZE:
        raise ValueError("AES-128 key must be %d bytes" % (CIPHER_KEY_SIZE,))
    if len(block) != CIPHER_BLOCK_SIZE:
        raise ValueError("AES block must be %d bytes" % (CIPHER_BLOCK_SIZE,))
    encryptor = Cipher(algorithms.AES(key), modes.ECB()).encryptor()
    return encryptor.update(block) + encryptor.finalize()


def _decrypt_block(key, block):
    if len(key) != CIPHER_KEY_SIZE:
        raise ValueError("AES-128 key must be %d bytes" % (CIPHER_KEY_SIZE,))
    if len(block) != CIPHER_BLOCK_SIZE:
        raise ValueError("AES block must be %d bytes" % (CIPHER_BLOCK_SIZE,))
    decryptor = Cipher(algorithms.AES(key), modes.ECB()).decryptor()
    return decryptor.update(block) + decryptor.finalize()


def encrypt(secret, src):
    """AES-128-ECB with key secret[0:16], zero-padding a final partial block."""
    key = secret[:CIPHER_KEY_SIZE]
    full_blocks = len(src) // CIPHER_BLOCK_SIZE
    out = bytearray()
    for i in range(full_blocks):
        start = i * CIPHER_BLOCK_SIZE
        out += _encrypt_block(key, src[start:start + CIPHER_BLOCK_SIZE])
    tail = src[full_blocks * CIPHER_BLOCK_SIZE:]
    if tail:
        out += _encrypt_block(key, tail + bytes(CIPHER_BLOCK_SIZE - len(tail)))
    return bytes(out)


def decrypt(secret, src):
    """AES-128-ECB decrypt of src[:len(src)//16*16] (full blocks only)."""
    key = secret[:CIPHER_KEY_SIZE]
    full_blocks = len(src) // CIPHER_BLOCK_SIZE
    out = bytearray()
    for i in range(full_blocks):
        start = i * CIPHER_BLOCK_SIZE
        out += _decrypt_block(key, src[start:start + CIPHER_BLOCK_SIZE])
    return bytes(out)


def encrypt_then_mac(secret, src):
    """2-byte HMAC-SHA256 prefix followed by the encrypted payload."""
    ciphertext = encrypt(secret, src)
    mac = hmac.new(
        secret[:PUB_KEY_SIZE], ciphertext, hashlib.sha256
    ).digest()[:CIPHER_MAC_SIZE]
    return mac + ciphertext


def mac_then_decrypt(secret, src):
    """Verify the 2-byte MAC and decrypt; empty bytes means rejection/invalid."""
    if len(src) <= CIPHER_MAC_SIZE:
        return b""
    if (len(src) - CIPHER_MAC_SIZE) % CIPHER_BLOCK_SIZE != 0:
        return b""
    expected = hmac.new(
        secret[:PUB_KEY_SIZE], src[CIPHER_MAC_SIZE:], hashlib.sha256
    ).digest()[:CIPHER_MAC_SIZE]
    if not hmac.compare_digest(expected, src[:CIPHER_MAC_SIZE]):
        return b""
    return decrypt(secret, src[CIPHER_MAC_SIZE:])


def build_lines():
    lines = []

    # 1. FIPS-197 AES-128 known-answer vector (also the library self-check).
    fips_ct = _encrypt_block(FIPS_KEY, FIPS_PT)
    if fips_ct != FIPS_CT:
        _abort(
            "FIPS-197 AES-128 mismatch: expected %s, got %s"
            % (FIPS_CT.hex(), fips_ct.hex())
        )
    if _decrypt_block(FIPS_KEY, FIPS_CT) != FIPS_PT:
        _abort("FIPS-197 AES-128 decrypt self-check failed")
    lines.append(
        "AES128 key=%s pt=%s ct=%s"
        % (FIPS_KEY.hex(), FIPS_PT.hex(), fips_ct.hex())
    )

    # 2. AES-128 with an all-zero key and an all-zero block.
    zero_ct = _encrypt_block(ZERO_KEY, ZERO_BLOCK)
    lines.append(
        "AES128 key=%s pt=%s ct=%s"
        % (ZERO_KEY.hex(), ZERO_BLOCK.hex(), zero_ct.hex())
    )

    # 3. ETM for the synthetic shared secret, then MTD over the ETM outputs.
    etm_outputs = {}
    for length in SRC_LENGTHS:
        src = bytes((i * 7 + 3) & 0xFF for i in range(length))
        out = encrypt_then_mac(SECRET, src)
        expected_len = CIPHER_MAC_SIZE + (
            (length + CIPHER_BLOCK_SIZE - 1) // CIPHER_BLOCK_SIZE
        ) * CIPHER_BLOCK_SIZE
        if len(out) != expected_len:
            _abort(
                "ETM self-check failed for length %d: expected %d bytes, got %d"
                % (length, expected_len, len(out))
            )
        etm_outputs[length] = (src, out)
        lines.append(
            "ETM secret=%s src=%s out=%s"
            % (SECRET.hex(), src.hex(), out.hex())
        )

    for length in SRC_LENGTHS:
        src, out = etm_outputs[length]
        result = mac_then_decrypt(SECRET, out)
        expected = src + bytes((-length) % CIPHER_BLOCK_SIZE)
        if result != expected:
            _abort(
                "MTD self-check failed for length %d: expected %s, got %s"
                % (length, expected.hex(), result.hex())
            )
        lines.append(
            "MTD secret=%s src=%s out=%s"
            % (SECRET.hex(), out.hex(), result.hex())
        )

    # 4. Rejections over the length-17 ETM output.
    _, out17 = etm_outputs[17]
    tampered_inputs = (
        ("MAC first-byte low-bit flip", bytes([out17[0] ^ 0x01]) + out17[1:]),
        ("ciphertext low-bit flip", out17[:2] + bytes([out17[2] ^ 0x01]) + out17[3:]),
        ("2-byte MAC alone", out17[:CIPHER_MAC_SIZE]),
        ("truncated to 2+15 bytes", out17[:CIPHER_MAC_SIZE + 15]),
    )
    for label, bad in tampered_inputs:
        if mac_then_decrypt(SECRET, bad) != b"":
            _abort("MTDBAD self-check failed (%s)" % (label,))
        lines.append(
            "MTDBAD secret=%s src=%s out=0" % (SECRET.hex(), bad.hex())
        )

    return lines


def main():
    lines = build_lines()
    sys.stdout.write("\n".join(lines) + "\n")
    sys.stdout.write("# vectors: %d\n" % (len(lines),))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
