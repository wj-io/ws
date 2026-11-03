#!/usr/bin/env python3
"""Run a relocated WS with its provider absent, present and incompatible."""
import argparse
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--binary", type=Path, required=True)
    parser.add_argument("--build", type=Path, required=True)
    args = parser.parse_args()
    suffix = "dylib" if sys.platform == "darwin" else "so"
    with tempfile.TemporaryDirectory(prefix="ws-provider-") as temporary:
        root = Path(temporary)
        binary = root / "deployment/bin/ws"
        binary.parent.mkdir(parents=True)
        shutil.copy2(args.binary.resolve(), binary)
        app = root / "unrelated/app"
        app.mkdir(parents=True)
        (app / "package.wd").write_text('return {module="app"}\n')
        (app / "main.ws").write_text('local b = require "ws.bytebuf"\n'
            'return {init=function()\n local x = b.from("provider")\n'
            ' assert(x:to_string() == "provider")\n x:close()\n print("PROVIDER_OK")\nend}\n')
        cwd = root / "unrelated"

        def run(*arguments, error=None):
            result = subprocess.run([str(binary), *map(str, arguments)], cwd=cwd,
                capture_output=True, text=True, timeout=30)
            output = result.stdout + result.stderr
            assert (result.returncode > 0) if error else (result.returncode == 0), output
            if error:
                assert error in output, output
                assert "EXTENSION_NOT_INITIALIZED" not in output, output
                assert "WS_FATAL" not in output, output
            return output

        run("--version")
        run("check", "--project", app)
        run("build", "--project", app, "--out", root / "compiled")
        config = cwd / "runtime.lua"
        config.write_text('return {source_root="../compiled/current",'
            'modules={app={entry_script="main.ws"}},start={{name="app"}}}\n')
        run(config, error="EXTENSION_LIBRARY_PATH")
        library = binary.parent.parent / "lib" / ("libwsio." + suffix)
        library.parent.mkdir()
        shutil.copy2(args.build.resolve() / "lib" / library.name, library)
        assert "PROVIDER_OK" in run(config)
        shutil.copy2(args.build.resolve() / "tests" / ("extension_bad_abi." + suffix), library)
        run(config, error="EXTENSION_DESCRIPTOR_ABI")
    print("framework deployment: relocated service, absent/incompatible provider and offline compiler passed")


if __name__ == "__main__":
    main()
