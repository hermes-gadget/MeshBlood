// Oracle-only shim for the rweather/Crypto Ed25519 class that upstream src/Identity.cpp
// includes as <Ed25519.h> (a PlatformIO dependency not vendored in the pinned tree).
// Verification only: delegates to the pinned lib/ed25519 ed25519_verify().
#pragma once
#include <stdint.h>
#include <stddef.h>
#include "ed_25519.h"

class Ed25519 {
public:
  static bool verify(const uint8_t* sig, const uint8_t* pub,
                     const uint8_t* msg, int msg_len) {
    return ed25519_verify(sig, msg, (size_t)msg_len, pub) != 0;
  }
};
