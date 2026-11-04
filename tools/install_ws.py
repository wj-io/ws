#!/usr/bin/env python3
"""Install a complete, versioned WS runtime below a user prefix.

The command entry resolves one immutable build before exec. Version names stay
readable while hidden content-addressed builds remain available to old processes.
"""
from __future__ import annotations

import argparse
from contextlib import contextmanager
import fcntl
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import re
import shlex
import shutil
import stat
import struct
import subprocess
import tempfile
import uuid

from build_paths import ROOT, default_build_dir, host_platform
from ws_version import read_version, _SEMVER

ROOT_MARKER = ".ws-install-root.json"
RELEASE_MANIFEST = ".install-manifest.json"
COMMAND_TARGET = "../share/ws/launcher"
MAX_FILE_BYTES = 256 * 1024 * 1024
MAX_PACKAGE_BYTES = 512 * 1024 * 1024
MAX_FILES = 8192
HASH = re.compile(r"[0-9a-f]{64}")
MODULE = re.compile(r"[A-Za-z_][A-Za-z0-9_.-]*")


def encoded(value):
    return (json.dumps(value, ensure_ascii=False, sort_keys=True, indent=2) + "\n").encode("utf-8")


def sha(content):
    return hashlib.sha256(content).hexdigest()


def relative_name(value):
    if not isinstance(value, str) or not value or "\\" in value or "\0" in value:
        raise ValueError("unsafe installed path: " + str(value))
    path = PurePosixPath(value)
    if path.is_absolute() or any(part in ("", ".", "..") for part in value.split("/")):
        raise ValueError("unsafe installed path: " + value)
    return value


def regular(root, name):
    """Read bounded regular files, without following any source subtree link."""
    relative_name(name)
    path = Path(root)
    for part in name.split("/"):
        path = path / part
        if path.is_symlink():
            raise ValueError("symlink install input: " + str(path))
    descriptor = os.open(path, os.O_RDONLY | os.O_NONBLOCK | getattr(os, "O_NOFOLLOW", 0))
    with os.fdopen(descriptor, "rb") as stream:
        metadata = os.fstat(stream.fileno())
        if not stat.S_ISREG(metadata.st_mode) or metadata.st_size > MAX_FILE_BYTES:
            raise ValueError("install input is not a bounded regular file: " + str(path))
        value = stream.read(MAX_FILE_BYTES + 1)
        if len(value) > MAX_FILE_BYTES:
            raise ValueError("install input grew beyond its size limit: " + str(path))
    return value


def native_platform(content, *, library):
    """Check native headers before executing ws or publishing a native library."""
    if content.startswith(b"\x7fELF"):
        if len(content) < 52 or content[4] not in (1, 2) or content[5] not in (1, 2):
            raise ValueError("invalid ELF install input")
        order = "<" if content[5] == 1 else ">"
        kind, machine = struct.unpack_from(order + "HH", content, 16)
        architecture = {3: "i386", 40: "arm", 62: "x86_64", 183: "arm64", 243: "riscv"}.get(machine)
        if (architecture is None or kind not in ((3,) if library else (2, 3)) or
                (machine in (62, 183, 243) and (content[4] != 2 or len(content) < 64)) or
                (machine in (3, 40) and content[4] != 1)):
            raise ValueError("unexpected ELF file type or architecture")
        bits = 64 if content[4] == 2 else 32
        offset = struct.unpack_from(order + ("Q" if bits == 64 else "I"), content, 32 if bits == 64 else 28)[0]
        width, count = struct.unpack_from(order + "HH", content, 54 if bits == 64 else 42)
        if count and (width < (56 if bits == 64 else 32) or offset + width * count > len(content)):
            raise ValueError("invalid ELF program headers")
        if library and any(struct.unpack_from(order + "I", content, offset + width * number)[0] == 3 for number in range(count)):
            raise ValueError("ELF executable cannot be installed as a shared library")
        return "linux-" + architecture
    formats = {b"\xcf\xfa\xed\xfe": ("<", 64), b"\xfe\xed\xfa\xcf": (">", 64),
               b"\xce\xfa\xed\xfe": ("<", 32), b"\xfe\xed\xfa\xce": (">", 32)}
    format = formats.get(content[:4])
    if format and len(content) >= (32 if format[1] == 64 else 28):
        order, bits = format
        machine, _, kind = struct.unpack_from(order + "III", content, 4)
        architecture = {7: "i386", 12: "arm", 0x01000007: "x86_64", 0x0100000C: "arm64"}.get(machine)
        if architecture is None or kind != (6 if library else 2) or bool(machine & 0x01000000) != (bits == 64):
            raise ValueError("unexpected Mach-O file type or architecture")
        return "macos-" + architecture
    raise ValueError("install input is not a supported native binary")


