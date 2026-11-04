#!/usr/bin/env python3
"""Object-default configuration binding and YAML/INI format contracts."""
from __future__ import annotations

from build_paths import default_binary
import argparse
from pathlib import Path
import selectors
import subprocess
import time
import unittest

from test_conf import fixture

ROOT = Path(__file__).resolve().parents[1]
BINARY = default_binary()


class ConfLoadScenarios(unittest.TestCase):
    maxDiff = None

    def run_code(self, code: str, content: str, *, filename="values.ini", files=None):
        with fixture(code) as (app, work, environment):
            (app / filename).write_text(content)
            for name, value in (files or {}).items():
                (app / name).write_text(value)
            return subprocess.run([str(BINARY), str(app / "runtime.lua")], cwd=work,
                                  env=environment, capture_output=True, text=True, timeout=12)

    def success(self, result):
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn("LOAD_OK", result.stdout, result.stdout + result.stderr)

    def test_user_dotted_path_without_header_updates_existing_object(self):
        result=self.run_code(r'''
local conf=require "ws.conf"
return {init=function()
    local obj={a={b={c=12,keep=99}},untouched="default"}
    local a,b=obj.a,obj.a.b
    local ok,err=conf.load("values.ini",obj)
    assert(ok==true and err==nil,tostring(err))
    assert(obj.a.b.c==13 and type(obj.a.b.c)=="number")
    assert(obj.a==a and obj.a.b==b and b.c==13)
    assert(b.keep==99 and obj.untouched=="default")
    print("LOAD_OK")
end}
''', "a.b.c=13\n")
        self.success(result)

    def test_ini_object_defaults_infer_types_and_named_sections(self):
        result=self.run_code(r'''
local conf=require "ws.conf"
return {init=function()
    local obj={port=80,enabled=false,label="original",ratio=1.0,keep="default"}
    local network={port=9000,host="localhost",keep=true}
    local absent={value=17}
    local ok,err,file=conf.load("values.ini",obj,"Network",network,"ABSENT",absent)
    assert(ok==true and err==nil,tostring(err))
    assert(obj.port==8080 and obj.enabled==true and obj.label=="13")
    assert(obj.ratio==1.25 and obj.keep=="default")
    assert(network.port==9001 and network.host=="localhost" and network.keep)
    assert(absent.value==17)
    assert(file and file:values().Network.port==9001)
    print("LOAD_OK")
end}
''', "[CONF]\nport=8080\nenabled=yes\nlabel=13\nratio=1.25\n[network]\nport=9001\n")
        self.success(result)

    def test_array_replacement_preserves_identity_and_removes_old_tail(self):
        result=self.run_code(r'''
local conf=require "ws.conf"
return {init=function()
    local obj={numbers={1,2,3},flags={false,true},words={"old","tail","tail2"},matrix={{1,2},{3,4}}}
    local numbers,flags,words=obj.numbers,obj.flags,obj.words
    local matrix,row=obj.matrix,obj.matrix[1]
    local ok,err=conf.load("values.ini",obj)
    assert(ok,tostring(err))
    assert(obj.numbers==numbers and numbers[1]==8 and numbers[2]==9 and numbers[3]==nil)
    assert(obj.flags==flags and flags[1]==true and flags[2]==false)
    assert(obj.words==words and words[1]=="only" and words[2]==nil and words[3]==nil)
    assert(obj.matrix==matrix and matrix[1]==row and row[1]==5 and row[2]==nil)
    assert(matrix[2][1]==6 and matrix[2][2]==7)
    assert(obj.newmatrix[1][1]==5 and obj.newmatrix[2][1]==6 and obj.newmatrix[2][2]==7)
    assert(obj.single_rows[1][1]==1 and obj.single_rows[2][1]==2)
    print("LOAD_OK")
end}
''', "[CONF]\nnumbers=8,9\nflags=yes,no\nwords=only\nmatrix=5|6,7\nnewmatrix=5|6,7\nsingle_rows=1|2\n")
        self.success(result)

    def test_failed_sections_or_conversion_leave_every_object_unchanged(self):
        result=self.run_code(r'''
local conf=require "ws.conf"
return {init=function()
    for _,path in ipairs({"bad-type.ini","bad-section.ini","missing.ini"}) do
        local obj={a={b={c=12}},keep="original"}
        local section={port=80}
        local a,b=obj.a,obj.a.b
        local ok,err=conf.load(path,obj,"DB",section)
        assert(ok==false and type(err)=="string",tostring(err))
        assert(obj.a==a and obj.a.b==b and b.c==12 and obj.keep=="original")
        assert(section.port==80)
    end
    print("LOAD_OK")
end}
''', "[CONF]\na.b.c=13\n", files={
            "bad-type.ini":"[CONF]\na.b.c=13\n[DB]\nport=not_an_integer\n",
            "bad-section.ini":"[CONF]\na.b.c=13\n[UNREGISTERED]\nx=1\nx.y=2\n",
        })
        self.success(result)

    def test_bad_binding_arguments_return_false_and_keep_defaults(self):
        result=self.run_code(r'''
local conf=require "ws.conf"
return {init=function()
    local obj={value=12}
    local section={port=80}
    local function rejected(...)
        local ok,err=conf.load("values.ini",...)
        assert(ok==false and type(err)=="string",tostring(err))
        assert(obj.value==12 and section.port==80)
    end
    rejected(obj,"DB")
    rejected(obj,123,section)
    rejected(obj,"DB",false)
    rejected(obj,"DB",section,"db",{})
    rejected(obj,"CONF",section)
    rejected(obj,"DB",obj)
    local parent={DB={port=80}}
    local ok,err=conf.load("values.ini",parent,"DB",section)
    assert(ok==false and type(err)=="string")
    assert(parent.DB.port==80)
    local child={port=80}; parent={nested=child}
    ok,err=conf.load("values.ini",parent,"DB",child)
    assert(ok==false and type(err)=="string" and child.port==80)
    print("LOAD_OK")
end}
''', "[CONF]\nvalue=13\n")
        self.success(result)

    def test_yaml_native_nested_data_scalars_and_named_section(self):
        result=self.run_code(r'''
local conf=require "ws.conf"
return {init=function()
    local obj={a={b={c=12,keep=99}},enabled=true,label="default",keep="unchanged"}
    local section={port=80,host="localhost"}
    local a,b=obj.a,obj.a.b
    local ok,err=conf.load("values.yaml",obj,"DB",section)
    assert(ok,tostring(err))
    assert(obj.a==a and obj.a.b==b and b.c==13 and b.keep==99)
    assert(obj.enabled==false and obj.label=="0013" and obj.keep=="unchanged")
    assert(obj.names[1]=="alpha" and obj.names[2]=="beta")
    assert(obj.message=="hello\nworld\n" and obj.date=="2026-10-29")
    assert(section.port==5432 and section.host=="localhost")
    print("LOAD_OK")
end}
''', '''# YAML natural mappings and sequences.
a:
  b:
    c: 13
enabled: false
label: "0013"
names: [alpha, beta]
message: |
  hello
  world
date: 2026-10-29
DB:
  port: 5432
''', filename="values.yaml")
        self.success(result)

    def test_yaml_explicit_conf_dotted_keys_and_case_insensitive_extension(self):
        result=self.run_code(r'''
local conf=require "ws.conf"
return {init=function()
    local obj={a={b={c=12}},keep=true}
    local section={flag=true,keep=22}
    local ok,err=conf.load("values.YML",obj,"db",section)
    assert(ok,tostring(err))
    assert(obj.a.b.c==13 and obj.keep)
    assert(section.flag==false and section.keep==22)
    print("LOAD_OK")
end}
''', "CONF:\n  a.b.c: 13\nDB:\n  flag: false\n",filename="values.YML")
        self.success(result)

    def test_yaml_env_is_processed_before_later_key_and_value_expansion(self):
        result=self.run_code(r'''
local conf=require "ws.conf"
return {init=function()
    local obj={a={b={c=12}},keep=true}
    local b=obj.a.b
    local ok,err=conf.load("values.yaml",obj)
    assert(ok,tostring(err))
    assert(obj.a.b==b and b.c==13 and obj.keep)
    print("LOAD_OK")
end}
''', '"${FIELD_NAME}":\n  b:\n    c: ${FIELD_VALUE}\nENV:\n  FIELD_NAME: a\n  FIELD_VALUE: 13\n',filename="values.yaml")
        self.success(result)

    def test_yaml_null_clears_map_field_and_empty_sequence_clears_array(self):
        result=self.run_code(r'''
local conf=require "ws.conf"
return {init=function()
    local obj={clear=12,keep=99,items={1,2,3},nested={clear="old",keep="keep"}}
    local items,nested=obj.items,obj.nested
    local ok,err=conf.load("values.yaml",obj)
    assert(ok,tostring(err))
    assert(obj.clear==nil and obj.keep==99)
    assert(obj.items==items and next(items)==nil)
    assert(obj.nested==nested and nested.clear==nil and nested.keep=="keep")
    assert(obj.missing==nil)
    print("LOAD_OK")
end}
''', "clear: null\nitems: []\nnested:\n  clear: ~\nmissing.path: null\n",filename="values.yaml")
        self.success(result)

    def test_yaml_rejections_are_atomic(self):
        invalid={
            "duplicate.yaml":"value: 13\nvalue: 14\n",
            "ambiguous.yaml":"a.b: 1\na: {b: 2}\n",
            "tag.yaml":"value: !Danger 13\n",
            "alias.yaml":"value: *missing\n",
            "cycle.yaml":"value: &loop {self: *loop}\n",
            "null-seq.yaml":"value: [1, null, 3]\n",
            "merge.yaml":"base: &base {x: 1}\nvalue: {<<: *base}\n",
            "multidoc.yaml":"---\nvalue: 13\n---\nvalue: 14\n",
            "infinite.yaml":"value: .inf\n",
            "syntax.yaml":"value: [1,2\n",
        }
        amplified=["n0: &n0 {leaf: value}"]
        for index in range(1,6):
            amplified.append(f"n{index}: &n{index} ["+",".join([f"*n{index-1}"]*10)+"]")
        invalid["aliases-limit.yaml"]="\n".join(amplified)+"\n"
        names=",".join('"'+name+'"' for name in invalid)
        result=self.run_code(r'''
local conf=require "ws.conf"
return {init=function()
    for _,path in ipairs({NAMES}) do
        local obj={value=12,a={b=99}}
        local a=obj.a
        local ok,err=conf.load(path,obj)
        assert(ok==false and type(err)=="string",path..": "..tostring(err))
        assert(obj.value==12 and obj.a==a and a.b==99)
    end
    print("LOAD_OK")
end}
'''.replace("NAMES",names),"value: 13\n",filename="values.yaml",files=invalid)
        self.success(result)

    def test_yaml_backward_aliases_are_copied_and_standard_tags_preserved(self):
        result=self.run_code(r'''
local conf=require "ws.conf"
return {init=function()
    local obj={}
    local ok,err=conf.load("values.yaml",obj)
    assert(ok,tostring(err))
    assert(obj.base.n==13 and obj.copy.n==13 and obj.base~=obj.copy)
    assert(obj.text=="13" and obj.number==13)
    obj.base.n=99
    assert(obj.copy.n==13)
    print("LOAD_OK")
end}
''', "base: &base {n: 13}\ncopy: *base\ntext: !!str 13\nnumber: !!int '13'\n",filename="values.yaml")
        self.success(result)

    def test_yaml_explicit_tag_is_validated_before_default_string_coercion(self):
        result=self.run_code(r'''
local conf=require "ws.conf"
return {init=function()
    for _,filename in ipairs({"values.yaml","int-null.yaml","bool-null.yaml","float-null.yaml","bool-empty.yaml"}) do
        local obj={value="default",keep=99}
        local ok,err=conf.load(filename,obj)
        assert(ok==false and type(err)=="string",filename..": "..tostring(err))
        assert(obj.value=="default" and obj.keep==99)
    end
    print("LOAD_OK")
end}
''', "value: !!int invalid_integer\n",filename="values.yaml",files={
            "int-null.yaml":"value: !!int null\n",
            "bool-null.yaml":"value: !!bool null\n",
            "float-null.yaml":"value: !!float ~\n",
            "bool-empty.yaml":"value: !!bool\n",
        })
        self.success(result)

    def test_legacy_ini_strings_and_explicit_yaml_parse_format(self):
        result=self.run_code(r'''
local conf=require "ws.conf"
return {init=function()
    local raw=assert(conf.parse("[CONF]\nvalue=13\nflag=true\n"))
    assert(raw.value=="13" and raw.flag=="true")
    local data,err=conf.parse("value: 13\nflag: false\nquoted: '13'\n",{format="yaml"})
    assert(data,tostring(err))
    assert(data.value==13 and data.flag==false and data.quoted=="13")
    local file,reason=conf.open("values.YML")
    assert(file,tostring(reason))
    assert(file:get("value")==13)
    print("LOAD_OK")
end}
''', "value: 13\n",filename="values.YML")
        self.success(result)

    def wait_marker(self, process, selector, marker, seen):
        deadline=time.monotonic()+8
        while time.monotonic()<deadline:
            for key,_ in selector.select(.1):
                line=key.fileobj.readline()
                if not line:
                    selector.unregister(key.fileobj)
                    break
                seen.append(line)
                if marker in line:
                    return
            if process.poll() is not None:
                break
        self.fail(f"missing {marker}; exit={process.poll()}, stdout={''.join(seen)}")

    def test_failed_shared_reload_rolls_back_bound_objects_and_new_keys(self):
        for failure in ("cas","budget"):
            with self.subTest(failure=failure):
                code=r'''
local conf=require "ws.conf"
local shared=require "ws.shared"
local module=require "ws.module"
return {init=function()
    local obj={a={b={c=12}},numbers={1,2,3}}
    local b,numbers=obj.a.b,obj.numbers
    local ok,err,file=conf.load("values.ini",obj)
    assert(ok,tostring(err))
    assert(file:publish("appdata")==1)
    local live=shared.open("appdata")
    if "FAILURE"=="cas" then
        assert(shared.writer("appdata"):publish({a={b={c=77}}},1)==2)
    end
    print("ROLLBACK_READY")
    local changed,reason
    repeat
        changed,reason=file:reload()
        if changed~=nil then module.sleep(10) end
    until changed==nil
    assert(type(reason)=="string" and reason:find("EXPECTED",1,true),tostring(reason))
    assert(obj.a.b==b and b.c==13 and obj.numbers==numbers)
    assert(numbers[1]==8 and numbers[2]==9 and numbers[3]==10)
    assert(obj.added==nil and obj.huge==nil)
    assert(file:get("a","b","c")==13 and file:status().version==1)
    assert(live:get("a","b","c")==( "FAILURE"=="cas" and 77 or 13))
    assert(file:close())
    print("ROLLBACK_DONE")
end}
'''.replace("FAILURE",failure).replace("EXPECTED", "DATA_VERSION_CONFLICT" if failure=="cas" else "SHARED_BUDGET_EXCEEDED")
                with fixture(code,shared_bytes=1600 if failure=="budget" else 1048576) as (app,work,environment):
                    target=app/"values.ini"
                    target.write_text("a.b.c=13\nnumbers=8,9,10\n")
                    process=subprocess.Popen([str(BINARY),str(app/"runtime.lua")],cwd=work,
                                             env=environment,stdout=subprocess.PIPE,stderr=subprocess.PIPE,
                                             text=True,bufsize=1)
                    seen=[]
                    try:
                        with selectors.DefaultSelector() as selector:
                            selector.register(process.stdout,selectors.EVENT_READ)
                            self.wait_marker(process,selector,"ROLLBACK_READY",seen)
                            replacement=app/"replacement.ini"
                            replacement.write_text("a.b.c=14\nnumbers=4\nadded.child=new\n"+
                                ("huge="+"x"*4096+"\n" if failure=="budget" else ""))
                            replacement.replace(target)
                            self.wait_marker(process,selector,"ROLLBACK_DONE",seen)
                        output,errors=process.communicate(timeout=5)
                        self.assertEqual(process.returncode,0,"".join(seen)+output+errors)
                    finally:
                        if process.poll() is None:
                            process.kill();process.communicate()

    def test_yaml_watch_updates_bound_objects_and_restores_initial_defaults(self):
        code=r'''
local conf=require "ws.conf"
local shared=require "ws.shared"
local module=require "ws.module"
return {init=function()
    local obj={a={b={c=12,keep=99}},keep="default"}
    local a,b=obj.a,obj.a.b
    local ok,err,file=conf.load("values.yaml",obj)
    assert(ok,tostring(err))
    assert(b.c==13 and obj.added=="first")
    assert(file:publish("appdata")==1)
    local live=shared.open("appdata")
    local old <close> = live:snapshot()
    assert(file:watch({interval_ms=10}))
    print("LOAD_READY")
    while b.c~=14 do module.sleep(10) end
    assert(obj.a==a and a.b==b and live:get("a","b","c")==14)
    assert(file:status().version==2 and old:get("a","b","c")==13)
    print("LOAD_UPDATED")
    while file:status().last_error==nil do module.sleep(10) end
    assert(b.c==14 and obj.added=="second" and live:get("a","b","c")==14)
    assert(file:status().version==2)
    print("LOAD_RETAINED")
    while b.c~=12 do module.sleep(10) end
    assert(obj.a==a and a.b==b and b.keep==99 and obj.keep=="default")
    assert(obj.added==nil and live:get("added")==nil)
    assert(live:get("a","b","c")==12 and file:status().version==3)
    assert(file:status().last_error==nil)
    assert(file:unwatch()); assert(file:close())
    print("LOAD_DONE")
end}
'''
        with fixture(code) as (app,work,environment):
            target=app/"values.yaml"
            target.write_text("a:\n  b:\n    c: 13\nadded: first\n")
            process=subprocess.Popen([str(BINARY),str(app/"runtime.lua")],cwd=work,
                                     env=environment,stdout=subprocess.PIPE,stderr=subprocess.PIPE,
                                     text=True,bufsize=1)
            seen=[]
            try:
                with selectors.DefaultSelector() as selector:
                    selector.register(process.stdout,selectors.EVENT_READ)
                    self.wait_marker(process,selector,"LOAD_READY",seen)
                    replacement=app/"replacement.yaml"
                    replacement.write_text("a:\n  b:\n    c: 14\nadded: second\n")
                    replacement.replace(target)
                    self.wait_marker(process,selector,"LOAD_UPDATED",seen)
                    replacement.write_text("a:\n  b:\n    c: not_an_integer\nadded: invalid\n")
                    replacement.replace(target)
                    self.wait_marker(process,selector,"LOAD_RETAINED",seen)
                    replacement.write_text("a:\n  b: {}\n")
                    replacement.replace(target)
                    self.wait_marker(process,selector,"LOAD_DONE",seen)
                output,errors=process.communicate(timeout=5)
                self.assertEqual(process.returncode,0,"".join(seen)+output+errors)
            finally:
                if process.poll() is None:
                    process.kill(); process.communicate()


if __name__ == "__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--binary",type=Path,default=BINARY)
    arguments=parser.parse_args()
    BINARY=arguments.binary.resolve()
    suite=unittest.defaultTestLoader.loadTestsFromTestCase(ConfLoadScenarios)
    raise SystemExit(not unittest.TextTestRunner(verbosity=2).run(suite).wasSuccessful())
