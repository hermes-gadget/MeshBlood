// MeshBlood upstream Dispatcher differential oracle (authoring only; unverified).
//
// Build (unmodified upstream sources):
//   g++ -std=c++17 -O1 \
//     -I /home/ben/meshblood-work/meshcore-upstream/src \
//     -I /home/ben/projects/MeshBlood/tools/oracle \
//     dispatcher_oracle.cpp \
//     /home/ben/meshblood-work/meshcore-upstream/src/Dispatcher.cpp \
//     /home/ben/meshblood-work/meshcore-upstream/src/Packet.cpp \
//     -o dispatcher_oracle
//
// Include note: Dispatcher.h -> Identity.h -> Utils.h includes <Stream.h>, which
// does not exist in upstream/src. The closest header in the pinned tree is
// upstream/test/mocks/Stream.h, so the build also needs
//   -I /home/ben/meshblood-work/meshcore-upstream/test/mocks
// placed after the two existing -I flags (so upstream's Utils.h/Identity.h and
// tools/oracle/SHA256.h still take priority).
//
// Scenario (MockClock::now drives millis(); one trace line per step):
//   A t=0     host.begin() + loop(): TX budget initialised, calibration not due
//   B t=1000  loop(): first noise-floor calibration (base init time 0, strictly passed)
//   C t=1000  sendPacket(flood TXT, pri 1, delay 0) + loop(): first raw TX starts
//   D t=1100  send completes: sent_flood, total airtime, budget and next_tx update
//   E t=1200  flood frame received: score 0.5, airtime 16, rx delay 19 (< 50), so
//             onRecvPacket runs now and queues RETRANSMIT_DELAYED(1,250) at 1450
//   F t=1450  loop(): queued retransmit starts sending
//   G t=1500  send completes
//   H t=3001  loop(): second noise-floor calibration (next due at 3000)
//
// `next_tx_time` has no public getter upstream, so <Dispatcher.h> is included
// with `private` mapped to `public` for this translation unit only, after the
// standard headers have been parsed.

#include <cstdio>
#include <cstring>
#include <cstdint>
#include <cmath>
#include <string>
#include <vector>

// Include the headers Dispatcher.h pulls in first, then relax access control for the
// Dispatcher class itself (its first members are implicit private, so `#define private
// public` alone is not enough: `class` becomes `struct` for this header only).
#include <MeshCore.h>
#include <Identity.h>
#include <Packet.h>
#include <Utils.h>
#define class struct
#define private public
#include <Dispatcher.h>
#undef private
#undef class

using namespace mesh;

// ---------------------------------------------------------------------------
// Mocks
// ---------------------------------------------------------------------------

class MockClock : public MillisecondClock {
public:
  uint32_t now = 0;
  unsigned long getMillis() override { return now; }
};

class MockRadio : public Radio {
public:
  bool deliver = false;
  uint8_t raw[MAX_TRANS_UNIT + 1];
  int raw_len = 0;

  bool sending = false;
  bool send_done = false;
  bool receiving = false;
  uint8_t sent[MAX_TRANS_UNIT];
  int sent_len = 0;

  int begin_count = 0;
  int on_send_finished_count = 0;
  int loop_count = 0;
  int calibrate_count = 0;
  int last_calib_threshold = -1;
  int set_cad_enabled_count = 0;
  int reset_agc_count = 0;

  MockRadio() {
    memset(raw, 0, sizeof(raw));
    memset(sent, 0, sizeof(sent));
  }

  // Stage a frame for the next recvRaw() poll (one-shot).
  void stageRaw(const uint8_t* bytes, int len) {
    if (len > (int)sizeof(raw)) len = (int)sizeof(raw);
    if (len < 0) len = 0;
    memcpy(raw, bytes, (size_t)len);
    raw_len = len;
    deliver = true;
  }

  void begin() override { begin_count++; }

  int recvRaw(uint8_t* bytes, int sz) override {
    if (!deliver) return 0;
    int n = raw_len;
    if (n > sz) n = sz;
    if (n < 0) n = 0;
    memcpy(bytes, raw, (size_t)n);
    deliver = false;
    raw_len = 0;
    return n;
  }

  uint32_t getEstAirtimeFor(int len_bytes) override {
    return (uint32_t)(len_bytes * 2);
  }

  float packetScore(float snr, int packet_len) override {
    (void)snr;
    (void)packet_len;
    return 0.5f;
  }

  bool startSendRaw(const uint8_t* bytes, int len) override {
    int n = len;
    if (n > (int)sizeof(sent)) n = (int)sizeof(sent);
    if (n < 0) n = 0;
    memcpy(sent, bytes, (size_t)n);
    sent_len = n;
    sending = true;
    send_done = false;
    return true;
  }

