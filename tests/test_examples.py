#!/usr/bin/env python3
"""Build and exercise authored WS examples, using real ws framework VMs."""
from __future__ import annotations

from build_paths import default_binary
import argparse
from pathlib import Path
import signal
import subprocess
import sys
import time

ROOT = Path(__file__).resolve().parent.parent


def run(binary: Path, arguments: list[str], marker: str, timeout=30):
    result = subprocess.run([str(binary), *arguments], cwd=ROOT, capture_output=True,
                            text=True, timeout=timeout)
    output = result.stdout + result.stderr
    assert result.returncode == 0 and marker in output, (arguments, result.returncode, output)
    print("PASS", " ".join(arguments))


def live(binary: Path, name: str, marker: str | None, configuration: str | None = None):
    process = subprocess.Popen([str(binary), configuration or f"examples/{name}/runtime.ws"], cwd=ROOT,
                               stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    try:
        time.sleep(1.0)
        if process.poll() is not None:
            output, errors = process.communicate()
            raise AssertionError((name, "stopped before its observation window", process.returncode, output, errors))
        process.send_signal(signal.SIGTERM)
        output, errors = process.communicate(timeout=10)
        assert process.returncode in (0, -signal.SIGTERM), (name, process.returncode, output, errors)
        if marker:
            assert marker in output + errors, (name, output, errors)
        print("PASS", name, "startup and bounded stop")
    finally:
        if process.poll() is None:
            process.kill()
            process.communicate()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--binary", type=Path, default=default_binary())
    args = parser.parse_args()
    binary = args.binary.resolve()
    authored_lua = [p for p in (ROOT / "examples").rglob("*.lua")
                    if not any(part.startswith(".") for part in p.relative_to(ROOT / "examples").parts)]
    assert not authored_lua, "example code/configuration must use WS: " + str(authored_lua)
    subprocess.run([sys.executable, "tools/build_examples.py", "--binary", str(binary)],
                   cwd=ROOT, check=True, timeout=120)
    for name, marker in (("demo", "DEMO_OK"), ("logging", "LOGGING_DEMO_OK"),
                         ("log_controls", "LOG_CONTROLS_OK"), ("generation", "GENERATED_APP_OK"),
                         ("ws_language", "WS_LANGUAGE_RPC_OK"), ("network", "NETWORK_EXAMPLE_OK"), ("wcp", "WCP_EXAMPLE_OK"), ("native_module", "NATIVE_MODULE_EXAMPLE_OK"), ("lualib", "LUALIB_EXAMPLE_OK")):
        run(binary, [f"examples/{name}/runtime.ws"], marker)
    run(binary, ["examples/log_controls/runtime_ini.ws"], "LOG_CONTROLS_OK")
    run(binary, ["run", "examples/scripts/hello.ws", "--", "Alice"], "Hello, Alice")
    run(binary, ["gen", "--project", "examples/scripts"], "Hello, generated")
    run(binary, ["gen", "--project", "examples/generation/modules"], "GENERATION_OK")
    run(binary, ["test", "--project", "examples/testing/modules", "--config", "examples/testing/ws.tests.ws"], "0 failed")
    run(binary, ["bench", "--project", "examples/testing/modules", "--config", "examples/testing/ws.tests.ws"], "0 failed")
    subprocess.run([sys.executable, "examples/test_loading/run.py", "--binary", str(binary)],
                   cwd=ROOT, check=True, timeout=90)
    live(binary, "config", "watching")
    live(binary, "debugging", "count")
    live(binary, "monitoring", None)
    live(binary, "telnet_debug", "telnet_debug listening", "examples/telnet_debug/runtime_auto.ws")
    print("WS examples: authored sources/configurations, test isolation and service execution passed")


if __name__ == "__main__":
    main()
