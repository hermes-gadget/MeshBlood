#!/usr/bin/env python3
"""Build parity-manifest.json from a pinned MeshCore checkout.

Usage:
    python3 tools/build_parity_manifest.py --upstream ../meshcore-upstream \
        --out parity-manifest.json --markdown docs/PARITY.md

The manifest is the machine-readable half of the parity ledger. Its entries are
created in `inventoried` state by this script; translation status, destinations,
tests and evidence are filled in by hand (or by later tooling) as work lands.
"""

from __future__ import annotations

import argparse
import datetime as dt
import json
import os
import subprocess
import sys

SCHEMA_VERSION = 1

# subsystem -> (id prefix)
PREFIX = {
    "ci": "CI",
    "core": "CORE",
    "helpers": "HELP",
    "role:companion_radio": "ROLE-COMPANION",
    "role:kiss_modem": "ROLE-KISS",
    "role:simple_repeater": "ROLE-REPEATER",
    "role:simple_room_server": "ROLE-ROOM",
    "role:simple_secure_chat": "ROLE-CHAT",
    "role:simple_sensor": "ROLE-SENSOR",
    "arch:esp32": "ARCH-ESP32",
    "arch:stm32": "ARCH-STM32",
    "boards": "BOARD",
    "variants": "VAR",
    "tests": "TEST",
    "lib": "LIB",
    "docs": "DOC",
    "root": "ROOT",
}

CODE_EXT = {".c", ".cc", ".cpp", ".cxx", ".h", ".hh", ".hpp", ".hxx", ".ino"}
DOC_EXT = {".md", ".txt", ".rst", ".pdf", ".png", ".jpg", ".svg"}
CONFIG_EXT = {".ini", ".json", ".csv", ".yml", ".yaml", ".toml"}


def git(upstream: str, *args: str) -> str:
    return subprocess.check_output(
        ["git", "-C", upstream, *args], text=True
    ).strip()


def classify(path: str) -> tuple[str, str | None]:
    """Return (subsystem, area) for an upstream-relative path."""
    parts = path.split("/")
    if path.startswith(".github/"):
        return "ci", None
    if path.startswith("src/helpers/"):
        if len(parts) >= 3 and "." not in parts[2]:
            return "helpers", parts[2]
        return "helpers", None
    if path.startswith("src/"):
        return "core", None
    if path.startswith("examples/"):
        return "role:" + parts[1], None
    if path.startswith("arch/"):
        return "arch:" + parts[1], None
    if path.startswith("boards/"):
        return "boards", None
    if path.startswith("variants/"):
        return "variants", parts[1] if len(parts) > 2 else None
    if path.startswith("test/"):
        return "tests", None
    if path.startswith("lib/"):
        return "lib", None
    if path.startswith("docs/"):
        return "docs", None
    return "root", None


def kind_for(path: str) -> str:
    ext = os.path.splitext(path)[1].lower()
    if ext in CODE_EXT:
        return "source"
    if ext in DOC_EXT:
        return "doc"
    if ext in CONFIG_EXT:
        return "config"
    return "other"


