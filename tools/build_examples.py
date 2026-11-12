#!/usr/bin/env python3
"""Compile authored WS examples into separate production/test generations."""
from __future__ import annotations

from build_paths import default_binary
import argparse
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parent.parent
EXAMPLES = ("config", "debugging", "demo", "generation", "log_controls", "logging", "monitoring",
            "test_loading", "testing", "ws_language", "network", "wcp", "native_module", "lualib", "telnet_debug",
            "http_server", "http_debug", "mysql", "redis", "named_instances")
NATIVE_EXAMPLES = {"mysql", "redis"}
TEST_EXAMPLES = {"test_loading", "testing"}


def build(binary: Path, names: list[str]):
    for name in names:
        source = ROOT / "examples" / name / "modules"
        # Production candidates exclude authored test sources. Imports remain
        # checked normally: selecting an entry never bypasses loader policy.
        entries = sorted(path.relative_to(source).as_posix() for path in source.rglob("*.ws")
                         if not path.name.endswith((".test.ws", ".gen.ws", "_test.ws")))
        output = None if name in NATIVE_EXAMPLES else ROOT / "build/examples" / name
        command = [str(binary), "build", "--project", str(source)]
        if output is not None:
            command += ["--out", str(output)]
        command += entries
        commands = [command]
        if name in TEST_EXAMPLES:
            commands.append([str(binary), "build", "--test", "--project", str(source),
                             "--out", str(ROOT / "build/examples" / (name + "-test"))])
        for command in commands:
            subprocess.run(command, cwd=ROOT, check=True, timeout=90)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--binary", type=Path, default=default_binary(),
                        help="ws executable; defaults to the current platform build")
    parser.add_argument("--only", action="append", choices=EXAMPLES,
                        help="build only a named example; repeat to select several")
    args = parser.parse_args()
    binary = args.binary.resolve()
    if not binary.is_file():
        parser.error(f"ws executable does not exist: {binary}; build ws first")
    try:
        build(binary, args.only or list(EXAMPLES))
    except (OSError, subprocess.CalledProcessError, subprocess.TimeoutExpired) as error:
        parser.exit(1, f"WS example build failed: {error}\n")
    print("WS example generations ready; .ws configurations run through the trusted config compiler")


if __name__ == "__main__":
    main()
