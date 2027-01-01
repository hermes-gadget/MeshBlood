// MeshBlood upstream Mesh differential oracle (authoring only; UNVERIFIED — never
// compiled by its author). The controller builds and iterates.
//
// Build (unmodified upstream sources; tools/oracle sits BEFORE upstream/test/mocks so
// the real AES.h and SHA256.h win over the upstream no-op mocks):
//
//   g++ -std=c++17 -O1 \
//     -I /home/ben/meshblood-work/meshcore-upstream/src \
//     -I /home/ben/projects/MeshBlood/tools/oracle \
//     -I /home/ben/meshblood-work/meshcore-upstream \
//     -I /home/ben/meshblood-work/meshcore-upstream/lib/ed25519 \
//     -I /home/ben/meshblood-work/meshcore-upstream/test/mocks \
//     /home/ben/projects/MeshBlood/tools/oracle/mesh_oracle.cpp \
//     /home/ben/meshblood-work/meshcore-upstream/src/Mesh.cpp \
//     /home/ben/meshblood-work/meshcore-upstream/src/Dispatcher.cpp \
//     /home/ben/meshblood-work/meshcore-upstream/src/Packet.cpp \
//     /home/ben/meshblood-work/meshcore-upstream/src/Utils.cpp \
//     /home/ben/meshblood-work/meshcore-upstream/src/Identity.cpp \
//     /home/ben/meshblood-work/meshcore-upstream/lib/ed25519/*.c \
//     -o /tmp/mesh_oracle
//
// TWO BUILD BLOCKERS in src/Identity.cpp that the prompt's command does not cover:
//
//  1. `-I .../lib/ed25519` is REQUIRED. Identity.cpp does `#include <ed_25519.h>` and
//     that header only exists at upstream/lib/ed25519/ed_25519.h (this harness includes
//     it too, for the seed -> keypair step).
//
//  2. `Ed25519.h` DOES NOT EXIST anywhere in the pinned upstream tree. Identity.cpp
//     does `#include <Ed25519.h>` and calls `Ed25519::verify(sig, pub_key, message,
//     msg_len)`, which upstream gets from the rweather/Crypto PlatformIO dependency
//     (platformio.ini: `rweather/Crypto @ ^0.4.0`). Nothing in upstream/src,
//     upstream/lib or upstream/test/mocks provides it, so Identity.cpp cannot compile
//     as-is. It needs this header-only shim at tools/oracle/Ed25519.h (NOT written
//     here — this task was scoped to AES.h + mesh_oracle.cpp only):
//
//       #pragma once
//       #include <stdint.h>
//       #include <stddef.h>
//       #include "ed_25519.h"
//       class Ed25519 {
//       public:
//         static bool verify(const uint8_t* sig, const uint8_t* pub,
//                            const uint8_t* msg, int msg_len) {
//           return ed25519_verify(sig, msg, (size_t)msg_len, pub) != 0;
//         }
//       };
//
//     (rweather's signature order is (signature, publicKey, message, messageLength);
//     ed_25519.h's is ed25519_verify(signature, message, message_length, public_key).
//     tools/oracle precedes test/mocks on the include path, so the shim resolves.)
//     Without Identity.cpp the scenario cannot link: Mesh.cpp needs Identity::verify,
//     LocalIdentity::sign, LocalIdentity::calcSharedSecret and Identity::Identity().
//
// Other notes: upstream Mesh's ctor is protected (Mesh.h:37-176), so MockMesh exposes
// it; Mesh::onRecvPacket is protected, so MockMesh::deliver() trampolines into it.
// Mesh's ctor initialiser list order (_rng, _rtc) does not match its declaration
// order (_rtc, _rng) — a -Wreorder warning only.
//
// ---------------------------------------------------------------------------
// Scenario. Mocks: RNG::random fills dest[i] = i (so RNG::nextInt(min,max) is
// deterministic: 0x03020100 % (max-min) + min, never called here), RTC 0x11223344,
// MillisecondClock::getMillis() = 0, Radio::getEstAirtimeFor(len) = 2*len,
// getRetransmitDelay 100, getDirectRetransmitDelay 0, getExtraAckTransmitCount 0,
// allowPacketForward knob (false until step D). Packets come from a MockManager pool
// whose slots are zeroed on allocNew (Packet's ctor leaves path[]/payload[]/_snr
// indeterminate, which would otherwise leak into the trace).
//
// Identities: seed(S)[i] = (S + 7*i) & 0xFF; self = seed(1), peer = seed(101);
// ed25519_create_keypair -> LocalIdentity::readFrom(prv||pub, 96) (prv_key is private
// upstream, readFrom is the public door). peer shared secret = 0x40+i, group channel
// hash 0x5A with secret 0x60+i.
//
// Lines are "step=<letter> key=value ..." (lowercase hex for byte strings and for
// action/crc/tag/auth/ts, decimal for counts and lengths). Every line ends with
// " hooks=<cumulative on*Recv hook calls so far>"; a step that triggered a hook also
// prints " hook=<name> <hook fields>" for each new call. A step that fired no hook has
// no " hook=" field and its hooks= count is unchanged.
//
//   kat enc key=.. pt=.. ct=..      AES-128 FIPS-197 C.1 known answer
//   kat dec ct=.. pt=..             decrypt back
//   A  createAdvert(self, {AA,BB,CC})            plen hdr hex
//   B  sendFlood(advert, 500, 1)                 q_hdr q_pri q_delay q_plen q_phs seen
//   C  peer createDatagram(TXT_MSG, dest=self, peer_secret, {31,32,33}), flood phs 1
//                                                 action hook=peer_data typ data dnr
//   D  allowPacketForward=true; peer advert (fresh), flood phs 1
//                                                 action path_count path_hash hook=advert ts id app
//   E  the same advert bytes again                action seen (hooks unchanged)
//   F  createAck({11,22,33,44}), flood phs 1      action hook=ack crc
//   G  createGroupDatagram(GRP_TXT, channel, {47,48}) flood phs 1
//                                                 action hook=group typ data chash
//   H  peer createAnonDatagram(ANON_REQ, peer, dest=self, ECDH secret, {61,62}) flood phs 1
//                                                 action hook=anon sender data dnr
//   I  createTrace(tag A1B2C3D4, auth 01020304, flags 00) + path entries in the payload
//      {self_hash, 0x77}, path_len=2 -> trace reached end of path
//                                                 action hook=trace tag auth flags path_len snrs hashes
//   J  same, path_len=0, _snr=6 -> self is the next hop and allows forwarding
//                                                 action snr_byte path_len
//   K  createPathReturn(dest=self, peer_secret, path={09}, path_len 1, extra_type 0,
//      extra={55,66})                             plen hex
//
// Details that the Blood side must mirror exactly:
//  - Step B: queueOutbound records (header, priority, scheduled_for = millis()+delay,
//    payload_len, getPathHashSize()); at millis()=0 q_delay == the 500 ms delay.
//  - Step C: data is the full 16-byte decrypted block (3 real bytes + 13 zero pad
//    bytes) because Utils::decrypt returns whole blocks. Header is rewritten to
//    ROUTE_TYPE_FLOOD with setPathHashSizeAndCount(1, 0) by the harness before the call.
//  - Step D: hdr/path are mutated by onRecvPacket (hash appended, count 1), so the
//    incoming copy is snapshotted BEFORE the call and that snapshot is fed again at E.
//  - Step H: the ANON_REQ branch recomputes the secret itself via
//    self_id.calcSharedSecret(secret, sender), so the harness encrypts with the real
//    ECDH secret (self.self_id.calcSharedSecret(anon_secret, peer_id)); the mock's
//    0x40+i secret would simply fail the MAC.
//  - Steps I/J: TRACE path entries live in the PAYLOAD, as Mesh::sendDirect() puts
//    them there (payload += entries, payload_len += n). The TRACE recv branch uses
//    path_len as a plain hop COUNTER (offset = path_len << (flags & 3)), NOT as the
//    new-scheme encoded byte, so setPathHashSizeAndCount must not be used here. The
//    header must be ROUTE_TYPE_DIRECT (that is what selects the TRACE branch).
//    flags 0x00 => path_sz 0 => 1-byte hash entries. pkt->path carries only the
//    per-hop SNR bytes (zero-filled here for I; J appends (int8_t)(getSNR()*4) = 6).
//    The harness calls createTrace and edits the packet instead of sendDirect(),
//    because sendDirect() would markSeen() it and set path_len = 0 itself.
//  - Step K: extra_len = 2, so createPathReturn takes the extra branch and never calls
//    getRNG()->random() (the RNG stub is still installed for the extra_len==0 path).
//    The secret argument is the same mock peer secret as step C.
//  - getDirectRetransmitDelay returns 0 here (per the task brief), so step J's action
//    is ACTION_RETRANSMIT_DELAYED(5, 0) = 06000000; docs/core-translation.md writes
//    "RETRANSMIT_DELAYED(5,100)". direct_retx_delay is a knob on MockMesh: set it to
//    100 to get 06000064 if the doc's value is the intended one.