  bool isSendComplete() override { return send_done; }
  void onSendFinished() override { on_send_finished_count++; }
  void loop() override { loop_count++; }

  void triggerNoiseFloorCalibrate(int threshold) override {
    calibrate_count++;
    last_calib_threshold = threshold;
  }

  void setCADEnabled(bool enable) override {
    (void)enable;
    set_cad_enabled_count++;
  }

  void resetAGC() override { reset_agc_count++; }
  bool isInRecvMode() const override { return true; }
  bool isReceiving() override { return receiving; }
  float getLastRSSI() const override { return -90.0f; }
  float getLastSNR() const override { return 6.0f; }
};

class MockManager : public PacketManager {
public:
  static const int POOL_SIZE = 16;

  struct OutEntry {
    Packet* packet;
    uint8_t priority;
    uint32_t scheduled_for;
  };
  struct InEntry {
    Packet* packet;
    uint32_t scheduled_for;
  };

  Packet pool[POOL_SIZE];
  bool used[POOL_SIZE];
  std::vector<OutEntry> outbound;
  std::vector<InEntry> inbound;
  int queued_outbound = 0;
  int freed = 0;

  MockManager() { memset(used, 0, sizeof(used)); }

  Packet* allocNew() override {
    for (int i = 0; i < POOL_SIZE; i++) {
      if (!used[i]) {
        used[i] = true;
        return &pool[i];
      }
    }
    return nullptr;
  }

  void free(Packet* packet) override {
    // Count every release call, including the scenario's stack Packet p.
    freed++;
    for (int i = 0; i < POOL_SIZE; i++) {
      if (packet == &pool[i]) {
        used[i] = false;
        return;
      }
    }
    // Non-pool pointer: counted, nothing in the pool to clear.
  }

  void queueOutbound(Packet* packet, uint8_t priority, uint32_t scheduled_for) override {
    OutEntry e;
    e.packet = packet;
    e.priority = priority;
    e.scheduled_for = scheduled_for;
    outbound.push_back(e);
    queued_outbound++;
  }

  Packet* getNextOutbound(uint32_t now) override {
    // Among entries due at `now`: lowest priority value first, then insertion order.
    int best = -1;
    for (int i = 0; i < (int)outbound.size(); i++) {
      if (outbound[i].scheduled_for > now) continue;
      if (best < 0 || outbound[i].priority < outbound[best].priority) best = i;
    }
    if (best < 0) return nullptr;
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
    if (i < 0 || i >= (int)outbound.size()) return nullptr;
    return outbound[i].packet;
  }

  Packet* removeOutboundByIdx(int i) override {
    if (i < 0 || i >= (int)outbound.size()) return nullptr;
    Packet* p = outbound[i].packet;
    outbound.erase(outbound.begin() + i);
    return p;
  }

  void queueInbound(Packet* packet, uint32_t scheduled_for) override {
    InEntry e;
    e.packet = packet;
    e.scheduled_for = scheduled_for;
    inbound.push_back(e);
  }

  Packet* getNextInbound(uint32_t now) override {
    for (int i = 0; i < (int)inbound.size(); i++) {
      if (inbound[i].scheduled_for <= now) {
        Packet* p = inbound[i].packet;
        inbound.erase(inbound.begin() + i);
        return p;
      }
    }
    return nullptr;
  }

  int getInboundTotal() const { return (int)inbound.size(); }
};

class MockHost : public Dispatcher {
public:
  // Default behaviour: retransmit the received packet with priority 1 after 250 ms.
  DispatcherAction action = (DispatcherAction)ACTION_RETRANSMIT_DELAYED(1, 250);
  DispatcherAction last_action = 0;

  uint8_t last_recv_header = 0;
  uint16_t last_recv_plen = 0;
  int onrecv_count = 0;

  int log_rxraw_count = 0;
  int log_rx_count = 0;
  int log_tx_count = 0;
  int log_tx_fail_count = 0;

  MockHost(Radio& radio, MillisecondClock& ms, PacketManager& mgr)
    : Dispatcher(radio, ms, mgr) {}

  uint16_t errFlags() const { return _err_flags; }
  unsigned long nextTxTime() const { return next_tx_time; }

  DispatcherAction onRecvPacket(Packet* pkt) override {
    onrecv_count++;
    last_recv_header = pkt->header;
    last_recv_plen = pkt->payload_len;
    last_action = action;
    return action;
  }

  void logRxRaw(float snr, float rssi, const uint8_t raw[], int len) override {
    (void)snr; (void)rssi; (void)raw; (void)len;
    log_rxraw_count++;
  }

  void logRx(Packet* packet, int len, float score) override {
    (void)packet; (void)len; (void)score;
    log_rx_count++;
  }

  void logTx(Packet* packet, int len) override {
    (void)packet; (void)len;
    log_tx_count++;
  }

