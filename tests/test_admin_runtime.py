#!/usr/bin/env python3
"""Privileged managed scripts use real module VMs, not a Lua test double."""
from __future__ import annotations

from build_paths import default_binary, default_build_dir
import argparse
import fcntl
import json
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
BINARY = default_binary()
FAULT_DRIVER = None


def literal(text: str) -> str:
    return json.dumps(text, ensure_ascii=False)


class AdminRuntime(unittest.TestCase):
    def run_case(self, commands: str, *, authorized=True, files=None, setup=None, fault_driver=None,
                 stdout_sink=None, marker=True):
        with tempfile.TemporaryDirectory(prefix="ws-admin-runtime-") as temporary:
            root = Path(temporary)
            for name in ("controller", "app", "other"):
                directory = root / "modules" / name
                directory.mkdir(parents=True)
                (directory / "package.wd").write_text(f'return {{module="{name}"}}')
            (root / "modules/app/state.lua").write_text('return {value=4}')
            (root / "modules/other/secret.lua").write_text('return {value=99}')
            (root / "modules/app/main.lua").write_text('''local original_print=print
local state=require("state")
return {dispatch=function(op)
  if op=="value" then return state.value end
  if op=="print_unchanged" then return print==original_print end
  if op=="saved" then return saved() end
  if op=="cpu" then local sum=0; for i=1,100000 do sum=sum+i end; return sum end
  if op=="release_external" then kept=nil; collectgarbage("collect"); return true end
end}
''')
            (root / "modules/other/main.lua").write_text('return {dispatch=function() return require("ws.admin") end}')
            (root / "modules/controller/main.lua").write_text('''local module=require("ws.module")
local admin=require("ws.admin")
return {init=function()
''' + commands + ('\nprint("ADMIN_RUNTIME_OK")' if marker else '') + '\nend}\n')
            scripts = root / "scripts"
            scripts.mkdir()
            for name, value in (files or {}).items():
                path = scripts / name
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_text(value)
            if setup:
                setup(root)
            configuration = root / "runtime.lua"
            allowlist = '{"controller"}' if authorized else '{}'
            module_build = BINARY.parent.parent
            if not (module_build / "modules/c").is_dir():
                module_build = default_build_dir()
            configuration.write_text('return {source_root="modules",admin_modules=' + allowlist + ',admin_script_root="scripts",'
                'module_paths={c=' + literal(str(module_build / "modules/c")) + ',ws=' + literal(str(module_build / "modules/ws")) + '},'
                'modules={controller={entry_script="controller/main.lua"},app={entry_script="app/main.lua"},other={entry_script="other/main.lua"}},'
                'start={{name="app"},{name="other"},{name="controller"}}}')
            if fault_driver:
                with tempfile.TemporaryFile(mode="w+") as log:
                    result = subprocess.run([str(fault_driver), str(configuration)], cwd=root,
                                            stdout=subprocess.PIPE, stderr=log, text=True, timeout=120)
                    log.seek(0, 2)
                    length = log.tell()
                    log.seek(max(0, length - 8192))
                    result.stderr = log.read() if result.returncode else ""
            else:
                result = subprocess.run([str(BINARY), str(configuration)], cwd=root,
                                        stdout=stdout_sink if stdout_sink is not None else subprocess.PIPE,
                                        stderr=subprocess.PIPE, text=True, timeout=12)
                result.stdout = result.stdout or ""
            return result

    def success(self, commands, **kwargs):
        result = self.run_case(commands, **kwargs)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn("ADMIN_RUNTIME_OK", result.stdout)
        return result

    def test_default_stats_and_exact_authorization(self):
        self.success('''assert(admin.stats_status().enabled==false)
local first=assert(admin.status("app"))
assert(first.name=="app" and first.state=="READY")
assert(first.stats_enabled==false and first.lua_heap_bytes==nil and first.task_cpu_ns==nil)
assert(admin.status("missing")==nil)
assert(#admin.modules()==3)
local ok,error=pcall(function() module.call("other","lua","anything") end)
assert(not ok and string.find(error,"ADMIN_FORBIDDEN",1,true))
assert(admin.set_stats(true)==true)
local generation=admin.stats_status().generation
local idle=assert(admin.status("other"))
assert(idle.task_cpu_ns==0)
module.call("app","lua","cpu")
local measured=assert(admin.status("app"))
assert(measured.stats_enabled and measured.lua_heap_bytes>0 and measured.sampled_at_ns>0)
assert(measured.task_cpu_ns>=0 and measured.stats_generation==generation)
if measured.cpu_available then assert(idle.cpu_available) end
assert(admin.set_stats(false)==false)
assert(admin.status("app").lua_heap_bytes==nil)
assert(admin.set_stats(true)==true and admin.stats_status().generation==generation+1)
assert(admin.log({op="status"}).ok)
''')
        denied = self.run_case("", authorized=False)
        self.assertNotEqual(denied.returncode, 0)
        self.assertIn("ADMIN_FORBIDDEN", denied.stderr)

    def test_target_vm_output_private_imports_and_retained_closure(self):
        code = '''local module=require("ws.module")
local state=require("state")
state.value=42
print(module.self(), state.value)
global saved:function():string = function():string
   print("late output is closed")
   return module.self()
end
return state.value, {answer=42}
'''
        commands = f'''local result=admin.exec("app",{literal(code)})
assert(result.ok,result.error)
assert(result.output=="app\\t42\\n")
assert(result.values[1]=="42" and string.find(result.values[2],"answer",1,true))
assert(module.call("app","lua","value")==42)
assert(module.call("app","lua","print_unchanged"))
assert(module.call("app","lua","saved")=="app")
local denied=admin.exec("app",'local secret=require("other.secret"); return secret.value')
assert(not denied.ok and string.find(denied.error,"IMPORT_NOT_ALLOWED",1,true))
assert(admin.status("app").state=="READY")
'''
        self.success(commands)

    def test_errors_and_catch_loops_are_bounded(self):
        protected = 'while true do pcall(function() while true do end end) end'
        nested = 'local co=coroutine.create(function() while true do end end); while true do coroutine.resume(co) end'
        allocation = 'local values:{string}={}; while true do values[#values+1]=string.rep("x",4096) end'
        commands = f'''local failed=admin.exec("app",'error("requested failure")')
assert(not failed.ok and string.find(failed.error,"requested failure",1,true))
local syntax=admin.exec("app",'local broken:integer="bad"')
assert(not syntax.ok)
local protected=admin.exec("app",{literal(protected)},{{instruction_limit=10000}})
assert(not protected.ok and string.find(protected.error,"ADMIN_INSTRUCTION_LIMIT",1,true))
local nested=admin.exec("app",{literal(nested)},{{instruction_limit=10000}})
assert(not nested.ok and string.find(nested.error,"ADMIN_INSTRUCTION_LIMIT",1,true))
local memory=admin.exec("app",{literal(allocation)},{{memory_limit_bytes=65536}})
assert(not memory.ok and string.find(memory.error,"ADMIN_MEMORY_LIMIT",1,true))
local wait=admin.exec("app",'local module=require("ws.module"); module.sleep(5000); return 1',{{timeout_ms=30}})
assert(not wait.ok and string.find(wait.error,"TIMEOUT",1,true))
assert(admin.status("app").state=="READY")
local good=admin.exec("app","return 42")
assert(good.ok and good.values[1]=="42",good.error)
'''
        self.success(commands)

    def test_shared_render_budget_and_rooted_files(self):
        code = 'local value=string.rep("x",4096); for i=1,20 do print(value) end; return value,value,value'
        self.success(f'''local capped=admin.exec("app",{literal(code)},{{max_output_bytes=1024}})
assert(capped.ok and capped.truncated and #capped.output<=1024)
local total=#capped.output
for _,value in ipairs(capped.values) do total=total+#value end
assert(total<=1024)
local file=admin.exec_file("app","one.ws")
assert(file.ok and file.values[1]=="17",file.error)
local outside=admin.exec_file("app","../runtime.lua")
assert(not outside.ok)
local test=admin.exec_file("app","bad.test.ws")
assert(not test.ok)
''', files={"one.ws": "return 17", "bad.test.ws": "return 19"})

    def test_echo_print_is_opt_in_safe_and_stops_with_retained_closure(self):
        source = '''local value:any=setmetatable({answer=42},{__tostring=function():string error("unexpected tostring") end})
print("ECHO_ON",value)
global saved:function():string=function():string print("LATE_PRINT_MUST_STAY_CLOSED");return "saved" end
return "RETURN_VALUE_IS_NOT_ECHOED"
'''
        result = self.success(f'''local quiet=admin.exec("app",'print("CAPTURE_ONLY");return 7')
assert(quiet.ok and quiet.output=="CAPTURE_ONLY\\n")
local loud=admin.exec("app",{literal(source)},{{echo_print=true}})
assert(loud.ok,loud.error)
assert(string.find(loud.output,"ECHO_ON",1,true))
assert(loud.values[1]=='"RETURN_VALUE_IS_NOT_ECHOED"')
assert(module.call("app","lua","saved")=="saved")
assert(module.call("app","lua","print_unchanged"))
''')
        self.assertEqual(result.stdout.count("ECHO_ON"), 1)
        self.assertIn('"answer"=42', result.stdout)
        self.assertNotIn("CAPTURE_ONLY", result.stdout)
        self.assertNotIn("LATE_PRINT_MUST_STAY_CLOSED", result.stdout)
        self.assertNotIn("RETURN_VALUE_IS_NOT_ECHOED", result.stdout)

    def test_echo_print_uses_capture_budget_and_file_execution(self):
        source = 'local value=string.rep("x",4096);for i=1,2000 do print(value) end;return "NOT_ECHOED"'
        result = self.success(f'''local result=admin.exec("app",{literal(source)},{{echo_print=true,max_output_bytes=1024}})
assert(result.ok and result.truncated and #result.output==1024)
local total=#result.output
for _,value in ipairs(result.values) do total=total+#value end
assert(total<=1024)
local file=admin.exec_file("app","echo.ws",{{echo_print=true}})
assert(file.ok and file.output=="FILE_ECHO\\n")
''', files={"echo.ws": 'print("FILE_ECHO");return "FILE_RETURN_NOT_ECHOED"'})
        self.assertEqual(result.stdout, "x" * 1024 + "FILE_ECHO\nADMIN_RUNTIME_OK\n")

    def test_echo_print_closed_and_full_stdout_do_not_fail_or_block_script(self):
        commands = '''local result=admin.exec("app",'print("PIPE_ECHO");print("SECOND");return 42',{echo_print=true})
assert(result.ok and result.output=="PIPE_ECHO\\nSECOND\\n" and result.values[1]=="42",result.error)
assert(admin.status("app").state=="READY")
'''
        read_fd, write_fd = os.pipe()
        os.close(read_fd)
        try:
            closed = self.run_case(commands, stdout_sink=write_fd, marker=False)
            self.assertEqual(closed.returncode, 0, closed.stderr)
            self.assertFalse(fcntl.fcntl(write_fd, fcntl.F_GETFL) & os.O_NONBLOCK)
        finally:
            os.close(write_fd)
        read_fd, write_fd = os.pipe()
        try:
            os.set_blocking(write_fd, False)
            while True:
                try:
                    os.write(write_fd, b"p" * 4096)
                except BlockingIOError:
                    break
            os.set_blocking(write_fd, True)
            full = self.run_case(commands, stdout_sink=write_fd, marker=False)
            self.assertEqual(full.returncode, 0, full.stderr)
            self.assertFalse(fcntl.fcntl(write_fd, fcntl.F_GETFL) & os.O_NONBLOCK)
        finally:
            os.close(read_fd)
            os.close(write_fd)

    def test_expected_incarnation_rejects_before_any_script_execution(self):
        self.success('''local incarnation=admin.status("app").incarnation
local ok,problem=pcall(admin.exec,"app",'global wrong_incarnation_hit:integer=1',{expected_incarnation=incarnation+1})
assert(not ok and string.find(problem,"ADMIN_INSTANCE_CHANGED",1,true))
local untouched=admin.exec("app","return wrong_incarnation_hit",{expected_incarnation=incarnation})
assert(untouched.ok and untouched.values[1]=="nil",untouched.error)
local matched=admin.exec("app","return 42",{expected_incarnation=incarnation})
assert(matched.ok and matched.values[1]=="42",matched.error)
''')

    def test_nested_if_elseif_and_branch_local_arity_cannot_be_disabled(self):
        source = '''local m=require("ws.module")
local selected:string=""
if m.self()=="missing" then selected="wrong"
elseif m.self()=="app" then
 if m.self()=="app" then selected="app branch" else selected="wrong nested" end
else selected="wrong outer" end
return selected,m.self()
'''
        forbidden = '''if false then return 1
elseif true then
 if true then
--#pragma arity off
 end
end
'''
        self.success(f'''local result=admin.exec("app",{literal(source)})
assert(result.ok,result.error)
assert(result.values[1]=='"app branch"' and result.values[2]=='"app"')
local denied=admin.exec("app",{literal(forbidden)})
assert(not denied.ok and string.find(denied.error,"ADMIN_ARITY_REQUIRED",1,true),denied.error)
''')

    def test_raw_render_and_file_types_do_not_invoke_or_block(self):
        import os

        def setup(root):
            (root / "scripts/link.ws").symlink_to(root / "scripts/one.ws")
            os.mkfifo(root / "scripts/pipe.ws")

        code = '''local value:any=setmetatable({answer=42},{__tostring=function():string error("unexpected metamethod") end})
rawset(value,"self",value)
print(value)
return value
'''
        self.success(f'''local result=admin.exec("app",{literal(code)})
assert(result.ok,result.error)
assert(string.find(result.output,"answer",1,true))
assert(string.find(result.values[1],"42",1,true))
assert(string.find(result.values[1],"<cycle>",1,true))
assert(not admin.exec_file("app","link.ws").ok)
assert(not admin.exec_file("app","pipe.ws").ok)
''', files={"one.ws": "return 1"}, setup=setup)

    def test_stop_cancels_waiting_script(self):
        self.success('''module.spawn_child(function() module.sleep(5); module.stop("app") end)
local result=admin.exec("app",'local module=require("ws.module"); module.sleep(5000); return 1')
assert(not result.ok and string.find(result.error,"MODULE_STOP",1,true))
module.sleep(1)
assert(admin.status("app").state=="CLOSED")
''')

    def test_native_module_vm_has_builtins_without_business_source_capture(self):
        self.success('''local target=module.load("c.counter",{args={initial=2}})
local result=admin.exec(target,'local m=require("ws.module"); print(m.self()); return m.self()')
assert(result.ok,result.error)
assert(result.output==target.."\\n")
local denied=admin.exec(target,'local state=require("app.state"); return state.value')
-- Native Lua require retains its own searchers; the native VM has no app capture.
assert(not denied.ok and (string.find(denied.error,"no matching module in WS capture/catalog",1,true)
 or string.find(denied.error,"ADMIN_IMPORT_FORBIDDEN",1,true)))
local no_privilege=admin.exec("app",'local a=require("ws.admin"); return a.modules()')
assert(not no_privilege.ok and string.find(no_privilege.error,"ADMIN_FORBIDDEN",1,true))
assert(module.call(target,"lua","add",3)==5)
''')

    def test_external_string_allocator_outlives_request_and_restores_vm_allocator(self):
        self.success('''module.spawn_child(function()
assert(not admin.stats_status().enabled)
local kept=admin.exec("app",'global kept:string=string.rep("x",8192); return #kept')
assert(kept.ok and kept.values[1]=="8192",kept.error)
assert(module.call("app","lua","release_external"))
-- A different VM also retains a budget-created external string to VM close.
local self=admin.exec("controller",'global kept:string=string.rep("y",16384); return #kept')
assert(self.ok and self.values[1]=="16384",self.error)
local again=admin.exec("app",'global kept:string=string.rep("z",4096); return #kept')
assert(again.ok and again.values[1]=="4096",again.error)
assert(module.call("app","lua","print_unchanged"))
end)
''')

    def test_restart_releases_old_vm_script_attachment_budget(self):
        self.success('''for i=1,64 do
  local result=admin.exec("app","return 1")
  assert(result.ok,result.error)
end
local full=admin.exec("app","return 2")
assert(not full.ok and string.find(full.error,"ADMIN_SOURCE_BUDGET",1,true))
module.stop("app")
while module.status("app").state~="CLOSED" do module.sleep(0) end
local old_incarnation=module.status("app").incarnation
module.restart("app")
while true do
 local current=module.status("app")
 if current.state=="READY" and current.incarnation~=old_incarnation and not current.restart_pending then break end
 assert(not current.restart_error,current.restart_error)
 module.sleep(1)
end
local fresh=admin.exec("app","return 42")
assert(fresh.ok and fresh.values[1]=="42",fresh.error)
''')

    def test_native_job_ledger_survives_permanent_allocator_failures(self):
        if FAULT_DRIVER is None:
            self.skipTest("pass --fault-driver to run the permanent-allocation-failure sweep")
        result = self.run_case('''local result=admin.exec("app",[[local module=require("ws.module")
print("bounded",{answer=42})
global kept:string=string.rep("external",2048)
local tools=require("ws.debug")
tools.register({name="probe",commands={{name="run",handler=function(args:table):table module.sleep(0);return {answer=42,text=kept} end}}})
module.sleep(0)
global escaped:function():integer=function():integer print("closed"); return 7 end
return {answer=42},function():integer return 1 end]],{echo_print=true})
assert(result.ok,result.error)
assert(result.values[2]=="<function>")
local tools=require("ws.debug")
local provider=tools.list("app")[1]
local called=tools.call("app","probe","run",{}, {expected_incarnation=provider.incarnation})
assert(called.ok and called.data.answer==42)
assert(module.call("app","lua","release_external"))
collectgarbage("collect")
''', fault_driver=FAULT_DRIVER)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn("allocation failures", result.stdout)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--binary", type=Path, default=BINARY)
    parser.add_argument("--fault-driver", type=Path)
    options, remaining = parser.parse_known_args()
    BINARY = options.binary.resolve()
    FAULT_DRIVER = options.fault_driver.resolve() if options.fault_driver else None
    unittest.main(argv=[__file__, *remaining])
