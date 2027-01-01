// Deterministic TxtDataHelpers KATs from unmodified MeshCore, pinned at
// 0ec908371c9e3e6c9244edff323990cfcf794a88. From the MeshBlood repo root:
// g++ -std=c++17 -O1 -ffp-contract=off -I tools/oracle -I /home/ben/meshblood-work/meshcore-upstream/test/mocks -I /home/ben/meshblood-work/meshcore-upstream/src tools/oracle/txtdata_oracle.cpp -o /home/ben/.hermes/cache/scratch/meshblood-txtdata-oracle
// /home/ben/.hermes/cache/scratch/meshblood-txtdata-oracle
//
// The upstream Arduino mock has no ltoa. Supply the used base-10 overload in
// this translation unit before including the unmodified implementation.
// Arduino.h is the upstream test mock; its quoted Stream.h is the sibling mock.
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>

static char* ltoa(long value, char* out, int) {
  std::sprintf(out, "%ld", value);
  return out;
}

#include <helpers/TxtDataHelpers.cpp>

int main() {
  static_assert(sizeof(float) == sizeof(uint32_t) && std::numeric_limits<float>::is_iec559);
  const float inputs[] = {
    0.0f, -0.0f, 1.5f, -2.25f, 0.1f, 12345.678f, 2147483520.0f,
    1e-8f, 3.3f, 4.2f, 2147483648.0f, 0x1p-23f, -0.125f, 1.2345f,
    -1.2345f, 9.9996f, 7.8125f, 915.0f,
    std::numeric_limits<float>::infinity(), std::numeric_limits<float>::quiet_NaN(),
  };
  for (const float f : inputs) {
    uint32_t bits;
    std::memcpy(&bits, &f, sizeof(bits));
    // Skip ftoa3 if upstream's conversion to int would be undefined.
    const float rounded = f * 1000.0f + (f >= 0 ? 0.5f : -0.5f);
    const bool valid = rounded >= -2147483648.0f && rounded < 2147483648.0f;
    std::printf("%08X\t%s\t%s\n", static_cast<unsigned>(bits), StrHelper::ftoa(f),
                valid ? StrHelper::ftoa3(f) : "-");
  }
}
