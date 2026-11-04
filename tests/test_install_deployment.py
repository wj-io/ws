#!/usr/bin/env python3
"""Run an installed WS after removing its source build, from an unrelated cwd."""
from __future__ import annotations

import argparse
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
from build_paths import default_build_dir
from ws_version import read_version


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build", type=Path, default=default_build_dir())
    args = parser.parse_args()
    # Import late so the isolated installer tests can run without native files.
    from install_ws import install

    with tempfile.TemporaryDirectory(prefix="ws-installed-runtime-") as temporary:
        temporary = Path(temporary).resolve()
        source = temporary / "source-build"
        source.mkdir()
        for relative in ("bin", "lib", "modules"):
            shutil.copytree(args.build.resolve() / relative, source / relative, symlinks=True)
        for relative in (".build-platform.json", "build-info.json", "compiler-build.json"):
            shutil.copy2(args.build.resolve() / relative, source / relative)
        prefix = temporary / "prefix with space's"
        version_directory = prefix / "share/ws/releases" / read_version()
        assert install(source, prefix) == version_directory
        command = prefix / "bin/ws"
        release = (prefix / "share/ws/current").resolve()
        assert command.is_symlink()
        assert (prefix / "share/ws/current").readlink().as_posix() == "releases/" + read_version()
        assert version_directory.is_symlink()
        assert release.parent == prefix / "share/ws/.builds"
        assert (release / "VERSION").read_text().strip() == read_version()
        assert not (release / "lib/liblua.a").exists()
        assert not (release / "tools").exists()
        assert not any(release.rglob("*.dSYM"))
        # Up-to-date reinstall preserves the current slot and its identities.
        install(source, prefix)
        assert (prefix / "share/ws/current").resolve() == release
        shutil.rmtree(source)

        app = temporary / "unrelated/app"
        app.mkdir(parents=True)
        work = app.parent
        environment = os.environ.copy()
        environment["PATH"] = str(prefix / "bin") + os.pathsep + environment.get("PATH", "")
        for name in ("LUA_PATH", "LUA_CPATH", "LUA_INIT", "LUA_INIT_5_5", "WS_BUILD_DIR"):
            environment.pop(name, None)

        def run(*arguments):
            result = subprocess.run(["ws", *map(str, arguments)], cwd=work,
                                    env=environment, text=True, capture_output=True, timeout=30)
            assert result.returncode == 0, (arguments, result.returncode, result.stdout, result.stderr)
            return result.stdout

        assert run("--version").splitlines()[0] == "ws " + read_version()
        assert json.loads(run("check", "--version", "--json"))["language_version"] == read_version()
        (work / "input.txt").write_text("CWD_OK")
        (work / "script.ws").write_text('''local name: string = arg[1] or "missing"
local file = assert(io.open("input.txt", "r"))
assert(file:read("a") == "CWD_OK")
file:close()
print("INSTALLED_SCRIPT", name)
''')
        argument = 'space and quote \' " $()'
        assert argument in run("run", "script.ws", "--", argument)
        (app / "package.wd").write_text('return {module="app"}\n')
        (app / "main.ws").write_text('''local module = require("ws.module")
local bytebuf = require("ws.bytebuf")
local native = require("example.native")
local type T = require("ws.types")

return {init=function()
   assert(native.add(20, 22) == 42)
   local c = module.load("c.counter", {args={initial=10}})
   local w = module.load("ws.counter", {args={initial=30}})
   assert(module.call(c, "lua", "add", 2) == 12)
   assert(module.call(w, "lua", "add", 5) == 35)
   local data = bytebuf.from("installed-runtime")
   local echoed = module.call(w, "lua", "echo", data)
   data:clear():write("changed")
   data:close()
   if echoed is T.WsByteBuf then
      assert(echoed:to_string() == "installed-runtime")
      echoed:close()
   else
      error("missing ByteBuf echo")
   end
   module.stop(c)
   module.stop(w)
   print("INSTALLED_RUNTIME_OK")
end}
''')
        run("check", "--project", "app")
        run("build", "--project", "app", "--out", "compiled")
        (work / "runtime.ws").write_text('return {source_root="compiled/current",'
            'modules={app={entry_script="main.ws"}},start={{name="app"}}}\n')
        assert "INSTALLED_RUNTIME_OK" in run("runtime.ws")
        # Verify shipped system code and maps, without binding a debugging port.
        terminal = release / "modules/ws/telnet_debug/current"
        for name in ("main", "commands", "terminal"):
            assert (terminal / (name + ".lua")).is_file()
            assert (terminal / (name + ".lua.wsmap")).is_file()
        assert (terminal / "package.wd").is_file()
        # React bytes belong to the installed captured module, not to a source
        # checkout or a frontend dev server. The offline SDK carries ws.http.
        web = release / "modules/ws/http_debug/current"
        for name in ("main", "assets"):
            assert (web / (name + ".lua")).is_file()
            assert (web / (name + ".lua.wsmap")).is_file()
        assert 'app.js' in (web / "assets.lua").read_text()
        assert (release / "modules/ws/http_server/current/main.lua").is_file()
    print("installed deployment: PATH/cwd/argv, offline compiler, embedded libraries, native/WS modules and shared ByteBuf passed")


if __name__ == "__main__":
    main()
