#!/usr/bin/env python3
"""Canonical host-specific WS build paths and native-output ownership guard."""
from __future__ import annotations
import argparse
import json
import os
from pathlib import Path
import platform
import re
import tempfile

ROOT = Path(__file__).resolve().parents[1]


def host_platform(system=None, machine=None):
    """Return macos-arm64/linux-x86_64/etc.; unknown safe architectures remain."""
    system = (platform.system() if system is None else system).strip().lower()
    machine = (platform.machine() if machine is None else machine).strip().lower()
    target_os = {"darwin": "macos", "macos": "macos", "linux": "linux"}.get(system)
    if target_os is None:
        raise ValueError("unsupported WS host system: " + system)
    target_arch = {"aarch64": "arm64", "arm64": "arm64", "amd64": "x86_64", "x86_64": "x86_64"}.get(machine, machine)
    if not re.fullmatch(r"[a-z0-9][a-z0-9_.-]*", target_arch) or target_arch in (".", ".."):
        raise ValueError("invalid WS host architecture: " + machine)
    return target_os + "-" + target_arch


def default_build_dir(root=ROOT):
    """Absolute default; WS_BUILD_DIR is an exact override, relative to root."""
    root = Path(root).resolve()
    override = os.environ.get("WS_BUILD_DIR")
    if override is not None:
        if not override or "\0" in override:
            raise ValueError("WS_BUILD_DIR must be a nonempty path")
        return (root / override).resolve()
    return root / "build" / host_platform()


def default_binary(root=ROOT):
    return default_build_dir(root) / "bin/ws"


def ensure_build_platform(build_dir, root=ROOT, *, system=None, machine=None):
    """Stamp a generated build subtree, rejecting unowned/mismatched natives.

    Never deletes outputs. The exclusively committed stamp also prevents two
    different hosts concurrently claiming the same initially empty directory.
    """
    root = Path(root).resolve()
    build = (root / build_dir).resolve()
    build_root = root / "build"
    if build != build_root and build_root not in build.parents:
        raise ValueError("platform guard only permits build/ or its subtrees")
    identity = host_platform(system, machine)
    target_os, target_arch = identity.split("-", 1)
    expected = {"schema_version": 1, "platform": identity, "target_os": target_os, "target_arch": target_arch}
    stamp = build / ".build-platform.json"

    def validate():
        if stamp.is_symlink() or not stamp.is_file():
            raise ValueError("invalid build platform stamp: " + str(stamp))
        try:
            stored = json.loads(stamp.read_text(encoding="utf-8"))
        except (OSError, ValueError) as error:
            raise ValueError("invalid build platform stamp: " + str(stamp)) from error
        if stored != expected:
            raise ValueError("build platform mismatch: " + str(build) + " is " + str(stored.get("platform") if isinstance(stored, dict) else stored)
                             + ", requested " + identity + "; choose another BUILD directory or clean this one")
        return expected

    if stamp.exists() or stamp.is_symlink():
        return validate()
    if build.exists() and not build.is_dir():
        raise ValueError("build output is not a directory: " + str(build))
    if build.exists():
        for path in build.rglob("*"):
            name = path.name.lower()
            if path.is_file() and (path.suffix.lower() in (".o", ".a", ".so", ".dylib", ".dll", ".lib", ".exe") or ".so." in name):
                raise ValueError("unstamped native build outputs: " + str(path) + "; choose a fresh BUILD directory or clean the old directory")
            if path.is_file() and path.name in ("ws", "lua"):
                with path.open("rb") as file:
                    magic = file.read(8)
                if magic.startswith((b"\x7fELF", b"\xcf\xfa\xed\xfe", b"\xfe\xed\xfa\xcf", b"\xce\xfa\xed\xfe", b"\xfe\xed\xfa\xce", b"\xca\xfe\xba\xbe", b"\xbe\xba\xfe\xca", b"MZ")):
                    raise ValueError("unstamped native executable: " + str(path) + "; choose a fresh BUILD directory or clean the old directory")
    build.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(dir=build, prefix=".ws-platform-", delete=False) as output:
        temporary = Path(output.name)
        output.write((json.dumps(expected, sort_keys=True, indent=2) + "\n").encode())
    try:
        try:
            os.link(temporary, stamp)
        except FileExistsError:
            return validate()
    finally:
        temporary.unlink(missing_ok=True)
    return expected


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--ensure", type=Path, help="validate/stamp a native build directory")
    args = parser.parse_args()
    try:
        if args.ensure is not None:
            ensure_build_platform(args.ensure)
        else:
            print(host_platform())
    except (ValueError, OSError) as error:
        parser.exit(1, "WS build path: " + str(error) + "\n")


if __name__ == "__main__":
    main()
