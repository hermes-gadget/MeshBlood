# Astra sign-off ledger

Independent review and sign-off for MeshBlood is recorded here. Reviews are requested through
Hermes's subagent delegation capability (`delegate_task`, option `astra`) against the exact
revision under review. Self-review, a substitute model or a chat imitation is never recorded as a
sign-off.

A sign-off expires when consequential code or test evidence changes — a review of an older
revision does not cover a later one. Astra approval does not turn an experimental build into
production firmware and cannot substitute for real physical hardware evidence.

## Gate ledger

| Gate | Scope | Revision(s) | Evidence inspected | Reviewer | Date (UTC) | Verdict | Blocking findings | Resolution |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| M0 review 2 | Source baseline, public repository, scope | MeshBlood `af78634`, Blood-ESP32 `bd188ff` | repos, docs, ledger, CI runs, upstream checkouts, branch protection, concept art file | `gpt-6.3-astra` | 2027-01-01 | **FAIL** — sign-off withheld | B1 public docs claimed capabilities and mappings that do not exist; B2 source-header third-party notices incomplete | addressed in M0.2; re-reviewed |
| M0 review 3 | Source baseline, public repository, scope | MeshBlood `36eff47`, Blood-ESP32 `cbeda559` | repos, docs, ledger, CI run, upstream checkouts, repo descriptions | `gpt-6.3-astra` | 2027-01-01 | **FAIL** — sign-off withheld | B1 residual overclaims (MeshBlood README line 49, GitHub About descriptions); B2 LGPL-2.1-or-later headers not classified (20 files) | addressed in M0.3; re-reviewed |
| M0 review 4 | Source baseline, public repository, scope | MeshBlood `c9587a9`, Blood-ESP32 `3ff731d` | repos, docs, ledger, CI run, upstream checkouts | `gpt-6.3-astra` | 2027-01-01 | **FAIL** — sign-off withheld | B3 incorrect notice statements (meshtiny note, 60 uncopyrighted variant files, Espressif notices wording); B4 RF enforcement presented as implemented/validated | addressed in M0.4; re-reviewed |
| M0 review 5 | Source baseline, public repository, scope | MeshBlood `da09608`, Blood-ESP32 `f601ef2` | repos, docs, ledger, CI run, upstream checkouts | `gpt-6.3-astra` | 2027-01-01 | **FAIL** — sign-off withheld | B4 residual "RF disabled by default" statements in CONTRIBUTING.md, MeshBlood platform-support and Blood-ESP32 platform-support; B3 closed | addressed in M0.5; re-reviewed |
| M0 final | Source baseline, public repository, scope | MeshBlood `0583c42`, Blood-ESP32 `fd96f3c` | repos, docs, ledger (988 paths + blob ids), CI run 53081822044, upstream checkouts, fork state | `gpt-6.3-astra` | 2027-01-01 | **PASS — M0 signed off** | none | M0 gate closed; requirement decomposition and effective build-flag mapping remain prerequisites before translation |
| M1 | Blood and hardware feasibility / Blood-ESP32 target | MeshBlood `13c645e`, Blood-ESP32 `6650640a` (review 3); review-3 non-blocking fixes in Blood-ESP32 `a50bcc8e` | boot/heap/trap/cold-boot-record logs, regression-status, smoke script, toolchain-feasibility | `gpt-6.3-astra` | 2027-01-01 | **PASS — M1 toolchain feasibility** | none at review 3 (reviews 1 and 2 FAIL, fixes recorded in Blood-ESP32 `docs/ASTRA-SIGNOFFS.md`) | covers narrow ESP32-S3 toolchain feasibility only — not general ABI support, production readiness or MeshCore parity |
| M2 review 1 | Core semantics | MeshBlood `c5a6ff2` | repo at `c5a6ff2`, 179 tests (debug and `--release`), ledger, contract, oracle harnesses, evidence logs | `gpt-6.3-astra` | 2027-01-01 | **FAIL** — sign-off withheld | B1 no production packet queue: `StaticPoolPacketManager` (`src/helpers/StaticPoolPacketManager.{h,cpp}`) left untranslated, manifest ids still inventoried; B2 dispatcher and mesh receive paths not integrated in production code (no adapter for the `Mesh::onRecvPacket` override; `Mesh.r#loop` ignores the mesh, test host returns a preset action, differential drives `on_recv_packet` directly); B3 `on_ack_recv` takes the packet as a read borrow so a role cannot `mark_do_not_retransmit()` as upstream `BaseChatMesh::onAckRecv` does; B4 dispatcher timestamps are 64-bit with only 64-bit rollover tests, while upstream millis is 32-bit (`(long)(now - ts) > 0`), e.g. now=5 deadline=0xfffffff5 differs | addressed in slice 9 (`a585379`, PR #27): StaticPoolPacketManager, HostServices + MeshNode adapter with loop integration tests, mut-pkt hooks + ACK test, 32-bit millis rollover tests |
| M2 review 2 | Core semantics (re-review) | MeshBlood `a585379`, upstream `0ec90837` | repo at `a585379` (identical trees to evidence revision `ce6ec77`), ledger (exit 0: 988 entries, 14 host verified, 974 inventoried), 200 test declarations, production paths vs upstream, oracle instructions, evidence logs | `gpt-6.3-astra` | 2027-01-01 | **PASS — M2 signed off** | none for M2; B1-B4 from review 1 all resolved | non-blocking: StaticPoolPacketManager indexed peeks return bool not a pointer (no upstream caller); manual-hold retention still unproven; `filter_recv_flood_packet` stays read-borrow though upstream takes `Packet*` (pinned MyMesh override does not mutate it); `Dispatcher.new` stores untruncated `now` in `next_tx_time` (comparisons truncate); integration tests use MockManager — add a StaticPoolPacketManager + MeshNode combined test before role work; controller evidence was cached at first (fresh uncached run recorded in `docs/evidence/m2-review1-fixes.log`) |
| M3 review 1 | Identity, storage, interface contracts | MeshBlood `33afd74`, upstream `0ec90837`, Blood-ESP32 `a50bcc8e` | repo at `33afd74`, `docs/gates/M3.md`, contracts, ledger (exit 0: 988 entries, 46 host verified, 942 inventoried), nine M3 evidence logs (340/340), golden/oracle sources, upstream helper sources | `gpt-6.3-astra` | 2027-01-01 | **FAIL** — sign-off withheld | B1 companion `NodePrefs.custom` used `NoFallback` instead of upstream `custom(&radio)` (fem_rxgain/fem_txgain not routed to the radio; HELP-0021 overclaimed); B2 `MeshEventListener` lost the non-const `ChannelDetails&`/`ContactInfo&` arguments; B3 "vetted crypto use" wording exceeded the evidence (project-authored AES/expanded-Ed25519, unaudited std.crypto) | addressed in PR #39 (`41d702a`): radio-backed `RadioPrefsFallback`, mutable listener args, `docs/crypto-assurance.md` + gating + wording fixes; re-reviewed |
| M3 review 2 | Identity, storage and interface contracts (re-review) | MeshBlood `41d702a`, upstream `0ec90837`, Blood-ESP32 `a50bcc8e` | repo at `41d702a` (source/test tree identical to tested `ca99ddd`), `docs/crypto-assurance.md`, `docs/gates/M3.md`, `docs/evidence/m3-review1-fixes.log` (343 executed, 343 passed, 0 failed/skipped/refused; lint 0), ledger (988 entries, 46 host verified, 942 inventoried), B1/B2 regression tests, differential fixtures, persistence/restart tests | `gpt-6.3-astra` | 2027-01-01 | **PASS — M3 signed off** | none for M3; B1, B2 resolved; B3 resolved for M3 under the goal §6 gating exception (crypto not certified vetted; firmware/role deployment withheld pending vetted bindings or independent review) | host-level compatibility sign-off only — not firmware, RF or security assurance. Non-blocking: fix stale `docs/gates/M3.md` revision line and obsolete comments (done in bookkeeping PR); add second reload assertion to the legacy FEM test (done); add direct upstream differential fixtures for preference migration/ACL/region/CLI before broadening parity claims; carry the crypto deployment restriction into M4 role integration and enforce at M5/M7 |
| M4 | Full application-role parity | — | — | — | — | not yet requested | — | — |
| M5 | Heltec V4 firmware | — | — | — | — | not yet requested | — | — |
| M6 | Remaining supported hardware | — | — | — | — | not yet requested | — | — |
| M7 | Hardened public release | — | — | — | — | not yet requested | — | — |
| M8 | Upstream maintenance installed and demonstrated | — | — | — | — | not yet requested | — | — |

Non-blocking findings carried across the M0 reviews, tracked for completion before the affected
work: ledger requirement fields are still empty (requirement decomposition and effective
build-flag mapping are gate work before translating affected subsystems). Fixed in M0.2:
positional ledger ids, Blood-ESP32 workspace paths, architecture packet/variant wording. Fixed in
M0.3: validator required-type and status-consistency checks, regeneration limits (verification
reset when an upstream file's blob changes, persistent `id_counters`, computed coverage snapshot),
and the Blood-ESP32 toolchain/licence wording (`3ff731d`). M0.4: id-format, blob-identity and
non-blank evidence checks, fail-closed regeneration on a missing prior blob, notice corrections
and RF-policy wording; observed Blood revision and probe wording in Blood-ESP32 `f601ef2`. M0.5:
residual RF-default wording fixed and the id/blob regex edge case closed with `fullmatch`/ASCII.

M2 review 1 non-blocking findings (tracked): `retransmit_delayed` masks the delay before combining it with the priority (upstream `Dispatcher.h` does not; test at `dispatcher_tests.blood` asserts the masked 0xffffffff case) — document the deliberate range restriction or reproduce upstream; manual-hold coverage proves only that `free` was not called, not retention + later release; stale deferral statements in `docs/core-translation.md` (lines 132-133, 412-414); upstream GoogleTest case counts are 5 toHex, 8 SimpleMeshTables, 14 routing-policy, 4 UTF8 (not the counts quoted in the review request; Blood suites include extras); differential tests do not assert every emitted field at every step and the dispatcher differential checks a configured host action rather than an independently observed dispatcher result.

## Required review inputs

Every request supplies: the implementation revision(s), the pinned upstream baseline, the actual
diffs, the test identifiers and raw (sanitized) output, and any hardware logs with their build
hashes and profile parameters. The reviewer may ask the controller to run additional reproducible
checks; the reviewer never compiles, flashes or touches the hardware itself.

## Independent reviews that are not Astra sign-offs

| Date (UTC) | Reviewer / route | Revision(s) | Verdict | Findings | Resolution |
| --- | --- | --- | --- | --- | --- |
| 2027-01-01 | DeepSeek (`delegate_task` default route — an Astra request was mis-routed to the default model; recorded as an independent review, NOT an Astra sign-off) | MeshBlood `7f35310`, Blood-ESP32 `27793de` | FAIL | 3 blocking (10 `.github/` paths missing from the manifest; hero image unlabelled; Blood baseline record not traceable upstream), 4 major, minor notes | All addressed in the M0.1 revision: 988-path manifest with path-coverage CI, labelled concept art, corrected Blood pin, corrected counts, expanded third-party notices, SHA-pinned actions, branch protection, architecture doc. |
