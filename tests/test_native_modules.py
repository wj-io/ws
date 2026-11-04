#!/usr/bin/env python3
"""Native ABI, directory loading and generated RPC contract acceptance tests."""
from __future__ import annotations

from build_paths import default_binary
import argparse
import json
import os
from pathlib import Path
import shlex
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
BINARY = default_binary()
SUFFIX = ".dylib" if sys.platform == "darwin" else ".so"


class NativeModules(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory(prefix="ws-native-modules-")
        self.addCleanup(self.temporary.cleanup)
        self.directory = Path(self.temporary.name)
        self.croot = self.directory / "catalog/c"
        self.wroot = self.directory / "catalog/ws"
        self.library = self.compile("counter", (ROOT / "modules/c/counter/module.c").read_text())

    def compile(self, name: str, source: str) -> Path:
        directory = self.croot / name
        directory.mkdir(parents=True, exist_ok=True)
        path = directory / "module.c"
        path.write_text(source)
        output = directory / ("module" + SUFFIX)
        flags = ["-dynamiclib"] if sys.platform == "darwin" else ["-shared", "-Wl,-z,defs"]
        subprocess.run([*shlex.split(os.environ.get("CC", "cc")), "-std=c17", "-fPIC", "-fvisibility=hidden",
                        "-Wall", "-Wextra", "-Wpedantic", "-Werror", *flags, "-I", str(ROOT / "src"),
                        str(path), "-o", str(output)], check=True, capture_output=True, text=True, timeout=30)
        return output

    def ws_module(self, name: str, source: str | None = None) -> None:
        project = self.directory / "sources" / name
        project.mkdir(parents=True)
        (project / "package.wd").write_text(f'return {{module="ws.{name}"}}\n')
        (project / "main.ws").write_text(source if source is not None else (ROOT / "modules/ws/counter/main.ws").read_text())
        result = subprocess.run([str(BINARY), "build", "--json", "--project", str(project), "--out", str(self.wroot / name)], capture_output=True, text=True, timeout=30)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)

    def run_ws(self, body: str, *, expected: int = 0, extra: str = "") -> str:
        modules = self.directory / "modules/app"
        modules.mkdir(parents=True, exist_ok=True)
        (modules / "package.wd").write_text('return {module="app"}\n')
        (modules / "main.lua").write_text(body)
        configuration = self.directory / "runtime.lua"
        configuration.write_text('return {source_root="modules",module_paths={c='
            + json.dumps(str(self.croot)) + ',ws=' + json.dumps(str(self.wroot))
            + '},modules={app={entry_script="app/main.lua"}' + extra + '},start={{name="app"}}}\n')
        result = subprocess.run([str(BINARY), "--max-steps", "1000000", str(configuration)],
                                cwd=self.directory, capture_output=True, text=True, timeout=15)
        output = result.stdout + result.stderr
        self.assertEqual(result.returncode, expected, output)
        if expected == 0:
            self.assertIn("NATIVE_CASE_OK", result.stdout, output)
        return output

    def test_singleton_ready_wait_and_c_to_ws_call(self):
        self.ws_module("counter")
        self.run_ws('''local m=require "ws.module"
return {init=function()
 local c=m.load("c.counter",{args={initial=10,delay_ms=10}})
 local w=m.load("ws.counter",{args={initial=20}})
 assert(m.status(c).state=="READY" and m.status(w).state=="READY")
 assert(m.load("c.counter")==c and m.call(c,"lua","get")==10)
 assert(m.call(c,"lua","add",2)==12)
 assert(m.call(c,"lua","wait",2)==12)
 assert(m.call(c,"lua","forward",w,5)==25)
 m.stop(c);m.stop(w);print("NATIVE_CASE_OK")
end}''')

    def test_multi_instance_numbers_and_fixed_mode(self):
        self.run_ws('''local m=require "ws.module"
return {init=function()
 local a=m.load("c.counter",{instance_mode="multiple",args={initial=1}})
 local b=m.load("c.counter",{args={initial=2}})
 local exact=m.load("c.counter",{id=17,args={initial=17}})
 assert(a~=b and exact=="c.counter#17")
 assert(m.load("c.counter",{id=17})==exact)
 assert(m.call(a,"lua","add",1)==2 and m.call(b,"lua","get")==2)
 assert(m.call(exact,"lua","get")==17)
 local ok=pcall(m.load,"c.counter",{instance_mode="singleton"});assert(not ok)
 print("NATIVE_CASE_OK")
end}''')

    def test_concurrent_loads_wait_same_singleton_without_reinitializing(self):
        self.run_ws('''local m=require "ws.module"
return {init=function()
 local first,second
 m.spawn_child(function() first=m.load("c.counter",{args={initial=7,delay_ms=30}}) end)
 m.sleep(1)
 m.spawn_child(function() second=m.load("c.counter",{args={initial=99}}) end)
 for _=1,100 do if first and second then break end;m.sleep(2) end
 assert(first and second and first==second and m.call(first,"lua","get")==7)
 print("NATIVE_CASE_OK")
end}''')

    def test_bytebuf_echo_snapshot_and_schema_rejection(self):
        self.run_ws('''local m=require "ws.module";local b=require "ws.bytebuf"
return {init=function()
 local target=m.load("c.counter")
 local input=b.from("snapshot");local output=m.call(target,"lua","echo",input)
 input:clear():write("changed");input:close();assert(output:to_string()=="snapshot");output:close()
 for _,value in ipairs({"wrong",{},false}) do local ok,e=pcall(m.call,target,"lua","add",value);assert(not ok and tostring(e):find("NATIVE")) end
 local ok=pcall(m.call,target,"lua","add",1,2);assert(not ok)
 assert(m.call(target,"lua","get")==0);print("NATIVE_CASE_OK")
end}''')

    def test_fail_auto_restart_and_explicit_stop_restart(self):
        self.run_ws('''local m=require "ws.module"
return {init=function()
 local target=m.load("c.counter",{auto_restart=true,args={initial=4}})
 local old=m.status(target).incarnation
 assert(not pcall(m.call,target,"lua","fail"))
 for _=1,200 do local s=m.status(target);if s.state=="READY" and s.incarnation~=old then break end;m.sleep(2) end
 assert(m.status(target).incarnation~=old and m.call(target,"lua","get")==4)
 assert(m.stop(target));for _=1,100 do if m.status(target).state=="CLOSED" then break end;m.sleep(2) end
 local previous=m.status(target).incarnation
 assert(m.restart(target)==target)
 for _=1,1000 do local state=m.status(target);if state.state=="READY" and state.incarnation~=previous and not state.restart_pending then break end;assert(not state.restart_error,state.restart_error);m.sleep(2) end
 assert(m.call(target,"lua","get")==4)
 print("NATIVE_CASE_OK")
end}''')

    def test_load_timeout_does_not_replay_initialization(self):
        output = self.run_ws('''local m=require "ws.module"
return {init=function()
 local ok,e=pcall(m.load,"c.counter",{timeout_ms=5,args={initial=77,delay_ms=40}})
 assert(not ok and tostring(e):find("TIMEOUT"),e)
 m.sleep(60);local target=m.load("c.counter")
 assert(m.call(target,"lua","get")==77);print("NATIVE_CASE_OK")
end}''')
        self.assertIn('phase="load"', output)
        self.assertIn('code="TIMEOUT"', output)

    def test_load_dependency_cycle_is_diagnosed(self):
        self.ws_module("a", 'local m=require "ws.module"\nreturn {init=function() m.load("ws.b") end}\n')
        self.ws_module("b", 'local m=require "ws.module"\nreturn {init=function() m.load("ws.a") end}\n')
        output = self.run_ws('''local m=require "ws.module"
return {init=function()
 local ok,e=pcall(m.load,"ws.a",{timeout_ms=500});assert(not ok and tostring(e):find("MODULE_START_FAILED"),e)
 print("NATIVE_CASE_OK")
end}''', expected=1)
        self.assertIn("MODULE_DEPENDENCY_CYCLE", output)
        self.assertIn("NATIVE_CASE_OK", output)

    def test_initializer_rpc_load_cycle_is_detected_at_the_waiting_task(self):
        self.ws_module("a", 'local m=require "ws.module"\nreturn {init=function() m.call("app","lua","dependency") end}\n')
        self.run_ws('''local m=require "ws.module";local detected=false
return {init=function()
 m.spawn_child(function()
  local target=m.load("ws.a",{timeout_ms=1000})
  assert(target=="ws.a" and detected);print("NATIVE_CASE_OK")
 end)
end,dispatch=function(operation)
 assert(operation=="dependency")
 local ok,e=pcall(m.load,"ws.a",{timeout_ms=200})
 assert(not ok and tostring(e):find("MODULE_DEPENDENCY_CYCLE"),e)
 detected=true;return 0
end}''')

    def test_startup_child_may_wait_for_its_own_module_ready(self):
        self.ws_module("child_ready", '''local m=require "ws.module"
local observed=false
return {init=function()
 m.spawn_child(function() observed=m.load("ws.child_ready",{timeout_ms=200})=="ws.child_ready" end)
 m.sleep(10)
end,dispatch=function(_operation:string):boolean return observed end}
''')
        self.run_ws('''local m=require "ws.module"
return {init=function()
 local target=m.load("ws.child_ready");m.sleep(20)
 assert(m.call(target,"lua","observed")==true);print("NATIVE_CASE_OK")
end}''')

    def test_bad_abi_and_partial_create_cleanup(self):
        source = (ROOT / "modules/c/counter/module.c").read_text()
        self.compile("bad", source.replace('.name="c.counter"', '.name="c.bad"').replace('.abi_version=WS_NATIVE_ABI_V1, .struct_size', '.abi_version=999, .struct_size'))
        marker = self.directory / "destroyed.txt"
        partial = source.replace('.name="c.counter"', '.name="c.partial"').replace('return *instance != NULL;', 'return 0;')
        partial = partial.replace('free(counter);', 'FILE *file=fopen(' + json.dumps(str(marker)) + ',"a");if(file){fputs("destroyed\\n",file);fclose(file);}free(counter);')
        self.compile("partial", partial)
        self.run_ws('''local m=require "ws.module"
return {init=function()
 local ok,e=pcall(m.load,"c.bad");assert(not ok and tostring(e):find("ABI"),e)
 assert(not pcall(m.load,"c.partial"));local target=m.load("c.counter")
 assert(m.call(target,"lua","get")==0);print("NATIVE_CASE_OK")
end}''')
        self.assertEqual(marker.read_text(), "destroyed\n")

    def test_catalog_names_and_private_require_cannot_bypass_boundaries(self):
        self.run_ws('''local m=require "ws.module"
return {init=function()
 for _,name in ipairs({"counter","c../counter","c.counter#1","c./counter","ws.unknown"}) do assert(not pcall(m.load,name)) end
 assert(not pcall(require,"c.counter"))
 local target=m.load("c.counter");assert(m.call(target,"lua","get")==0)
 print("NATIVE_CASE_OK")
end}''')

    def test_caught_load_failures_reach_named_logger_without_leaking_arguments(self):
        logfile = self.directory / "module-failures.log"
        self.run_ws('''local m=require("ws.module")
local log=require("ws.log")
return {init=function()
 log.set_output("ws.module",{type="file",filename=LOGFILE,interval="none",max_bytes=0})
 local ok,e=pcall(m.load,"counter");assert(not ok and tostring(e):find("INVALID_EXTENSION_NAME",1,true))
 ok,e=pcall(m.load,"ws.missing_catalog_entry");assert(not ok and tostring(e):find("EXTENSION_NOT_FOUND",1,true))
 ok,e=pcall(m.load,"c.counter",{PRIVATE_OPTION_SECRET="PRIVATE_VALUE_SECRET"})
 assert(not ok and tostring(e):find("INVALID_LOAD_OPTIONS",1,true))
 local name=m.load("c.counter",{args={initial=17}})
 assert(m.call(name,"lua","get")==17)
 print("NATIVE_CASE_OK")
end}'''.replace("LOGFILE", json.dumps(str(logfile))))
        output = logfile.read_text()
        self.assertEqual(output.count('phase="load"'), 3, output)
        for code in ("INVALID_EXTENSION_NAME", "EXTENSION_NOT_FOUND", "INVALID_LOAD_OPTIONS"):
            self.assertIn('code="' + code + '"', output)
        self.assertIn('operation="module.load"', output)
        self.assertIn('target="ws.missing_catalog_entry"', output)
        self.assertIn('module="app"', output)
        self.assertNotIn("PRIVATE_OPTION_SECRET", output)
        self.assertNotIn("PRIVATE_VALUE_SECRET", output)

    def test_export_is_idempotent_and_preserves_stale_or_unrelated_files(self):
        output = self.directory / "contract"
        command = [str(BINARY), "native", "export", str(self.library), "--out", str(output)]
        first = subprocess.run(command, capture_output=True, text=True, timeout=15)
        self.assertEqual(first.returncode, 0, first.stdout + first.stderr)
        self.assertEqual({p.name for p in output.iterdir()}, {"interface.wd", "client.ws", "package.wd", "schema.json"})
        frozen = {p.name: p.read_bytes() for p in output.iterdir()}
        self.assertEqual(subprocess.run(command, capture_output=True, timeout=15).returncode, 0)
        (output / "unrelated.txt").write_text("preserve\n")
        self.assertNotEqual(subprocess.run(command, capture_output=True, timeout=15).returncode, 0)
        self.assertEqual((output / "unrelated.txt").read_text(), "preserve\n")
        (output / "unrelated.txt").unlink()
        (output / "interface.wd").write_text("stale\n")
        failed = subprocess.run(command, capture_output=True, text=True, timeout=15)
        self.assertNotEqual(failed.returncode, 0)
        self.assertEqual((output / "interface.wd").read_text(), "stale\n")
        self.assertEqual((output / "client.ws").read_bytes(), frozen["client.ws"])

    def test_ready_instance_can_idempotently_load_itself(self):
        self.ws_module("self", 'local m=require "ws.module"\nreturn {dispatch=function():string return m.load("ws.self") end}\n')
        self.run_ws('''local m=require "ws.module"
return {init=function()
 local target=m.load("ws.self");assert(m.call(target,"lua","identity")==target)
 print("NATIVE_CASE_OK")
end}''')

    def test_abandoned_native_continuation_runs_cancel_once_before_restart(self):
        marker = self.directory / "cancelled.txt"
        source = (ROOT / "modules/c/counter/module.c").read_text().replace('.name="c.counter"', '.name="c.cancel"')
        source = source.replace('release_wait((Wait *)context);',
            'FILE *file=fopen(' + json.dumps(str(marker)) + ',"a");if(file){fputs("cancel\\n",file);fclose(file);}release_wait((Wait *)context);')
        self.compile("cancel", source)
        self.run_ws('''local m=require "ws.module"
return {init=function()
 local target=m.load("c.cancel",{auto_restart=true,args={initial=2}})
 local finished=false
 m.spawn_child(function() local ok=pcall(m.call,target,"lua","wait",10000);assert(not ok);finished=true end)
 m.sleep(5);assert(not pcall(m.call,target,"lua","fail"))
 m.sleep(50);assert(finished and m.call(target,"lua","get")==2)
 print("NATIVE_CASE_OK")
end}''')
        self.assertEqual(marker.read_text(), "cancel\n")

    def test_generated_client_executes_typed_rpc_and_rejects_contract_mismatch(self):
        project = self.directory / "typed"
        contract = project / "contracts"
        exported = subprocess.run([str(BINARY), "native", "export", str(self.library), "--out", str(contract)], capture_output=True, text=True, timeout=15)
        self.assertEqual(exported.returncode, 0, exported.stdout + exported.stderr)
        other = (ROOT / "modules/c/counter/module.c").read_text().replace('.name="c.counter"', '.name="c.other"')
        self.compile("other", other)
        app = project / "app"
        app.mkdir()
        (app / "package.wd").write_text('return {module="app"}\n')
        (app / "main.ws").write_text('''local module=require "ws.module"
local proxy=require "contracts.client"
local b=require "ws.bytebuf"
return {init=function()
 local target=module.load("c.counter",{args={initial=1}})
 local client=proxy.connect(target);assert(client.add(3)==4)
 local data=b.from("contract");local result=client.echo(data);data:close()
 assert(result:to_string()=="contract");result:close()
 local other=module.load("c.other")
 local ok=pcall(proxy.connect,other);assert(not ok)
 print("NATIVE_CASE_OK")
end}
''')
        output = self.directory / "typed-build"
        built = subprocess.run([str(BINARY), "build", "--json", "--project", str(project), "--out", str(output)], capture_output=True, text=True, timeout=30)
        self.assertEqual(built.returncode, 0, built.stdout + built.stderr)
        configuration = self.directory / "typed-runtime.lua"
        configuration.write_text('return {source_root=' + json.dumps(str(output / "current"))
            + ',module_paths={c=' + json.dumps(str(self.croot)) + '},modules={app={entry_script="app/main.ws"}},start={{name="app"}}}\n')
        result = subprocess.run([str(BINARY), str(configuration)], capture_output=True, text=True, timeout=15)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn("NATIVE_CASE_OK", result.stdout)

    def test_early_invoke_rejection_cancels_owned_context_once(self):
        marker = self.directory / "early-cancel.txt"
        source = (ROOT / "modules/c/counter/module.c").read_text().replace('.name="c.counter"', '.name="c.reject"')
        source = source.replace('release_wait((Wait *)context);',
            'FILE *file=fopen(' + json.dumps(str(marker)) + ',"a");if(file){fputs("cancel\\n",file);fclose(file);}release_wait((Wait *)context);')
        original = 'return host->invoke(call, "ws.module", "sleep", 1, resumed, cancel_wait, (uintptr_t)wait);'
        self.assertIn(original, source)
        source = source.replace(original, 'return host->invoke(call, "ws.test", "sleep", 1, resumed, cancel_wait, (uintptr_t)wait);')
        self.compile("reject", source)
        self.run_ws('''local m=require "ws.module"
return {init=function()
 local target=m.load("c.reject")
 local ok,e=pcall(m.call,target,"lua","wait",1);assert(not ok and tostring(e):find("NATIVE"),e)
 assert(m.stop(target));m.sleep(5);collectgarbage("collect")
 print("NATIVE_CASE_OK")
end}''')
        self.assertEqual(marker.read_text(), "cancel\n")

    def test_native_fixture_runs_through_test_rpc_without_initializing_during_collection(self):
        marker = self.directory / "fixture-lifecycle.txt"
        source = (ROOT / "modules/c/counter/module.c").read_text().replace('.name="c.counter"', '.name="c.fixture"')
        marker_literal = json.dumps(str(marker))
        create = '*instance = calloc(1, sizeof(Counter));'
        self.assertIn(create, source)
        source = source.replace(create, create + '\n    if(*instance){FILE *file=fopen(' + marker_literal + ',"a");if(file){fputs("create\\n",file);fclose(file);}}')
        initialize = 'static int initialize(const WsNativeHostV1 *host, WsNativeCall *call) {'
        self.assertIn(initialize, source)
        source = source.replace(initialize, initialize + '\n    FILE *file=fopen(' + marker_literal + ',"a");if(file){fputs("init\\n",file);fclose(file);}')
        forward = 'return host->invoke(call, "ws.module", "call", 4, NULL, NULL, 0);'
        self.assertIn(forward, source)
        source = source.replace(forward, 'return host->invoke(call, "ws.test", "call", 4, NULL, NULL, 0);')
        library = self.compile("fixture", source)
        app = self.directory / "modules/app"
        app.mkdir(parents=True)
        (app / "package.wd").write_text('return {module="app"}\n')
        (app / "main.lua").write_text('error("PRODUCTION_ENTRY_MUST_NOT_RUN_IN_TEST_HOST")\n')
        (app / "native.test.lua").write_text('''local test=require "ws.test"
local module=require "ws.module"
local bytebuf=require "ws.bytebuf"
return test.suite{name="native fixture",cases={test.case("rpc",function(t)
 t:eq(module.status("nativeCounter").state,"READY")
 t:eq(module.call("nativeCounter","lua","add",3),9)
 t:eq(module.call("nativeCounter","lua","wait",2),9)
 local data <close> = bytebuf.from("test fixture bytes")
 local echoed <close> = module.call("nativeCounter","lua","echo",data)
 t:eq(echoed:to_string(),"test fixture bytes")
 local ok,e=pcall(module.call,"nativeCounter","lua","forward","app",1)
 t:truthy(not ok and tostring(e):find("NATIVE"))
 print("NATIVE_TEST_RPC_OK")
end)}}
''')
        (self.directory / "runtime.lua").write_text('return {source_root="modules",modules={app={entry_script="app/main.lua"},nativeCounter={native_library='
            + json.dumps(str(library)) + ',startup_args={initial=6}}},start={}}\n')
        (self.directory / "ws.test.lua").write_text('return {runtime="runtime.lua",defaults={collect_timeout_ms=1000,boot_timeout_ms=1000,timeout_ms=1000,cleanup_timeout_ms=500},files={{file="app/native.test.lua",mode="unit",start={{name="nativeCounter"}}}}}\n')
        listed = subprocess.run([str(BINARY), "test", "--config", "ws.test.lua", "--list"],
                                cwd=self.directory, capture_output=True, text=True, timeout=15)
        self.assertEqual(listed.returncode, 0, listed.stdout + listed.stderr)
        self.assertFalse(marker.exists(), "collection must not create or initialize a native fixture")
        executed = subprocess.run([str(BINARY), "test", "--config", "ws.test.lua", "--report-dir", "report"],
                                  cwd=self.directory, capture_output=True, text=True, timeout=15)
        self.assertEqual(executed.returncode, 0, executed.stdout + executed.stderr)
        self.assertIn("NATIVE_TEST_RPC_OK", executed.stdout)
        self.assertEqual(marker.read_text(), "create\ninit\n")
        report = json.loads((self.directory / "report/summary.json").read_text())
        self.assertEqual([result["status"] for result in report["results"]], ["PASS"])


def main() -> int:
    global BINARY
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--binary", type=Path, default=BINARY)
    args = parser.parse_args()
    BINARY = args.binary.resolve()
    if not BINARY.is_file(): parser.error(f"binary missing: {BINARY}")
    result = unittest.TextTestRunner(verbosity=2).run(unittest.defaultTestLoader.loadTestsFromTestCase(NativeModules))
    return 0 if result.wasSuccessful() else 1


if __name__ == "__main__":
    raise SystemExit(main())
