#!/usr/bin/env python3
"""Explicitly build framework C/WS modules; never invoke make or load in check."""
from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path
import shlex
import subprocess
import sys
import tempfile

from build_paths import default_binary, default_build_dir

ROOT = Path(__file__).resolve().parents[1]
CONTRACT_NAMES = ("interface.wd", "client.ws", "package.wd", "schema.json")


def compile_counter(build: Path) -> Path:
    if sys.platform == "darwin":
        suffix, shared = ".dylib", ["-dynamiclib"]
    elif sys.platform.startswith("linux"):
        suffix, shared = ".so", ["-shared"]
    else:
        raise ValueError("framework native modules currently support macOS and Linux")
    output = build / "modules/c/counter" / ("module" + suffix)
    output.parent.mkdir(parents=True, exist_ok=True)
    cc = shlex.split(os.environ.get("CC", "cc"))
    if not cc:
        raise ValueError("CC is empty")
    flags = shlex.split(os.environ.get("CFLAGS", "-O2 -g"))
    cppflags = shlex.split(os.environ.get("CPPFLAGS", ""))
    ldflags = shlex.split(os.environ.get("LDFLAGS", ""))
    # Clang-instrumented shared libraries resolve sanitizer hooks from the
    # instrumented host; ordinary plugins still require a closed symbol set.
    if sys.platform.startswith("linux") and not any("-fsanitize" in f for f in flags + ldflags):
        shared.append("-Wl,-z,defs")
    if sys.platform == "darwin":
        ldflags += ["-Wl,-install_name,@rpath/ws-counter.dylib"]
    compiler = subprocess.run([*cc, "--version"], capture_output=True, text=True, check=True, timeout=10).stdout
    recipe = hashlib.sha256(json.dumps({"cc": cc, "compiler": compiler, "flags": flags,
        "cppflags": cppflags, "ldflags": ldflags, "shared": shared,
        "source": (ROOT / "modules/c/counter/module.c").read_text(),
        "sdk": (ROOT / "src/native/ws_native.h").read_text(),
        "builder": Path(__file__).read_text()}, sort_keys=True).encode()).hexdigest()
    stamp = output.parent / ".module-build.json"
    if stamp.is_file() and output.is_file():
        try:
            previous = json.loads(stamp.read_text())
            if previous == {"recipe": recipe, "sha256": hashlib.sha256(output.read_bytes()).hexdigest()}:
                return output
        except (ValueError, OSError):
            pass
    descriptor, temporary_name = tempfile.mkstemp(prefix=".module-", suffix=suffix, dir=output.parent)
    os.close(descriptor)
    temporary = Path(temporary_name)
    try:
        subprocess.run([*cc, "-std=c17", "-Wall", "-Wextra", "-Wpedantic", "-Werror", "-fPIC",
                        "-fvisibility=hidden", *cppflags, *flags, *shared, "-I", str(ROOT / "src"),
                        str(ROOT / "modules/c/counter/module.c"), *ldflags, "-o", str(temporary)],
                       cwd=ROOT, check=True, timeout=90)
        if output.is_file() and output.read_bytes() == temporary.read_bytes():
            stamp.write_text(json.dumps({"recipe": recipe, "sha256": hashlib.sha256(output.read_bytes()).hexdigest()}) + "\n")
            return output
        os.replace(temporary, output)
        stamp.write_text(json.dumps({"recipe": recipe, "sha256": hashlib.sha256(output.read_bytes()).hexdigest()}) + "\n")
    finally:
        temporary.unlink(missing_ok=True)
    return output


def build(binary: Path, build_root: Path, initialize_contracts: bool = False) -> None:
    library = compile_counter(build_root)
    digest = hashlib.sha256(library.read_bytes()).hexdigest()
    exporter = hashlib.sha256(binary.read_bytes()).hexdigest()[:16]
    exported = build_root / "native-contracts" / (digest + "-" + exporter)
    subprocess.run([str(binary), "native", "export", str(library), "--out", str(exported)],
                   cwd=ROOT, check=True, timeout=30)
    authored = ROOT / "examples/native_module/modules/contracts"
    actual_names = {path.name for path in exported.iterdir()}
    if actual_names != set(CONTRACT_NAMES):
        raise ValueError("native export produced an unexpected artifact set")
    if initialize_contracts:
        # Explicit developer operation; normal builds only compare authored data.
        if authored.exists() and any(authored.iterdir()):
            raise ValueError("--initialize-contracts requires an absent or empty authored contract directory")
        authored.mkdir(parents=True, exist_ok=True)
        for name in CONTRACT_NAMES:
            (authored / name).write_bytes((exported / name).read_bytes())
    else:
        stale = [name for name in CONTRACT_NAMES if not (authored / name).is_file()
                 or (authored / name).read_bytes() != (exported / name).read_bytes()]
        if stale:
            raise ValueError("native example contracts are stale: " + ", ".join(stale)
                             + f"; review the exported generation at {exported} and update the four authored files together")
    subprocess.run([sys.executable, str(ROOT / "tools/build_web_assets.py"), "--check"], cwd=ROOT, check=True)
    for name in ("counter", "telnet_debug", "http_server", "http_debug"):
        subprocess.run([str(binary), "build", "--project", str(ROOT / "modules/ws" / name),
                        "--out", str(build_root / "modules/ws" / name), "main.ws"],
                       cwd=ROOT, check=True, timeout=90)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--binary", type=Path, default=default_binary())
    parser.add_argument("--build", type=Path, default=default_build_dir())
    parser.add_argument("--initialize-contracts", action="store_true",
                        help="explicitly initialize an empty checked-in example contract directory once")
    args = parser.parse_args()
    binary = args.binary.resolve()
    build_root = args.build.resolve()
    if not binary.is_file():
        parser.error(f"WS binary not found: {binary}")
    if build_root == ROOT or ROOT not in build_root.parents or build_root.relative_to(ROOT).parts[0] != "build":
        parser.error("--build must be build/ or a child of the repository build/ directory")
    try:
        build(binary, build_root, args.initialize_contracts)
    except (ValueError, OSError, subprocess.SubprocessError) as error:
        parser.exit(1, f"framework module build failed: {error}\n")
    print("Framework modules ready: c.counter, ws.counter, ws.telnet_debug, ws.http_server and ws.http_debug; authored contracts verified")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