def count_lines(path: str) -> int:
    try:
        with open(path, "rb") as fh:
            return fh.read().count(b"\n")
    except OSError:
        return 0


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--upstream", required=True, help="path to the pinned MeshCore checkout")
    ap.add_argument("--out", default="parity-manifest.json")
    ap.add_argument("--markdown", default=None)
    args = ap.parse_args()

    upstream = os.path.abspath(args.upstream)
    commit = git(upstream, "rev-parse", "HEAD")
    commit_date = git(upstream, "log", "-1", "--format=%cI")
    commit_subject = git(upstream, "log", "-1", "--format=%s")

    files = git(upstream, "ls-files").splitlines()
    blob_by_path: dict[str, str] = {}
    for line in git(upstream, "ls-files", "-s").splitlines():
        meta, _, path = line.partition("\t")
        parts = meta.split()
        if len(parts) >= 2:
            blob_by_path[path] = parts[1]

    # Preserve ids and populated requirement fields from an existing manifest: ids are stable
    # across regeneration and new paths take fresh numbers after the highest id ever issued
    # (id_counters keeps the high-water mark so ids of deleted paths are never recycled).
    previous: dict[str, dict] = {}
    if os.path.exists(args.out):
        with open(args.out, encoding="utf-8") as fh:
            old = json.load(fh)
        for e in old.get("entries", []):
            if isinstance(e, dict) and e.get("upstream_path") and e.get("id"):
                previous[e["upstream_path"]] = e
    else:
        old = {}

    counters: dict[str, int] = {}
    for prefix, n in (old.get("id_counters") or {}).items():
        if isinstance(n, int):
            counters[prefix] = max(counters.get(prefix, 0), n)
    for e in previous.values():
        prefix, _, num = e["id"].rpartition("-")
        if prefix and num.isdigit():
            counters[prefix] = max(counters.get(prefix, 0), int(num))

    entries = []

    for rel in files:
        subsystem, area = classify(rel)
        prefix = PREFIX[subsystem]
        old_e = previous.get(rel)
        new_blob = blob_by_path.get(rel)
        if old_e is not None:
            entry = dict(old_e)
            entry.update(
                subsystem=subsystem,
                area=area,
                upstream_commit=commit,
                kind=kind_for(rel),
                lines=count_lines(os.path.join(upstream, rel)),
                upstream_blob=new_blob,
            )
            old_blob = old_e.get("upstream_blob")
            blob_missing = not isinstance(old_blob, str) or len(old_blob) != 40
            blob_changed = bool(new_blob) and old_blob != new_blob
            was_verified = (old_e.get("status") != "inventoried"
                            or bool(old_e.get("evidence"))
                            or bool(old_e.get("last_verified_commit")))
            if (blob_missing or blob_changed) and was_verified:
                entry.update(
                    status="inventoried",
                    reviewer=None,
                    last_verified_commit=None,
                    tests=[],
                    evidence=[],
                )
                prev_notes = (old_e.get("notes") or "").strip()
                if blob_missing:
                    note = ("upstream blob identity missing or invalid in the previous "
                            f"manifest at pin {commit[:12]}; verification reset")
                else:
                    note = (f"upstream blob changed {old_blob[:12]} -> {new_blob[:12]} "
                            f"at pin {commit[:12]}; verification reset")
                entry["notes"] = f"{prev_notes}; {note}" if prev_notes else note
        else:
            counters[prefix] = counters.get(prefix, 0) + 1
            entry = {
                "id": f"{prefix}-{counters[prefix]:04d}",
                "subsystem": subsystem,
                "area": area,
                "upstream_path": rel,
                "upstream_commit": commit,
                "upstream_blob": new_blob,
                "kind": kind_for(rel),
                "lines": count_lines(os.path.join(upstream, rel)),
                "status": "inventoried",
                "requirement": None,
                "behaviour": None,
                "destination": None,
                "symbols": [],
                "roles": [],
                "platforms": [],
                "build_flags": [],
                "tests": [],
                "evidence": [],
                "reviewer": None,
                "last_verified_commit": None,
                "notes": "",
            }
        entries.append(entry)

    entries.sort(key=lambda e: (e["subsystem"], e["upstream_path"]))

    by_subsystem: dict[str, dict] = {}
    for e in entries:
        s = by_subsystem.setdefault(e["subsystem"], {"entries": 0, "lines": 0})
        s["entries"] += 1
        s["lines"] += e["lines"]

    by_status: dict[str, int] = {}
    for e in entries:
        st = e.get("status", "inventoried")
        by_status[st] = by_status.get(st, 0) + 1

    tags = {}
    for tag in git(upstream, "tag", "--list").splitlines():
        if tag.startswith(("companion-", "repeater-", "room-server-")):
            tags[tag] = git(upstream, "rev-list", "-n1", tag)

    manifest = {
        "schema_version": SCHEMA_VERSION,
        "project": "MeshBlood",
        "generated_at": dt.datetime.now(dt.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
        "upstream": {
            "repo": "https://github.com/meshcore-dev/MeshCore",
            "pinned_commit": commit,
            "pinned_commit_date": commit_date,
            "pinned_subject": commit_subject,
            "pinned_ref": "main",
            "release_tags": tags,
            "latest_observed_commit": commit,
            "latest_observed_checked_at": dt.datetime.now(dt.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
        },
        "status_legend": [
            "inventoried: listed from the pinned tree; destination/notes say whether any code is translated and what is still missing",
            "ported-unverified: Blood translation exists, no test evidence yet",
            "host verified: approved host tests pass for this entry",
            "hardware verified: physical test on the named board passes",
            "blocked: concrete blocker recorded in notes",
            "not applicable: out of scope with a written justification",
        ],
        "totals": {
            "entries": len(entries),
            "lines": sum(e["lines"] for e in entries),
            "by_status": by_status,
            "by_subsystem": by_subsystem,
        },
        "id_counters": counters,
        "entries": entries,
    }

    with open(args.out, "w", encoding="utf-8") as fh:
        json.dump(manifest, fh, indent=2, sort_keys=False)
        fh.write("\n")

    print(f"wrote {args.out}: {len(entries)} entries, {manifest['totals']['lines']} lines")

    if args.markdown:
        write_markdown(manifest, args.markdown)
        print(f"wrote {args.markdown}")
    return 0


def write_markdown(manifest: dict, path: str) -> None:
    u = manifest["upstream"]
    t = manifest["totals"]
    lines = []
    lines.append("# MeshBlood parity ledger\n")
    lines.append(
        "Generated from `parity-manifest.json`, the machine-readable ledger of record. "
        "Every pinned upstream path has an inventory entry here. An entry in `inventoried` state is "
        "an inventory row, not a completed requirement: the requirement-level fields (behaviour, "
        "symbols, roles, platforms, build flags, tests, evidence, reviewer, last verified commit) "
        "are filled in as translation lands.\n"
    )
    lines.append("## Pinned upstream\n")
    lines.append(f"- Repository: {u['repo']}")
    lines.append(f"- Pinned commit: `{u['pinned_commit']}` ({u['pinned_commit_date']})")
    lines.append(f"- Pinned ref: `{u['pinned_ref']}`")
    lines.append(f"- Latest observed: `{u['latest_observed_commit']}` (checked {u['latest_observed_checked_at']})")
    lines.append("")
    lines.append("## Status legend\n")
    for s in manifest["status_legend"]:
        lines.append(f"- {s}")
    lines.append("")
    lines.append("## Coverage snapshot\n")
    lines.append(f"- Entries: **{t['entries']}**")
    lines.append(f"- Upstream lines inventoried: **{t['lines']}**")
    bs = t.get("by_status", {})
    host_ok = bs.get("host verified", 0)
    hw_ok = bs.get("hardware verified", 0)
    translated = host_ok + hw_ok
    pct = (100.0 * translated / t["entries"]) if t["entries"] else 0.0
    pct_hw = (100.0 * hw_ok / t["entries"]) if t["entries"] else 0.0
    lines.append(f"- Host-verified or better: **{translated}** ({pct:.2f}% of entries)")
    lines.append(f"- Hardware-verified: **{hw_ok}** ({pct_hw:.2f}% of entries)")
    lines.append("")
    lines.append("Coverage is counted from ledger entries, never from lines of code. "
                 "A line count is inventory size only and is not a parity percentage.\n")
    lines.append("| Subsystem | Entries | Upstream lines |")
    lines.append("| --- | ---: | ---: |")
    for sub in sorted(t["by_subsystem"]):
        s = t["by_subsystem"][sub]
        lines.append(f"| `{sub}` | {s['entries']} | {s['lines']} |")
    lines.append("")
    lines.append("## How to update\n")
    lines.append("1. Change an entry's `status`, `destination`, `tests` and `evidence` in "
                 "`parity-manifest.json` in the same commit as the translation.")
    lines.append("2. Regenerate this file (or edit it in step with the JSON) so the two agree.")
    lines.append("3. A test on an old commit does not prove a later revision: re-run and "
                 "re-record after any change.")
    lines.append("")
    with open(path, "w", encoding="utf-8") as fh:
        fh.write("\n".join(lines) + "\n")


if __name__ == "__main__":
    sys.exit(main())
