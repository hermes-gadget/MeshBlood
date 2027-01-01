#pragma once
// MeshBlood oracle-only AES-128 block cipher (FIPS-197), ECB single block.
//
// Why this file exists: unmodified upstream src/Utils.cpp does
//     #include <AES.h>
//     AES128 aes; aes.setKey(shared_secret, CIPHER_KEY_SIZE);
//     aes.encryptBlock(dest, src); aes.decryptBlock(dest, src);
// and upstream's own test/mocks/AES.h is a no-op — every encryptThenMAC /
// MACThenDecrypt round trip would "succeed" without any cipher at all. With
// tools/oracle ahead of upstream/test/mocks on the include path this class
// wins, so the oracle's MAC + ciphertext bytes are real AES-128 output.
//
// Contract (matches the upstream call sites in src/Utils.cpp):
//   class AES128 {
//     void setKey(const uint8_t* key, size_t keySize);
//     void encryptBlock(uint8_t* output, const uint8_t* input);
//     void decryptBlock(uint8_t* output, const uint8_t* input);
//   };
// 16-byte keys only (CIPHER_KEY_SIZE is 16 everywhere upstream). keySize is
// clamped to 16 and zero-padded when short; nothing is asserted or printed.
//
// Implementation notes:
//  - FIPS-197 AES-128: 10 rounds, 11 round keys (176 bytes) kept in _rk. The
//    object holds no global/static state; the only members are the round keys.
//  - The S-box and its inverse are *computed* from the GF(2^8) definition
//    (multiplicative inverse + affine map, FIPS-197 5.1.1) into stack arrays
//    at the start of each setKey/encryptBlock/decryptBlock call, so this file
//    carries no 256-byte literal table (one mistyped byte there would be a
//    silent, global crypto bug) and no state survives a call.
//  - decryptBlock is the straightforward inverse cipher (InvShiftRows,
//    InvSubBytes, AddRoundKey, InvMixColumns; FIPS-197 Fig. 12), not the
//    equivalent inverse cipher.
//  - output may alias input: the block is loaded into a local state first.
//
// Oracle-only helper; not part of any shipped project. Authoring only: this
// file has never been compiled by its author.

#include <stdint.h>
#include <stddef.h>
#include <string.h>

class AES128 {
  // 11 round keys, FIFO byte order: round key r is _rk[r*16 .. r*16+15], which
  // is exactly the FIPS-197 state byte order (s[r + 4c]).
  uint8_t _rk[176];

  static uint8_t xtime(uint8_t x) {
    return (uint8_t)((uint8_t)(x << 1) ^ ((x & 0x80) ? 0x1b : 0x00));
  }

  static uint8_t gmul(uint8_t a, uint8_t b) {
    uint8_t p = 0;
    for (int i = 0; i < 8; i++) {
      if (b & 1) p = (uint8_t)(p ^ a);
      a = xtime(a);
      b = (uint8_t)(b >> 1);
    }
    return p;
  }

  // Multiplicative inverse in GF(2^8) as a^254 (0 maps to 0, which is what the
  // S-box construction wants: sbox[0] = affine(0) = 0x63).
  static uint8_t ginv(uint8_t a) {
    uint8_t r = 1;
    uint8_t base = a;
    unsigned e = 254;
    while (e != 0) {
      if (e & 1u) r = gmul(r, base);
      base = gmul(base, base);
      e >>= 1;
    }
    return r;
  }

  static uint8_t rotl8(uint8_t x, int n) {
    return (uint8_t)(((unsigned)x << n) | ((unsigned)x >> (8 - n)));
  }

  // sbox[i] = affine(gfinv(i)); inv is the exact inverse permutation.
  static void buildSbox(uint8_t sbox[256], uint8_t inv[256]) {
    for (int i = 0; i < 256; i++) {
      uint8_t x = ginv((uint8_t)i);
      sbox[i] = (uint8_t)(x ^ rotl8(x, 1) ^ rotl8(x, 2) ^ rotl8(x, 3) ^ rotl8(x, 4) ^ 0x63);
    }
    for (int i = 0; i < 256; i++) inv[sbox[i]] = (uint8_t)i;
  }

  void addRoundKey(uint8_t s[16], int round) const {
    for (int i = 0; i < 16; i++) s[i] = (uint8_t)(s[i] ^ _rk[round * 16 + i]);
  }

  static void subBytes(uint8_t s[16], const uint8_t sbox[256]) {
    for (int i = 0; i < 16; i++) s[i] = sbox[s[i]];
  }

  static void invSubBytes(uint8_t s[16], const uint8_t inv[256]) {
    for (int i = 0; i < 16; i++) s[i] = inv[s[i]];
  }

