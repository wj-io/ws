#!/usr/bin/env python3
"""Check every WS language reference snippet with the real compiler frontend.

This compiles captured examples and parses emitted Lua, without executing
example business code or the explicitly documented unsafe-nil example.
"""
from __future__ import annotations

from build_paths import default_build_dir
import argparse
import json
import os
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
from ws_lualib import catalog_data, discover


def lua_literal(value):
    if value is None:
        return "nil"
    if isinstance(value, bool):
        return "true" if value else "false"
    if isinstance(value, (int, float)):
        return str(value)
    if isinstance(value, str):
        return '"' + "".join(f"\\{byte:03d}" for byte in value.encode()) + '"'
    if isinstance(value, dict):
        return "{" + ",".join("[" + lua_literal(key) + "]=" + lua_literal(item) for key, item in value.items()) + "}"
    if isinstance(value, list):
        return "{" + ",".join(lua_literal(item) for item in value) + "}"
    raise ValueError(f"unsupported snippet input: {type(value).__name__}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--lua", type=Path, default=default_build_dir() / "tools/lua")
    parser.add_argument("--core", type=Path, default=Path(os.environ.get("WS_COMPILER_CORE_ROOT", ROOT / "src/compiler/core")))
    args = parser.parse_args()
    examples = []
    for path in sorted((ROOT / "docs/language/data").glob("*.json")):
        document = json.loads(path.read_text())
        for entry in document.get("entries", []):
            for example in entry.get("examples", []):
                if example["language"] not in {"ws", "wd"}:
                    continue
                expected = example.get("expect")
                if expected not in {"pass", "error"}:
                    raise ValueError(f"{entry['id']}: WS example needs explicit expect=pass/error")
                entry_path = example.get("entry", "main.wd" if example["language"] == "wd" else "main.ws")
                files = {"package.wd": "return {public=true}", entry_path: example["code"]}
                files.update(example.get("files", {}))
                examples.append({"name": entry["id"] + ": " + example["title"], "files": files,
                                 "mode": example.get("mode", "production"), "profile": example.get("profile", "business"),
                                 "entry": entry_path, "expect": expected})
    sdk = {row["name"]: (ROOT / "language/sdk" / row["path"]).read_text()
           for row in json.loads((ROOT / "language/sdk/index.json").read_text())["modules"]}
    script = """table.insert(package.searchers,1,function(name)
   if name=='tl' or name=='teal' or name:match('^teal%.') then error('unexpected upstream compiler dependency: '..name) end
end)
local original_path=package.path
"""
    script += "dofile('src/compiler/core_bootstrap.lua').install(" + lua_literal(str(args.core.resolve())) + ")\n"
    script += "assert(package.path==original_path,'core bootstrap changed business search paths')\n"
    script += "package.preload['ws.compiler.generator']=function() return dofile('src/compiler/generator.lua') end\n"
    script += "package.preload['ws.compiler.directives']=function() return dofile('src/compiler/directives.lua') end\n"
    script += "local frontend=dofile('src/compiler/frontend.lua')\nlocal sdk=" + lua_literal(sdk) + "\n"
    script += "local libraries=" + lua_literal(catalog_data(discover())) + "\n"
    script += "local cases=" + lua_literal(examples) + "\n"
    script += r"""
for _, case in ipairs(cases) do
   local result=frontend.compile({files=case.files,entries={case.entry},sdk=sdk,libraries=libraries,mode=case.mode,
      options={profile=case.profile,allow_declaration_entries=case.entry:match('%.wd$')~=nil}})
   if result.ok ~= (case.expect=='pass') then
      io.stderr:write(case.name, ': expected ',case.expect,'\n')
      for _, d in ipairs(result.diagnostics) do
         io.stderr:write(d.file,':',d.line,':',d.column,' ',d.code,' ',d.message,'\n')
      end
      error('language reference example failed')
   end
   if result.ok then
      for path, source in pairs(result.outputs) do assert(load(source,'@'..path,'t',{})) end
   else assert(next(result.outputs)==nil,'failed example leaked executable output') end
end
print('WS language reference examples: '..#cases..' checked without executing business code')
"""
    environment = {**os.environ, "LUA_PATH": "", "LUA_CPATH": ""}
    result = subprocess.run([str(args.lua.resolve()), "-"], input=script, text=True, cwd=ROOT, env=environment,
                            stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=30)
    sys.stdout.write(result.stdout)
    sys.stderr.write(result.stderr)
    return result.returncode


if __name__ == "__main__":
    raise SystemExit(main())
