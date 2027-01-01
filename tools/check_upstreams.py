#!/usr/bin/env python3
"""Read-only upstream update check.

Compares the pinned revisions recorded in UPSTREAM.md with the current public heads of
MeshCore (`main`, the behavioural oracle) and upstream Blood (`dev`, the compiler baseline).
It only reads the public GitHub API (via `gh api` when available, `curl` otherwise) and
UPSTREAM.md; it never fetches into the tree, never writes and never moves a pin.

Exit status: 0 when every recorded pin is the current head, 1 when a newer head is seen
(reported, not acted on), 2 when the check could not run.
"""

import json
import re
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
UPSTREAM = ROOT / "UPSTREAM.md"

# (label, owner/repo, ref, regex against UPSTREAM.md)
TRACKED = [
    ("MeshCore", "meshcore-dev/MeshCore", "main", r"^\| Commit \| `([0-9a-f]{40})` \|"),
    ("Blood (upstream)", "anomalyco/blood", "dev", r"^\| Blood \(upstream baseline\) \| `([0-9a-f]{40})`"),
    ("Blood-ESP32", "hermes-gadget/Blood-ESP32", "main", r"MeshBlood pins \*\*Blood-ESP32\*\* commit `([0-9a-f]{40})`"),
]


def find_pin(pattern: str) -> str | None:
    text = UPSTREAM.read_text(encoding="utf-8")
    m = re.search(pattern, text, re.M)
    return m.group(1) if m else None


def gh_get(url: str) -> dict | None:
    """Read a public GitHub API URL without writing anything."""
    if shutil.which("gh"):
        p = subprocess.run(["gh", "api", url], capture_output=True, text=True)
    elif shutil.which("curl"):
        p = subprocess.run(["curl", "-fsS", "-H", "Accept: application/vnd.github+json", url],
                           capture_output=True, text=True)
    else:
        return None
    if p.returncode != 0:
        return None
    try:
        return json.loads(p.stdout)
    except json.JSONDecodeError:
        return None


def main() -> int:
    rows = []
    worst = 0
    for label, repo, ref, pattern in TRACKED:
        pin = find_pin(pattern)
        if not pin:
            rows.append((label, repo, ref, "no pin found in UPSTREAM.md", "?", None))
            worst = max(worst, 2)
            continue
        head = gh_get(f"repos/{repo}/commits/{ref}")
        if head is None or "sha" not in head:
            rows.append((label, repo, ref, pin, "unavailable (API)", None))
            worst = max(worst, 2)
            continue
        sha = head["sha"]
        subject = head.get("commit", {}).get("message", "").splitlines()[0] if head.get("commit") else ""
        state = "current" if sha == pin else "NEWER HEAD OBSERVED"
        if sha != pin:
            worst = max(worst, 1)
        rows.append((label, repo, ref, pin, state, (sha, subject)))

    for label, repo, ref, pin, state, extra in rows:
        print(f"{label} ({repo}@{ref})")
        print(f"  pinned: {pin}")
        if extra and isinstance(extra, tuple):
            sha, subject = extra
            print(f"  head:   {sha} — {subject}")
            print(f"  compare: https://github.com/{repo}/compare/{pin}...{sha}")
        print(f"  status: {state}")
    return worst


if __name__ == "__main__":
    sys.exit(main())