  // Row r of the state (s[r + 4c]) rotates left by r.
  static void shiftRows(uint8_t s[16]) {
    uint8_t t;
    t = s[1];  s[1]  = s[5];  s[5]  = s[9];  s[9]  = s[13]; s[13] = t;  // row 1
    t = s[2];  s[2]  = s[10]; s[10] = t;                              // row 2
    t = s[6];  s[6]  = s[14]; s[14] = t;
    t = s[15]; s[15] = s[11]; s[11] = s[7];  s[7]  = s[3];  s[3]  = t;  // row 3
  }

  static void invShiftRows(uint8_t s[16]) {
    uint8_t t;
    t = s[13]; s[13] = s[9];  s[9]  = s[5];  s[5]  = s[1];  s[1]  = t;  // row 1
    t = s[2];  s[2]  = s[10]; s[10] = t;                              // row 2
    t = s[6];  s[6]  = s[14]; s[14] = t;
    t = s[3];  s[3]  = s[7];  s[7]  = s[11]; s[11] = s[15]; s[15] = t;  // row 3
  }

  static void mixColumns(uint8_t s[16]) {
    for (int c = 0; c < 4; c++) {
      uint8_t* col = &s[c * 4];
      const uint8_t a0 = col[0], a1 = col[1], a2 = col[2], a3 = col[3];
      col[0] = (uint8_t)(gmul(a0, 2) ^ gmul(a1, 3) ^ a2 ^ a3);
      col[1] = (uint8_t)(a0 ^ gmul(a1, 2) ^ gmul(a2, 3) ^ a3);
      col[2] = (uint8_t)(a0 ^ a1 ^ gmul(a2, 2) ^ gmul(a3, 3));
      col[3] = (uint8_t)(gmul(a0, 3) ^ a1 ^ a2 ^ gmul(a3, 2));
    }
  }

  static void invMixColumns(uint8_t s[16]) {
    for (int c = 0; c < 4; c++) {
      uint8_t* col = &s[c * 4];
      const uint8_t a0 = col[0], a1 = col[1], a2 = col[2], a3 = col[3];
      col[0] = (uint8_t)(gmul(a0, 14) ^ gmul(a1, 11) ^ gmul(a2, 13) ^ gmul(a3, 9));
      col[1] = (uint8_t)(gmul(a0, 9) ^ gmul(a1, 14) ^ gmul(a2, 11) ^ gmul(a3, 13));
      col[2] = (uint8_t)(gmul(a0, 13) ^ gmul(a1, 9) ^ gmul(a2, 14) ^ gmul(a3, 11));
      col[3] = (uint8_t)(gmul(a0, 11) ^ gmul(a1, 13) ^ gmul(a2, 9) ^ gmul(a3, 14));
    }
  }

public:
  void setKey(const uint8_t* key, size_t keySize) {
    uint8_t sbox[256], inv[256];
    buildSbox(sbox, inv);

    uint8_t k[16];
    memset(k, 0, sizeof(k));
    if (keySize > 16) keySize = 16;
    if (keySize > 0 && key != 0) memcpy(k, key, keySize);

    memcpy(_rk, k, 16);            // w[0..3]
    uint8_t rcon = 0x01;
    for (int i = 4; i < 44; i++) {
      uint8_t t[4];
      memcpy(t, &_rk[(i - 1) * 4], 4);
      if ((i & 3) == 0) {          // RotWord + SubWord + Rcon
        const uint8_t a0 = t[0];
        t[0] = (uint8_t)(sbox[t[1]] ^ rcon);
        t[1] = sbox[t[2]];
        t[2] = sbox[t[3]];
        t[3] = sbox[a0];
        rcon = xtime(rcon);
      }
      for (int b = 0; b < 4; b++) {
        _rk[i * 4 + b] = (uint8_t)(_rk[(i - 4) * 4 + b] ^ t[b]);
      }
    }
  }

  void encryptBlock(uint8_t* output, const uint8_t* input) {
    uint8_t sbox[256], inv[256];
    buildSbox(sbox, inv);

    uint8_t s[16];
    memcpy(s, input, 16);

    addRoundKey(s, 0);
    for (int round = 1; round <= 10; round++) {
      subBytes(s, sbox);
      shiftRows(s);
      if (round < 10) mixColumns(s);
      addRoundKey(s, round);
    }

    memcpy(output, s, 16);
  }

  void decryptBlock(uint8_t* output, const uint8_t* input) {
    uint8_t sbox[256], inv[256];
    buildSbox(sbox, inv);

    uint8_t s[16];
    memcpy(s, input, 16);

    addRoundKey(s, 10);
    for (int round = 9; round >= 1; round--) {
      invShiftRows(s);
      invSubBytes(s, inv);
      addRoundKey(s, round);
      invMixColumns(s);
    }
    invShiftRows(s);
    invSubBytes(s, inv);
    addRoundKey(s, 0);

    memcpy(output, s, 16);
  }
};
