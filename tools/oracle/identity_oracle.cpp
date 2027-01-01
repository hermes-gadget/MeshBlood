// MeshBlood expanded-key Ed25519 known-answer oracle (authoring only; unverified).
//
// Build (unmodified upstream sources; all .c files are compiled as C++ by g++):
//   g++ -std=c++17 -O1 -I /home/ben/meshblood-work/meshcore-upstream/lib/ed25519 identity_oracle.cpp \
//       /home/ben/meshblood-work/meshcore-upstream/lib/ed25519/*.c -o /tmp/identity_oracle
//
// No extra defines, include paths or libraries are needed: every upstream .c
// includes "ed_25519.h" first, so the ed25519_* entry points keep C linkage
// under g++; the internal fe/ge/sc/sha512 entry points are consistently
// C++-linked across the translation units. The harness itself only calls the
// four public APIs declared in "ed_25519.h".
//
// Coverage (29 vector lines, in this order):
//   KEY   x4  ed25519_create_keypair for RFC 8032 test seeds 1-3 plus the
//             synthetic seed 00 01 ... 1f
//   PUB   x4  ed25519_derive_pub on each 64-byte expanded private key
//   SIGN x16  ed25519_sign for each of the 4 keys over: empty message,
//             0x72, "abc", and the 32-byte pattern (i*7+3)&0xFF
//   EXCH  x5  ed25519_key_exchange for (prv1,pub2), (prv2,pub1),
//             (prv3,pub4), (prv4,pub3), (prv1,pub1)
//
// Output format: one line per vector, lowercase hex, key=value fields
// separated by single spaces. Nothing else is written to stdout.

#include <cstdio>
#include <cstddef>

#include "ed_25519.h"

namespace {

typedef unsigned char u8;

void print_hex(const u8 *data, std::size_t len) {
    static const char digits[] = "0123456789abcdef";
    for (std::size_t i = 0; i < len; ++i) {
        std::putchar(digits[data[i] >> 4]);
        std::putchar(digits[data[i] & 0x0f]);
    }
}

void field(const char *name, const u8 *data, std::size_t len) {
    std::printf(" %s=", name);
    print_hex(data, len);
}

void print_key(const u8 *seed, const u8 *pub, const u8 *prv) {
    std::printf("KEY");
    field("seed", seed, 32);
    field("pub", pub, 32);
    field("prv", prv, 64);
    std::printf("\n");
}

void print_pub(const u8 *prv, const u8 *pub) {
    std::printf("PUB");
    field("prv", prv, 64);
    field("pub", pub, 32);
    std::printf("\n");
}

void print_sign(const u8 *prv, const u8 *pub, const u8 *msg, std::size_t len, const u8 *sig) {
    std::printf("SIGN");
    field("prv", prv, 64);
    field("pub", pub, 32);
    field("msg", msg, len);
    field("sig", sig, 64);
    std::printf("\n");
}

void print_exch(const u8 *prv, const u8 *peer, const u8 *shared) {
    std::printf("EXCH");
    field("prv", prv, 64);
    field("peer", peer, 32);
    field("shared", shared, 32);
    std::printf("\n");
}

}  // namespace

int main() {
    u8 seeds[4][32] = {
        // RFC 8032 test 1
        {0x9d, 0x61, 0xb1, 0x9d, 0xef, 0xfd, 0x5a, 0x60,
         0xba, 0x84, 0x4a, 0xf4, 0x92, 0xec, 0x2c, 0xc4,
         0x44, 0x49, 0xc5, 0x69, 0x7b, 0x32, 0x69, 0x19,
         0x70, 0x3b, 0xac, 0x03, 0x1c, 0xae, 0x7f, 0x60},
        // RFC 8032 test 2
        {0x4c, 0xcd, 0x08, 0x9b, 0x28, 0xff, 0x96, 0xda,
         0x9d, 0xb6, 0xc3, 0x46, 0xec, 0x11, 0x4e, 0x0f,
         0x5b, 0x8a, 0x31, 0x9f, 0x35, 0xab, 0xa6, 0x24,
         0xda, 0x8c, 0xf6, 0xed, 0x4f, 0xb8, 0xa6, 0xfb},
        // RFC 8032 test 3
        {0xc5, 0xaa, 0x8d, 0xf4, 0x3f, 0x9f, 0x83, 0x7b,
         0xed, 0xb7, 0x44, 0x2f, 0x31, 0xdc, 0xb7, 0xb1,
         0x66, 0xd3, 0x85, 0x35, 0x07, 0x6f, 0x09, 0x4b,
         0x85, 0xce, 0x3a, 0x2e, 0x0b, 0x44, 0x58, 0xf7},
        // Synthetic seed: bytes 0x00 .. 0x1f
        {0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07,
         0x08, 0x09, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f,
         0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17,
         0x18, 0x19, 0x1a, 0x1b, 0x1c, 0x1d, 0x1e, 0x1f},
    };

    u8 pub[4][32];
    u8 prv[4][64];
    u8 derived[32];

    // 1. KEY
    for (int k = 0; k < 4; ++k) {
        ed25519_create_keypair(pub[k], prv[k], seeds[k]);
        print_key(seeds[k], pub[k], prv[k]);
    }

    // 2. PUB
    for (int k = 0; k < 4; ++k) {
        ed25519_derive_pub(derived, prv[k]);
        print_pub(prv[k], derived);
    }

    // 3. SIGN: four messages per key
    u8 msg_empty[1] = {0};
    u8 msg_72[1] = {0x72};
    u8 msg_abc[3] = {0x61, 0x62, 0x63};
    u8 msg_pattern[32];
    for (int i = 0; i < 32; ++i) {
        msg_pattern[i] = static_cast<u8>((i * 7 + 3) & 0xFF);
    }

    const u8 *msgs[4] = {msg_empty, msg_72, msg_abc, msg_pattern};
    const std::size_t msg_lens[4] = {0, 1, 3, 32};

    u8 sig[64];
    for (int k = 0; k < 4; ++k) {
        for (int m = 0; m < 4; ++m) {
            ed25519_sign(sig, msgs[m], msg_lens[m], pub[k], prv[k]);
            print_sign(prv[k], pub[k], msgs[m], msg_lens[m], sig);
        }
    }

    // 4. EXCH
    struct exch_case {
        int prv_index;
        int peer_index;
    };
    const exch_case cases[5] = {
        {0, 1},
        {1, 0},
        {2, 3},
        {3, 2},
        {0, 0},
    };

    u8 shared[32];
    for (int c = 0; c < 5; ++c) {
        ed25519_key_exchange(shared, pub[cases[c].peer_index], prv[cases[c].prv_index]);
        print_exch(prv[cases[c].prv_index], pub[cases[c].peer_index], shared);
    }

    return 0;
}