#include <cstdio>
#include <cstring>
#include <cstdint>
#include <string>
#include <vector>

#include <Mesh.h>                       // upstream src (pulls Dispatcher.h, Identity.h, Packet.h, Utils.h)
#include <helpers/SimpleMeshTables.h>   // upstream src
#include <AES.h>                        // tools/oracle: real FIPS-197 AES-128
#include <ed_25519.h>                   // upstream lib/ed25519 (needs -I .../lib/ed25519)

using namespace mesh;

// ---------------------------------------------------------------------------
// Trace formatting (lowercase hex, no banners, stdout only)
// ---------------------------------------------------------------------------

static std::string hx(const uint8_t* p, int n) {
  static const char* digits = "0123456789abcdef";
  std::string s;
  s.reserve((size_t)n * 2);
  for (int i = 0; i < n; i++) {
    s += digits[(p[i] >> 4) & 0x0F];
    s += digits[p[i] & 0x0F];
  }
  return s;
}

static std::string h8(unsigned v) {
  char b[8];
  snprintf(b, sizeof(b), "%02x", v & 0xFFu);
  return std::string(b);
}

static std::string h32(uint32_t v) {
  char b[16];
  snprintf(b, sizeof(b), "%08x", (unsigned)v);
  return std::string(b);
}

