#!/usr/bin/env python3
"""Publish prebuilt framework providers with matching headers, WD and API data.

This tool never compiles, invokes ws, or loads a native library. The build owns
the shared object; the package records its bytes and platform identity.
"""
from build_paths import default_build_dir
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import stat
import struct
import tempfile

import build_ws_language_sdk as sdk_generator
from framework_extensions import ROOT, discover, safe_path
from ws_lualib import discover as discover_libraries
from ws_version import read_version


def encoded(value):
    return (json.dumps(value, ensure_ascii=False, sort_keys=True, indent=2) + "\n").encode()


def read_regular(root, name, maximum=256 * 1024 * 1024):
    if not safe_path(name):
        raise ValueError("unsafe framework package input: " + str(name))
    root = Path(root)
    path = root
    if root.is_symlink():
        raise ValueError("symlink framework package root")
    for part in name.split("/"):
        path = path / part
        if path.is_symlink():
            raise ValueError("symlink framework package input: " + name)
    descriptor = os.open(path, os.O_RDONLY | os.O_NONBLOCK | getattr(os, "O_NOFOLLOW", 0))
    with os.fdopen(descriptor, "rb") as source:
        metadata = os.fstat(source.fileno())
        if not stat.S_ISREG(metadata.st_mode) or metadata.st_size > maximum:
            raise ValueError("framework input is not a bounded regular file: " + name)
        content = source.read(maximum + 1)
        if len(content) > maximum:
            raise ValueError("framework input grew beyond its size limit: " + name)
    return content


def binary_identity(content):
    """Inspect shared-object headers without executing code or trusting uname."""
    if content.startswith(b"\x7fELF"):
        if len(content) < 52 or content[4] not in (1, 2) or content[5] not in (1, 2):
            raise ValueError("unsupported ELF header")
        order = "<" if content[5] == 1 else ">"
        bits = 64 if content[4] == 2 else 32
        if len(content) < (64 if bits == 64 else 52):
            raise ValueError("truncated ELF header")
        kind, machine = struct.unpack_from(order + "HH", content, 16)
        architecture = {3: "i386", 40: "arm", 62: "x86_64", 183: "aarch64", 243: "riscv"}.get(machine)
        if kind != 3 or architecture is None:
            raise ValueError("framework binary must be a supported ELF shared object")
        offset = struct.unpack_from(order + ("Q" if bits == 64 else "I"), content, 32 if bits == 64 else 28)[0]
        width, count = struct.unpack_from(order + "HH", content, 54 if bits == 64 else 42)
        if count and (width < (56 if bits == 64 else 32) or offset + width * count > len(content)):
            raise ValueError("invalid ELF program headers")
        if any(struct.unpack_from(order + "I", content, offset + width * index)[0] == 3 for index in range(count)):
            raise ValueError("framework binary is an ELF executable, not a shared library")
        return {"platform": "linux", "architecture": architecture, "word_bits": bits,
                "endianness": "little" if order == "<" else "big", "binary_format": "elf"}
    formats = {b"\xcf\xfa\xed\xfe": ("<", 64), b"\xfe\xed\xfa\xcf": (">", 64),
               b"\xce\xfa\xed\xfe": ("<", 32), b"\xfe\xed\xfa\xce": (">", 32)}
    magic = bytes(content[:4])
    if magic in formats:
        order, bits = formats[magic]
        if len(content) < (32 if bits == 64 else 28):
            raise ValueError("truncated Mach-O header")
        machine, _, kind = struct.unpack_from(order + "III", content, 4)
        architecture = {7: "i386", 12: "arm", 0x01000007: "x86_64", 0x0100000C: "arm64"}.get(machine)
        if kind != 6 or architecture is None:
            raise ValueError("framework binary must be a supported Mach-O dylib")
        return {"platform": "darwin", "architecture": architecture, "word_bits": bits,
                "endianness": "little" if order == "<" else "big", "binary_format": "mach-o"}
    raise ValueError("framework binary is not a supported ELF/Mach-O shared library")