  void logTxFail(Packet* packet, int len) override {
    (void)packet; (void)len;
    log_tx_fail_count++;
  }

  // Upstream base default (1.0f).
  float getAirtimeBudgetFactor() const override { return 1.0f; }
};

// ---------------------------------------------------------------------------
// Trace output
// ---------------------------------------------------------------------------

static std::string hexBytes(const uint8_t* p, int n) {
  static const char* digits = "0123456789abcdef";
  std::string s;
  s.reserve((size_t)n * 2);
  for (int i = 0; i < n; i++) {
    s += digits[(p[i] >> 4) & 0x0F];
    s += digits[p[i] & 0x0F];
  }
  return s;
}

static void printStep(char step, uint32_t now, const MockHost& host,
                      const MockRadio& radio, const MockManager& mgr) {
  std::string tx = "-";
  if (radio.sent_len > 0) tx = hexBytes(radio.sent, radio.sent_len);

  printf("step=%c t=%lu sent_f=%u sent_d=%u recv_f=%u recv_d=%u total_air=%lu rx_air=%lu budget=%lu next_tx=%lu err=%u out_q=%d in_q=%d tx=%s calib=%d\n",
         step,
         (unsigned long)now,
         (unsigned)host.getNumSentFlood(),
         (unsigned)host.getNumSentDirect(),
         (unsigned)host.getNumRecvFlood(),
         (unsigned)host.getNumRecvDirect(),
         host.getTotalAirTime(),
         host.getReceiveAirTime(),
         host.getRemainingTxBudget(),
         host.nextTxTime(),
         (unsigned)host.errFlags(),
         mgr.getOutboundCount(now),
         mgr.getInboundTotal(),
         tx.c_str(),
         radio.calibrate_count);
}

// ---------------------------------------------------------------------------
// Scenario
// ---------------------------------------------------------------------------

int main() {
  MockClock clock;
  MockRadio radio;
  MockManager mgr;
  MockHost host(radio, clock, mgr);

  // Kept alive for the whole scenario: sent at C and released by the dispatcher at D.
  Packet p;

  // A: t=0 begin() + loop() with an idle radio.
  clock.now = 0;
  radio.send_done = false;
  host.begin();
  host.loop();
  printStep('A', clock.now, host, radio, mgr);

  // B: t=1000, first noise-floor calibration.
  clock.now = 1000;
  radio.send_done = false;
  host.loop();
  printStep('B', clock.now, host, radio, mgr);

  // C: t=1000, queue a flood TXT packet (priority 1, delay 0) and let checkSend start it.
  clock.now = 1000;
  radio.send_done = false;
  p.header = ROUTE_TYPE_FLOOD | (PAYLOAD_TYPE_TXT_MSG << PH_TYPE_SHIFT);
  p.path_len = 0;
  p.payload_len = 5;
  p.payload[0] = 1;
  p.payload[1] = 2;
  p.payload[2] = 3;
  p.payload[3] = 4;
  p.payload[4] = 5;
  host.sendPacket(&p, 1, 0);
  host.loop();
  printStep('C', clock.now, host, radio, mgr);

  // D: t=1100, the first send completes.
  clock.now = 1100;
  radio.send_done = true;
  host.loop();
  printStep('D', clock.now, host, radio, mgr);

  // E: t=1200, deliver a flood frame; onRecvPacket queues a retransmit for 1450.
  clock.now = 1200;
  radio.send_done = false;
  {
    static const uint8_t raw5[8] = {0x11, 0x00, 0x05, 1, 2, 3, 4, 5};
    radio.stageRaw(raw5, 8);
  }
  host.loop();
  printStep('E', clock.now, host, radio, mgr);

  // F: t=1450, the queued retransmit starts sending.
  clock.now = 1450;
  radio.send_done = false;
  host.loop();
  printStep('F', clock.now, host, radio, mgr);

  // G: t=1500, the retransmit completes.
  clock.now = 1500;
  radio.send_done = true;
  host.loop();
  printStep('G', clock.now, host, radio, mgr);

  // H: t=3001, second noise-floor calibration fires.
  clock.now = 3001;
  radio.send_done = false;
  host.loop();
  printStep('H', clock.now, host, radio, mgr);

  printf("logs rxraw=%d rx=%d tx=%d txfail=%d freed=%d onrecv=%d last_recv_header=%02x last_recv_plen=%u last_action=%08x\n",
         host.log_rxraw_count,
         host.log_rx_count,
         host.log_tx_count,
         host.log_tx_fail_count,
         mgr.freed,
         host.onrecv_count,
         (unsigned)host.last_recv_header,
         (unsigned)host.last_recv_plen,
         (unsigned)host.last_action);

  return 0;
}
