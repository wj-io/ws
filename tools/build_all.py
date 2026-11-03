#!/usr/bin/env python3
"""Build native macOS and real Linux-container WS distributions."""
from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path
import shlex
import shutil
import struct
import subprocess
import sys

from build_paths import host_platform

ROOT = Path(__file__).resolve().parents[1]
ENGINE_TOKEN = "<container-engine>"
ARCHITECTURES = {"x86_64": "amd64", "arm64": "arm64"}
COMPILER_VARIABLES = ("CC", "AR", "CFLAGS", "CPPFLAGS", "LDFLAGS")
INHERITED_BUILD_VARIABLES = {
    "MAKEFLAGS", "MAKEOVERRIDES", "MFLAGS", "MAKELEVEL", "MAKEFILES", "GNUMAKEFLAGS",
    "BUILD", "WS_BUILD_DIR", "TARGET_OS", "TARGET_ARCH", "CC", "AR", "CFLAGS",
    "CPPFLAGS", "LDFLAGS", "ARCHFLAGS", "SDKROOT", "MACOSX_DEPLOYMENT_TARGET",
    "CPATH", "C_INCLUDE_PATH", "CPLUS_INCLUDE_PATH", "LIBRARY_PATH",
}


class BuildError(RuntimeError):
    pass


def clean_environment(environment=None):
    """Separate recursive Make settings and host flags from each target build."""
    environment = os.environ if environment is None else environment
    return {name: value for name, value in environment.items()
            if name not in INHERITED_BUILD_VARIABLES}


def _compiler_arguments(prefix, environment):
    defaults = {"CC": "cc", "AR": "ar", "CFLAGS": "-O2 -g", "CPPFLAGS": "", "LDFLAGS": ""}
    return [name + "=" + environment.get(prefix + "_" + name, defaults[name])
            for name in COMPILER_VARIABLES]


def make_plan(root=ROOT, *, target="all", linux_arch="arm64", engine="auto", jobs=4,
              host=None, environment=None):
    """Return a JSON-safe plan without executing commands or creating outputs."""
    root = Path(root).resolve()
    environment = os.environ if environment is None else environment
    host = host_platform() if host is None else host
    if target not in ("all", "macos", "linux"):
        raise BuildError("target must be all, macos or linux")
    if linux_arch not in (*ARCHITECTURES, "all"):
        raise BuildError("LINUX_ARCH must be x86_64, arm64 or all")
    if not isinstance(jobs, int) or isinstance(jobs, bool) or jobs < 1 or jobs > 1024:
        raise BuildError("BUILD_JOBS must be an integer from 1 to 1024")
    if engine not in ("auto", "podman", "docker") and not Path(engine).is_absolute():
        raise BuildError("CONTAINER_ENGINE must be auto, podman, docker or an absolute executable path")
    if ":" in str(root) or "\n" in str(root) or "\0" in str(root):
        raise BuildError("container workspace paths must not contain colon, newline or NUL")
    if target in ("all", "macos") and not host.startswith("macos-"):
        extra = ("; MACOS_BUILD_HOST remote execution is not implemented; no code was sent"
                 if environment.get("MACOS_BUILD_HOST") else
                 "; run the macOS target on a macOS builder (remote execution is not configured)")
        raise BuildError("cannot produce a macOS native distribution on " + host + extra)
    if target in ("all", "macos") and host.removeprefix("macos-") not in ARCHITECTURES:
        raise BuildError("macOS builds require an arm64 or x86_64 host")

    selected = list(ARCHITECTURES) if linux_arch == "all" else [linux_arch]
    plan = {"schema_version": 1, "target": target, "workspace": str(root),
            "host_platform": host, "jobs": jobs, "engine": engine,
            "image_bootstrap_may_require_network": True,
            "linux_build_network": "none", "images": [], "targets": []}
    if target in ("all", "macos"):
        identity = host
        build = "build/" + identity
        plan["targets"].append({"platform": identity, "kind": "host-native",
            "build_dir": str(root / build), "binary": str(root / build / "bin/ws"),
            "provider": str(root / build / "lib/libwsio.dylib"),
            "argv": ["make", "--no-print-directory", "-j" + str(jobs), "native", "BUILD=" + build,
                     *_compiler_arguments("MACOS", environment)]})
    if target in ("all", "linux"):
        containerfile = root / "tools/container/Containerfile"
        try:
            recipe_digest = hashlib.sha256(containerfile.read_bytes()).hexdigest()
        except OSError as error:
            raise BuildError("cannot read Linux builder recipe: " + str(error)) from error
        executable = ENGINE_TOKEN if engine == "auto" else engine
        for arch in selected:
            image = "localhost/ws-linux-builder:bookworm-v1-" + arch
            container_platform = "linux/" + ARCHITECTURES[arch]
            plan["images"].append({"image": image, "platform": container_platform,
                "architecture": arch, "recipe_sha256": recipe_digest,
                "inspect": [executable, "image", "inspect", image],
                "bootstrap": [executable, "build", "--platform", container_platform,
                    "--label", "org.ws.builder.recipe-sha256=" + recipe_digest,
                    "--file", str(containerfile), "--tag", image, str(containerfile.parent)],
                "probe": [executable, "run", "--rm", "--platform", container_platform,
                    "--network", "none", image, "uname", "-sm"]})
            identity = "linux-" + arch
            build = "build/" + identity
            plan["targets"].append({"platform": identity, "kind": "linux-container",
                "build_dir": str(root / build), "binary": str(root / build / "bin/ws"),
                "provider": str(root / build / "lib/libwsio.so"),
                "argv": [executable, "run", "--rm", "--platform", container_platform,
                    "--network", "none", "--user", str(os.getuid()) + ":" + str(os.getgid()),
                    "--volume", str(root) + ":" + str(root) + ":rw", "--workdir", str(root),
                    image, "make", "--no-print-directory", "-j" + str(jobs), "native", "BUILD=" + build,
                    *_compiler_arguments("LINUX", environment)]})
    return plan