static std::string num(unsigned long v) {
  char b[32];
  snprintf(b, sizeof(b), "%lu", v);
  return std::string(b);
}

// ---------------------------------------------------------------------------
// Mocks
// ---------------------------------------------------------------------------

class MockClock : public MillisecondClock {
public:
  unsigned long now = 0;
  unsigned long getMillis() override { return now; }
};

class MockRng : public RNG {
public:
  int random_calls = 0;
  // Deterministic fill: i-th byte = i (so nextInt() is fixed too).
  void random(uint8_t* dest, size_t sz) override {
    random_calls++;
    for (size_t i = 0; i < sz; i++) dest[i] = (uint8_t)(i & 0xFF);
  }
};

class MockRtc : public RTCClock {
public:
  uint32_t now;
  explicit MockRtc(uint32_t t) : now(t) {}
  uint32_t getCurrentTime() override { return now; }
  void setCurrentTime(uint32_t t) override { now = t; }
};

class MockRadio : public Radio {
public:
  int recv_raw_calls = 0;
  int start_send_calls = 0;

  int recvRaw(uint8_t* bytes, int sz) override {
    (void)bytes;
    (void)sz;
    recv_raw_calls++;
    return 0;
  }
  uint32_t getEstAirtimeFor(int len_bytes) override {
    return (uint32_t)len_bytes * 2u;
  }
  float packetScore(float snr, int packet_len) override {
    (void)snr;
    (void)packet_len;
    return 0.5f;
  }
  bool startSendRaw(const uint8_t* bytes, int len) override {
    (void)bytes;
    (void)len;
    start_send_calls++;
    return true;
  }
  bool isSendComplete() override { return true; }
  void onSendFinished() override {}
  bool isInRecvMode() const override { return true; }
  bool isReceiving() override { return false; }
  float getLastRSSI() const override { return -90.0f; }
  float getLastSNR() const override { return 6.0f; }
};