def program_versions(binary, version, build_info, compiler_info):
    result = subprocess.run([str(binary), "--version"], text=True, capture_output=True, timeout=15, check=False)
    lines = result.stdout.splitlines()
    if result.returncode or not lines or lines[0] != "ws " + version or len(result.stdout) > 65536:
        raise ValueError("ws executable release version does not match VERSION")
    fields = {}
    for line in lines[1:]:
        if "=" in line:
            key, value = line.split("=", 1)
            if key in fields:
                raise ValueError("duplicate ws executable version field: " + key)
            fields[key] = value
    expected = {"VMBuildID": build_info.get("vm_build_id"), "LanguageVersion": version,
                "LanguageCompilerBuildID": compiler_info.get("build_id")}
    if any(not isinstance(value, str) or fields.get(key) != value for key, value in expected.items()):
        raise ValueError("ws executable build identity differs from build metadata")


def source_snapshot(build, root):
    """Capture only deployable runtime files and validate their exact identities."""
    build, root = Path(build).resolve(), Path(root).resolve()
    version = read_version(root)
    platform = host_platform()
    target_os, target_arch = platform.split("-", 1)
    expected_stamp = {"schema_version": 1, "platform": platform, "target_os": target_os, "target_arch": target_arch}
    files, inputs, links, source_links = {}, {}, {}, {}

    def add(name, source_root=build, source_name=None, executable=False):
        name = relative_name(name)
        source_name = source_name or name
        data = regular(source_root, source_name)
        files[name] = {"data": data, "mode": 0o755 if executable else 0o644}
        inputs[(Path(source_root), source_name)] = data
        if len(files) > MAX_FILES or sum(len(row["data"]) for row in files.values()) > MAX_PACKAGE_BYTES:
            raise ValueError("WS runtime installation exceeds its package budget")
        return data

    stamp = json.loads(add(".build-platform.json"))
    if stamp != expected_stamp:
        raise ValueError("cannot install a build for another platform; build natively first")
    build_info = json.loads(add("build-info.json"))
    compiler_info = json.loads(add("compiler-build.json"))
    if (not isinstance(build_info, dict) or not isinstance(compiler_info, dict) or
            build_info.get("runtime_version") != version or compiler_info.get("language_version") != version or
            any(build_info.get(key) != value for key, value in expected_stamp.items() if key != "schema_version") or
            not HASH.fullmatch(str(build_info.get("vm_build_id", ""))) or not HASH.fullmatch(str(compiler_info.get("build_id", "")))):
        raise ValueError("stale or mismatched WS build metadata; run make native")
    add("VERSION", root)
    binary = add("bin/ws", executable=True)
    if native_platform(binary, library=False) != platform:
        raise ValueError("ws executable platform differs from the native build metadata")
    if not os.access(build / "bin/ws", os.X_OK):
        raise ValueError("ws executable is not executable")
    suffix = "dylib" if target_os == "macos" else "so"
    library = add("lib/libwsio." + suffix)
    if native_platform(library, library=True) != platform:
        raise ValueError("wsio library platform differs from the native build metadata")

    # The source inventory determines required framework modules. Generated
    # caches for removed or unrelated modules are never swept into a release.
    for kind in ("c", "ws"):
        authored = root / "modules" / kind
        if authored.is_symlink() or not authored.is_dir():
            raise ValueError("framework module source inventory is unavailable: " + str(authored))
        for source in sorted(authored.iterdir()):
            if not source.is_dir():
                continue
            if source.is_symlink() or not MODULE.fullmatch(source.name):
                raise ValueError("unsafe framework module inventory: " + str(source))
            name = source.name
            prefix = "modules/" + kind + "/" + name
            if kind == "c":
                data = add(prefix + "/module." + suffix)
                if native_platform(data, library=True) != platform:
                    raise ValueError("native module platform mismatch: " + name)
                continue
            current = build / prefix / "current"
            if not current.is_symlink():
                raise ValueError("missing framework WS module generation: " + name)
            selected = os.readlink(current)
            if not re.fullmatch(r"\.ws-generations/[0-9a-f]{64}", selected):
                raise ValueError("framework WS current must select a local immutable generation: " + name)
            source_links[current] = selected
            generation = prefix + "/" + selected
            manifest_data = add(generation + "/.ws-build.json")
            manifest = json.loads(manifest_data)
            if (not isinstance(manifest, dict) or manifest.get("schema_version") != 1 or manifest.get("language") != "ws" or
                    manifest.get("language_version") != version or manifest.get("compiler_build_id") != compiler_info["build_id"] or
                    manifest.get("build_id") != selected.split("/")[-1] or manifest.get("mode") != "production"):
                raise ValueError("stale or invalid framework WS generation: " + name)
            outputs = manifest.get("outputs")
            if not isinstance(outputs, list) or not outputs:
                raise ValueError("framework WS generation lacks its output inventory: " + name)
            expected = {".ws-build.json"}
            for row in outputs:
                if not isinstance(row, dict):
                    raise ValueError("invalid framework WS output inventory: " + name)
                relative = relative_name(row.get("path"))
                if relative in expected or not HASH.fullmatch(str(row.get("sha256", ""))) or type(row.get("bytes")) is not int:
                    raise ValueError("invalid framework WS output identity: " + name)
                expected.add(relative)
                content = add(generation + "/" + relative)
                if len(content) != row["bytes"] or sha(content) != row["sha256"]:
                    raise ValueError("framework WS generation content mismatch: " + name + "/" + relative)
            if not {"main.lua", "main.lua.wsmap", "package.wd"} <= expected:
                raise ValueError("framework WS generation lacks its entry, map or package declaration: " + name)
            actual, actual_links = tree_inventory(build / generation)
            if actual_links or set(actual) != expected:
                raise ValueError("framework WS generation contains unregistered files: " + name)
            add(prefix + "/.ws-build-root")
            links[prefix + "/current"] = selected

    program_versions(build / "bin/ws", version, build_info, compiler_info)
    # Refuse a mixed snapshot if any build product changed during capture or
    # execution of the source binary's version query.
    for (source_root, name), original in inputs.items():
        if regular(source_root, name) != original:
            raise ValueError("install input changed while capturing: " + str(source_root / name))
    for current, original in source_links.items():
        if not current.is_symlink() or os.readlink(current) != original:
            raise ValueError("framework WS current changed while capturing: " + str(current))
    metadata = {name: {"sha256": sha(row["data"]), "bytes": len(row["data"]), "mode": row["mode"]} for name, row in sorted(files.items())}
    identity = {"ws_version": version, "platform": platform, "files": metadata, "links": dict(sorted(links.items()))}
    digest = sha(encoded(identity))
    manifest = {"schema_version": 2, "product": "ws", **identity, "package_digest": digest, "release_id": version_name(version)}
    return files, links, manifest, build_info, compiler_info