def package_files(provider, catalog, build_root, sdk_root):
    """Return one complete release snapshot, using the current generated SDK."""
    root, build_root, sdk_root = Path(catalog["root"]), Path(build_root), Path(sdk_root)
    current_sdk = sdk_generator.render(discover_libraries(root), catalog)
    sdk_generator.publish(current_sdk, sdk_root, check=True)
    index = json.loads(current_sdk["index.json"])
    version = read_version()
    if index.get("ws_version") != version:
        raise ValueError("SDK and WS release version differ")
    if index.get("framework_catalog_digest") != catalog["digest"]:
        raise ValueError("SDK and framework provider metadata differ")
    candidates = [build_root / "lib" / (provider["binary"] + suffix) for suffix in (".so", ".dylib")]
    candidates = [path for path in candidates if path.exists() or path.is_symlink()]
    if len(candidates) != 1:
        raise ValueError("expected exactly one prebuilt provider library for " + provider["id"] + "; use one BUILD per platform")
    binary = candidates[0]
    content = read_regular(build_root, binary.relative_to(build_root).as_posix())
    identity = binary_identity(content)
    if binary.suffix != (".so" if identity["platform"] == "linux" else ".dylib"):
        raise ValueError("framework library suffix does not match its binary platform")
    files = {binary.name: content, "VERSION": (version + "\n").encode("ascii")}
    for item in provider["headers"]:
        files["include/" + item["path"]] = read_regular(root, item["source"], 8 * 1024 * 1024)
    for item in provider["api"]:
        api = read_regular(root, item["source"], 8 * 1024 * 1024)
        json.loads(api)
        files["api/" + item["path"]] = api
    names = {row["name"] for row in provider["exports"]} | set(provider["sdk_dependencies"])
    modules = [row for row in index["modules"] if row["name"] in names]
    if {row["name"] for row in modules} != names:
        raise ValueError("framework package has an unknown SDK dependency")
    for module in modules:
        files["sdk/" + module["path"]] = current_sdk[module["path"]].encode()
    apis = [row for row in index["apis"] if row["module"] in names]
    declarations = {row["path"] for row in modules}
    if any(row["path"] not in declarations for row in apis):
        raise ValueError("framework API definition depends on an unbundled declaration")
    subset = {**index, "modules": modules, "apis": apis, "api_count": len(apis), "subset": True,
              "package_provider_id": provider["id"], "package_provider_version": provider["version"],
              "catalog_files": [row for row in index["catalog_files"] if row["path"] in declarations],
              "declaration_files": [row for row in index["declaration_files"] if row["path"] in declarations],
              "framework_exports": provider["exports"],
              "framework_providers": [row for row in index["framework_providers"] if row["id"] == provider["id"]]}
    files["sdk/index.json"] = encoded(subset)
    manifest = {"schema_version": 1, "ws_version": version, "provider_id": provider["id"], "provider_version": provider["version"],
                "descriptor_abi": provider["descriptor_abi"], "host_abi": provider["host_abi"],
                "capabilities": provider["capabilities"], "features": provider["features"],
                "exports": provider["exports"], "binary": binary.name, **identity,
                "framework_catalog_digest": catalog["digest"], "sdk_digest": index["digest"],
                "source_manifest_sha256": hashlib.sha256(catalog["captured"][root / provider["manifest"]]).hexdigest(),
                "files": {name: {"sha256": hashlib.sha256(value).hexdigest(), "bytes": len(value)}
                          for name, value in sorted(files.items())}}
    files["manifest.json"] = encoded(manifest)
    return files


def existing_files(directory):
    directory = Path(directory)
    if directory.is_symlink() or directory.exists() and not directory.is_dir():
        raise ValueError("framework package output must be a real directory")
    result = {}
    if directory.exists():
        for path in directory.rglob("*"):
            if path.is_symlink():
                raise ValueError("framework package contains a symlink")
            mode = path.lstat().st_mode
            if stat.S_ISREG(mode):
                result[path.relative_to(directory).as_posix()] = read_regular(directory, path.relative_to(directory).as_posix())
            elif not stat.S_ISDIR(mode):
                raise ValueError("framework package contains a nonregular file")
    return result


def publish(files, directory, check=False):
    """Replace an owned package only after a complete stage and hash checks."""
    directory = Path(directory)
    actual = existing_files(directory)
    if actual == files:
        return
    if check:
        raise ValueError("framework package is stale: " + str(directory))
    if actual:
        try:
            old = json.loads(actual["manifest.json"])
            new = json.loads(files["manifest.json"])
            ownership = old["files"]
        except (KeyError, ValueError, TypeError) as error:
            raise ValueError("refusing an unowned framework package directory") from error
        if (not isinstance(ownership, dict) or old.get("schema_version") != 1 or old.get("provider_id") != new["provider_id"] or
                set(actual) != set(ownership) | {"manifest.json"}):
            raise ValueError("unknown files in existing framework package")
        for name, item in ownership.items():
            if (not safe_path(name) or not isinstance(item, dict) or
                    item.get("sha256") != hashlib.sha256(actual[name]).hexdigest() or item.get("bytes") != len(actual[name])):
                raise ValueError("existing framework package was modified: " + str(name))
    directory.parent.mkdir(parents=True, exist_ok=True)
    if any(path.is_symlink() for path in [directory.parent, *directory.parent.parents]):
        raise ValueError("symlink framework package parent")
    stage = Path(tempfile.mkdtemp(prefix=".ws-framework-stage-", dir=directory.parent))
    backup = None
    try:
        for name, content in files.items():
            if not safe_path(name):
                raise ValueError("unsafe framework package output")
            target = stage / name
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes(content)
        if directory.exists():
            backup = Path(tempfile.mkdtemp(prefix=".ws-framework-old-", dir=directory.parent))
            backup.rmdir()
            os.replace(directory, backup)
        try:
            os.replace(stage, directory)
        except BaseException:
            if backup is not None:
                os.replace(backup, directory)
                backup = None
            raise
    finally:
        if stage.exists():
            shutil.rmtree(stage)
        if backup is not None and backup.exists():
            shutil.rmtree(backup)


def build(build_root, *, root=ROOT, sdk_root=None, check=False):
    catalog = discover(root)
    build_root = Path(build_root).resolve()
    sdk_root = Path(sdk_root) if sdk_root is not None else Path(root) / "language/sdk"
    # Capture every provider before publishing any release directory.
    snapshots = [(provider, package_files(provider, catalog, build_root, sdk_root)) for provider in catalog["providers"]]
    for provider, files in snapshots:
        publish(files, build_root / "extensions/native" / provider["id"], check)
    return len(snapshots)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build", type=Path, default=default_build_dir())
    parser.add_argument("--check", action="store_true")
    arguments = parser.parse_args()
    try:
        count = build(arguments.build.resolve(), check=arguments.check)
    except (ValueError, OSError, KeyError) as error:
        parser.exit(1, "framework package: " + str(error) + "\n")
    print("Framework extension packages " + ("checked: " if arguments.check else "published: ") + str(count))


if __name__ == "__main__":
    main()