class MockManager : public PacketManager {
public:
  static const int POOL_SIZE = 64;

  struct OutEntry {
    Packet* packet;
    uint8_t priority;
    uint32_t scheduled_for;
    uint16_t payload_len;
    uint8_t phs;
  };

  Packet pool[POOL_SIZE];
  bool used[POOL_SIZE];
  std::vector<OutEntry> outbound;
  std::vector<Packet*> inbound;

  MockManager() { memset(used, 0, sizeof(used)); }

  Packet* allocNew() override {
    for (int i = 0; i < POOL_SIZE; i++) {
      if (!used[i]) {
        // Packet's ctor only sets header/path_len/payload_len; zero the slot so
        // path[]/payload[]/_snr/transport_codes cannot leak into the trace.
        memset((void*)&pool[i], 0, sizeof(Packet));
        used[i] = true;
        return &pool[i];
      }
    }
    return NULL;
  }

  void free(Packet* packet) override {
    for (int i = 0; i < POOL_SIZE; i++) {
      if (packet == &pool[i]) {
        used[i] = false;
        return;
      }
    }
  }

  void queueOutbound(Packet* packet, uint8_t priority, uint32_t scheduled_for) override {
    OutEntry e;
    e.packet = packet;
    e.priority = priority;
    e.scheduled_for = scheduled_for;
    e.payload_len = packet->payload_len;
    e.phs = packet->getPathHashSize();
    outbound.push_back(e);
  }

  Packet* getNextOutbound(uint32_t now) override {
    int best = -1;
    for (int i = 0; i < (int)outbound.size(); i++) {
      if (outbound[i].scheduled_for > now) continue;
      if (best < 0 || outbound[i].priority < outbound[best].priority) best = i;
    }
    if (best < 0) return NULL;
    Packet* p = outbound[best].packet;
    outbound.erase(outbound.begin() + best);
    return p;
  }

  int getOutboundCount(uint32_t now) const override {
    int n = 0;
    for (size_t i = 0; i < outbound.size(); i++) {
      if (outbound[i].scheduled_for <= now) n++;
    }
    return n;
  }

  int getOutboundTotal() const override { return (int)outbound.size(); }

  int getFreeCount() const override {
    int n = 0;
    for (int i = 0; i < POOL_SIZE; i++) {
      if (!used[i]) n++;
    }
    return n;
  }

  Packet* getOutboundByIdx(int i) override {
    if (i < 0 || i >= (int)outbound.size()) return NULL;
    return outbound[i].packet;
  }

  Packet* removeOutboundByIdx(int i) override {
    if (i < 0 || i >= (int)outbound.size()) return NULL;
    Packet* p = outbound[i].packet;
    outbound.erase(outbound.begin() + i);
    return p;
  }

  void queueInbound(Packet* packet, uint32_t scheduled_for) override {
    (void)scheduled_for;
    inbound.push_back(packet);
  }

  Packet* getNextInbound(uint32_t now) override {
    (void)now;
    if (inbound.empty()) return NULL;
    Packet* p = inbound.front();
    inbound.erase(inbound.begin());
    return p;
  }
};

struct Event {
  std::string name;
  std::string text;   // already formatted "key=value ..." fields
};

class MockMesh : public Mesh {
public:
  // ---- knobs ---------------------------------------------------------
  bool allow_fwd = false;          // allowPacketForward()
  uint32_t retx_delay = 100;       // getRetransmitDelay()
  uint32_t direct_retx_delay = 0;  // getDirectRetransmitDelay()  (see header: doc says (5,100))
  uint32_t cad_retry_delay = 240;  // getCADFailRetryDelay() (loop() never runs here)
  uint8_t peer_hash = 0;           // searchPeersByHash() match byte
  uint8_t group_hash = 0x5A;       // searchChannelsByHash() match byte
  uint8_t group_secret[PUB_KEY_SIZE];

  std::vector<Event> events;

