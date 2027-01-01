#!/usr/bin/env python3
"""Validate the MeshBlood parity ledger (structure, consistency and upstream coverage)."""

from __future__ import annotations

import argparse
import json
import os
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
    "area",
    "upstream_path",
    "upstream_commit",
    "kind",
    "lines",
    "status",
    "requirement",
    "behaviour",
    "destination",
    "symbols",
    "roles",
    "platforms",
    "build_flags",
    "tests",
    "evidence",
    "reviewer",
    "last_verified_commit",
    "notes",
}


def tree_files(root: str) -> set[str]:
    found: set[str] = set()
    for dirpath, dirnames, filenames in os.walk(root):
        dirnames[:] = [d for d in dirnames if d != ".git"]
        for name in filenames:
            rel = os.path.relpath(os.path.join(dirpath, name), root)
            found.add(rel.replace(os.sep, "/"))
    return found


def count_lines(path: str) -> int:
    with open(path, "rb") as fh:
        return fh.read().count(b"\n")


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("manifest", nargs="?", default="parity-manifest.json")
    ap.add_argument("--tree-root", default=None,
                    help="directory of the pinned upstream tree to compare the manifest against")
    args = ap.parse_args()

    with open(args.manifest, encoding="utf-8") as fh:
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
    seen_ids: set[str] = set()
    seen_paths: set[str] = set()
    counts: dict[str, int] = {}
    lines = 0

    for i, e in enumerate(entries):
        missing = REQUIRED_FIELDS - set(e)
        if missing:
            errors.append(f"entry {i} missing fields: {sorted(missing)}")
            continue
        if e["id"] in seen_ids:
            errors.append(f"duplicate id: {e['id']}")
        seen_ids.add(e["id"])
        if e["upstream_path"] in seen_paths:
            errors.append(f"duplicate upstream_path: {e['upstream_path']}")
        seen_paths.add(e["upstream_path"])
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

    if args.tree_root:
        expected = tree_files(args.tree_root)
        missing = sorted(expected - seen_paths)
        extra = sorted(seen_paths - expected)
        if missing:
            errors.append(f"{len(missing)} pinned upstream paths missing from the manifest, e.g. {missing[:5]}")
        if extra:
            errors.append(f"{len(extra)} manifest paths not in the pinned upstream tree, e.g. {extra[:5]}")
        bad_lines = 0
        for e in entries:
            if "upstream_path" not in e or "lines" not in e:
                continue
            rel = e["upstream_path"]
            if rel not in expected:
                continue
            try:
                actual = count_lines(os.path.join(args.tree_root, rel))
            except OSError:
                errors.append(f"{e.get('id')}: cannot read {rel} in tree")
                continue
            if actual != e["lines"]:
                bad_lines += 1
                if bad_lines <= 5:
                    errors.append(f"{e.get('id')}: lines={e['lines']} but tree has {actual} for {rel}")
        if bad_lines > 5:
            errors.append(f"{bad_lines} entries have wrong line counts")

    if errors:
        print(f"ledger check FAILED ({len(errors)} problems)")
        for line in errors[:40]:
            print(" -", line)
        return 1

    print(f"ledger check ok: {len(entries)} entries, {lines} lines, statuses {counts}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
