#!/usr/bin/env python3
"""Validate the MeshBlood parity ledger (structure, consistency and upstream coverage)."""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import re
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
    "upstream_blob",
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
LIST_FIELDS = ("symbols", "roles", "platforms", "build_flags", "tests", "evidence")
STR_OR_NONE_FIELDS = ("requirement", "behaviour", "destination", "reviewer",
                      "last_verified_commit", "area", "kind")
VERIFIED_STATUSES = {"host verified", "hardware verified"}
JUSTIFIED_STATUSES = {"blocked", "not applicable"}
ID_RE = re.compile(r"[A-Z][A-Z0-9]*(?:-[A-Z0-9]+)*-[0-9]{4}", re.ASCII)
BLOB_RE = re.compile(r"[0-9a-f]{40}", re.ASCII)


def git_blob_sha(data: bytes) -> str:
    h = hashlib.sha1()
    h.update(b"blob %d\0" % len(data))
    h.update(data)
    return h.hexdigest()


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
    by_subsystem: dict[str, dict] = {}

    for i, e in enumerate(entries):
        missing = REQUIRED_FIELDS - set(e)
        if missing:
            errors.append(f"entry {i} missing fields: {sorted(missing)}")
            continue
        eid = e["id"]
        if not isinstance(eid, str) or not ID_RE.fullmatch(eid):
            errors.append(f"entry {i}: invalid id {eid!r}")
        blob = e.get("upstream_blob")
        if not isinstance(blob, str) or not BLOB_RE.fullmatch(blob):
            errors.append(f"{eid}: upstream_blob must be a 40-hex git blob id")
        if eid in seen_ids:
            errors.append(f"duplicate id: {eid}")
        seen_ids.add(eid)
        if e["upstream_path"] in seen_paths:
            errors.append(f"duplicate upstream_path: {e['upstream_path']}")
        seen_paths.add(e["upstream_path"])
        if e["status"] not in ALLOWED_STATUS:
            errors.append(f"{eid}: unknown status {e['status']!r}")
        if e["upstream_commit"] != upstream_commit:
            errors.append(f"{eid}: upstream_commit differs from pinned commit")
        if not isinstance(e["lines"], int) or isinstance(e["lines"], bool):
            errors.append(f"{eid}: lines must be an integer")
            e_lines = 0
        else:
            e_lines = e["lines"]
        if not isinstance(e["notes"], str):
            errors.append(f"{eid}: notes must be a string")
        for f in LIST_FIELDS:
            v = e.get(f)
            if not isinstance(v, list) or any(not isinstance(x, str) for x in v):
                errors.append(f"{eid}: {f} must be a list of strings")
        for f in STR_OR_NONE_FIELDS:
            v = e.get(f)
            if v is not None and not isinstance(v, str):
                errors.append(f"{eid}: {f} must be a string or null")
        if e["status"] in VERIFIED_STATUSES:
            ev = e.get("evidence") or []
            if not ev or any(not x.strip() for x in ev):
                errors.append(f"{eid}: status {e['status']!r} requires non-blank evidence")
            lvc = e.get("last_verified_commit") or ""
            if not lvc.strip():
                errors.append(f"{eid}: status {e['status']!r} requires last_verified_commit")
        if e["status"] in JUSTIFIED_STATUSES and not (e.get("notes") or "").strip():
            errors.append(f"{eid}: status {e['status']!r} requires notes")
        counts[e["status"]] = counts.get(e["status"], 0) + 1
        lines += e_lines
        sub = by_subsystem.setdefault(e["subsystem"], {"entries": 0, "lines": 0})
        sub["entries"] += 1
        sub["lines"] += e_lines

    totals = m["totals"]
    if totals.get("entries") != len(entries):
        errors.append(f"totals.entries={totals.get('entries')} != {len(entries)}")
    if totals.get("lines") != lines:
        errors.append(f"totals.lines={totals.get('lines')} != {lines}")
    if totals.get("by_status") != counts:
        errors.append(f"totals.by_status={totals.get('by_status')} != {counts}")
    if totals.get("by_subsystem") != by_subsystem:
        errors.append("totals.by_subsystem does not match the entries")

    if args.tree_root:
        expected = tree_files(args.tree_root)
        missing = sorted(expected - seen_paths)
        extra = sorted(seen_paths - expected)
        if missing:
            errors.append(f"{len(missing)} pinned upstream paths missing from the manifest, e.g. {missing[:5]}")
        if extra:
            errors.append(f"{len(extra)} manifest paths not in the pinned upstream tree, e.g. {extra[:5]}")
        bad_lines = 0
        bad_blobs = 0
        for e in entries:
            if "upstream_path" not in e or "lines" not in e:
                continue
            rel = e["upstream_path"]
            if rel not in expected:
                continue
            try:
                with open(os.path.join(args.tree_root, rel), "rb") as fh:
                    data = fh.read()
            except OSError:
                errors.append(f"{e.get('id')}: cannot read {rel} in tree")
                continue
            actual = data.count(b"\n")
            if actual != e["lines"]:
                bad_lines += 1
                if bad_lines <= 5:
                    errors.append(f"{e.get('id')}: lines={e['lines']} but tree has {actual} for {rel}")
            if git_blob_sha(data) != e.get("upstream_blob"):
                bad_blobs += 1
                if bad_blobs <= 5:
                    errors.append(f"{e.get('id')}: upstream_blob does not match {rel} content")
        if bad_lines > 5:
            errors.append(f"{bad_lines} entries have wrong line counts")
        if bad_blobs > 5:
            errors.append(f"{bad_blobs} entries have wrong blob ids")

    if errors:
        print(f"ledger check FAILED ({len(errors)} problems)")
        for line in errors[:40]:
            print(" -", line)
        return 1

    print(f"ledger check ok: {len(entries)} entries, {lines} lines, statuses {counts}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
