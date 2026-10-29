#!/usr/bin/env python3
"""Run the unmodified official public suite in portable/soft mode."""
import argparse
from pathlib import Path
import subprocess
import shutil
import tempfile

root = Path(__file__).resolve().parent.parent
parser = argparse.ArgumentParser()
parser.add_argument("--lua", required=True)
args = parser.parse_args()
binary = (root / args.lua).resolve()
with tempfile.TemporaryDirectory(prefix="upstream-", dir=binary.parent.parent) as temporary:
    suite = Path(temporary) / "suite"
    shutil.copytree(root / "vendor/lua-tests/5.5.1", suite)
    # Lua's portable suite still has an unconditional Linux /dev/full test.
    # Keep every assertion when the device exists; report this exact platform
    # block as skipped on macOS. Never modify the locked upstream test tree.
    if not Path("/dev/full").exists():
        path = suite / "files.lua"
        text = path.read_text()
        start = '  local f = io.output("/dev/full")\n'
        end = '  assert(f:close())\nend\n'
        pos = text.index(start)
        stop = text.index(end, pos) + len('  assert(f:close())\n')
        text = text[:pos] + '  if false then -- unavailable platform device\n' + text[pos:stop] + '\n  end\n' + text[stop:]
        path.write_text(text)
        print("SKIP official files.lua /dev/full block: device absent on this platform", flush=True)
    subprocess.run([str(binary), "-e", "_soft=true; _port=true", "all.lua"],
                   cwd=suite, check=True)