def tree_inventory(directory):
    """Return relative file metadata and link targets without following links."""
    files, links = {}, {}
    directory = Path(directory)
    if directory.is_symlink() or not directory.is_dir():
        raise ValueError("installation directory must be a real directory: " + str(directory))
    for parent, directories, names in os.walk(directory, followlinks=False):
        for name in list(directories):
            path = Path(parent) / name
            if path.is_symlink():
                directories.remove(name)
                links[path.relative_to(directory).as_posix()] = os.readlink(path)
        for name in names:
            path = Path(parent) / name
            relative = path.relative_to(directory).as_posix()
            if path.is_symlink():
                links[relative] = os.readlink(path)
            else:
                content = regular(directory, relative)
                files[relative] = {"sha256": sha(content), "bytes": len(content), "mode": stat.S_IMODE(path.stat().st_mode)}
    return files, links


def version_name(version):
    if not isinstance(version, str) or len(version) > 200 or not _SEMVER.fullmatch(version):
        raise ValueError("installed release version must be one complete SemVer")
    return version


def legacy_release_name(version, platform, digest):
    if not isinstance(version, str) or not isinstance(platform, str):
        raise ValueError("installed release has no version or platform")
    return version[:96] + "-" + platform + "-" + digest[:16]


def validate_release(directory, expected=None, *, staging=False):
    directory = Path(directory)
    if directory.is_symlink():
        if staging or directory.parent.name != "releases" or directory.parent.is_symlink() or directory.parent.parent.is_symlink():
            raise ValueError("installed release has an unexpected alias location")
        version = version_name(directory.name)
        selected = os.readlink(directory)
        match = re.fullmatch(r"\.\./\.builds/([0-9a-f]{64})", selected)
        backing = directory.parent.parent / ".builds"
        if not match or backing.is_symlink() or not backing.is_dir():
            raise ValueError("installed version alias has an unsafe build target")
        manifest = validate_release(backing / match[1], expected)
        if manifest["schema_version"] != 2 or manifest["ws_version"] != version or manifest["release_id"] != version:
            raise ValueError("installed version alias does not match its build version")
        return manifest
    if not directory.is_dir():
        raise ValueError("installed release must be a real directory: " + str(directory))
    manifest = json.loads(regular(directory, RELEASE_MANIFEST))
    if (not isinstance(manifest, dict) or type(manifest.get("schema_version")) is not int or manifest.get("schema_version") not in (1, 2) or manifest.get("product") != "ws" or
            not HASH.fullmatch(str(manifest.get("package_digest", ""))) or
            not isinstance(manifest.get("files"), dict) or not isinstance(manifest.get("links"), dict)):
        raise ValueError("invalid installed release manifest: " + str(directory))
    for name in [*manifest["files"], *manifest["links"]]:
        relative_name(name)
    identity = {key: manifest.get(key) for key in ("ws_version", "platform", "files", "links")}
    if sha(encoded(identity)) != manifest["package_digest"]:
        raise ValueError("installed release identity is damaged: " + str(directory))
    version_name(manifest.get("ws_version"))
    if manifest["schema_version"] == 1:
        if (manifest.get("release_id") != legacy_release_name(manifest.get("ws_version"), manifest.get("platform"), manifest["package_digest"]) or
                (not staging and manifest.get("release_id") != directory.name)):
            raise ValueError("installed legacy release name does not match its identity: " + str(directory))
    elif (manifest.get("release_id") != version_name(manifest.get("ws_version")) or
            (not staging and manifest["package_digest"] != directory.name)):
        raise ValueError("installed build name does not match its identity: " + str(directory))
    files, links = tree_inventory(directory)
    files.pop(RELEASE_MANIFEST, None)
    if files != manifest["files"] or links != manifest["links"] or (expected is not None and manifest != expected):
        raise ValueError("installed release contents are modified: " + str(directory))
    return manifest


