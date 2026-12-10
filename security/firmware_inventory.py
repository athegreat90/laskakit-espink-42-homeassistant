#!/usr/bin/env python3
"""
Parses scripts/dependencies.psd1, prints the pinned firmware dependency inventory,
and queries OSV (https://api.osv.dev/v1/query) for known esp32:esp32 advisories.
"""
from __future__ import annotations

import argparse
import json
import re
import subprocess
import sys
import urllib.request
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parent.parent
MANIFEST_PATH = REPO_ROOT / "scripts" / "dependencies.psd1"
ARDUINO_ESP32_GIT = "https://github.com/espressif/arduino-esp32.git"
OSV_API = "https://api.osv.dev/v1/query"


def parse_dependencies_psd1(text: str) -> dict:
    core_match = re.search(r"Esp32CoreVersion\s*=\s*'([^']+)'", text)
    core_ver = core_match.group(1) if core_match else ""

    libs = []
    for m in re.finditer(
        r"@\{\s*Name\s*=\s*'([^']+)'\s*;\s*Version\s*=\s*'([^']+)'\s*;\s*Purpose\s*=\s*'([^']+)'\s*\}",
        text,
    ):
        libs.append({"name": m.group(1), "version": m.group(2), "purpose": m.group(3)})
    return {"esp32_core": core_ver, "libraries": libs}


def resolve_git_tag_sha(repo_url: str, tag: str) -> str | None:
    try:
        out = subprocess.check_output(
            ["git", "ls-remote", repo_url, f"refs/tags/{tag}"],
            text=True,
            timeout=15,
        ).strip()
        if out:
            return out.split()[0]
    except Exception as exc:
        print(f"::warning::Could not resolve git tag {tag}: {exc}", file=sys.stderr)
    return None


def query_osv_commit(commit_sha: str) -> list[dict]:
    payload = json.dumps({"commit": commit_sha}).encode("utf-8")
    req = urllib.request.Request(
        OSV_API,
        data=payload,
        headers={"Content-Type": "application/json"},
        method="POST",
    )
    try:
        with urllib.request.urlopen(req, timeout=15) as resp:
            data = json.loads(resp.read().decode("utf-8"))
            return data.get("vulns", [])
    except Exception as exc:
        print(f"::warning::OSV query failed: {exc}", file=sys.stderr)
        return []


def main() -> int:
    parser = argparse.ArgumentParser(description="Firmware dependency inventory and OSV check.")
    parser.add_argument("--require-clear", action="store_true", help="Exit non-zero if OSV advisories are found.")
    parser.add_argument("--offline", action="store_true", help="Skip remote OSV/git queries.")
    args = parser.parse_args()

    inv = parse_dependencies_psd1(MANIFEST_PATH.read_text(encoding="utf-8"))
    print(f"Pinned Core: esp32:esp32@{inv['esp32_core']}")
    print("Pinned Libraries:")
    for lib in inv["libraries"]:
        print(f"  - {lib['name']}@{lib['version']}: {lib['purpose']}")

    vulns: list[dict] = []
    if not args.offline and inv["esp32_core"]:
        sha = resolve_git_tag_sha(ARDUINO_ESP32_GIT, inv["esp32_core"])
        if sha:
            print(f"Resolved esp32:esp32@{inv['esp32_core']} -> {sha}")
            vulns = query_osv_commit(sha)
            for v in vulns:
                vid = v.get("id", "UNKNOWN")
                summary = v.get("summary", "")
                print(f"::warning::OSV advisory {vid}: {summary}")
        else:
            print("Tag SHA unavailable; skipping OSV query.")

    print(f"OSV advisories found: {len(vulns)}")
    if args.require_clear and vulns:
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