  MockMesh(Radio& radio, MillisecondClock& ms, RNG& rng, RTCClock& rtc, PacketManager& mgr,
           MeshTables& tables)
    : Mesh(radio, ms, rng, rtc, mgr, tables) {
    memset(group_secret, 0, sizeof(group_secret));
  }

  // Mesh::onRecvPacket is protected upstream; this is the harness door.
  DispatcherAction deliver(Packet* pkt) { return Mesh::onRecvPacket(pkt); }

  // ---- Mesh virtuals -------------------------------------------------
  bool allowPacketForward(const Packet* packet) override {
    (void)packet;
    return allow_fwd;
  }
  uint32_t getRetransmitDelay(const Packet* packet) override {
    (void)packet;
    return retx_delay;
  }
  uint32_t getDirectRetransmitDelay(const Packet* packet) override {
    (void)packet;
    return direct_retx_delay;
  }
  uint8_t getExtraAckTransmitCount() const override { return 0; }
  uint32_t getCADFailRetryDelay() const override { return cad_retry_delay; }

  int searchPeersByHash(const uint8_t* hash) override {
    return (hash[0] == peer_hash) ? 1 : 0;
  }

  void getPeerSharedSecret(uint8_t* dest_secret, int peer_idx) override {
    (void)peer_idx;
    for (int i = 0; i < PUB_KEY_SIZE; i++) dest_secret[i] = (uint8_t)(0x40 + i);
  }

  int searchChannelsByHash(const uint8_t* hash, GroupChannel channels[], int max_matches) override {
    if (max_matches < 1 || hash[0] != group_hash) return 0;
    channels[0].hash[0] = group_hash;
    memcpy(channels[0].secret, group_secret, PUB_KEY_SIZE);
    return 1;
  }

  // ---- hooks (recorded, printed by emit()) ---------------------------
  void onPeerDataRecv(Packet* packet, uint8_t type, int sender_idx, const uint8_t* secret,
                      uint8_t* data, size_t len) override {
    (void)packet;
    (void)sender_idx;
    (void)secret;
    Event e;
    e.name = "peer_data";
    e.text = "typ=" + h8(type) + " data=" + hx(data, (int)len);
    events.push_back(e);
  }

  void onAdvertRecv(Packet* packet, const Identity& id, uint32_t timestamp, const uint8_t* app_data,
                    size_t app_data_len) override {
    (void)packet;
    Event e;
    e.name = "advert";
    e.text = "ts=" + h32(timestamp) + " id=" + hx(id.pub_key, PUB_KEY_SIZE) +
             " app=" + hx(app_data, (int)app_data_len);
    events.push_back(e);
  }

  void onGroupDataRecv(Packet* packet, uint8_t type, const GroupChannel& channel, uint8_t* data,
                       size_t len) override {
    (void)packet;
    Event e;
    e.name = "group";
    e.text = "typ=" + h8(type) + " data=" + hx(data, (int)len) + " chash=" + h8(channel.hash[0]);
    events.push_back(e);
  }

  void onAnonDataRecv(Packet* packet, const uint8_t* secret, const Identity& sender, uint8_t* data,
                      size_t len) override {
    (void)packet;
    (void)secret;
    Event e;
    e.name = "anon";
    e.text = "sender=" + hx(sender.pub_key, PUB_KEY_SIZE) + " data=" + hx(data, (int)len);
    events.push_back(e);
  }

  void onTraceRecv(Packet* packet, uint32_t tag, uint32_t auth_code, uint8_t flags,
                   const uint8_t* path_snrs, const uint8_t* path_hashes, uint8_t path_len) override {
    (void)packet;
    Event e;
    e.name = "trace";
    e.text = "tag=" + h32(tag) + " auth=" + h32(auth_code) + " flags=" + h8(flags) +
             " path_len=" + num(path_len) + " snrs=" + hx(path_snrs, (int)path_len) +
             " hashes=" + hx(path_hashes, (int)path_len);
    events.push_back(e);
  }