def _select_engine(requested):
    names = ("podman", "docker") if requested == "auto" else (requested,)
    for name in names:
        executable = shutil.which(name)
        if executable:
            return executable
    raise BuildError("no usable container CLI found; install/start Podman or Docker, or set CONTAINER_ENGINE")


def _command(argv, *, root, environment, capture=False, timeout=None, allow_failure=False):
    print("WS build: " + shlex.join(argv), file=sys.stderr, flush=True)
    try:
        result = subprocess.run(argv, cwd=root, env=environment, check=False,
                                stdout=subprocess.PIPE if capture else None,
                                stderr=subprocess.STDOUT if capture else None,
                                text=True, errors="replace", timeout=timeout)
    except (OSError, subprocess.TimeoutExpired) as error:
        raise BuildError("command could not complete: " + str(error)) from error
    if result.returncode and not allow_failure:
        detail = (result.stdout or "")[-6000:]
        raise BuildError("command exited " + str(result.returncode) + ": " + shlex.join(argv) +
                         ("\n" + detail if detail else ""))
    return result


def _image_is_current(output, digest):
    try:
        images = json.loads(output)
        labels = images[0].get("Config", {}).get("Labels") or images[0].get("Labels") or {}
        return labels.get("org.ws.builder.recipe-sha256") == digest
    except (ValueError, IndexError, TypeError, AttributeError):
        return False


def _podman_rootless(output):
    """Only a positively reported boolean enables Podman's keep-id mapping."""
    try:
        current = json.loads(output)
        for name in ("host", "security", "rootless"):
            if not isinstance(current, dict):
                return False
            current = {str(key).lower(): value for key, value in current.items()}.get(name)
        return current is True
    except (ValueError, TypeError):
        return False