def launcher_content(data_root):
    return ("#!/bin/sh\n# Managed by WS install; launcher format 1.\n"
            + "ws_install_root=" + shlex.quote(str(data_root)) + "\n"
            + 'ws_release_root=$(CDPATH= cd -P "$ws_install_root/current" && pwd -P) || exit 1\n'
            + 'exec "$ws_release_root/bin/ws" "$@"\n').encode("utf-8")


def ensure_directory(path):
    if path.is_symlink() or path.exists() and not path.is_dir():
        raise ValueError("installation path is not a real directory: " + str(path))
    path.mkdir(parents=True, exist_ok=True)


def install_marker(prefix, data_root):
    return {"schema_version": 1, "product": "ws", "prefix": str(prefix), "launcher_format": 1,
            "launcher_sha256": sha(launcher_content(data_root))}


def preflight(prefix, data_root):
    for path in (prefix / "bin", prefix / "share", data_root, data_root / "releases", data_root / ".builds"):
        if path.is_symlink() or path.exists() and not path.is_dir():
            raise ValueError("installation path is not a real directory: " + str(path))
    marker = data_root / ROOT_MARKER
    owned = marker.exists() or marker.is_symlink()
    if owned:
        if json.loads(regular(data_root, ROOT_MARKER)) != install_marker(prefix, data_root):
            raise ValueError("unrecognized WS installation ownership marker")
    elif data_root.exists() and any(data_root.iterdir()):
        raise ValueError("refusing to claim a nonempty unmanaged installation directory")
    command = prefix / "bin/ws"
    if command.exists() or command.is_symlink():
        if not owned or not command.is_symlink() or os.readlink(command) != COMMAND_TARGET:
            raise ValueError("refusing to replace unrelated command: " + str(command))
    launcher = data_root / "launcher"
    if launcher.exists() or launcher.is_symlink():
        if not owned or regular(data_root, "launcher") != launcher_content(data_root):
            raise ValueError("refusing to replace an unrelated WS launcher")
        if stat.S_IMODE(launcher.stat().st_mode) != 0o755:
            raise ValueError("installed WS launcher permissions are modified; expected 0755")
    current = data_root / "current"
    if current.exists() or current.is_symlink():
        if not owned or not current.is_symlink():
            raise ValueError("refusing to replace an unmanaged WS current entry")
        selected = os.readlink(current)
        if not re.fullmatch(r"releases/[A-Za-z0-9.+_-]+", selected):
            raise ValueError("installed current has an unsafe release target")
        relative_name(selected)
        validate_release(data_root / selected)


