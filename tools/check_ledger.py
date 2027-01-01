#!/usr/bin/env python3
"""Validate the MeshBlood parity ledger (structure and internal consistency)."""

from __future__ import annotations

import json
import sys

ALLOWED_STATUS = {
    "inventoried",
    "ported-unverified",
    "host verified",
    "hardware verified",
    "blocked",
    "not applicable",
}
REQUIRED_FIELDS = {
    "id",
    "subsystem",
    "upstream_path",
    "upstream_commit",
    "status",
    "destination",
    "tests",
    "evidence",
}


def main(path: str = "parity-manifest.json") -> int:
    with open(path, encoding="utf-8") as fh:
        m = json.load(fh)

    errors: list[str] = []

    for key in ("schema_version", "upstream", "entries", "totals"):
        if key not in m:
            errors.append(f"missing top-level key: {key}")
    if errors:
        print("\n".join(errors))
        return 1

    upstream_commit = m["upstream"].get("pinned_commit")
    entries = m["entries"]
    seen: set[str] = set()
    counts: dict[str, int] = {}
    lines = 0

    for i, e in enumerate(entries):
        missing = REQUIRED_FIELDS - set(e)
        if missing:
            errors.append(f"entry {i} missing fields: {sorted(missing)}")
            continue
        if e["id"] in seen:
            errors.append(f"duplicate id: {e['id']}")
        seen.add(e["id"])
        if e["status"] not in ALLOWED_STATUS:
            errors.append(f"{e['id']}: unknown status {e['status']!r}")
        if e["upstream_commit"] != upstream_commit:
            errors.append(f"{e['id']}: upstream_commit differs from pinned commit")
        counts[e["status"]] = counts.get(e["status"], 0) + 1
        lines += int(e.get("lines") or 0)

    totals = m["totals"]
    if totals.get("entries") != len(entries):
        errors.append(f"totals.entries={totals.get('entries')} != {len(entries)}")
    if totals.get("lines") != lines:
        errors.append(f"totals.lines={totals.get('lines')} != {lines}")
    if totals.get("by_status") != counts:
        errors.append(f"totals.by_status={totals.get('by_status')} != {counts}")

    if errors:
        print(f"ledger check FAILED ({len(errors)} problems)")
        for line in errors[:40]:
            print(" -", line)
        return 1

    print(f"ledger check ok: {len(entries)} entries, {lines} lines, statuses {counts}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1] if len(sys.argv) > 1 else "parity-manifest.json"))
