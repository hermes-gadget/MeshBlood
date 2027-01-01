// Upstream MeshCore Packet oracle (controller-owned harness).
// Compiles the unmodified upstream src/Packet.cpp against this directory's
// SHA256.h (real SHA-256) and prints deterministic golden vectors.
#include <cstdio>
#include <cstring>
#include <string>
#include "Packet.h"
#include "SHA256.h"

using namespace mesh;

static std::string hex(const uint8_t* p, size_t n) {
  static const char* d = "0123456789abcdef";
  std::string s;
  for (size_t i = 0; i < n; i++) { s += d[p[i] >> 4]; s += d[p[i] & 15]; }
  return s;
}

static std::string parseHex(const std::string& s) {
  std::string out;
  for (size_t i = 0; i + 1 < s.size(); i += 2) {
    auto v = [](char c) -> int { return c >= 'a' ? c - 'a' + 10 : (c >= 'A' ? c - 'A' + 10 : c - '0'); };
    out += (char)((v(s[i]) << 4) | v(s[i + 1]));
  }
  return out;
}

static void dumpPacket(const char* name, const Packet& p) {
  uint8_t blob[300];
  uint8_t h[8];
  memset(blob, 0, sizeof(blob));
  uint8_t n = p.writeTo(blob);
  p.calculatePacketHash(h);
  printf("PKT|%s|header=%u|path_len=%u|payload_len=%u|route=%u|flood=%d|direct=%d|tcodes=%d|ptype=%u|ver=%u|phsize=%u|phcount=%u|phbytes=%u|rawlen=%d|write=%s|hash=%s|write_n=%u\n",
         name, (unsigned)p.header, (unsigned)p.path_len, (unsigned)p.payload_len,
         (unsigned)p.getRouteType(), (int)p.isRouteFlood(), (int)p.isRouteDirect(),
         (int)p.hasTransportCodes(), (unsigned)p.getPayloadType(), (unsigned)p.getPayloadVer(),
         (unsigned)p.getPathHashSize(), (unsigned)p.getPathHashCount(), (unsigned)p.getPathByteLen(),
         p.getRawLength(), hex(blob, n).c_str(), hex(h, 8).c_str(), (unsigned)n);
}

static void readCase(const char* name, const std::string& blobhex) {
  std::string blob = parseHex(blobhex);
  Packet p;
  p.payload_len = 0xAAAA;  // sentinel: readFrom must overwrite on success
  p.path_len = 0xBEEF;
  bool ok = p.readFrom((const uint8_t*)blob.data(), (uint8_t)blob.size());
  if (!ok) { printf("READ|%s|input=%s|ok=0\n", name, blobhex.c_str()); return; }
  uint8_t out[300];
  memset(out, 0, sizeof(out));
  uint8_t n = p.writeTo(out);
  uint8_t h[8];
  p.calculatePacketHash(h);
  printf("READ|%s|input=%s|ok=1|header=%u|path_len=%u|payload_len=%u|tc0=%u|tc1=%u|path=%s|payload=%s|roundtrip=%s|hash=%s\n",
         name, blobhex.c_str(), (unsigned)p.header, (unsigned)p.path_len, (unsigned)p.payload_len,
         (unsigned)p.transport_codes[0], (unsigned)p.transport_codes[1],
         hex(p.path, p.getPathByteLen()).c_str(), hex(p.payload, p.payload_len).c_str(),
         hex(out, n).c_str(), hex(h, 8).c_str());
}