  bool onPeerPathRecv(Packet* packet, int sender_idx, const uint8_t* secret, uint8_t* path,
                      uint8_t path_len, uint8_t extra_type, uint8_t* extra,
                      uint8_t extra_len) override {
    (void)packet;
    (void)sender_idx;
    (void)secret;
    const int hash_bytes = (int)((path_len & 63) * (uint8_t)((path_len >> 6) + 1));
    Event e;
    e.name = "peer_path";
    e.text = "path_len=" + h8(path_len) + " path=" + hx(path, hash_bytes) +
             " extra_type=" + h8(extra_type) + " extra=" + hx(extra, (int)extra_len);
    events.push_back(e);
    return false;   // never ask Mesh for a reciprocal return path
  }

  void onPathRecv(Packet* packet, Identity& sender, uint8_t* path, uint8_t path_len,
                  uint8_t extra_type, uint8_t* extra, uint8_t extra_len) override {
    (void)packet;
    (void)sender;
    (void)path;
    (void)path_len;
    (void)extra_type;
    (void)extra;
    (void)extra_len;
    Event e;
    e.name = "path";
    events.push_back(e);   // declared upstream, never called by Mesh.cpp
  }

  void onControlDataRecv(Packet* packet) override {
    Event e;
    e.name = "control";
    e.text = "hdr=" + h8(packet->header) + " plen=" + num(packet->payload_len);
    events.push_back(e);
  }

  void onRawDataRecv(Packet* packet) override {
    Event e;
    e.name = "raw";
    e.text = "plen=" + num(packet->payload_len);
    events.push_back(e);
  }

  void onAckRecv(Packet* packet, uint32_t ack_crc) override {
    (void)packet;
    Event e;
    e.name = "ack";
    e.text = "crc=" + h32(ack_crc);
    events.push_back(e);
  }
};

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

// Locally generated packets get flood routing with 1-byte path hashes, 0 hops.
static void set_flood_phs1(Packet* p) {
  p->header = (uint8_t)((p->header & (uint8_t)(~PH_ROUTE_MASK)) | ROUTE_TYPE_FLOOD);
  p->setPathHashSizeAndCount(1, 0);
}

// TRACE packets need ROUTE_TYPE_DIRECT, and path_len must stay a plain hop counter
// (the TRACE branch reads it as one; it is not the new-scheme encoded byte).
static void set_direct_trace(Packet* p) {
  p->header = (uint8_t)((p->header & (uint8_t)(~PH_ROUTE_MASK)) | ROUTE_TYPE_DIRECT);
}

// seed(S)[i] = (S + 7*i) & 0xFF -> ed25519 keypair -> LocalIdentity.
static LocalIdentity make_identity(uint8_t S) {
  uint8_t seed[SEED_SIZE];
  for (int i = 0; i < SEED_SIZE; i++) seed[i] = (uint8_t)((S + 7 * i) & 0xFF);

  uint8_t pub[PUB_KEY_SIZE];
  uint8_t prv[PRV_KEY_SIZE];
  ed25519_create_keypair(pub, prv, seed);

  // LocalIdentity::prv_key is private upstream; readFrom(prv||pub, 96) is the
  // public entry point (Identity.cpp: len == PRV_KEY_SIZE + PUB_KEY_SIZE).
  uint8_t blob[PRV_KEY_SIZE + PUB_KEY_SIZE];
  memcpy(blob, prv, PRV_KEY_SIZE);
  memcpy(blob + PRV_KEY_SIZE, pub, PUB_KEY_SIZE);
  LocalIdentity id;
  id.readFrom(blob, sizeof(blob));
  return id;
}

static std::string hook_fields(MockMesh& m, size_t& cursor) {
  std::string s;
  while (cursor < m.events.size()) {
    s += " hook=";
    s += m.events[cursor].name;
    if (!m.events[cursor].text.empty()) {
      s += " ";
      s += m.events[cursor].text;
    }
    cursor++;
  }
  return s;
}

// One line: "step=<c> <pre> hook=<name> <fields>... <post> hooks=<total>"
static void emit(char step, const std::string& pre, const std::string& post, MockMesh& m,
                 size_t& cursor) {
  std::string line = "step=";
  line += step;
  if (!pre.empty()) {
    line += " ";
    line += pre;
  }
  line += hook_fields(m, cursor);
  if (!post.empty()) {
    line += " ";
    line += post;
  }
  line += " hooks=";
  line += num((unsigned long)m.events.size());
  fputs(line.c_str(), stdout);
  fputc('\n', stdout);
}

