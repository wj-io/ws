#!/usr/bin/env python3
"""Configuration parsing, stable file reload and shared publication contracts."""
from __future__ import annotations

from build_paths import default_binary
import argparse
from contextlib import contextmanager
import os
from pathlib import Path
import selectors
import subprocess
import tempfile
import time
import unittest

ROOT = Path(__file__).resolve().parents[1]
BINARY = default_binary()


@contextmanager
def fixture(code: str, *, text: str = "[CONF]\nvalue=1\n", shared_bytes: int = 1048576,
            env: dict[str, str] | None = None):
    with tempfile.TemporaryDirectory(prefix="ws-conf-") as temporary:
        directory = Path(temporary)
        application = directory / "application"
        module_dir = application / "modules" / "config"
        module_dir.mkdir(parents=True)
        (module_dir / "main.lua").write_text(code)
        (module_dir / "package.wd").write_text('return {module="config"}\n')
        (application / "app.conf").write_text(text)
        (application / "runtime.lua").write_text(
            'return {source_root="modules", modules={'
            'config={instance_mode="singleton",entry_script="config/main.lua"}},'
            'shared={appdata={publisher="config",max_bytes=' + str(shared_bytes) + '}},'
            'start={{name="config"}}}\n'
        )
        work = directory / "different-working-directory"
        work.mkdir()
        environment = {key: value for key, value in os.environ.items() if not key.startswith("CFG_")}
        environment.update(env or {})
        yield application, work, environment


