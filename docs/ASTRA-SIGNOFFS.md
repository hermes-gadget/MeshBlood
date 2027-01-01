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
| M0 | Source baseline, public repository, scope | MeshBlood `7f35310`, Blood-ESP32 `27793de` | repos, docs, ledger, CI, upstream checkouts | — | — | FAIL (independent review, not Astra — see below); fixed, Astra re-review requested | manifest missed 10 `.github/` paths; hero image unlabelled; Blood baseline record conflict | fixed in the follow-up commit listed in the table below |
| M1 | Blood and hardware feasibility / Blood-ESP32 target | — | — | — | — | not yet requested | — | — |
| M2 | Core semantics | — | — | — | — | not yet requested | — | — |
| M3 | Identity, storage, interface contracts | — | — | — | — | not yet requested | — | — |
| M4 | Full application-role parity | — | — | — | — | not yet requested | — | — |
| M5 | Heltec V4 firmware | — | — | — | — | not yet requested | — | — |
| M6 | Remaining supported hardware | — | — | — | — | not yet requested | — | — |
| M7 | Hardened public release | — | — | — | — | not yet requested | — | — |
| M8 | Upstream maintenance installed and demonstrated | — | — | — | — | not yet requested | — | — |

## Required review inputs

Every request supplies: the implementation revision(s), the pinned upstream baseline, the actual
diffs, the test identifiers and raw (sanitized) output, and any hardware logs with their build
hashes and profile parameters. The reviewer may ask the controller to run additional reproducible
checks; the reviewer never compiles, flashes or touches the hardware itself.

## Independent reviews that are not Astra sign-offs

| Date (UTC) | Reviewer / route | Revision(s) | Verdict | Findings | Resolution |
| --- | --- | --- | --- | --- | --- |
| 2027-01-01 | DeepSeek (`delegate_task` default route — an Astra request was mis-routed to the default model; recorded as an independent review, NOT an Astra sign-off) | MeshBlood `7f35310`, Blood-ESP32 `27793de` | FAIL | 3 blocking (10 `.github/` paths missing from the manifest; hero image unlabelled; Blood baseline record not traceable upstream), 4 major, minor notes | All addressed in the M0 follow-up commit: 988-path manifest with path-coverage CI, labelled concept art, corrected Blood pin, corrected counts, expanded third-party notices, SHA-pinned actions, branch protection, architecture doc. Astra re-review requested on the fixed revision. |