// ---------------------------------------------------------------------------
// Scenario
// ---------------------------------------------------------------------------

int main() {
  // ---- AES-128 known-answer test (FIPS-197 C.1) -----------------------
  {
    uint8_t key[16], pt[16], ct[16], back[16];
    for (int i = 0; i < 16; i++) {
      key[i] = (uint8_t)i;
      pt[i] = (uint8_t)(i * 0x11);
    }
    AES128 aes;
    aes.setKey(key, sizeof(key));
    aes.encryptBlock(ct, pt);
    aes.decryptBlock(back, ct);
    printf("kat enc key=%s pt=%s ct=%s\n", hx(key, 16).c_str(), hx(pt, 16).c_str(),
           hx(ct, 16).c_str());
    printf("kat dec ct=%s pt=%s\n", hx(ct, 16).c_str(), hx(back, 16).c_str());
  }

  // ---- fixtures -------------------------------------------------------
  MockClock clock;
  MockRadio radio;
  MockRng rng;
  MockRtc rtc(0x11223344u);
  MockManager mgr;
  SimpleMeshTables tables_self;
  SimpleMeshTables tables_peer;

  LocalIdentity id_self = make_identity(1);
  LocalIdentity id_peer = make_identity(101);

  uint8_t peer_secret[PUB_KEY_SIZE];
  uint8_t group_secret[PUB_KEY_SIZE];
  for (int i = 0; i < PUB_KEY_SIZE; i++) {
    peer_secret[i] = (uint8_t)(0x40 + i);
    group_secret[i] = (uint8_t)(0x60 + i);
  }

  MockMesh self(radio, clock, rng, rtc, mgr, tables_self);
  MockMesh peer(radio, clock, rng, rtc, mgr, tables_peer);
  self.self_id = id_self;
  peer.self_id = id_peer;
  self.peer_hash = id_peer.pub_key[0];
  peer.peer_hash = id_self.pub_key[0];
  memcpy(self.group_secret, group_secret, PUB_KEY_SIZE);
  memcpy(peer.group_secret, group_secret, PUB_KEY_SIZE);

  size_t cursor = 0;
  DispatcherAction act = 0;

  // ---- step A: createAdvert(self, {AA,BB,CC}) -------------------------
  const uint8_t app_a[3] = {0xAA, 0xBB, 0xCC};
  Packet* advert = self.createAdvert(self.self_id, app_a, 3);
  emit('A',
       "plen=" + num(advert->payload_len) + " hdr=" + h8(advert->header) +
           " hex=" + hx(advert->payload, (int)advert->payload_len),
       "", self, cursor);

  // ---- step B: sendFlood(advert, delay 500, phs 1) --------------------
  self.sendFlood(advert, 500, 1);
  const MockManager::OutEntry q = mgr.outbound[0];
  const bool seen_b = tables_self.wasSeen(advert);
  emit('B',
       "q_hdr=" + h8(q.packet->header) + " q_pri=" + num(q.priority) + " q_delay=" +
           num(q.scheduled_for) + " q_plen=" + num(q.payload_len) + " q_phs=" + num(q.phs) +
           " seen=" + num(seen_b ? 1 : 0),
       "", self, cursor);

  // ---- step C: peer TXT datagram addressed to self --------------------
  const uint8_t data_c[3] = {0x31, 0x32, 0x33};
  Packet* dg = peer.createDatagram(PAYLOAD_TYPE_TXT_MSG, self.self_id, peer_secret, data_c, 3);
  set_flood_phs1(dg);
  act = self.deliver(dg);
  emit('C', "action=" + h32(act),
       "dnr=" + num(dg->isMarkedDoNotRetransmit() ? 1 : 0), self, cursor);

  // ---- step D: allow forwarding, fresh peer advert --------------------
  self.allow_fwd = true;
  const uint8_t app_d[2] = {0x44, 0x55};
  Packet* adv_d = peer.createAdvert(peer.self_id, app_d, 2);
  set_flood_phs1(adv_d);
  Packet adv_d_input = *adv_d;   // pre-receive snapshot, replayed at step E
  act = self.deliver(adv_d);
  emit('D',
       "action=" + h32(act) + " path_count=" + num(adv_d->getPathHashCount()) +
           " path_hash=" + h8(adv_d->path[0]),
       "", self, cursor);

  // ---- step E: the same advert bytes again (wasSeen) ------------------
  Packet adv_e = adv_d_input;
  act = self.deliver(&adv_e);
  const bool seen_e = tables_self.wasSeen(&adv_e);
  emit('E', "action=" + h32(act) + " seen=" + num(seen_e ? 1 : 0), "", self, cursor);

  // ---- step F: ACK {11,22,33,44} --------------------------------------
  const uint8_t ack4[4] = {0x11, 0x22, 0x33, 0x44};
  Packet* ack = self.createAck(ack4, 4);
  set_flood_phs1(ack);
  act = self.deliver(ack);
  emit('F', "action=" + h32(act), "", self, cursor);

  // ---- step G: group text datagram ------------------------------------
  GroupChannel ch;
  memset(&ch, 0, sizeof(ch));
  ch.hash[0] = 0x5A;
  memcpy(ch.secret, group_secret, PUB_KEY_SIZE);
  const uint8_t data_g[2] = {0x47, 0x48};
  Packet* grp = self.createGroupDatagram(PAYLOAD_TYPE_GRP_TXT, ch, data_g, 2);
  set_flood_phs1(grp);
  act = self.deliver(grp);
  emit('G', "action=" + h32(act), "", self, cursor);

  // ---- step H: peer anonymous request to self -------------------------
  uint8_t anon_secret[PUB_KEY_SIZE];
  self.self_id.calcSharedSecret(anon_secret, id_peer);
  const uint8_t data_h[2] = {0x61, 0x62};
  Packet* anon = peer.createAnonDatagram(PAYLOAD_TYPE_ANON_REQ, peer.self_id, self.self_id,
                                         anon_secret, data_h, 2);
  set_flood_phs1(anon);
  act = self.deliver(anon);
  emit('H', "action=" + h32(act),
       "dnr=" + num(anon->isMarkedDoNotRetransmit() ? 1 : 0), self, cursor);

  // ---- step I: TRACE that has reached the end of its path -------------
  Packet* tr_i = self.createTrace(0xA1B2C3D4u, 0x01020304u, 0x00);
  tr_i->payload[tr_i->payload_len++] = self.self_id.pub_key[0];
  tr_i->payload[tr_i->payload_len++] = 0x77;
  set_direct_trace(tr_i);
  tr_i->path_len = 2;   // 2 hops traversed => offset (2<<0) == len (2) => end of path
  act = self.deliver(tr_i);
  emit('I', "action=" + h32(act), "", self, cursor);

  // ---- step J: TRACE where self is the next hop, forwarding allowed ---
  Packet* tr_j = self.createTrace(0xA1B2C3D4u, 0x01020304u, 0x00);
  tr_j->payload[tr_j->payload_len++] = self.self_id.pub_key[0];
  tr_j->payload[tr_j->payload_len++] = 0x77;
  set_direct_trace(tr_j);
  tr_j->path_len = 0;   // expected hash slot is payload[9]
  tr_j->_snr = 6;       // getSNR() = 1.5 -> appended byte = (int8_t)(1.5*4) = 6
  act = self.deliver(tr_j);
  emit('J', "action=" + h32(act),
       "snr_byte=" + h8(tr_j->path[0]) + " path_len=" + num(tr_j->path_len), self, cursor);

  // ---- step K: createPathReturn --------------------------------------
  const uint8_t path_k[1] = {0x09};
  const uint8_t extra_k[2] = {0x55, 0x66};
  Packet* pr = self.createPathReturn(self.self_id, peer_secret, path_k, 1, 0x00, extra_k, 2);
  emit('K',
       "plen=" + num(pr->payload_len) + " hex=" + hx(pr->payload, (int)pr->payload_len),
       "", self, cursor);

  return 0;
}
