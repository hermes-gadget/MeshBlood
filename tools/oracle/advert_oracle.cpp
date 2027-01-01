// AdvertDataHelpers KAT oracle: compiles the UNMODIFIED upstream MeshCore
// src/helpers/AdvertDataHelpers.cpp + headers and prints deterministic golden lines.
// This is a test oracle only; nothing here is part of MeshBlood's implementation.
//
// Output (no banners, one line per case, lowercase hex, key=value fields):
//   ENC   enc idx=<n> len=<len> hex=<app_data hex> [lat=<f6> lon=<f6>]
//         lat/lon are appended only when the case sets a location.
//   PARSE parse idx=<n> valid=<0|1> type=<n> hasname=<0|1> namelen=<n> namehex=<hex>
//         lat=<i32> lon=<i32> f1=<u16> f2=<u16> hasloc=<0|1>
//   TIME  time secs=<n> short=<0|1> text=<escaped text>
//         Every space in the formatted text is printed as '_' so leading/trailing
//         and doubled spaces are visible ("0 secs  from now" ->
//         "0_secs__from_now", short "0 secs " -> "0_secs_"). Replace '_' -> ' '.
//
// Build from the MeshBlood repository root (upstream checkout read-only; in this
// workspace the checkout is /home/ben/meshblood-work/meshcore-upstream):
//
//   g++ -std=c++17 -O1 -include stdio.h -include string.h \
//       -DMAX_ADVERT_DATA_SIZE=32 \
//       -I /path/to/meshcore-upstream/test/mocks \
//       -I /path/to/meshcore-upstream/src \
//       tools/oracle/advert_oracle.cpp \
//       /path/to/meshcore-upstream/src/helpers/AdvertDataHelpers.cpp \
//       -o /tmp/advert_oracle
//   /tmp/advert_oracle
//
// Why the extra flags (compile risks found by reading, not by compiling):
//   * AdvertDataHelpers.h includes <Mesh.h>; with test/mocks before src that resolves
//     to test/mocks/Mesh.h (minimal, and deliberately used so the heavy src/Mesh.h +
//     Dispatcher/Utils tree is not pulled in). That mock does not include MeshCore.h,
//     so it does not define MAX_ADVERT_DATA_SIZE; -DMAX_ADVERT_DATA_SIZE=32 supplies
//     the same value (MeshCore.h line 12). Putting src before test/mocks instead would
//     drag the real Mesh.h/Dispatcher.h into this small harness.
//   * AdvertDataHelpers.cpp includes <Arduino.h> for sprintf. The upstream mock
//     (test/mocks/Arduino.h, included via -I .../test/mocks) declares millis()/delay()
//     and pulls Stream.h (<string.h>), but it declares neither sprintf nor <stdio.h>.
//     `-include stdio.h` declares sprintf for that translation unit.
//   * AdvertDataHelpers.cpp calls memcpy in encodeTo/isValidName/the parser BEFORE its
//     `#include <Arduino.h>` on line 71. The real src/Mesh.h reaches <string.h> through
//     Dispatcher.h, but test/mocks/Mesh.h does not, so the unmodified .cpp would see an
//     undeclared memcpy; `-include string.h` declares it for both translation units.
//     No oracle-only header is added to tools/oracle (that would shadow the shared mock
//     headers for the other oracles).
//
// PARSE idx 0..5 feed back the bytes produced by ENC 0..5. The three handcrafted cases:
//   idx 6: {0x01}, len 1  -- one byte, type chat, no name flag, valid.
//   idx 7: len 3 but flags claim lat/lon ({0x11,0,0}); the backing array is 9 bytes of
//          zeros so unmodified upstream's memcpy(8) stays inside the object. Upstream
//          reads lat=lon=0 and reports valid=false because app_data_len < i; the Blood
//          parser's bounds guard stops before the read and reports the same fields.
//   idx 8: len 0 over a 1-byte backing array {0x01}: upstream reads app_data[0]
//          unconditionally (so a zero-length slice with no storage at all would read
//          out of bounds upstream); flags=0x01, valid=false, all fields zero.
//
// Authored only; NOT compiled or run by the author (the controller builds it).
#include <cstdio>
#include <cstring>
#include <string>
#include <helpers/AdvertDataHelpers.h>

static std::string to_hex(const uint8_t* p, size_t n) {
  static const char* d = "0123456789abcdef";
  std::string s;
  s.reserve(n * 2);
  for (size_t i = 0; i < n; i++) {
    s += d[(p[i] >> 4) & 0x0F];
    s += d[p[i] & 0x0F];
  }
  return s;
}

static void print_enc(int idx, const uint8_t* data, int len) {
  printf("enc idx=%d len=%d hex=%s\n", idx, len, to_hex(data, (size_t)len).c_str());
}

static void print_enc_loc(int idx, const uint8_t* data, int len, double lat, double lon) {
  printf("enc idx=%d len=%d hex=%s lat=%.6f lon=%.6f\n", idx, len,
         to_hex(data, (size_t)len).c_str(), lat, lon);
}

