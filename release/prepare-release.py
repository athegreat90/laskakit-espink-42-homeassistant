#!/usr/bin/env python3
"""
Validates VERSION + CHANGELOG.md consistency and writes SHA256 checksums for
offline-preview release binaries. Never modifies remotes or publishes releases automatically.
"""
from __future__ import annotations

import hashlib
import re
import sys
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parent.parent
VERSION_FILE = REPO_ROOT / "VERSION"
CHANGELOG_FILE = REPO_ROOT / "CHANGELOG.md"
PREVIEW_BUILD_DIR = REPO_ROOT / ".build-preview"


def main() -> int:
    version = VERSION_FILE.read_text(encoding="utf-8").strip()
    if not re.fullmatch(r"\d+\.\d+\.\d+", version):
        sys.stderr.write(f"Invalid VERSION '{version}'; expected SemVer X.Y.Z\n")
        return 1

    changelog = CHANGELOG_FILE.read_text(encoding="utf-8")
    if f"## [{version}]" not in changelog:
        sys.stderr.write(f"CHANGELOG.md does not contain section '## [{version}]'\n")
        return 1

    bins = sorted(PREVIEW_BUILD_DIR.glob("*/*.ino.bin")) if PREVIEW_BUILD_DIR.exists() else []
    if not bins:
        print(f"Version {version} validated against CHANGELOG.md (no .build-preview binaries present yet).")
        return 0

    out_dir = REPO_ROOT / "release" / f"v{version}"
    out_dir.mkdir(parents=True, exist_ok=True)
    checksums = []
    for b in bins:
        digest = hashlib.sha256(b.read_bytes()).hexdigest()
        target_name = f"{b.parent.name}-{b.name}"
        checksums.append(f"{digest}  {target_name}")
    (out_dir / "SHA256SUMS.txt").write_text("\n".join(checksums) + "\n", encoding="utf-8")
    print(f"Prepared release checksum manifest at {out_dir / 'SHA256SUMS.txt'}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