@contextmanager
def installation_lock(data_root):
    descriptor = os.open(data_root / ".install.lock", os.O_CREAT | os.O_RDWR | getattr(os, "O_NOFOLLOW", 0), 0o600)
    try:
        if not stat.S_ISREG(os.fstat(descriptor).st_mode):
            raise ValueError("WS installation lock is not a regular file")
        fcntl.flock(descriptor, fcntl.LOCK_EX)
        yield
    finally:
        os.close(descriptor)


def replace_symlink(path, target):
    """Atomically update an existing managed link or create one exclusively."""
    if not path.exists() and not path.is_symlink():
        path.symlink_to(target)
        return
    if not path.is_symlink():
        raise ValueError("refusing to replace a non-symlink installation entry: " + str(path))
    temporary = path.parent / ("." + path.name + "-" + uuid.uuid4().hex)
    try:
        temporary.symlink_to(target)
        os.replace(temporary, path)
    finally:
        temporary.unlink(missing_ok=True)


def restore_symlink(path, previous, installed):
    if not path.is_symlink() or os.readlink(path) != installed:
        raise ValueError("installed link changed during activation: " + str(path))
    if previous is None:
        path.unlink()
    else:
        replace_symlink(path, previous)


def version_alias_target(path):
    if not path.exists() and not path.is_symlink():
        return None
    if not path.is_symlink():
        raise ValueError("refusing to replace a real version directory or file: " + str(path))
    validate_release(path)
    return os.readlink(path)


