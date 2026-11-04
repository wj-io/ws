#!/usr/bin/env python3
"""Production-VM integration contracts for the process configuration section cache."""
from __future__ import annotations

import argparse
import json
import os
from pathlib import Path
import queue
import subprocess
import tempfile
import threading
import time
import unittest

from build_paths import default_binary

BINARY = default_binary()
MARKER = "CONF_SECTIONS_OK"


def lua(value):
    if isinstance(value, dict):
        return "{" + ",".join("[" + json.dumps(key) + "]=" + lua(item) for key, item in value.items()) + "}"
    if isinstance(value, list):
        return "{" + ",".join(map(lua, value)) + "}"
    if isinstance(value, bool):
        return "true" if value else "false"
    return json.dumps(value)


class ConfSectionScenarios(unittest.TestCase):
    maxDiff = None

    def run_runtime(self, modules, files, *, stages=(), env=None, conf_files=None, cli_conf=()):
        with tempfile.TemporaryDirectory(prefix="ws-conf-sections-") as temporary:
            root = Path(temporary)
            app = root / "application"
            app.mkdir()
            work = root / "different-cwd"
            work.mkdir()
            definitions = {}
            for name, source in modules.items():
                folder = app / "modules" / name
                folder.mkdir(parents=True)
                (folder / "main.lua").write_text(source)
                (folder / "package.wd").write_text("return {module=" + json.dumps(name) + "}\n")
                definitions[name] = {"entry_script": name + "/main.lua"}
            for name, content in files.items():
                target = app / name
                target.parent.mkdir(parents=True, exist_ok=True)
                target.write_text(content)
            configuration = {"source_root": "modules", "modules": definitions,
                             "start": [{"name": name} for name in modules]}
            if "config" in modules:
                configuration["shared"] = {"appdata": {"publisher": "config", "max_bytes": 1048576}}
            if conf_files is not None:
                configuration["conf_files"] = conf_files
            runtime = app / "runtime.lua"
            runtime.write_text("return " + lua(configuration) + "\n")
            environment = {key: value for key, value in os.environ.items() if not key.startswith("CFG_")}
            environment.update(env or {})
            command = [str(BINARY)]
            for path in cli_conf:
                command += ["--conf", path]
            command.append(str(runtime))
            process = subprocess.Popen(command, cwd=work, env=environment, stdout=subprocess.PIPE,
                                       stderr=subprocess.STDOUT, text=True, bufsize=1)
            lines, events = [], queue.Queue()

            def collect():
                for line in process.stdout:
                    lines.append(line)
                    events.put(line)

            reader = threading.Thread(target=collect, daemon=True)
            reader.start()
            try:
                for marker, updates in stages:
                    deadline = time.monotonic() + 15
                    while True:
                        self.assertLess(time.monotonic(), deadline, "waiting for " + marker + ":\n" + "".join(lines))
                        try:
                            line = events.get(timeout=.1)
                        except queue.Empty:
                            self.assertIsNone(process.poll(), "runtime exited before " + marker + ":\n" + "".join(lines))
                            self.assertLess(time.monotonic(), deadline, "waiting for " + marker + ":\n" + "".join(lines))
                            continue
                        if marker in line:
                            break
                    for name, content in updates.items():
                        target = app / name
                        replacement = target.with_name(target.name + ".replacement")
                        replacement.write_text(content)
                        replacement.replace(target)
                try:
                    code = process.wait(timeout=20)
                except subprocess.TimeoutExpired:
                    self.fail("configuration scenario did not finish:\n" + "".join(lines))
                reader.join(timeout=2)
                output = "".join(lines)
                self.assertEqual(code, 0, output)
                self.assertIn(MARKER, output)
                return output
            finally:
                if process.poll() is None:
                    process.kill()
                    process.wait(timeout=5)
                reader.join(timeout=2)
                process.stdout.close()

    def test_cross_vm_ini_defaults_and_unbound_sections_use_original_source(self):
        self.run_runtime({
            "publisher": r'''
local conf=require("ws.conf")
local typed={count=0,flag=false,items={0}}
local file
return {init=function()
 local ok,reason,handle=conf.load("raw.ini",{},"Shared",typed)
 assert(ok,reason);file=handle
 assert(typed.count==13 and typed.flag==true and typed.items[2]==2)
end,dispatch=function(command)
 assert(command=="typed");return typed.count,type(typed.count)
end}
''',
            "numbers": r'''
local conf=require("ws.conf")
return {init=function()
 local value={count=0,flag=false,items={0},keep=99}
 local items=value.items
 local ok,reason,version=conf.load_section("sHaReD",value)
 assert(ok and reason==nil and math.type(version)=="integer",reason)
 assert(value.count==13 and value.flag and value.items==items and items[2]==2 and value.keep==99)
end}
''',
            "strings": r'''
local conf=require("ws.conf")
local m=require("ws.module")
return {init=function()
 local count,kind=m.call("publisher","lua","typed");assert(count==13 and kind=="number")
 local value={count="",flag="",items=""}
 assert(conf.load_section("shared",value))
 assert(value.count=="0013" and value.flag=="yes" and value.items=="1,2")
 local unbound={}
 assert(conf.load_section("Unbound",unbound));assert(unbound.label=="kept without an explicit binding")
 print("CONF_SECTIONS_OK")
end}
''',
        }, {"raw.ini": "[Shared]\ncount=0013\nflag=yes\nitems=1,2\n[Unbound]\nlabel=kept without an explicit binding\n"})

    def test_yaml_quotes_tags_null_arrays_and_aliases_survive_retention(self):
        self.run_runtime({"config": r'''
local conf=require("ws.conf")
return {init=function()
 local file=assert(conf.open("values.yaml"));assert(file:close())
 local value={quoted="",tagged="",forced=0,drop=77,items={1,2,3},nested={drop="old",keep=99}}
 local items,nested=value.items,value.nested
 assert(conf.load_section("Fancy",value))
 assert(value.quoted=="0013" and value.tagged=="13" and value.forced==13)
 assert(value.drop==nil and value.items==items and next(items)==nil)
 assert(value.nested==nested and nested.drop==nil and nested.keep==99)
 assert(value.base.n==13 and value.copy.n==13 and value.base~=value.copy)
 value.base.n=99;assert(value.copy.n==13)
 local second={};local ok,reason,version=conf.load_section("fancy",second);assert(ok,reason)
 assert(second.base.n==13 and second.copy.n==13 and second.quoted=="0013")
 for _,path in ipairs({"bad-tag.yaml","bad-alias.yaml","bad-null.yaml"}) do
  local rejected,problem=conf.open(path);assert(rejected==nil and type(problem)=="string")
  local still={};local accepted,_,same=conf.load_section("Fancy",still)
  assert(accepted and same==version and still.base.n==13)
 end
 print("CONF_SECTIONS_OK")
end}
'''}, {
            "values.yaml": "CONF: {root: 1}\nFancy:\n  quoted: '0013'\n  tagged: !!str 13\n  forced: !!int '13'\n  drop: null\n  items: []\n  nested: {drop: ~}\n  base: &base {n: 13}\n  copy: *base\n",
            "bad-tag.yaml": "Fancy: {n: !Unknown 13}\n",
            "bad-alias.yaml": "Fancy: {n: *missing}\n",
            "bad-null.yaml": "Fancy: {items: [1, null, 3]}\n",
        })

    def test_env_is_private_and_expansion_is_frozen_without_rereading_source(self):
        self.run_runtime({
            "publisher": r'''
local conf=require("ws.conf")
return {init=function()
 local vars={LABEL="producer-label"};local env={REGION="producer-region"}
 local file=assert(conf.open("frozen.ini",{vars=vars,env=env}))
 vars.LABEL="mutated";env.REGION="mutated";file:close()
end}
''',
            "reader": r'''
local conf=require("ws.conf")
local m=require("ws.module")
return {init=function()
 local signal=assert(conf.open("signal.ini"))
 print("FROZEN_READY")
 local changed,problem
 repeat changed,problem=signal:reload();assert(changed~=nil,tostring(problem));if not changed then m.sleep(10) end until changed
 local value={port=0,region="",name=""}
 assert(conf.load_section("DB",value))
 assert(value.port==8001 and value.region=="producer-region" and value.name=="producer-label")
 local hidden={keep=7};local ok,reason=conf.load_section("ENV",hidden)
 assert(ok==false and tostring(reason):find("CONF_SECTION_NOT_FOUND",1,true) and hidden.keep==7)
 signal:close();print("CONF_SECTIONS_OK")
end}
''',
        }, {"frozen.ini": "[ENV]\nPORT=8001\n[DB]\nport=${PORT}\nregion=${REGION}\nname=${LABEL}\n",
            "signal.ini": "[CONF]\nvalue=1\n"}, env={"REGION": "process-region", "LABEL": "process-label"},
            stages=[("FROZEN_READY", {"frozen.ini": "[ENV]\nPORT=9002\n[DB]\nport=${PORT}\nregion=changed\nname=changed\n", "signal.ini": "[CONF]\nvalue=2\n"})])

    def test_whole_section_override_delete_fallback_and_publisher_lifetime(self):
        self.run_runtime({
            "publisher": r'''
local conf=require("ws.conf")
local a,b
return {init=function() a=assert(conf.open("first.ini"));b=assert(conf.open("second.yaml")) end,
 dispatch=function(command)
  if command=="reload" then return b:reload() end
  if command=="close" then assert(a:close());assert(b:close());return true end
  error("unknown command")
 end}
''',
            "reader": r'''
local conf=require("ws.conf")
local m=require("ws.module")
return {init=function()
 local value={port=99,host="default"};local ok,reason,before=conf.load_section("DB",value)
 assert(ok,reason);assert(value.port==99 and value.host=="new-file" and value.only_first==nil)
 print("OVERRIDE_READY")
 local changed,problem
 repeat changed,problem=m.call("publisher","lua","reload");assert(changed~=nil,tostring(problem));if not changed then m.sleep(10) end until changed
 local fallback={port=99,host="default"};local accepted,why,after=conf.load_section("db",fallback)
 assert(accepted,why);assert(after>before and fallback.port==10 and fallback.host=="default" and fallback.only_first=="yes")
 assert(m.call("publisher","lua","close"))
 m.stop("publisher");while m.status("publisher").state~="CLOSED" do m.sleep(1) end
 local retained={port=0};local read,problem,version=conf.load_section("DB",retained)
 assert(read,problem);assert(retained.port==10 and version==after)
 print("CONF_SECTIONS_OK")
end}
''',
        }, {"first.ini": "[DB]\nport=10\nonly_first=yes\n", "second.yaml": "DB:\n  host: new-file\n"},
            stages=[("OVERRIDE_READY", {"second.yaml": "OTHER:\n  value: replacement-without-DB\n"})])

    def test_failed_load_and_reload_keep_objects_shared_and_global_source_atomic(self):
        self.run_runtime({"config": r'''
local conf=require("ws.conf")
local shared=require("ws.shared")
local m=require("ws.module")
return {init=function()
 local object={value=12,nested={keep=7}};local section={port=80}
 local nested=object.nested
 local ok,reason,file=conf.load("values.yaml",object,"DB",section);assert(ok,reason)
 assert(file:publish("appdata")==1)
 local live=shared.open("appdata")
 local original={port=0};local read,why,generation=conf.load_section("DB",original);assert(read,why)
 local loaded,failure=conf.load("bad-load.yaml",object,"DB",section)
 assert(loaded==false and type(failure)=="string")
 assert(object.value==13 and object.nested==nested and nested.keep==7 and section.port==9001)
 local stable={port=0};local accepted,_,same=conf.load_section("DB",stable)
 assert(accepted and same==generation and stable.port==9001 and live:get("value")==13)
 assert(shared.writer("appdata"):publish({value=77},1)==2)
 print("ATOMIC_READY")
 local changed,problem
 repeat changed,problem=file:reload();if changed~=nil then m.sleep(10) end until changed==nil
 assert(tostring(problem):find("DATA_VERSION_CONFLICT",1,true),tostring(problem))
 assert(object.value==13 and object.nested==nested and section.port==9001)
 assert(file:get("value")==13 and file:status().version==1 and live:get("value")==77)
 local retained={port=0};local good,_,version=conf.load_section("DB",retained)
 assert(good and version==generation and retained.port==9001)
 file:close();print("CONF_SECTIONS_OK")
end}
'''}, {"values.yaml": "value: 13\nDB: {port: 9001}\n", "bad-load.yaml": "value: 14\nDB: {port: not-an-integer}\n"},
            stages=[("ATOMIC_READY", {"values.yaml": "value: 14\nDB: {port: 9002}\n"})])

    def test_noop_and_stale_watcher_cannot_steal_section_priority(self):
        self.run_runtime({"config": r'''
local conf=require("ws.conf")
local m=require("ws.module")
return {init=function()
 local old=assert(conf.open("first.ini"))
 local latest=assert(conf.open("second.ini"))
 local value={};local ok,reason,version=conf.load_section("DB",value);assert(ok,reason)
 assert(value.label=="second")
 assert(old:reload()==false)
 local same={};local read,_,same_version=conf.load_section("DB",same)
 assert(read and same.label=="second" and same_version==version)
 local newer=assert(conf.open("first.ini"))
 local newest=assert(conf.open("second.ini"))
 local current={};local good,_,fixed=conf.load_section("DB",current);assert(good and current.label=="second")
 local reported
 assert(old:watch({interval_ms=10,on_error=function(problem) reported=problem end}))
 while reported==nil do m.sleep(10) end
 assert(tostring(reported):find("CONF_SOURCE_STALE",1,true),tostring(reported))
 local unchanged={};local accepted,_,after=conf.load_section("DB",unchanged)
 assert(accepted and after==fixed and unchanged.label=="second")
 assert(old:unwatch());old:close();latest:close();newer:close();newest:close()
 print("CONF_SECTIONS_OK")
end}
'''}, {"first.ini": "[DB]\nlabel=first\n", "second.ini": "[DB]\nlabel=second\n"})

    def test_bad_default_objects_fail_without_mutating_them(self):
        self.run_runtime({"config": r'''
local conf=require("ws.conf")
return {init=function()
 local file=assert(conf.open("values.ini"))
 local function rejected(object)
  local ok,reason=conf.load_section("DB",object)
  assert(ok==false and type(reason)=="string")
 end
 local child={value=7};local alias={left=child,right=child,port=80}
 rejected(alias);assert(alias.left==child and alias.right==child and child.value==7 and alias.port==80)
 local cycle={port=80};cycle.self=cycle;rejected(cycle);assert(cycle.self==cycle and cycle.port==80)
 local calls=0;local object=setmetatable({port=80},{__pairs=function() calls=calls+1;error("must not call __pairs") end})
 rejected(object);assert(calls==0 and object.port==80)
 local callback=function() end;local functional={port=80,callback=callback}
 rejected(functional);assert(functional.port==80 and functional.callback==callback)
 local malformed={port={keep=99}};local port=malformed.port
 rejected(malformed);assert(malformed.port==port and port.keep==99)
 local valid={port=0};assert(conf.load_section("DB",valid));assert(valid.port==13)
 file:close();print("CONF_SECTIONS_OK")
end}
'''}, {"values.ini": "[DB]\nport=13\n"})

    def test_large_files_keep_caller_limits_when_retaining_and_reloading_sections(self):
        padding = "#" + "x" * 1100000 + "\n"
        for extension, original, updated, limited in (
            ("ini", "[DB]\nport=13\n", "[DB]\nport=14\n", "[LIMITED]\nport=7\n"),
            ("yaml", "DB: {port: 13}\n", "DB: {port: 14}\n", "LIMITED: {port: 7}\n"),
        ):
            with self.subTest(format=extension):
                self.run_runtime({
                    "publisher": r'''
local conf=require("ws.conf")
local large,limited,limited_version
local extension=EXTENSION
return {init=function()
 local rejected,reason=conf.open("large."..extension)
 assert(rejected==nil and tostring(reason):find("CONF_LIMIT",1,true),tostring(reason))
 large=assert(conf.open("large."..extension,{max_bytes=4194304}))
 limited=assert(conf.open("limited."..extension));limited_version=limited:status().source_version
end,dispatch=function(command)
 assert(command=="reload")
 local changed,problem=limited:reload()
 if changed==false then return false end
 assert(changed==nil and tostring(problem):find("CONF_LIMIT",1,true),tostring(problem))
 assert(limited:status().source_version==limited_version and limited:status().reloads==0)
 local value={port=0};assert(conf.load_section("LIMITED",value));assert(value.port==7)
 assert(large:reload()==true)
 local rejected,reason=conf.open("large."..extension)
 assert(rejected==nil and tostring(reason):find("CONF_LIMIT",1,true),tostring(reason))
 return true
end}
'''.replace("EXTENSION", json.dumps(extension)),
                    "reader": r'''
local conf=require("ws.conf")
local m=require("ws.module")
return {init=function()
 local value={port=0};assert(conf.load_section("DB",value));assert(value.port==13)
 print("LARGE_READY")
 while not m.call("publisher","lua","reload") do m.sleep(10) end
 local updated={port=0};assert(conf.load_section("db",updated));assert(updated.port==14)
 print("CONF_SECTIONS_OK")
end}
''',
                }, {"large." + extension: padding + original, "limited." + extension: limited},
                    stages=[("LARGE_READY", {
                        "large." + extension: padding + updated,
                        "limited." + extension: padding + limited,
                    })])

    def test_runtime_conf_files_and_cli_conf_are_preloaded_before_first_init(self):
        self.run_runtime({"config": r'''
local conf=require("ws.conf")
return {init=function()
 local value={port=0,host="default"}
 local ok,reason,version=conf.load_section("DB",value)
 assert(ok and math.type(version)=="integer",reason)
 assert(value.port==20 and value.host=="cli-file")
 print("CONF_SECTIONS_OK")
end}
'''}, {"runtime.ini": "[DB]\nport=10\n", "cli.yaml": "DB: {port: 20, host: cli-file}\n"},
            conf_files=["runtime.ini"], cli_conf=["cli.yaml"])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--binary", type=Path, default=BINARY)
    args = parser.parse_args()
    BINARY = args.binary.resolve()
    suite = unittest.defaultTestLoader.loadTestsFromTestCase(ConfSectionScenarios)
    raise SystemExit(not unittest.TextTestRunner(verbosity=2).run(suite).wasSuccessful())