static void print_parse(int idx, const uint8_t* data, uint8_t len) {
  AdvertDataParser p(data, len);
  const char* nm = p.getName();
  size_t nlen = strlen(nm);
  printf("parse idx=%d valid=%d type=%d hasname=%d namelen=%zu namehex=%s "
         "lat=%d lon=%d f1=%u f2=%u hasloc=%d\n",
         idx, p.isValid() ? 1 : 0, (int)p.getType(), p.hasName() ? 1 : 0, nlen,
         to_hex((const uint8_t*)nm, nlen).c_str(), (int)p.getIntLat(),
         (int)p.getIntLon(), (unsigned)p.getFeat1(), (unsigned)p.getFeat2(),
         p.hasLatLon() ? 1 : 0);
}

int main() {
  uint8_t enc[6][MAX_ADVERT_DATA_SIZE];
  memset(enc, 0, sizeof(enc));
  uint8_t enc_len[6];
  memset(enc_len, 0, sizeof(enc_len));

  // 0: chat, no name.
  {
    AdvertDataBuilder b(ADV_TYPE_CHAT);
    enc_len[0] = b.encodeTo(enc[0]);
    print_enc(0, enc[0], enc_len[0]);
  }
  // 1: chat + name "Hello".
  {
    AdvertDataBuilder b(ADV_TYPE_CHAT, "Hello");
    enc_len[1] = b.encodeTo(enc[1]);
    print_enc(1, enc[1], enc_len[1]);
  }
  // 2: repeater + name "RPT-1" + lat 51.5 lon -0.125 (both exactly representable).
  {
    AdvertDataBuilder b(ADV_TYPE_REPEATER, "RPT-1", 51.5, -0.125);
    enc_len[2] = b.encodeTo(enc[2]);
    print_enc_loc(2, enc[2], enc_len[2], 51.5, -0.125);
  }
  // 3: room + name "My Room" + feat1 0x1234 + feat2 0x5678.
  {
    AdvertDataBuilder b(ADV_TYPE_ROOM, "My Room");
    b.setFeat1(0x1234);
    b.setFeat2(0x5678);
    enc_len[3] = b.encodeTo(enc[3]);
    print_enc(3, enc[3], enc_len[3]);
  }
  // 4: sensor + 28 'A', U+20AC (3-byte UTF-8), 9 'A' = a 40-byte name that exceeds
  // MAX_ADVERT_DATA_SIZE. With i=1 the prefix limit is 31 bytes: the 3-byte char ends
  // exactly at byte 31 and is kept, the 9 trailing 'A's are dropped (len 32).
  {
    std::string long_name(28, 'A');
    long_name += "\xE2\x82\xAC";
    long_name += std::string(9, 'A');
    AdvertDataBuilder b(ADV_TYPE_SENSOR, long_name.c_str());
    enc_len[4] = b.encodeTo(enc[4]);
    print_enc(4, enc[4], enc_len[4]);
  }
  // 5: chat + lat/lon + name "Loc" + feat1 0x00FF only (no feat2).
  {
    AdvertDataBuilder b(ADV_TYPE_CHAT, "Loc", 51.5, -0.125);
    b.setFeat1(0x00FF);
    enc_len[5] = b.encodeTo(enc[5]);
    print_enc_loc(5, enc[5], enc_len[5], 51.5, -0.125);
  }

  // Parse back every encoded blob with the same length.
  for (int i = 0; i < 6; i++) {
    print_parse(i, enc[i], enc_len[i]);
  }

  // 6: 1-byte blob {0x01}: type chat, no flags.
  {
    uint8_t one[1] = {0x01};
    print_parse(6, one, 1);
  }
  // 7: flags claim lat/lon but app_data_len is 3: valid=false, hasloc=1.
  {
    uint8_t trunc[9] = {0x11, 0, 0, 0, 0, 0, 0, 0, 0};
    print_parse(7, trunc, 3);
  }
  // 8: app_data_len 0 (backing array has one byte because upstream reads app_data[0]).
  {
    uint8_t empty_len[1] = {0x01};
    print_parse(8, empty_len, 0);
  }

  static const int32_t times[] = {0, 5, 59, 60, 61, 3599, 3600, 86399, 86400,
                                  -5, -90, -7200, -90000};
  for (size_t i = 0; i < sizeof(times) / sizeof(times[0]); i++) {
    for (int s = 0; s < 2; s++) {
      char dest[64];
      AdvertTimeHelper::formatRelativeTimeDiff(dest, times[i], s != 0);
      std::string escaped;
      for (const char* q = dest; *q != 0; q++) {
        escaped += (*q == ' ') ? '_' : *q;
      }
      printf("time secs=%d short=%d text=%s\n", (int)times[i], s, escaped.c_str());
    }
  }
  return 0;
}
