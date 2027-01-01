# Security policy

MeshBlood is experimental research firmware. It is not a production replacement for MeshCore, it
has no security audit, and it must not be used for essential, unattended or emergency
communication. Blood's ownership and cryptography claims are not a security audit of MeshBlood.

## Cryptography

MeshBlood's cryptographic code is a translation of the pinned upstream MeshCore primitives plus
project-authored Blood implementations for the AES-128 block cipher and MeshCore's expanded-key
Ed25519 operations; the pinned Blood `std.crypto` it partly relies on is itself marked early
pre-alpha and unaudited. Know what that does and does not establish before trusting any of it:
[docs/crypto-assurance.md](docs/crypto-assurance.md) states the provenance, the evidence (KAT
conformance only), the non-claims (no audit, no side-channel review) and the deployment gate
that keeps firmware/radio paths gated until vetted platform primitives or an independent
review exist.

## Reporting a problem

- Do not publish exploit details, proof-of-concept code or private network data in a public issue.
- Use GitHub's private vulnerability reporting ("Security" → "Report a vulnerability") on this
  repository, or contact the maintainer privately, with the affected revision, a description and the
  smallest reproduction you can give.
- MeshBlood does not modify upstream MeshCore. If the issue is in upstream MeshCore, coordinate the
  report privately with the upstream project through its own security process. Do not open public
  disclosures for upstream issues without the owner's approval.

## Scope notes

- Never test against other people's nodes, traffic, accounts or the live UK mesh.
- Test identities, keys and messages are synthetic and separate from UKMesh and personal
  identities.
- RF testing follows [docs/legacy-rf-test-policy.md](docs/legacy-rf-test-policy.md); the current
  UK main/narrow profile is forbidden for testing.
- Known compiler and dependency limitations are tracked in `docs/toolchain-feasibility.md` and
  `docs/platform-support.md`; an untested capability is never claimed as supported.
