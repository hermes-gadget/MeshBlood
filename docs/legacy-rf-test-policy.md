# Legacy RF test policy

MeshBlood is developed on a lab bench with one designated Heltec WiFi LoRa 32 V4 attached to the
Raspberry Pi. This policy is a hard constraint on every MeshBlood or Blood-ESP32 test that can
transmit.

## Never

- **Do not transmit on the current UK main / narrow MeshCore profile.** It is forbidden for RF
  testing, including aliases and any profile with equivalent radio parameters.
- Do not send advertisements, messages, management commands, test floods or background traffic to
  the live UK mesh.
- Do not use third-party nodes, traffic, accounts or messages as a test harness; do not decode or
  retain unrelated traffic.
- Do not assume a MeshCore preset makes a hardware configuration lawful: check the actual
  frequency, bandwidth, spreading factor, coding rate, transmit power (including antenna gain),
  occupied bandwidth and duty cycle against the applicable Ofcom technical conditions
  (IR 2030) and the device's limits.

## Default state — requirements (not yet implemented)

The following are requirements for the lab firmware and test harnesses once they exist:

- RF **disabled by default** at boot.
- Transmit refused unless a verified allowlisted legacy profile is explicitly selected.
- The refusal validated offline, after cold boot, after reset, after configuration restore and
  after any role change.

**Status: none of this is implemented or validated.** No MeshBlood firmware or test harness exists
yet, the allowlist below is empty, and no RF transmission is authorised.

## Allowlist

| Profile | Frequency | BW | SF | CR | Power | Occupied BW | Verified against | Date |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| *none* | | | | | | | | |

**The allowlist is currently empty — no RF transmit is authorised.** A profile is added only when
its parameters are measured from upstream source/history and checked against the current Ofcom
conditions and the lab hardware, and the result is recorded in this table with its evidence.

## Test conduct

- Use synthetic lab identities, separate from UKMesh and personal identities. Never publish real
  node IDs, locations, keys or messages.
- Use owned, explicitly authorised peers only; prefer shielded/attenuated bench setups.
- Keep traffic low duty-cycle and minimal; halt immediately if the profile or isolation is no
  longer assured.
- Record for every RF test: firmware commit, compiler revision, profile identifier and verified
  parameters, synthetic test IDs, pass criteria, results.
- Recovery: know and verify the recovery image/method before replacing firmware; keep the owner's
  existing firmware, settings and identity backed up privately (never in Git).

## Scope of this policy

This is a lab-test restriction. No general MeshBlood release or lab configuration exists yet. A
general release, when prepared, is intended to preserve upstream configuration parity, including
support for the narrow profile, with the restriction living in the lab test configuration and the
test procedure rather than the product feature set.