class ConfScenarios(unittest.TestCase):
    maxDiff = None

    def run_code(self, code: str, *, text: str = "[CONF]\nvalue=1\n", env=None, shared_bytes=1048576):
        with fixture(code, text=text, env=env, shared_bytes=shared_bytes) as (app, work, environment):
            return subprocess.run([str(BINARY), str(app / "runtime.lua")], cwd=work,
                                  env=environment, capture_output=True, text=True, timeout=12)

    def success(self, result, marker="CONF_OK"):
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn(marker, result.stdout, result.stdout + result.stderr)

    def test_reference_syntax_sections_types_arrays_and_durations(self):
        result = self.run_code(r'''
local conf = require "ws.conf"
return {init=function()
    local data, err = conf.parse([=[
# Comments and empty lines are skipped.
[conf]
Port = ${PORT}
Title = "hello world"
Enabled = YeS
Rate = 0.25
Ports = 1,2,3
Matrix = 1,2|3,4
Names = "a,b","c"
Delay = 1d6h
Nested.Value = first
Nested.Value = last
Hash = literal#hash
[ENV]
PORT=8000
[SETTING]
network.max_clients=200
[database]
Host=localhost
]=], {sections={DATABASE="database"}, types={
        Port="integer",Enabled="boolean",Rate="number",Ports="integer[]",
        Matrix="integer[][]",Names="string[]",Delay="duration_ms",
        ["settings.network.max_clients"]="integer",
    }})
    assert(data,err)
    assert(data.Port==8000 and data.Title=="hello world" and data.Enabled==true)
    assert(data.Rate==0.25 and data.Ports[3]==3 and data.Matrix[2][2]==4)
    assert(data.Names[1]=="a,b" and data.Names[2]=="c")
    assert(data.Delay==108000000 and data.Nested.Value=="last")
    assert(data.Hash=="literal#hash" and data.database.Host=="localhost")
    assert(data.settings.network.max_clients==200 and data.ENV==nil)
    local raw=assert(conf.parse("[CONF]\nn=123\nb=true\nlist=1,2\n"))
    assert(raw.n=="123" and raw.b=="true" and raw.list=="1,2")
    print("CONF_OK")
end}
''')
        self.success(result)

    def test_expansion_priority_local_env_and_cfg_override(self):
        result = self.run_code(r'''
local conf = require "ws.conf"
return {init=function()
    local source="[CONF]\nName=${SERVICE}\nPort=1\nEmpty=${EMPTY}\n[ENV]\nSERVICE=local\nEMPTY=\nCFG_Port=8123\n"
    local data=assert(conf.parse(source,{vars={SERVICE="extra"},types={Port="integer"}}))
    assert(data.Name=="extra" and data.Port==8123 and data.Empty=="")
    local other,err=conf.parse("[CONF]\nx=${CONF_LOCAL_ONLY}\n")
    assert(other==nil and type(err)=="string")
    assert(conf.parse("[ENV]\nCONF_LOCAL_ONLY=local\n[CONF]\nx=${CONF_LOCAL_ONLY}\n").x=="local")
    other,err=conf.parse("[CONF]\nx=${CONF_LOCAL_ONLY}\n")
    assert(other==nil and type(err)=="string")
    local osvalue=assert(conf.parse("[CONF]\nx=${SERVICE}\n",{env={SERVICE="overlay"}}))
    assert(osvalue.x=="overlay")
    local nonrecursive=assert(conf.parse("[CONF]\nx=${FIRST}\n",{vars={FIRST="${SECOND}",SECOND="expanded"}}))
    assert(nonrecursive.x=="${SECOND}")
    print("CONF_OK")
end}
''', env={"SERVICE": "os", "CFG_Port": "9123"})
        self.success(result)

    def test_invalid_input_required_defaults_and_validation(self):
        result = self.run_code(r'''
local conf=require "ws.conf"
return {init=function()
    local invalid={"x=1","[CONF]\nx","[CONF]\n=1","[UNKNOWN]\nx=1",
        "[CONF]\na=1\na.b=2","[CONF]\nx=${MISSING_CONF_VARIABLE_123}"}
    for _,source in ipairs(invalid) do
        local value,err=conf.parse(source)
        assert(value==nil and type(err)=="string",tostring(err))
    end
    for _,item in ipairs({{"integer","1.5"},{"integer","99999999999999999999999"},
        {"number","nan"},{"number","inf"},{"boolean","maybe"}}) do
        local value,err=conf.parse("[CONF]\nx="..item[2],{types={x=item[1]}})
        assert(value==nil and type(err)=="string")
    end
    local data=assert(conf.parse("[CONF]\nx=2",{types={x="integer"},defaults={nested={enabled=false}},required={"x","nested.enabled"}}))
    assert(data.x==2 and data.nested.enabled==false)
    local value,err=conf.parse("[CONF]\nx=2",{required={"missing"}})
    assert(value==nil and type(err)=="string")
    value,err=conf.parse("[CONF]\nx=2",{validate=function() return false,"rejected" end})
    assert(value==nil and tostring(err):find("rejected",1,true))
    assert(not pcall(conf.parse,"[CONF]\nx=2",{unknown_option=true}))
    print("CONF_OK")
end}
''')
        self.success(result)

    def test_file_paths_values_copies_shared_snapshot_and_close(self):
        result = self.run_code(r'''
local conf=require "ws.conf"
local shared=require "ws.shared"
return {init=function()
    local retained
    local config,err=conf.open("app.conf",{types={value="integer"},validate=function(data)
        retained=data; data.nested={ok=true}
    end})
    assert(config,err)
    retained.value=999
    assert(config:get("value")==1)
    local localcopy=config:values(); localcopy.value=1000
    local nested=config:get("nested"); nested.ok=false
    assert(config:get("value")==1 and config:get("nested","ok")==true)
    assert(config:publish("appdata")==1)
    local handle=shared.open("appdata")
    assert(handle:get("value")==1)
    local pinned <close> = handle:snapshot()
    local changed,version=config:reload()
    assert(changed==false and version==1)
    changed,version=config:reload(true)
    assert(changed==true and version==2)
    assert(handle:get("value")==1 and pinned:version()==1)
    local status=config:status()
    assert(status.dataset=="appdata" and status.version==2 and status.watching==false)
    assert(config:close())
    assert(config:status().closed==true)
    assert(handle:get("value")==1)
    print("CONF_OK")
end}
''')
        self.success(result)

    def test_publisher_authority_and_cas_preserve_previous_shared_data(self):
        result = self.run_code(r'''
local conf=require "ws.conf"
local shared=require "ws.shared"
return {init=function()
    local config=assert(conf.open("app.conf",{types={value="integer"}}))
    assert(config:publish("appdata")==1)
    local writer=shared.writer("appdata")
    assert(writer:publish({value=77},1)==2)
    local changed,err=config:reload(true)
    assert(changed==nil and tostring(err):find("DATA_VERSION_CONFLICT",1,true),tostring(err))
    assert(config:get("value")==1 and config:status().version==1)
    assert(shared.open("appdata"):get("value")==77)
    local other,reason=config:publish("not_registered")
    assert(other==nil and type(reason)=="string")
    print("CONF_OK")
end}
''')
        self.success(result)

    def test_validation_cannot_yield_and_limits_reject_excess(self):
        result = self.run_code(r'''
local conf=require "ws.conf"
local module=require "ws.module"
return {init=function()
    local value,err=conf.parse("[CONF]\nx=1",{validate=function() module.sleep(1) end})
    assert(value==nil and type(err)=="string")
    value,err=conf.open("app.conf",{max_bytes=4})
    assert(value==nil and tostring(err):find("CONF_LIMIT",1,true))
    value,err=conf.parse("[CONF]\nx="..string.rep("a",2048),{max_bytes=128})
    assert(value==nil and type(err)=="string")
    local path=string.rep("a.",40).."value"
    value,err=conf.parse("[CONF]\n"..path.."=1")
    assert(value==nil and type(err)=="string")
    assert(not pcall(conf.parse,"[CONF]\nx=1",{max_bytes=false}))
    print("CONF_OK")
end}
''')
        self.success(result)

    def test_configuration_construction_and_variable_maps_are_bounded(self):
        result=self.run_code(r'''
local conf=require "ws.conf"
return {init=function()
    local lines={"[CONF]"}
    for i=1,2000 do lines[#lines+1]="key"..i..string.rep(".a",30).."=1" end
    local value,err=conf.parse(table.concat(lines,"\n"))
    assert(value==nil and tostring(err):find("CONF_LIMIT",1,true),tostring(err))
    local ok,reason=pcall(conf.parse,"[CONF]\nx=1",{vars={UNUSED=string.rep("x",4194305)}})
    assert(not ok and tostring(reason):find("CONF_ARGUMENT",1,true),tostring(reason))
    assert(conf.parse("[CONF]\nx=still_usable").x=="still_usable")
    print("CONF_OK")
end}
''')
        self.success(result)

    def test_shared_budget_failure_keeps_local_and_shared_configuration(self):
        result = self.run_code(r'''
local conf=require "ws.conf"
local shared=require "ws.shared"
return {init=function()
    local attempts=0
    local config=assert(conf.open("app.conf",{types={value="integer"},validate=function(data)
        attempts=attempts+1
        if attempts==2 then data.huge=string.rep("x",4096) end
    end}))
    assert(config:publish("appdata")==1)
    local changed,err=config:reload(true)
    assert(changed==nil and tostring(err):find("SHARED_BUDGET_EXCEEDED",1,true),tostring(err))
    assert(config:get("huge")==nil and config:get("value")==1)
    assert(config:status().version==1 and shared.open("appdata"):get("huge")==nil)
    changed,err=config:reload(true)
    assert(changed==true and err==2,tostring(err))
    print("CONF_OK")
end}
''', shared_bytes=1600)
        self.success(result)

    def test_only_configured_publisher_can_publish(self):
        with fixture("return {}") as (app, work, environment):
            other=app/"modules"/"other"
            other.mkdir()
            (other/"package.wd").write_text('return {module="other"}')
            (other/"main.lua").write_text(r'''
local conf=require "ws.conf"
return {init=function()
    local file=assert(conf.open("app.conf"))
    local version,err=file:publish("appdata")
    assert(version==nil and tostring(err):find("NOT_DATA_PUBLISHER",1,true),tostring(err))
    print("CONF_OK")
end}
''')
            (app/"runtime.lua").write_text('return {source_root="modules",modules={'
                'config={instance_mode="singleton",entry_script="config/main.lua"},'
                'other={instance_mode="singleton",entry_script="other/main.lua"}},'
                'shared={appdata={publisher="config"}},start={{name="config"},{name="other"}}}')
            result=subprocess.run([str(BINARY),str(app/"runtime.lua")],cwd=work,env=environment,
                                  capture_output=True,text=True,timeout=12)
            self.success(result)

    def test_loading_and_nonregular_file_guards(self):
        result = self.run_code(r'''
local conf=require "ws.conf"
local ok,err=pcall(conf.open,"app.conf")
assert(not ok and tostring(err):find("PREPARE_EFFECT_FORBIDDEN",1,true))
return {init=function()
    local value,reason=conf.open(".")
    assert(value==nil and type(reason)=="string")
    print("CONF_OK")
end}
''')
        self.success(result)

    def test_long_interval_watcher_unwatch_exits_promptly(self):
        result=self.run_code(r'''
local conf=require "ws.conf"
local module=require "ws.module"
return {init=function()
    local config=assert(conf.open("app.conf"))
    assert(config:publish("appdata"))
    assert(config:watch({interval_ms=3600000}))
    module.sleep(10)
    assert(config:unwatch())
    assert(config:close())
    print("CONF_OK")
end}
''')
        self.success(result)

    def test_watcher_allows_module_stop_drain_and_vm_restart(self):
        with fixture(r'''
local conf=require "ws.conf"
return {init=function()
    local config=assert(conf.open("app.conf",{types={value="integer"}}))
    assert(config:publish("appdata"))
    assert(config:watch({interval_ms=3600000}))
end}
''') as (app,work,environment):
            controller=app/"modules"/"controller"
            controller.mkdir()
            (controller/"package.wd").write_text('return {module="controller"}')
            (controller/"main.lua").write_text(r'''
local module=require "ws.module"
local shared=require "ws.shared"
return {init=function()
    while module.status("config").state~="READY" do module.sleep(1) end
    local before=module.status("config").incarnation
    module.stop("config")
    while module.status("config").state~="CLOSED" do module.sleep(1) end
    assert(module.restart("config"))
    while module.status("config").state~="READY" do module.sleep(1) end
    assert(module.status("config").incarnation>before)
    assert(shared.open("appdata"):get("value")==1)
    local _,version=shared.open("appdata"):get("value")
    assert(version==2)
    module.stop("config")
    print("CONF_OK")
end}
''')
            (app/"runtime.lua").write_text('return {source_root="modules",modules={'
                'config={instance_mode="singleton",entry_script="config/main.lua"},'
                'controller={instance_mode="singleton",entry_script="controller/main.lua"}},'
                'shared={appdata={publisher="config"}},start={{name="config"},{name="controller"}}}')
            result=subprocess.run([str(BINARY),str(app/"runtime.lua")],cwd=work,env=environment,
                                  capture_output=True,text=True,timeout=5)
            self.success(result)

    def wait_marker(self, process, selector, marker, seen):
        deadline = time.monotonic() + 8
        while time.monotonic() < deadline:
            for key, _ in selector.select(0.1):
                line = key.fileobj.readline()
                if not line:
                    selector.unregister(key.fileobj)
                    break
                seen.append(line)
                if marker in line:
                    return
            if process.poll() is not None:
                break
        self.fail(f"missing {marker}; exit={process.poll()}, stdout={''.join(seen)}")

    def test_watch_reload_atomic_replace_error_retention_and_recovery(self):
        code = r'''
local conf=require "ws.conf"
local module=require "ws.module"
local shared=require "ws.shared"
return {init=function()
    local config=assert(conf.open("app.conf",{types={value="integer"}}))
    assert(config:publish("appdata")==1)
    local handle=shared.open("appdata")
    local old <close> = handle:snapshot()
    local task,err=config:watch({interval_ms=10,on_error=function() error("callback failure is isolated") end})
    assert(task,err)
    print("WATCH_READY")
    while config:get("value")~=2 do module.sleep(10) end
    assert(handle:get("value")==2 and old:get("value")==1)
    assert(config:status().version==2)
    print("WATCH_UPDATED")
    while config:status().last_error==nil do module.sleep(10) end
    assert(config:get("value")==2 and handle:get("value")==2)
    assert(config:status().version==2)
    print("WATCH_RETAINED")
    while config:get("value")~=3 do module.sleep(10) end
    assert(handle:get("value")==3 and config:status().version==3)
    assert(config:status().last_error==nil)
    assert(config:unwatch())
    assert(config:close())
    print("WATCH_DONE")
end}
'''
        with fixture(code) as (app, work, environment):
            process = subprocess.Popen([str(BINARY), str(app / "runtime.lua")], cwd=work,
                                       env=environment, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                                       text=True, bufsize=1)
            seen=[]
            try:
                with selectors.DefaultSelector() as selector:
                    selector.register(process.stdout, selectors.EVENT_READ)
                    self.wait_marker(process,selector,"WATCH_READY",seen)
                    self.assertIsNone(process.poll())
                    replacement=app/"replacement.conf"
                    replacement.write_text("[CONF]\nvalue=2\n")
                    replacement.replace(app/"app.conf")
                    self.wait_marker(process,selector,"WATCH_UPDATED",seen)
                    replacement.write_text("[CONF]\nvalue=bad_integer\n")
                    replacement.replace(app/"app.conf")
                    self.wait_marker(process,selector,"WATCH_RETAINED",seen)
                    replacement.write_text("[CONF]\nvalue=3\n")
                    replacement.replace(app/"app.conf")
                    self.wait_marker(process,selector,"WATCH_DONE",seen)
                remaining,errors=process.communicate(timeout=5)
                self.assertEqual(process.returncode,0,"".join(seen)+remaining+errors)
            finally:
                if process.poll() is None:
                    process.kill(); process.communicate()


if __name__ == "__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--binary",type=Path,default=BINARY)
    arguments=parser.parse_args()
    BINARY=arguments.binary.resolve()
    suite=unittest.defaultTestLoader.loadTestsFromTestCase(ConfScenarios)
    raise SystemExit(not unittest.TextTestRunner(verbosity=2).run(suite).wasSuccessful())
