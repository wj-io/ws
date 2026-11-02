#!/usr/bin/env python3
"""Reproduce the pinned Teal evaluation; does not change the ws runtime."""
import argparse
import json
from pathlib import Path
import re
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[3]
PROBE = Path(__file__).with_name("probe.lua")
REVISIONS = {
    "stable": "2b6b3c2e53249f3b910e07fc9e7cc03f6b14f3ea",
    "development": "28b9e8148adf3aaec029c753c96034adcfd86c6b",
}

def command(arguments, **kwargs):
    return subprocess.run(list(map(str, arguments)), capture_output=True, text=True,
                          timeout=30, **kwargs)

def probe(lua, compiler, target, *arguments):
    result = command([lua, PROBE, compiler, target, *arguments])
    if result.returncode:
        raise RuntimeError(result.stderr)
    return json.loads(result.stdout)

def ws_cases(lua, ws, compiler, target):
    """Actual generated code: RPC works, scope and runtime globals still matter."""
    sdk = """local record Module
   call: function(string, string, string, integer): integer
   sleep: function(integer)
end
return Module
"""
    programs = {
        "rpc": """local module = require('ws.module')
local record App init: function(any) end
function App.init(_: any)
   local result: integer = module.call('server', 'lua', 'double', 21)
   assert(result == 42)
   module.sleep(0)
   print('TEAL_WS_RPC_OK', result)
end
return App
""",
        "private_import": """local helper = require('server.helper')
local record App init: function(any) end
function App.init(_: any) print(helper.value()) end
return App
""",
        "unavailable_global": """local record App init: function(any) end
function App.init(_: any) io.open('not-read-by-ws', 'r') end
return App
""",
    }
    server = """local record App dispatch: function(string, integer): integer end
function App.dispatch(command: string, value: integer): integer
   assert(command == 'double')
   return value * 2
end
return App
"""
    helper = """local record Helper value: function(): integer end
function Helper.value(): integer return 7 end
return Helper
"""
    results = {}
    for name, client in programs.items():
        with tempfile.TemporaryDirectory(prefix="ws-teal-") as temporary:
            directory = Path(temporary)
            source, output = directory / "source", directory / "output"
            for tree in (source, output):
                for owner in ("client", "server"):
                    (tree / owner).mkdir(parents=True)
                    (tree / owner / "package.wd").write_text(f'return {{module="{owner}"}}\n')
            (directory / "types/ws").mkdir(parents=True)
            (directory / "types/ws/module.d.tl").write_text(sdk)
            files = {"client/main": client, "server/main": server, "server/helper": helper}
            include = str(directory / "types/?.lua") + ";" + str(source / "?.lua") + ";"
            checked = {}
            for relative, code in files.items():
                (source / f"{relative}.tl").write_text(code)
            for relative in files:
                src, dest = source / f"{relative}.tl", output / f"{relative}.lua"
                checked[relative] = probe(lua, compiler, target, src, dest, include)["result"]
            valid = all(not item.get("compiler_error") and not item["syntax_errors"] and
                        not item["type_errors"] for item in checked.values())
            case = {"strict_check_passed": valid, "compile": checked}
            if valid:
                config = directory / "runtime.lua"
                config.write_text('return {source_root="output",modules={'
                    'server={entry_script="server/main.lua"},client={entry_script="client/main.lua"}},'
                    'start={{name="server"},{name="client"}}}')
                result = command([ws, config], cwd=directory)
                case.update(exit_code=result.returncode, stdout=result.stdout, stderr=result.stderr)
                # Remove ephemeral paths from the recorded diagnostics.
                case["stderr"] = case["stderr"].replace(str(directory.resolve()), "<fixture>")
                case["stderr"] = case["stderr"].replace(str(directory), "<fixture>")
                case["stderr"] = re.sub(r"ws-teal-[^/\s]+", "<fixture>", case["stderr"])
            results[name] = case
    return results

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--lua", type=Path, default=ROOT / "build/tools/lua")
    parser.add_argument("--ws", type=Path, default=ROOT / "build/bin/ws")
    parser.add_argument("--stable", type=Path, required=True)
    parser.add_argument("--development", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    lua, ws = args.lua.resolve(), args.ws.resolve()
    report = {"evaluation_date": "2026-11-02", "scope": "focused probes; not upstream conformance certification",
              "compiler_revisions": REVISIONS, "ws_version": command([ws, "--version"]).stdout,
              "results": {}}
    for label, target in (("stable", "5.4"), ("development", "5.5")):
        repo = getattr(args, label).resolve()
        revision = command(["git", "-C", repo, "rev-parse", "HEAD"]).stdout.strip()
        if revision != REVISIONS[label]:
            raise RuntimeError(f"{label}: expected pinned {REVISIONS[label]}, got {revision}")
        result = probe(lua, repo, target)
        result["ws_cases"] = ws_cases(lua, ws, repo, target)
        report["results"][label] = result
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(report, ensure_ascii=False, indent=2) + "\n")
    print(f"Recorded {len(report['results']['stable']['cases'])} language probes and 3 ws cases per compiler: {args.output}")

if __name__ == "__main__":
    main()
