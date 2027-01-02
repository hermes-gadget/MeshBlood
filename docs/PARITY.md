# MeshBlood parity ledger

Generated from `parity-manifest.json`, the machine-readable ledger of record. Every pinned upstream path has an inventory entry here. An entry in `inventoried` state is an inventory row, not a completed requirement: the requirement-level fields (behaviour, symbols, roles, platforms, build flags, tests, evidence, reviewer, last verified commit) are filled in as translation lands.

## Pinned upstream

- Repository: https://github.com/meshcore-dev/MeshCore
- Pinned commit: `0ec908371c9e3e6c9244edff323990cfcf794a88` (2026-12-10T12:44:40+11:00)
- Pinned ref: `main`
- Latest observed: `0ec908371c9e3e6c9244edff323990cfcf794a88` (checked 2027-01-02T01:59:51Z)

## Status legend

- inventoried: listed from the pinned tree; destination/notes say whether any code is translated and what is still missing
- ported-unverified: Blood translation exists, no test evidence yet
- host verified: approved host tests pass for this entry
- hardware verified: physical test on the named board passes
- blocked: concrete blocker recorded in notes
- not applicable: out of scope with a written justification

## Coverage snapshot

- Entries: **988**
- Upstream lines inventoried: **128411**
- Host-verified or better: **54** (5.47% of entries)
- Hardware-verified: **0** (0.00% of entries)

Coverage is counted from ledger entries, never from lines of code. A line count is inventory size only and is not a parity percentage.

| Subsystem | Entries | Upstream lines |
| --- | ---: | ---: |
| `arch:esp32` | 7 | 2045 |
| `arch:stm32` | 13 | 4437 |
| `boards` | 55 | 2937 |
| `ci` | 10 | 341 |
| `core` | 12 | 2506 |
| `docs` | 18 | 5538 |
| `helpers` | 179 | 28506 |
| `lib` | 55 | 22944 |
| `role:companion_radio` | 5 | 3948 |
| `role:kiss_modem` | 3 | 1416 |
| `role:simple_repeater` | 4 | 2024 |
| `role:simple_room_server` | 3 | 1495 |
| `role:simple_secure_chat` | 1 | 613 |
| `role:simple_sensor` | 5 | 1637 |
| `root` | 25 | 2048 |
| `tests` | 18 | 2053 |
| `variants` | 575 | 43923 |

## How to update

1. Change an entry's `status`, `destination`, `tests` and `evidence` in `parity-manifest.json` in the same commit as the translation.
2. Regenerate this file (or edit it in step with the JSON) so the two agree.
3. A test on an old commit does not prove a later revision: re-run and re-record after any change.