def validate_artifacts(target):
    """Reject missing outputs and a native format/CPU inconsistent with its path."""
    identity = target["platform"]
    os_name, arch = identity.split("-", 1)
    expected = {"x86_64": 62, "arm64": 183}
    for field in ("binary", "provider"):
        path = Path(target[field])
        try:
            with path.open("rb") as source:
                header = source.read(32)
        except OSError as error:
            raise BuildError("missing " + identity + " artifact: " + str(path)) from error
        if os_name == "linux":
            if len(header) < 20 or header[:5] != b"\x7fELF\x02" or header[5] not in (1, 2):
                raise BuildError("expected a 64-bit Linux ELF artifact: " + str(path))
            machine = struct.unpack_from("<H" if header[5] == 1 else ">H", header, 18)[0]
            if machine != expected[arch]:
                raise BuildError("ELF architecture does not match " + identity + ": " + str(path))
        else:
            endian = {b"\xcf\xfa\xed\xfe": "<", b"\xfe\xed\xfa\xcf": ">"}.get(header[:4])
            if endian is None or len(header) < 8:
                raise BuildError("expected a 64-bit macOS Mach-O artifact: " + str(path))
            machine = struct.unpack_from(endian + "I", header, 4)[0]
            if machine != {"x86_64": 0x01000007, "arm64": 0x0100000C}[arch]:
                raise BuildError("Mach-O architecture does not match " + identity + ": " + str(path))
    stamp = Path(target["build_dir"]) / ".build-platform.json"
    try:
        stored = json.loads(stamp.read_text())
    except (OSError, ValueError) as error:
        raise BuildError("missing or invalid native platform stamp: " + str(stamp)) from error
    if not isinstance(stored, dict) or stored.get("platform") != identity:
        raise BuildError("native platform stamp does not match " + identity + ": " + str(stamp))


def execute_plan(plan, environment=None):
    """Execute every selected target; a partial build never counts as success."""
    environment = clean_environment(environment)
    root = Path(plan["workspace"])
    engine = None
    podman_rootless = False
    if plan["images"]:
        engine = _select_engine(plan["engine"])
        podman = Path(engine).name == "podman"
        try:
            info = _command([engine, "info", *(["--format", "json"] if podman else [])],
                            root=root, environment=environment, capture=True, timeout=30)
        except BuildError as error:
            raise BuildError("container engine is unavailable; start its VM/daemon and retry (no fallback): " + str(error)) from error
        podman_rootless = podman and _podman_rootless(info.stdout)

    def resolved(argv):
        result = list(argv)
        if engine is not None:
            result[0] = engine
        # keep-id is a rootless feature; do not assume a Mac Podman connection
        # is rootless (the VM may expose its rootful API socket).
        if podman_rootless and len(result) > 1 and result[1] == "run":
            result.insert(2, "--userns=keep-id")
        return result

    for image in plan["images"]:
        inspect = _command(resolved(image["inspect"]), root=root, environment=environment,
                           capture=True, timeout=30, allow_failure=True)
        if inspect.returncode or not _image_is_current(inspect.stdout, image["recipe_sha256"]):
            _command(resolved(image["bootstrap"]), root=root, environment=environment)
        probe = _command(resolved(image["probe"]), root=root, environment=environment, capture=True, timeout=30)
        expected = "Linux " + ("aarch64" if image["architecture"] == "arm64" else "x86_64")
        if probe.stdout.strip() != expected:
            raise BuildError("container is not the requested Linux architecture: expected " + expected +
                             ", got " + repr(probe.stdout.strip()))

    for target in plan["targets"]:
        argv = resolved(target["argv"]) if target["kind"] == "linux-container" else target["argv"]
        _command(argv, root=root, environment=environment)
        validate_artifacts(target)
    print("WS build complete: " + ", ".join(target["platform"] for target in plan["targets"]), flush=True)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--target", choices=("all", "macos", "linux"), default="all")
    parser.add_argument("--jobs", type=int, default=os.environ.get("BUILD_JOBS", "4"))
    parser.add_argument("--engine", default=os.environ.get("CONTAINER_ENGINE", "auto"))
    parser.add_argument("--linux-arch", choices=(*ARCHITECTURES, "all"), default=os.environ.get("LINUX_ARCH", "arm64"))
    parser.add_argument("--plan", action="store_true", help="print JSON only; do not probe engines or build")
    args = parser.parse_args(argv)
    try:
        plan = make_plan(target=args.target, linux_arch=args.linux_arch, engine=args.engine, jobs=args.jobs)
        if args.plan:
            print(json.dumps(plan, indent=2, ensure_ascii=False))
        else:
            execute_plan(plan)
    except (BuildError, OSError, ValueError) as error:
        parser.exit(1, "WS build all failed: " + str(error) + "\n")


if __name__ == "__main__":
    main()
