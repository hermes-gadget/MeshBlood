# Upstream oracle harness

Controller-owned, MIT-licensed harness that compiles the **unmodified** upstream MeshCore
`src/Packet.cpp` at the pinned commit (see `UPSTREAM.md`) and prints deterministic golden
vectors. It is a test oracle only: nothing here is part of MeshBlood's implementation.

`SHA256.h` is a plain FIPS 180-4 SHA-256 with the Arduino-style streaming/HMAC API that
upstream `Packet.cpp` calls (the upstream repository's `test/mocks/SHA256.h` is deliberately
non-cryptographic, so it cannot produce real packet hashes).

Build and run from the repository root, with an upstream checkout of the pinned commit:

```sh
g++ -std=c++17 -O1 -I tools/oracle -I /path/to/MeshCore/src \
    tools/oracle/packet_oracle.cpp /path/to/MeshCore/src/Packet.cpp -o /tmp/packet_oracle
/tmp/packet_oracle > /tmp/packet_vectors.txt
```

`packet_vectors.txt` is the output that `tests/golden/packet_vectors.blood` was generated from
(`PKT` lines = constructed packet fields, `writeTo` hex, packet-hash hex, path helpers,
`getRawLength`; `READ` lines = `readFrom` results for valid and invalid blobs; the `SHA` line is
the FIPS `abc` check of the harness's SHA-256).

## Dispatcher differential oracle

`dispatcher_oracle.cpp` compiles the **unmodified** upstream `src/Dispatcher.cpp` and
`src/Packet.cpp` with mock `Radio`/`MillisecondClock`/`PacketManager` implementations and drives a
fixed eight-step scenario (begin, calibration timer, queue + send, send completion, flood receive
with the rx-delay path, delayed retransmit, second calibration). It prints one `step=A..H` trace
line per step plus a final `logs` line. The trace is the expected-value source for
`tests/unit/dispatcher_differential_tests.blood`.

Upstream `Dispatcher.h` includes `<Stream.h>` (via `Identity.h`/`Utils.h`); the pinned tree only
ships it under `test/mocks`, so add that include directory. The harness includes `Dispatcher.h`
with `class`/`private` remapped to `struct`/`public` in that translation unit only, to read the
private `next_tx_time` field (there is no getter upstream).

```sh
g++ -std=c++17 -O1 -I /path/to/MeshCore/src -I /path/to/MeshCore/test/mocks -I tools/oracle \
    tools/oracle/dispatcher_oracle.cpp /path/to/MeshCore/src/Dispatcher.cpp \
    /path/to/MeshCore/src/Packet.cpp -o /tmp/dispatcher_oracle
/tmp/dispatcher_oracle
```
