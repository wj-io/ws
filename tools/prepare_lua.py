#!/usr/bin/env python3
"""Verify the immutable upstream trees, then reconstruct our Lua build tree."""
from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess

from build_paths import default_build_dir, ensure_build_platform
from ws_version import read_version

ROOT = Path(__file__).resolve().parent.parent


def digest(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def tree_hashes(path: Path) -> dict[str, str]:
    return {str(p.relative_to(path)): digest(p)
            for p in sorted(path.rglob("*"))
            if p.is_file() and p.name not in {".prepared", ".source-manifest.json"}}


def verify() -> tuple[dict, list, list]:
    lock = json.loads((ROOT / "vendor/lua/upstream.lock").read_text())
    for entry in lock.values():
        archive = ROOT / entry["archive"]
        if digest(archive) != entry["archive_sha256"]:
            raise SystemExit(f"upstream archive changed: {archive}")
        tree = ROOT / entry["tree"]
        actual = {str(p.relative_to(tree)) for p in tree.rglob("*") if p.is_file()}
        if actual != set(entry["files"]):
            raise SystemExit(f"upstream tree file list changed: {tree}")
        for name, expected in entry["files"].items():
            if digest(tree / name) != expected:
                raise SystemExit(f"upstream source changed: {tree / name}")
    series = json.loads((ROOT / "patches/lua/series.json").read_text())
    for patch in series:
        if digest(ROOT / "patches/lua" / patch["path"]) != patch["sha256"]:
            raise SystemExit(f"patch differs from series: {patch['path']}")
        original = ROOT / "vendor/lua/fixes" / (patch["upstream_commit"] + ".diff")
        if digest(original) != patch["original_diff_sha256"]:
            raise SystemExit(f"upstream fix differs from lock: {original}")
    local_series = json.loads((ROOT / "patches/lua/local-series.json").read_text())
    if not isinstance(local_series, list):
        raise SystemExit("WS local fix series must be an ordered list")
    local_paths, local_ids = set(), set()
    for patch in local_series:
        if (not isinstance(patch, dict) or patch.get("source") != "ws-local"
                or type(patch.get("upstream_reported")) is not bool
                or patch.get("lua_base") != lock["lua"]["version"]
                or not isinstance(patch.get("id"), str)
                or not re.fullmatch(r"[a-z0-9-]+", patch["id"])
                or not isinstance(patch.get("path"), str)
                or not re.fullmatch(r"local/[0-9]{4}-[a-z0-9-]+\.patch", patch["path"])
                or not isinstance(patch.get("sha256"), str)
                or not re.fullmatch(r"[0-9a-f]{64}", patch["sha256"])
                or not isinstance(patch.get("reason"), str) or not patch["reason"]
                or any(key in patch for key in ("upstream_commit", "original_diff_sha256"))):
            raise SystemExit("invalid WS local fix provenance/schema")
        if patch["path"] in local_paths or patch["id"] in local_ids:
            raise SystemExit("duplicate WS local fix path/id")
        local_paths.add(patch["path"])
        local_ids.add(patch["id"])
        path = ROOT / "patches/lua" / patch["path"]
        if not path.is_file() or path.is_symlink() or digest(path) != patch["sha256"]:
            raise SystemExit(f"WS local fix differs from local-series: {patch['path']}")
    actual_local = {p.relative_to(ROOT / "patches/lua").as_posix()
                    for p in (ROOT / "patches/lua/local").rglob("*.patch")}
    if actual_local != local_paths:
        raise SystemExit("WS local fix inventory differs from local-series")
    return lock, series, local_series


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--build", default=default_build_dir())
    parser.add_argument("--verify-only", action="store_true")
    args = parser.parse_args()
    lock, series, local_series = verify()
    if args.verify_only:
        print(f"official Lua 5.5.1 source/tests, {len(series)} upstream fixes and "
              f"{len(local_series)} independently locked WS local fixes verified")
        return
    build = (ROOT / args.build).resolve()
    if build == ROOT or ROOT not in build.parents or build.parts[len(ROOT.parts)] != "build":
        raise SystemExit("build directory must be build/ or a subtree of build/")
    try:
        platform_info = ensure_build_platform(build)
    except (ValueError, OSError) as error:
        raise SystemExit(str(error)) from error
    cc = os.environ.get("CC", "cc")
    compiler = subprocess.check_output([cc, "--version"], text=True).splitlines()[0]
    patch_id = hashlib.sha256(json.dumps(series, sort_keys=True).encode()).hexdigest()
    local_patch_id = hashlib.sha256(json.dumps(local_series, sort_keys=True).encode()).hexdigest()
    info = {
        "platform": platform_info["platform"],
        "target_os": platform_info["target_os"],
        "target_arch": platform_info["target_arch"],
        "runtime_version": read_version(ROOT),
        "lua_base": "5.5.1",
        "source_sha256": lock["lua"]["archive_sha256"],
        "patch_set_id": patch_id,
        "upstream_fix_count": len(series),
        "local_patch_set_id": local_patch_id,
        "local_fix_count": len(local_series),
        "patch_summary": f"{len(series)} upstream fixes + {len(local_series)} WS local "
                         + ("fix" if len(local_series) == 1 else "fixes"),
        "vm_abi": "lua55-ws-runtime-v1",
        "host_abi": "ws-native-sdk-v1",
        "compiler_abi": "lua55-source-only",
        "managed_vm": False,
        "compiler": compiler,
        "cflags": os.environ.get("CFLAGS", ""),
        "cppflags": os.environ.get("CPPFLAGS", ""),
        "ldflags": os.environ.get("LDFLAGS", ""),
        "build_recipe_sha256": digest(ROOT / "Makefile"),
        "prepare_tool_sha256": digest(Path(__file__).resolve()),
        "version_tool_sha256": digest(ROOT / "tools/ws_version.py"),
    }
    info["vm_build_id"] = hashlib.sha256(json.dumps(info, sort_keys=True).encode()).hexdigest()
    serialized = json.dumps(info, sort_keys=True, indent=2) + "\n"
    manifest = build / "build-info.json"
    tree = build / "lua"
    source_manifest = tree / ".source-manifest.json"
    if manifest.exists() and manifest.read_text() == serialized and (tree / ".prepared").exists() and source_manifest.exists():
        if tree_hashes(tree) == json.loads(source_manifest.read_text()):
            return
    build.mkdir(parents=True, exist_ok=True)
    candidate = build / "lua.pending"
    if candidate.exists():
        shutil.rmtree(candidate)
    shutil.copytree(ROOT / lock["lua"]["tree"], candidate)
    for patch in series + local_series:
        subprocess.run(["patch", "-s", "-f", "-p1", "-F0", "-i",
                        str(ROOT / "patches/lua" / patch["path"])],
                       cwd=candidate, check=True)
    (candidate / ".source-manifest.json").write_text(json.dumps(tree_hashes(candidate), sort_keys=True, indent=2) + "\n")
    if tree.exists():
        shutil.rmtree(tree)
    candidate.rename(tree)
    include = build / "include"
    include.mkdir(exist_ok=True)
    header = "/* Generated by tools/prepare_lua.py. */\n"
    for key, value in info.items():
        if isinstance(value, str):
            header += f"#define WS_{key.upper()} {json.dumps(value)}\n"
        elif type(value) is int:
            header += f"#define WS_{key.upper()} {value}\n"
    (include / "ws_build.h").write_text(header)
    manifest.write_text(serialized)
    (tree / ".prepared").write_text(info["vm_build_id"] + "\n")
    print(f"Lua {info['lua_base']} + {info['patch_summary']}: {info['vm_build_id'][:16]}")


if __name__ == "__main__":
    main()