int main() {
  // SHA-256 sanity: FIPS 180-4 "abc"
  {
    SHA256 s;
    uint8_t out[32];
    s.update((const uint8_t*)"abc", 3);
    s.finalize(out, 32);
    printf("SHA|abc|%s\n", hex(out, 32).c_str());
  }

  // 1. simple flood advert, no path
  {
    Packet p;
    p.header = ROUTE_TYPE_FLOOD | (PAYLOAD_TYPE_ADVERT << PH_TYPE_SHIFT) | (PAYLOAD_VER_1 << PH_VER_SHIFT);
    p.payload_len = 0;
    dumpPacket("flood_advert_empty", p);
  }
  // 2. direct ack, 1-byte payload
  {
    Packet p;
    p.header = ROUTE_TYPE_DIRECT | (PAYLOAD_TYPE_ACK << PH_TYPE_SHIFT);
    p.payload_len = 1;
    p.payload[0] = 0xAB;
    dumpPacket("direct_ack_1", p);
  }
  // 3. flood txt, payload 5 bytes
  {
    Packet p;
    p.header = ROUTE_TYPE_FLOOD | (PAYLOAD_TYPE_TXT_MSG << PH_TYPE_SHIFT);
    p.payload_len = 5;
    for (int i = 0; i < 5; i++) p.payload[i] = (uint8_t)(0x10 + i);
    dumpPacket("flood_txt_5", p);
  }
  // 4. transport direct with codes
  {
    Packet p;
    p.header = ROUTE_TYPE_TRANSPORT_DIRECT | (PAYLOAD_TYPE_REQ << PH_TYPE_SHIFT);
    p.transport_codes[0] = 0x1234;
    p.transport_codes[1] = 0xBEEF;
    p.payload_len = 2;
    p.payload[0] = 0xDE; p.payload[1] = 0xAD;
    dumpPacket("transport_direct", p);
  }
  // 5. transport flood with a 2-byte-hash path of 3 hops
  {
    Packet p;
    p.header = ROUTE_TYPE_TRANSPORT_FLOOD | (PAYLOAD_TYPE_PATH << PH_TYPE_SHIFT);
    p.transport_codes[0] = 0;
    p.transport_codes[1] = 1;
    p.setPathHashSizeAndCount(2, 3);
    for (int i = 0; i < 6; i++) p.path[i] = (uint8_t)(0xA0 + i);
    p.payload_len = 3;
    p.payload[0] = 1; p.payload[1] = 2; p.payload[2] = 3;
    dumpPacket("transport_flood_path2x3", p);
  }
  // 6. TRACE packet (hash covers path_len too)
  {
    Packet p;
    p.header = ROUTE_TYPE_DIRECT | (PAYLOAD_TYPE_TRACE << PH_TYPE_SHIFT);
    p.setPathHashSizeAndCount(1, 2);
    p.path[0] = 0x11; p.path[1] = 0x22;
    p.payload_len = 4;
    p.payload[0] = 0x55; p.payload[1] = 0x66; p.payload[2] = 0x77; p.payload[3] = 0x88;
    dumpPacket("direct_trace", p);
  }
  // 7. max path (hash size 1, count 64 = 64 bytes) and max payload 184
  {
    Packet p;
    p.header = ROUTE_TYPE_FLOOD | (PAYLOAD_TYPE_GRP_TXT << PH_TYPE_SHIFT) | (PAYLOAD_VER_1 << PH_VER_SHIFT);
    p.setPathHashSizeAndCount(1, 64);
    for (int i = 0; i < 64; i++) p.path[i] = (uint8_t)i;
    p.payload_len = MAX_PACKET_PAYLOAD;
    for (int i = 0; i < MAX_PACKET_PAYLOAD; i++) p.payload[i] = (uint8_t)(i * 3 + 1);
    dumpPacket("max_path64_payload184", p);
  }
  // 8. hash size 3, count 21 (63 bytes)
  {
    Packet p;
    p.header = ROUTE_TYPE_DIRECT | (PAYLOAD_TYPE_RESPONSE << PH_TYPE_SHIFT);
    p.setPathHashSizeAndCount(3, 21);
    for (int i = 0; i < 63; i++) p.path[i] = (uint8_t)(0x30 + i);
    p.payload_len = 7;
    for (int i = 0; i < 7; i++) p.payload[i] = (uint8_t)(0x70 + i);
    dumpPacket("direct_hash3x21", p);
  }
  // 9. marked do-not-retransmit (header 0xFF): fields decode as route 3, type 15, ver 3
  {
    Packet p;
    p.header = 0xFF;
    p.payload_len = 1; p.payload[0] = 0;
    dumpPacket("marked_dnr", p);
  }
  // 10. path hash count 0 with hash size 2 (path_len = 0x40)
  {
    Packet p;
    p.header = ROUTE_TYPE_FLOOD | (PAYLOAD_TYPE_ANON_REQ << PH_TYPE_SHIFT);
    p.path_len = 0x40;
    p.payload_len = 0;
    dumpPacket("path_hs2_count0", p);
  }

  // readFrom cases built from the encoder, so no hand-encoded vectors
  auto roundtrip = [](const char* name, Packet& p) {
    uint8_t b[300];
    uint8_t n = p.writeTo(b);
    readCase(name, hex(b, n));
  };
  {
    Packet p;
    p.header = ROUTE_TYPE_FLOOD | (PAYLOAD_TYPE_TXT_MSG << PH_TYPE_SHIFT);
    p.payload_len = 3; p.payload[0] = 1; p.payload[1] = 2; p.payload[2] = 3;
    roundtrip("rt_flood_txt", p);
  }
  {
    Packet p;
    p.header = ROUTE_TYPE_DIRECT | (PAYLOAD_TYPE_ACK << PH_TYPE_SHIFT);
    p.setPathHashSizeAndCount(2, 2);
    p.path[0] = 0xAA; p.path[1] = 0xBB; p.path[2] = 0xCC; p.path[3] = 0xDD;
    p.payload_len = 1; p.payload[0] = 0x99;
    roundtrip("rt_direct_path2x2", p);
  }
  {
    Packet p;
    p.header = ROUTE_TYPE_TRANSPORT_FLOOD | (PAYLOAD_TYPE_GRP_DATA << PH_TYPE_SHIFT);
    p.transport_codes[0] = 0x0001; p.transport_codes[1] = 0x0203;
    p.payload_len = 4; p.payload[0] = 9; p.payload[1] = 8; p.payload[2] = 7; p.payload[3] = 6;
    roundtrip("rt_transport_flood", p);
  }
  // Byte-identical re-encode of a TRACE packet (hash covers path_len too)
  {
    Packet p;
    p.header = ROUTE_TYPE_DIRECT | (PAYLOAD_TYPE_TRACE << PH_TYPE_SHIFT);
    p.setPathHashSizeAndCount(1, 1);
    p.path[0] = 0x7E;
    p.payload_len = 2; p.payload[0] = 0x01; p.payload[1] = 0x02;
    roundtrip("rt_trace", p);
  }
  // invalid encodings
  readCase("bad_no_payload", "2100");
  readCase("bad_hash_size4", "2100c0");
  readCase("bad_path_bytes_overflow", "21a8");
  readCase("bad_truncated_path", "2182aabbccdd");
  {
    std::string big = "2100";
    for (int i = 0; i < 185; i++) big += "5a";
    readCase("bad_payload_185", big);
  }
  readCase("bad_hash_size4_with_codes", "00aabbccddc0");
  return 0;
}