def install(build: Path, prefix: Path, root: Path = ROOT) -> Path:
    """Publish a captured native runtime and return its readable version alias."""
    files, links, manifest, build_info, compiler_info = source_snapshot(build, root)
    prefix = Path(prefix).expanduser().resolve()
    data_root = prefix / "share/ws"
    preflight(prefix, data_root)
    for directory in (prefix, prefix / "bin", prefix / "share", data_root):
        ensure_directory(directory)
    marker = data_root / ROOT_MARKER
    descriptor, temporary_name = tempfile.mkstemp(prefix=".ws-root-", dir=prefix / "share")
    temporary_marker = Path(temporary_name)
    try:
        with os.fdopen(descriptor, "wb") as output:
            output.write(encoded(install_marker(prefix, data_root)))
        try:
            os.link(temporary_marker, marker)
        except FileExistsError:
            pass
    finally:
        temporary_marker.unlink(missing_ok=True)
    with installation_lock(data_root):
        preflight(prefix, data_root)
        releases = data_root / "releases"
        ensure_directory(releases)
        builds = data_root / ".builds"
        ensure_directory(builds)
        release = builds / manifest["package_digest"]
        version_alias = releases / manifest["release_id"]
        version_alias_target(version_alias)
        stage = None
        try:
            if release.exists() or release.is_symlink():
                validate_release(release, manifest)
            else:
                stage = Path(tempfile.mkdtemp(prefix=".stage-", dir=builds))
                for name, value in files.items():
                    output = stage / name
                    output.parent.mkdir(parents=True, exist_ok=True)
                    output.write_bytes(value["data"])
                    output.chmod(value["mode"])
                for name, target in links.items():
                    output = stage / name
                    output.parent.mkdir(parents=True, exist_ok=True)
                    output.symlink_to(target)
                (stage / RELEASE_MANIFEST).write_bytes(encoded(manifest))
                validate_release(stage, manifest, staging=True)
                program_versions(stage / "bin/ws", manifest["ws_version"], build_info, compiler_info)
                os.rename(stage, release)
                stage = None
            # Entry collisions are checked again before activating a release.
            # The launcher is installed once; it resolves a stable release in a
            # subshell so cwd and arguments are preserved for the actual ws.
            preflight(prefix, data_root)
            launcher = data_root / "launcher"
            if not launcher.exists():
                temporary = data_root / (".launcher-" + uuid.uuid4().hex)
                try:
                    temporary.write_bytes(launcher_content(data_root))
                    temporary.chmod(0o755)
                    os.link(temporary, launcher)
                finally:
                    temporary.unlink(missing_ok=True)
            command = prefix / "bin/ws"
            if not command.is_symlink():
                command.symlink_to(COMMAND_TARGET)
            current = data_root / "current"
            wanted_alias = "../.builds/" + release.name
            wanted_current = "releases/" + version_alias.name
            previous_alias = version_alias_target(version_alias)
            previous_current = os.readlink(current) if current.is_symlink() else None
            alias_changed = current_changed = False
            try:
                if previous_alias != wanted_alias:
                    replace_symlink(version_alias, wanted_alias)
                    alias_changed = True
                if previous_current != wanted_current:
                    replace_symlink(current, wanted_current)
                    current_changed = True
                validate_release(version_alias, manifest)
            except BaseException:
                # In particular, a same-version rebuild may have changed the
                # active alias without changing the textual current target.
                if current_changed:
                    restore_symlink(current, previous_current, wanted_current)
                if alias_changed:
                    restore_symlink(version_alias, previous_alias, wanted_alias)
                raise
            return version_alias
        finally:
            if stage is not None:
                shutil.rmtree(stage)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build", type=Path, default=default_build_dir())
    parser.add_argument("--prefix", type=Path, default=Path.home() / ".local")
    args = parser.parse_args()
    try:
        release = install(args.build, args.prefix)
    except (ValueError, OSError, subprocess.SubprocessError) as error:
        parser.exit(1, "WS installation failed: " + str(error) + "\n")
    prefix = args.prefix.expanduser().resolve()
    print("WS installed: " + str(prefix / "bin/ws"))
    print("Runtime release: " + str(release))
    if str(prefix / "bin") not in os.environ.get("PATH", "").split(os.pathsep):
        print("Add the command directory to PATH: export PATH=" + shlex.quote(str(prefix / "bin")) + ':"$PATH"')


if __name__ == "__main__":
    main()
