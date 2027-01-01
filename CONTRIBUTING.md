# Contributing

MeshBlood is a faithful Blood-language translation of MeshCore. Contributions that move the parity
ledger forward are welcome; contributions that quietly change protocol behaviour are not.

## Ground rules

- The pinned upstream revision in `UPSTREAM.md` is the behavioural reference. Do not modify upstream
  behaviour to simplify a port; if upstream behaviour is unsafe, document the discrepancy and raise
  it before deciding what to do.
- Production logic is Blood. Platform SDK libraries, bootloaders and build tooling are
  infrastructure, never an alternative implementation of MeshCore logic.
- Every change updates `parity-manifest.json` (status, destination, tests, evidence) and
  `docs/PARITY.md` in the same commit, and records tests actually run.
- Keep secret material, real identities, coordinates and private traffic out of the repository.
- RF work follows `docs/legacy-rf-test-policy.md`: RF-off is a requirement for future lab
  firmware (not yet implemented or validated), no RF transmission is authorised, and the current
  UK main/narrow profile is never used for testing.
- Do not claim a capability that has no evidence. `blocked` is an acceptable, honest status.

## Checks before a pull request

- `python3 tools/check_ledger.py` passes.
- Any host tests relevant to the change pass, with their exact command and output recorded.
- Commits are small, descriptive, and reference the upstream commit(s) they translate.

## Independent review

Major milestones and every release candidate need Astra sign-off recorded in
`docs/ASTRA-SIGNOFFS.md` before they are treated as verified.
