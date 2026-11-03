#!/usr/bin/env python3
"""Read the single WS release version and refresh generated manifest fields."""
from __future__ import annotations

import argparse
import json
import os
from pathlib import Path
import re
import tempfile

ROOT = Path(__file__).resolve().parent.parent
_NUMBER = r"(?:0|[1-9][0-9]*)"
_PRERELEASE = r"(?:0|[1-9][0-9]*|[0-9]*[A-Za-z-][0-9A-Za-z-]*)"
_SEMVER = re.compile(
    rf"{_NUMBER}\.{_NUMBER}\.{_NUMBER}"
    rf"(?:-{_PRERELEASE}(?:\.{_PRERELEASE})*)?"
    r"(?:\+[0-9A-Za-z-]+(?:\.[0-9A-Za-z-]+)*)?", re.ASCII)
MANIFESTS = ("extensions/ws-language/package.json", "extensions/ws-lua-debug/package.json")


def read_version(root: Path | None = None) -> str:
    """Read one SemVer, with an optional final newline; never use a fallback."""
    path = (Path(root) if root is not None else ROOT) / "VERSION"
    try:
        raw = path.read_text(encoding="ascii")
    except (OSError, UnicodeError) as error:
        raise ValueError(f"cannot read WS version: {path}: {error}") from error
    version = raw.removesuffix("\n")
    if len(version) > 200 or _SEMVER.fullmatch(version) is None:
        raise ValueError(f"invalid WS version in {path}: expected one SemVer such as 0.1.0-dev")
    return version


def sync_manifests(root: Path | None = None, *, check: bool = False) -> list[str]:
    root = Path(root) if root is not None else ROOT
    version = read_version(root)
    pending = []
    for relative in MANIFESTS:
        path = root / relative
        data = json.loads(path.read_text(encoding="utf-8"))
        if data.get("version") != version:
            data["version"] = version
            pending.append((relative, path, json.dumps(data, ensure_ascii=False, indent=2) + "\n"))
    if check and pending:
        raise ValueError("WS version fields are stale; run make version-sync: " + ", ".join(row[0] for row in pending))
    for _, path, content in pending:
        descriptor, temporary = tempfile.mkstemp(prefix=".ws-version-", dir=path.parent)
        try:
            with os.fdopen(descriptor, "w", encoding="utf-8") as stream:
                stream.write(content)
            os.chmod(temporary, path.stat().st_mode & 0o777)
            os.replace(temporary, path)
        finally:
            if os.path.exists(temporary):
                os.unlink(temporary)
    return [row[0] for row in pending]


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    action = parser.add_mutually_exclusive_group()
    action.add_argument("--sync", action="store_true", help="refresh generated package.json version fields")
    action.add_argument("--check", action="store_true", help="reject stale generated package.json version fields")
    args = parser.parse_args()
    try:
        if args.sync or args.check:
            sync_manifests(check=args.check)
            print(f"WS version {'checked' if args.check else 'synchronized'}: {read_version()}")
        else:
            print(read_version())
    except (ValueError, OSError) as error:
        parser.exit(1, f"{error}\n")


if __name__ == "__main__":
    main()
