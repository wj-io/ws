#!/usr/bin/env python3
"""Black-box logging contracts, output routing, rolling files and failure recovery."""

from __future__ import annotations

from build_paths import default_binary
import argparse
from pathlib import Path
import os
import re
import subprocess
import tempfile
import time
import unittest


ROOT = Path(__file__).resolve().parents[1]
BINARY = default_binary()


class LogScenarios(unittest.TestCase):
    maxDiff = None

    def run_fixture(
        self,
        code: str,
        *,
        sources: dict[str, str] | None = None,
        definitions: str = 'app={instance_mode="singleton",entry_script="app/main.lua"}',
        starts: str = '{name="app"}',
        files: dict[str, str] | None = None,
        old_files: tuple[str, ...] = (),
        blocked_archives: tuple[str, ...] = (),
        fifos: tuple[str, ...] = (),
        closed_stdout: bool = False,
    ) -> tuple[subprocess.CompletedProcess[str], dict[str, str]]:
        with tempfile.TemporaryDirectory(prefix="ws-log-") as temporary:
            directory = Path(temporary)
            actual_sources = sources or {"app/main.lua": code}
            for relative, text in actual_sources.items():
                target = directory / "modules" / relative
                target.parent.mkdir(parents=True, exist_ok=True)
                target.write_text(text, encoding="utf-8")
                package = directory / "modules" / relative.split("/", 1)[0] / "package.wd"
                if not package.exists():
                    package.write_text(
                        'return {module="' + relative.split("/", 1)[0] + '"}\n',
                        encoding="utf-8",
                    )
            (directory / "logs").mkdir()
            for relative, text in (files or {}).items():
                target = directory / relative
                target.parent.mkdir(parents=True, exist_ok=True)
                target.write_text(text, encoding="utf-8")
            for relative in old_files:
                # Three days is safely a different local-calendar hour and day,
                # including daylight-saving transitions. No sleeps are needed.
                previous = time.time() - 3 * 24 * 60 * 60
                os.utime(directory / relative, (previous, previous))
            for relative in blocked_archives:
                target = directory / relative
                target.mkdir(parents=True)
                (target / "keep").write_text("not a log archive", encoding="utf-8")
            for relative in fifos:
                os.mkfifo(directory / relative)
            config = directory / "runtime.lua"
            config.write_text(
                'return {source_root="modules",modules={'
                + definitions
                + "},start={"
                + starts
                + "}}\n",
                encoding="utf-8",
            )
            command = [str(BINARY), "--max-steps", "100000", str(config)]
            if closed_stdout:
                with subprocess.Popen(
                    command, cwd=directory, stdout=subprocess.PIPE,
                    stderr=subprocess.PIPE, text=True,
                ) as child:
                    assert child.stdout is not None
                    child.stdout.close()
                    child.stdout = None
                    _, errors = child.communicate(timeout=12)
                    result = subprocess.CompletedProcess(command, child.returncode, "", errors)
            else:
                result = subprocess.run(
                    command, cwd=directory, capture_output=True, text=True,
                    timeout=12, check=False,
                )
            outputs = {
                str(path.relative_to(directory)): path.read_text(encoding="utf-8")
                for path in (directory / "logs").rglob("*")
                if path.is_file()
            }
            return result, outputs

    def assert_success(self, result: subprocess.CompletedProcess[str], marker: str = "LOG_OK") -> None:
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn(marker, result.stdout, result.stdout + result.stderr)

    def test_default_level_name_and_context(self) -> None:
        result, _ = self.run_fixture(r'''
local log = require "ws.log"
return {init=function()
    assert(log.debug(nil,"filtered",true) == false)
    assert(log.info("","value","DEFAULT_CONTEXT") == true)
    assert(log.warn("audit","value","WARN_CONTEXT") == true)
    assert(log.error(nil,"value","ERROR_CONTEXT") == true)
    assert(log.flush() == true)
    print("LOG_OK")
end}
''')
        self.assert_success(result)
        self.assertNotIn("filtered", result.stderr)
        lines = result.stderr.splitlines()
        self.assertEqual(len(lines), 3, result.stderr)
        for line in lines:
            self.assertIn("module=app", line)
            self.assertRegex(line, r"thread=\S+")
            self.assertRegex(line, r"co=task:\d+")
            self.assertRegex(line, r"app/main\.lua:\d+")
        self.assertIn("[default]", lines[0])
        self.assertIn("[audit]", lines[1])

    def test_global_and_name_filters_run_before_field_validation(self) -> None:
        result, _ = self.run_fixture(r'''
local log = require "ws.log"
return {init=function()
    assert(log.set_level("warn"))
    assert(log.set_name_level("audit","debug"))
    assert(not log.is_enabled("audit","info"))
    assert(log.debug("audit",{}, "not a valid key", "unpaired") == false)
    assert(log.set_name_level("audit","error"))
    assert(not log.is_enabled("audit","warn"))
    assert(log.warn("audit","unpaired") == false)
    assert(log.is_enabled("audit","error"))
    assert(log.error("audit","value","VISIBLE_ERROR"))
    assert(log.set_name_level("audit",nil))
    assert(log.is_enabled("audit","warn"))
    assert(log.warn("audit","value","VISIBLE_WARN"))
    local ok = pcall(log.warn,"audit","unpaired")
    assert(not ok)
    assert(log.set_level("debug"))
    assert(log.debug(nil,"value","VISIBLE_DEBUG"))
    print("LOG_OK")
end}
''')
        self.assert_success(result)
        self.assertEqual(len(result.stderr.splitlines()), 3, result.stderr)
        for marker in ("VISIBLE_ERROR", "VISIBLE_WARN", "VISIBLE_DEBUG"):
            self.assertIn(marker, result.stderr)

    def test_rendering_uses_raw_values_escapes_lines_and_bounds_cycles(self) -> None:
        result, _ = self.run_fixture(r'''
local log = require "ws.log"
return {init=function()
    local calls = 0
    local mt = {
        __tostring=function() calls=calls+1; error("must not stringify") end,
        __pairs=function() calls=calls+1; error("must not call pairs") end,
        __index=function() calls=calls+1; error("must not index") end,
    }
    local object = setmetatable({value="RAW_VALUE"},mt)
    object.self = object
    _G.hidden = setmetatable({},mt)
    assert(log.set_format("{global.hidden.missing}|{fields}"))
    assert(log.info(nil,"object",object,"text","one\ntwo\r\0end",
        "fn",function() end,"co",coroutine.create(function() end),"nothing",nil))
    assert(calls == 0)
    assert(log.info(nil,"huge",string.rep("a",100000)))
    print("LOG_OK")
end}
''')
        self.assert_success(result)
        lines = result.stderr.splitlines()
        self.assertEqual(len(lines), 2, result.stderr)
        self.assertIn("RAW_VALUE", lines[0])
        self.assertRegex(lines[0].lower(), r"cycle|circular")
        self.assertRegex(lines[0], r"\\(?:n|x0a)")
        self.assertRegex(lines[0], r"\\(?:r|x0d)")
        self.assertNotIn("\0", result.stderr)
        self.assertLessEqual(len(lines[1].encode("utf-8")), 16 * 1024)
        self.assertIn("<string-limit>", lines[1])

    def test_format_global_values_caller_location_and_configuration_validation(self) -> None:
        code = r'''
local log = require "ws.log"
return {init=function()
    _G.app = {region="cn-east"}
    assert(log.set_format("{{ok}}|{sys.moduleid}|{sys.thread}|{sys.coroutine}|{sys.file}|{sys.line}|{sys.pid}|{sys.incarnation}|{global.app.region}|{global.missing}|{fields}"))
    for _, bad in ipairs({"{sys.not_a_system_variable}","{unknown}","{sys.line","extra}"}) do
        assert(not pcall(log.set_format,bad))
    end
    assert(not pcall(log.set_level,"trace"))
    assert(not pcall(log.set_name_level,"audit","trace"))
    assert(log.info(nil,"value","LOCATION_MARK"))
    print("LOG_OK")
end}
'''
        result, _ = self.run_fixture(code)
        self.assert_success(result)
        expected_line = code.splitlines().index('    assert(log.info(nil,"value","LOCATION_MARK"))') + 1
        line = result.stderr.strip()
        parts = line.split("|")
        self.assertEqual(parts[0], "{ok}")
        self.assertEqual(parts[1], "app")
        self.assertRegex(parts[2], r"^\d+$")
        self.assertRegex(parts[3], r"^task:\d+$")
        self.assertTrue(parts[4].endswith("app/main.lua"), line)
        self.assertEqual(parts[5], str(expected_line))
        self.assertRegex(parts[6], r"^\d+$")
        self.assertRegex(parts[7], r"^[1-9]\d*$")
        self.assertIn("cn-east", parts[8])
        self.assertEqual(parts[9], "nil")
        self.assertIn("LOCATION_MARK", parts[10])

    def test_binary_strings_names_and_format_cannot_break_output_encoding(self) -> None:
        result, _ = self.run_fixture(r'''
local log = require "ws.log"
return {init=function()
    local invalid = string.char(255,192,128)
    assert(log.set_format("中文-"..invalid.."\n-{sys.name}|{fields}"))
    assert(log.info("name-"..invalid.."\r","value","内容-"..invalid.."\nnext"))
    assert(log.set_format("{fields}"))
    assert(log.info(nil,"value",string.rep("中文",10000)))
    print("LOG_OK")
end}
''')
        self.assert_success(result)
        records = result.stderr.splitlines()
        self.assertEqual(len(records), 2, result.stderr)
        self.assertIn("中文", records[0])
        self.assertIn("内容", records[0])
        self.assertIn(r"\xff", records[0])
        self.assertNotIn("�", result.stderr)
        self.assertLessEqual(len(records[1].encode("utf-8")), 16 * 1024)
        self.assertIn("<string-limit>", records[1])

    def test_limits_defaults_partial_updates_reset_and_detached_result(self) -> None:
        result, _ = self.run_fixture(r'''
local log = require "ws.log"
return {init=function()
    local defaults = {
        max_depth=3, max_table_items=64, max_string_bytes=1024,
        max_nodes=256, max_record_bytes=16384,
    }
    local function equal(actual, expected)
        local count = 0
        for key,value in pairs(expected) do assert(actual[key] == value,key); count=count+1 end
        for key in pairs(actual) do assert(expected[key] ~= nil,key); count=count-1 end
        assert(count == 0)
    end
    equal(log.get_limits(),defaults)
    local copy = log.get_limits()
    assert(getmetatable(copy) == nil)
    copy.max_depth = 16
    copy.extra = true
    equal(log.get_limits(),defaults)
    assert(log.set_limits({max_depth=5,max_table_items=2}))
    local changed = log.get_limits()
    assert(changed.max_depth == 5 and changed.max_table_items == 2)
    assert(changed.max_nodes == defaults.max_nodes)
    assert(changed.max_string_bytes == defaults.max_string_bytes)
    assert(changed.max_record_bytes == defaults.max_record_bytes)
    assert(log.set_limits({}))
    equal(log.get_limits(),changed)
    assert(log.set_limits(nil))
    equal(log.get_limits(),defaults)
    print("LOG_OK")
end}
''')
        self.assert_success(result)
        self.assertEqual(result.stderr, "")

    def test_limits_validation_is_atomic_and_options_are_read_raw(self) -> None:
        result, _ = self.run_fixture(r'''
local log = require "ws.log"
return {init=function()
    assert(log.set_limits({max_depth=4,max_table_items=7,max_string_bytes=81,max_nodes=99,max_record_bytes=512}))
    local before = log.get_limits()
    local invalid = {
        {max_depth=-1}, {max_depth=17}, {max_depth=3.0},
        {max_table_items=0}, {max_table_items=1025}, {max_table_items=16.0},
        {max_string_bytes=15}, {max_string_bytes=65537}, {max_string_bytes=16.0},
        {max_nodes=0}, {max_nodes=4097}, {max_nodes=16.0},
        {max_record_bytes=127}, {max_record_bytes=65537}, {max_record_bytes=128.0},
        {max_depth=1,max_nodes=-1}, {unknown=1}, {[1]=1}, {[true]=1},
        {max_depth="1"}, {max_nodes=false}, false, "invalid",
    }
    for _,options in ipairs(invalid) do
        local ok, err = pcall(log.set_limits,options)
        assert(not ok and type(err) == "string" and err:find("LOG_ARGUMENT",1,true),tostring(err))
        local after = log.get_limits()
        for key,value in pairs(before) do assert(after[key] == value,key) end
    end
    local calls = 0
    local raw = setmetatable({max_depth=2},{
        __index=function() calls=calls+1; error("must not index") end,
        __pairs=function() calls=calls+1; error("must not call pairs") end,
    })
    assert(log.set_limits(raw))
    assert(calls == 0 and log.get_limits().max_depth == 2)
    assert(log.get_limits().max_nodes == before.max_nodes)
    assert(log.set_limits({max_depth=0,max_table_items=1,max_string_bytes=16,max_nodes=1,max_record_bytes=128}))
    assert(log.set_limits({max_depth=16,max_table_items=1024,max_string_bytes=65536,max_nodes=4096,max_record_bytes=65536}))
    print("LOG_OK")
end}
''')
        self.assert_success(result)
        self.assertEqual(result.stderr, "")

    def test_table_depth_is_root_based_and_configurable(self) -> None:
        result, _ = self.run_fixture(r'''
local log = require "ws.log"
return {init=function()
    local tree = {l1={l2={l3={l4="DEEP_LEAF"}}}}
    assert(log.set_format("{fields}"))
    assert(log.info(nil,"default",tree))
    assert(log.set_limits({max_depth=0}))
    assert(log.info(nil,"zero",{leaf="ZERO_LEAF"}))
    assert(log.info(nil,"scalar","SCALAR_AT_ZERO"))
    assert(log.set_limits({max_depth=1}))
    assert(log.info(nil,"one",{plain="ROOT_SCALAR",child={leaf="CHILD_LEAF"}}))
    assert(log.set_limits({max_depth=4}))
    assert(log.info(nil,"deeper",tree))
    assert(log.set_limits(nil))
    assert(log.info(nil,"restored",tree))
    print("LOG_OK")
end}
''')
        self.assert_success(result)
        lines = result.stderr.splitlines()
        self.assertEqual(len(lines), 6, result.stderr)
        self.assertIn("<depth-limit>", lines[0])
        self.assertNotIn("DEEP_LEAF", lines[0])
        self.assertEqual(lines[1], "zero=<depth-limit>")
        self.assertIn("SCALAR_AT_ZERO", lines[2])
        self.assertIn("ROOT_SCALAR", lines[3])
        self.assertIn("<depth-limit>", lines[3])
        self.assertNotIn("CHILD_LEAF", lines[3])
        self.assertIn("DEEP_LEAF", lines[4])
        self.assertNotIn("<depth-limit>", lines[4])
        self.assertIn("<depth-limit>", lines[5])

    def test_table_item_limits_apply_to_each_table(self) -> None:
        result, _ = self.run_fixture(r'''
local log = require "ws.log"
return {init=function()
    assert(log.set_format("{fields}"))
    local wide = {}
    for i=1,70 do wide["key_"..i] = "VALUE_"..i end
    assert(log.info(nil,"default",wide))
    assert(log.set_limits({max_table_items=2}))
    assert(log.info(nil,"small",wide))
    assert(log.info(nil,"nested",{left=wide,right=wide}))
    print("LOG_OK")
end}
''')
        self.assert_success(result)
        lines = result.stderr.splitlines()
        self.assertEqual(len(lines), 3, result.stderr)
        self.assertEqual(len(re.findall(r'"VALUE_\d+"', lines[0])), 64)
        self.assertIn("<item-limit>", lines[0])
        self.assertEqual(len(re.findall(r'"VALUE_\d+"', lines[1])), 2)
        self.assertIn("<item-limit>", lines[1])
        self.assertEqual(len(re.findall(r'"VALUE_\d+"', lines[2])), 4)
        self.assertEqual(lines[2].count("<item-limit>"), 2)

    def test_string_byte_limit_preserves_utf8_and_escapes(self) -> None:
        result, _ = self.run_fixture(r'''
local log = require "ws.log"
return {init=function()
    assert(log.set_format("{fields}"))
    assert(log.info(nil,"default",string.rep("a",1025)))
    assert(log.set_limits({max_string_bytes=16}))
    assert(log.info(nil,"exact",string.rep("b",16)))
    assert(log.info(nil,"utf8",string.rep("中",6)))
    assert(log.info(nil,"binary",string.rep(string.char(0),17)))
    print("LOG_OK")
end}
''')
        self.assert_success(result)
        lines = result.stderr.splitlines()
        self.assertEqual(len(lines), 4, result.stderr)
        self.assertIn("a" * 1024, lines[0])
        self.assertNotIn("a" * 1025, lines[0])
        self.assertIn("<string-limit>", lines[0])
        self.assertIn('"' + "b" * 16 + '"', lines[1])
        self.assertNotIn("<string-limit>", lines[1])
        self.assertEqual(lines[2].count("中"), 5)
        self.assertIn("<string-limit>", lines[2])
        self.assertEqual(lines[3].count(r"\x00"), 16)
        self.assertIn("<string-limit>", lines[3])
        self.assertNotIn("�", result.stderr)

    def test_node_budget_is_shared_by_fields_and_all_global_placeholders(self) -> None:
        result, _ = self.run_fixture(r'''
local log = require "ws.log"
return {init=function()
    _G.first = "FIRST_GLOBAL"
    _G.second = "SECOND_GLOBAL"
    assert(log.set_limits({max_nodes=2}))
    assert(log.set_format("{global.first}|{global.second}|{global.first}"))
    assert(log.info(nil))
    assert(log.info(nil,"unused",{big=true}))
    local ok, err = pcall(log.info,nil,"unpaired")
    assert(not ok and type(err) == "string" and err:find("LOG_ARGUMENT",1,true))
    assert(log.set_format("{{fields}}|{global.first}|{global.second}|{global.first}"))
    assert(log.info(nil,"unused",{big=true}))
    assert(log.set_limits({max_nodes=1}))
    assert(log.set_format("{fields}|{global.second}"))
    assert(log.info(nil,"first","FIRST_FIELD","later","LATER_FIELD"))
    assert(log.set_format("{fields}"))
    assert(log.info(nil,"object",{hidden="NESTED_VALUE"},"later","LATER_AGAIN"))
    print("LOG_OK")
end}
''')
        self.assert_success(result)
        lines = result.stderr.splitlines()
        self.assertEqual(len(lines), 5, result.stderr)
        self.assertEqual(lines[0].count("FIRST_GLOBAL"), 1)
        self.assertEqual(lines[0].count("SECOND_GLOBAL"), 1)
        self.assertIn("<node-limit>", lines[0])
        self.assertEqual(lines[0], lines[1])
        self.assertEqual(lines[2], "{fields}|" + lines[0])
        self.assertIn("FIRST_FIELD", lines[3])
        self.assertNotIn("LATER_FIELD", lines[3])
        self.assertNotIn("SECOND_GLOBAL", lines[3])
        self.assertIn("<node-limit>", lines[3])
        self.assertNotIn("NESTED_VALUE", lines[4])
        self.assertNotIn("LATER_AGAIN", lines[4])
        self.assertIn("<node-limit>", lines[4])

    def test_record_byte_limit_includes_newline_and_caps_utf8(self) -> None:
        result, _ = self.run_fixture(r'''
local log = require "ws.log"
return {init=function()
    assert(log.set_format("{fields}"))
    assert(log.set_limits({max_string_bytes=65536,max_record_bytes=128}))
    assert(log.info(nil,"value",string.rep("中",200)))
    assert(log.set_limits({max_record_bytes=65536}))
    assert(log.info(nil,"value",string.rep("x",65536)))
    print("LOG_OK")
end}
''')
        self.assert_success(result)
        lines = result.stderr.splitlines(keepends=True)
        self.assertEqual(len(lines), 2, result.stderr)
        self.assertLessEqual(len(lines[0].encode("utf-8")), 128)
        self.assertLessEqual(len(lines[1].encode("utf-8")), 65536)
        self.assertTrue(all(line.endswith("\n") for line in lines))
        self.assertTrue(all("<truncated>" in line for line in lines))
        self.assertNotIn("�", result.stderr)

    def test_deep_cycle_and_combined_limits_remain_bounded(self) -> None:
        result, _ = self.run_fixture(r'''
local log = require "ws.log"
return {init=function()
    assert(log.set_format("{fields}"))
    local tree = {leaf="DEEP_VISIBLE"}
    for _=1,15 do tree = {child=tree} end
    assert(log.set_limits({max_depth=16,max_table_items=1,max_string_bytes=65536,max_nodes=4096,max_record_bytes=65536}))
    assert(log.info(nil,"deep",tree))
    local cyclic = {}; cyclic.self = cyclic
    assert(log.info(nil,"cycle",cyclic))
    assert(log.set_limits({max_depth=2,max_table_items=1,max_string_bytes=16,max_nodes=8,max_record_bytes=128}))
    assert(log.info(nil,"mixed",{first=string.rep("中",1000),second=tree,third=cyclic},"later",tree))
    print("LOG_OK")
end}
''')
        self.assert_success(result)
        lines = result.stderr.splitlines(keepends=True)
        self.assertEqual(len(lines), 3, result.stderr)
        self.assertIn("DEEP_VISIBLE", lines[0])
        self.assertNotIn("<depth-limit>", lines[0])
        self.assertIn("<cycle>", lines[1])
        self.assertLessEqual(len(lines[2].encode("utf-8")), 128)
        self.assertRegex(lines[2], r"<(?:depth|item|string|node)-limit>|<truncated>")
        self.assertNotIn("�", result.stderr)

    def test_multiple_module_identity_and_ordinary_coroutine_identity(self) -> None:
        result, _ = self.run_fixture(r'''
local log = require "ws.log"
return {init=function()
    assert(log.set_format("{sys.moduleid}|{sys.coroutine}|{fields}"))
    assert(log.info(nil,"where","managed"))
    local thread = coroutine.create(function()
        assert(log.info(nil,"where","ordinary-1"))
        assert(log.info(nil,"where","ordinary-2"))
    end)
    assert(coroutine.resume(thread))
    assert(log.info(nil,"where","managed-again"))
    print("LOG_OK")
end}
''', definitions='app={instance_mode="multiple",entry_script="app/main.lua"}', starts='{name="app",id=17}')
        self.assert_success(result)
        records = [line.split("|") for line in result.stderr.splitlines()]
        self.assertEqual(len(records), 4, result.stderr)
        self.assertTrue(all(record[0] == "app#17" for record in records))
        self.assertRegex(records[0][1], r"^task:\d+$")
        self.assertEqual(records[0][1], records[3][1])
        self.assertRegex(records[1][1], r"^lua:\d+$")
        self.assertEqual(records[1][1], records[2][1])
        self.assertNotEqual(records[0][1], records[1][1])

    def test_process_configuration_with_vm_local_global_values(self) -> None:
        result, _ = self.run_fixture("", sources={
            "app/main.lua": r'''
local log = require "ws.log"
local module = require "ws.module"
return {init=function()
    _G.scope = "APP_SCOPE"
    assert(log.set_format("{sys.moduleid}|{global.scope}|{fields}"))
    assert(log.set_level("debug"))
    assert(log.set_limits({max_depth=7,max_table_items=12}))
    assert(log.debug(nil,"value","APP_VALUE"))
    module.call("other","lua","write")
    assert(log.get_limits().max_table_items == 3)
    print("LOG_OK")
end}
''',
            "other/main.lua": r'''
local log = require "ws.log"
return {dispatch=function()
    assert(log.get_limits().max_depth == 7 and log.get_limits().max_table_items == 12)
    local copy = log.get_limits()
    copy.max_depth = 0
    assert(log.get_limits().max_depth == 7)
    assert(log.set_limits({max_table_items=3}))
    _G.scope = "OTHER_SCOPE"
    assert(log.debug(nil,"value","OTHER_VALUE"))
end}
''',
        }, definitions='app={instance_mode="singleton",entry_script="app/main.lua"},other={instance_mode="singleton",entry_script="other/main.lua"}', starts='{name="other"},{name="app"}')
        self.assert_success(result)
        records = result.stderr.splitlines()
        self.assertEqual(len(records), 2, result.stderr)
        self.assertIn("app|", records[0])
        self.assertIn("APP_SCOPE", records[0])
        self.assertNotIn("OTHER_SCOPE", records[0])
        self.assertIn("other|", records[1])
        self.assertIn("OTHER_SCOPE", records[1])
        self.assertNotIn("APP_SCOPE", records[1])

    def test_loading_guard(self) -> None:
        result, _ = self.run_fixture(r'''
local log = require "ws.log"
local ok, err = pcall(log.info,nil,"forbidden",true)
assert(not ok and tostring(err):find("PREPARE_EFFECT_FORBIDDEN",1,true))
ok, err = pcall(log.set_level,"debug")
assert(not ok and tostring(err):find("PREPARE_EFFECT_FORBIDDEN",1,true))
ok, err = pcall(log.set_limits,{max_depth=1})
assert(not ok and tostring(err):find("PREPARE_EFFECT_FORBIDDEN",1,true))
return {init=function() print("LOG_OK") end}
''')
        self.assert_success(result)
        self.assertEqual(result.stderr, "")

    def test_logger_configuration_survives_module_vm_restart(self) -> None:
        result, files = self.run_fixture("", sources={
            "app/main.lua": r'''
local log = require "ws.log"
local module = require "ws.module"
return {init=function()
    assert(log.set_format("{sys.moduleid}|{sys.incarnation}|{fields}"))
    assert(log.set_level("debug"))
    assert(log.set_limits({max_depth=6}))
    assert(log.set_output(nil,{type="file",filename="logs/restart.log",interval="none",max_bytes=0}))
    local original = module.status("other").incarnation
    module.call("other","lua","BEFORE_RESTART")
    module.stop("other")
    for _=1,100 do
        if module.status("other").state == "CLOSED" then break end
        module.sleep(1)
    end
    assert(module.status("other").state == "CLOSED")
    module.restart("other")
    for _=1,1000 do
        local state=module.status("other")
        assert(not state.restart_error,state.restart_error)
        if state.state=="READY" and state.incarnation~=original and not state.restart_pending then break end
        module.sleep(1)
    end
    assert(module.status("other").incarnation ~= original)
    module.call("other","lua","AFTER_RESTART")
    print("LOG_OK")
end}
''',
            "other/main.lua": r'''
local log = require "ws.log"
return {dispatch=function(marker)
    assert(log.get_limits().max_depth == 6)
    assert(log.debug(nil,"value",marker))
end}
''',
        }, definitions='app={instance_mode="singleton",entry_script="app/main.lua"},other={instance_mode="singleton",entry_script="other/main.lua"}', starts='{name="other"},{name="app"}')
        self.assert_success(result)
        self.assertEqual(result.stderr, "")
        records = [line.split("|") for line in files["logs/restart.log"].splitlines()]
        self.assertEqual(len(records), 2)
        self.assertEqual(records[0][0], "other")
        self.assertEqual(records[1][0], "other")
        self.assertNotEqual(records[0][1], records[1][1])
        self.assertIn("BEFORE_RESTART", records[0][2])
        self.assertIn("AFTER_RESTART", records[1][2])

    def test_console_stream_override_and_file_default_route(self) -> None:
        result, files = self.run_fixture(r'''
local log = require "ws.log"
return {init=function()
    assert(log.set_format("{sys.name}|{fields}"))
    assert(log.set_output(nil,{type="file",filename="logs/all.log",interval="none",max_bytes=0}))
    assert(log.set_output("terminal",{type="console",stream="stdout"}))
    assert(log.info("","value","DEFAULT_FILE"))
    assert(log.info("other","value","FALLBACK_FILE"))
    assert(log.warn("terminal","value","TERMINAL_ONLY"))
    assert(log.flush("terminal"))
    assert(log.flush())
    print("LOG_OK")
end}
''')
        self.assert_success(result)
        self.assertEqual(result.stderr, "")
        self.assertIn("TERMINAL_ONLY", result.stdout)
        self.assertNotIn("DEFAULT_FILE", result.stdout)
        self.assertEqual(set(files), {"logs/all.log"})
        self.assertIn("default|", files["logs/all.log"])
        self.assertIn("DEFAULT_FILE", files["logs/all.log"])
        self.assertIn("other|", files["logs/all.log"])
        self.assertIn("FALLBACK_FILE", files["logs/all.log"])
        self.assertNotIn("TERMINAL_ONLY", files["logs/all.log"])

    def test_file_append_and_transactional_configuration_failure(self) -> None:
        result, files = self.run_fixture(r'''
local log = require "ws.log"
return {init=function()
    assert(log.set_format("{fields}"))
    assert(log.set_output(nil,{type="file",filename="logs/append.log",interval="none",max_bytes=0}))
    assert(log.info(nil,"value","BEFORE_BAD_CONFIG"))
    local f=assert(io.open("logs/not-directory","w"));f:close()
    assert(not pcall(log.set_output,nil,{type="file",filename="logs/not-directory/never.log"}))
    assert(not pcall(log.set_output,nil,{type="file",filename="logs/other.log",interval="week"}))
    assert(not pcall(log.set_output,nil,{type="file",filename="logs/other.log",max_bytes=-1}))
    assert(not pcall(log.set_output,nil,{type="file",filename="logs/other.log",max_files=-1}))
    assert(not pcall(log.set_output,nil,{type="console",stream="other"}))
    assert(log.info(nil,"value","AFTER_BAD_CONFIG"))
    print("LOG_OK")
end}
''', files={"logs/append.log": "PREVIOUS_PROCESS\n"})
        self.assert_success(result)
        content = files["logs/append.log"]
        self.assertTrue(content.startswith("PREVIOUS_PROCESS\n"))
        self.assertIn("BEFORE_BAD_CONFIG", content)
        self.assertIn("AFTER_BAD_CONFIG", content)
        self.assertEqual(len(content.splitlines()), 3)

    def test_output_override_and_default_can_be_reset(self) -> None:
        result, files = self.run_fixture(r'''
local log = require "ws.log"
return {init=function()
    assert(log.set_format("{sys.name}|{fields}"))
    assert(log.set_output(nil,{type="file",filename="logs/reset.log",interval="none",max_bytes=0}))
    assert(log.set_output("audit",{type="console",stream="stdout"}))
    assert(log.info("audit","value","NAMED_OVERRIDE"))
    assert(log.set_output("audit",nil))
    assert(log.info("audit","value","INHERITED_DEFAULT"))
    assert(log.set_output("",nil))
    assert(log.info("audit","value","RESET_TO_STDERR"))
    print("LOG_OK")
end}
''')
        self.assert_success(result)
        self.assertIn("NAMED_OVERRIDE", result.stdout)
        self.assertNotIn("INHERITED_DEFAULT", result.stdout)
        self.assertIn("INHERITED_DEFAULT", files["logs/reset.log"])
        self.assertNotIn("NAMED_OVERRIDE", files["logs/reset.log"])
        self.assertIn("RESET_TO_STDERR", result.stderr)
        self.assertNotIn("RESET_TO_STDERR", files["logs/reset.log"])

    def test_size_rotation_retention_and_oversized_record(self) -> None:
        result, files = self.run_fixture(r'''
local log = require "ws.log"
return {init=function()
    assert(log.set_format("{fields}"))
    assert(log.set_output(nil,{type="file",filename="logs/size.log",max_bytes=1,interval="none",max_files=2}))
    for i=1,5 do assert(log.info(nil,"value","ENTRY_"..i)) end
    print("LOG_OK")
end}
''')
        self.assert_success(result)
        self.assertEqual(set(files), {"logs/size.log", "logs/size.log.1", "logs/size.log.2"})
        self.assertIn("ENTRY_5", files["logs/size.log"])
        self.assertIn("ENTRY_4", files["logs/size.log.1"])
        self.assertIn("ENTRY_3", files["logs/size.log.2"])
        self.assertTrue(all(len(text.splitlines()) == 1 for text in files.values()))
        self.assertTrue(all("ENTRY_1" not in text and "ENTRY_2" not in text for text in files.values()))

    def test_size_boundary_is_checked_before_write(self) -> None:
        result, files = self.run_fixture(r'''
local log = require "ws.log"
return {init=function()
    assert(log.set_format("1234567"))
    assert(log.set_output(nil,{type="file",filename="logs/exact.log",max_bytes=16,interval="none",max_files=1}))
    for _=1,3 do assert(log.info(nil)) end
    print("LOG_OK")
end}
''')
        self.assert_success(result)
        self.assertEqual(files["logs/exact.log"], "1234567\n")
        self.assertEqual(files["logs/exact.log.1"], "1234567\n1234567\n")

    def test_lowered_retention_removes_previous_excess_archives(self) -> None:
        result, files = self.run_fixture(r'''
local log = require "ws.log"
return {init=function()
    assert(log.set_format("{fields}"))
    assert(log.set_output(nil,{type="file",filename="logs/reconfigure.log",max_bytes=1,interval="none",max_files=4}))
    for i=1,3 do assert(log.info(nil,"value","INITIAL_"..i)) end
    assert(log.set_output(nil,{type="file",filename="logs/reconfigure.log",max_bytes=1,interval="none",max_files=1}))
    assert(log.info(nil,"value","AFTER_LOWER_LIMIT"))
    print("LOG_OK")
end}
''')
        self.assert_success(result)
        self.assertEqual(set(files), {"logs/reconfigure.log", "logs/reconfigure.log.1"})
        self.assertIn("AFTER_LOWER_LIMIT", files["logs/reconfigure.log"])
        self.assertIn("INITIAL_3", files["logs/reconfigure.log.1"])

    def test_zero_retention_removes_old_current_without_archives(self) -> None:
        result, files = self.run_fixture(r'''
local log = require "ws.log"
return {init=function()
    assert(log.set_format("{fields}"))
    assert(log.set_output(nil,{type="file",filename="logs/no-history.log",max_bytes=1,interval="none",max_files=0}))
    assert(log.info(nil,"value","EXPIRED"))
    assert(log.info(nil,"value","CURRENT"))
    print("LOG_OK")
end}
''')
        self.assert_success(result)
        self.assertEqual(set(files), {"logs/no-history.log"})
        self.assertIn("CURRENT", files["logs/no-history.log"])
        self.assertNotIn("EXPIRED", files["logs/no-history.log"])

    def test_file_and_independent_console_receive_one_record_each(self) -> None:
        result, files = self.run_fixture(r"""
local log=require 'ws.log'
return {init=function()
 log.configure({format='{fields}',output={type='file',filename='logs/dual.log',interval='none'},console={enabled=true,stream='stderr'}})
 assert(log.info(nil,'message','DUAL_RECORD'))
 local c=log.get_config();assert(c.console.enabled and c.console.stream=='stderr')
 log.configure({names={audit={output={type='file',filename='logs/audit-dual.log',interval='none'}}}})
 assert(log.info('audit','message','AUDIT_DUAL'))
 assert(log.status().emitted==2)
 log.configure({console={enabled=false}})
 assert(log.info(nil,'message','FILE_ONLY'))
 assert(log.get_config().console.stream=='stderr')
 print('LOG_OK')
end}
""")
        self.assert_success(result)
        self.assertEqual(files['logs/dual.log'].count('DUAL_RECORD'),1)
        self.assertEqual(result.stderr.count('DUAL_RECORD'),1)
        self.assertEqual(result.stderr.count('AUDIT_DUAL'),1)
        self.assertEqual(files['logs/audit-dual.log'].count('AUDIT_DUAL'),1)
        self.assertIn('FILE_ONLY',files['logs/dual.log'])
        self.assertNotIn('FILE_ONLY',result.stderr)

    def test_console_targets_are_deduplicated_and_filters_are_shared(self) -> None:
        result, _ = self.run_fixture(r"""
local log=require 'ws.log'
return {init=function()
 log.configure({format='{fields}',console={enabled=true,stream='stderr'}})
 assert(log.info(nil,'message','ONCE_STDERR'))
 log.configure({console={stream='stdout'}})
 assert(log.info(nil,'message','BOTH_STREAMS'))
 log.set_level('error');assert(not log.info(nil,'message','FILTERED'))
 log.set_level('info');local id=log.mute({},1000)
 assert(not log.info(nil,'message','MUTED'));log.unmute(id)
 local before=log.get_config().config_version
 for _,bad in ipairs({{enabled='true'},{stream='file'},{unknown=true}}) do
  assert(not pcall(log.configure,{console=bad}))
 end
 assert(log.get_config().config_version==before)
 log.reset();assert(not log.get_config().console.enabled)
 print('LOG_OK')
end}
""")
        self.assert_success(result)
        self.assertEqual(result.stderr.count('ONCE_STDERR'),1)
        self.assertEqual(result.stderr.count('BOTH_STREAMS'),1)
        self.assertEqual(result.stdout.count('BOTH_STREAMS'),1)
        self.assertNotIn('FILTERED',result.stderr+result.stdout)
        self.assertNotIn('MUTED',result.stderr+result.stdout)

    def test_broken_console_does_not_drop_file_record_or_replay_summary(self) -> None:
        result, files = self.run_fixture(r"""
local log=require 'ws.log'
return {init=function()
 log.configure({format='{fields}',output={type='file',filename='logs/partial.log',interval='none'},
  console={enabled=true,stream='stdout'},
  rate_limit={enabled=true,rate=1,burst=1,summary_interval_ms=3600000}})
 for i=1,10 do
  local ok,err=log.info(nil,'message','FILE_SURVIVES')
  if i==1 then assert(ok==nil and err:find('LOG_IO',1,true)) else assert(ok==false) end
 end
 assert(not log.flush());assert(not log.flush())
 assert(log.status().io_errors>=3)
end}
""",closed_stdout=True)
        self.assertEqual(result.returncode,0,result.stderr)
        self.assertEqual(files['logs/partial.log'].count('FILE_SURVIVES'),1)
        self.assertEqual(files['logs/partial.log'].count('ws.log suppressed=9'),1)

    def test_file_failure_still_delivers_to_console(self) -> None:
        result, files = self.run_fixture(r"""
local log=require 'ws.log'
return {init=function()
 log.configure({format='{fields}',output={type='file',filename='logs/failed-primary.log',max_bytes=1,max_files=1,interval='none'},
  console={enabled=true,stream='stderr'}})
 local ok,err=log.info(nil,'message','CONSOLE_SURVIVES')
 assert(ok==nil and err:find('LOG_IO',1,true))
 print('LOG_OK')
end}
""",files={'logs/failed-primary.log':'KEEP_OLD\n'},blocked_archives=('logs/failed-primary.log.1',))
        self.assert_success(result)
        self.assertEqual(result.stderr.count('CONSOLE_SURVIVES'),1)
        self.assertEqual(files['logs/failed-primary.log'],'KEEP_OLD\n')

    def test_rate_summary_is_sent_to_file_and_console(self) -> None:
        result, files = self.run_fixture(r"""
local log=require 'ws.log'
return {init=function()
 log.configure({format='{fields}',output={type='file',filename='logs/summary-dual.log',interval='none'},
  console={enabled=true,stream='stderr'},rate_limit={enabled=true,rate=1,burst=1,summary_interval_ms=3600000}})
 for i=1,10 do log.info(nil,'message','ONLY_FIRST') end
 assert(log.flush());assert(log.status().emitted==1 and log.status().summaries==1)
 print('LOG_OK')
end}
""")
        self.assert_success(result)
        self.assertEqual(files['logs/summary-dual.log'].count('ONLY_FIRST'),1)
        self.assertEqual(result.stderr.count('ONLY_FIRST'),1)
        self.assertEqual(files['logs/summary-dual.log'].count('ws.log suppressed=9'),1)
        self.assertEqual(result.stderr.count('ws.log suppressed=9'),1)

    def test_file_output_creates_nested_directories(self) -> None:
        result, files = self.run_fixture(r"""
local log=require 'ws.log'
return {init=function()
 log.set_format('{fields}')
 log.set_output(nil,{type='file',filename='logs/new/nested/service.log',max_bytes=0,interval='none'})
 assert(log.info(nil,'value','CREATED'));print('LOG_OK')
end}
""")
        self.assert_success(result)
        self.assertIn('CREATED',files['logs/new/nested/service.log'])

    def test_rejected_configuration_does_not_create_directories(self) -> None:
        result, _ = self.run_fixture(r"""
local log=require 'ws.log'
return {init=function()
 local before=log.get_config().config_version
 assert(not pcall(log.configure,{output={type='file',filename='logs/not-created/deep/app.log'},level='invalid'}))
 assert(log.get_config().config_version==before)
 assert(not os.rename('logs/not-created','logs/unexpected-created'))
 print('LOG_OK')
end}
""")
        self.assert_success(result)

    def test_archive_age_cleanup_is_scoped_and_runs_without_rotation(self) -> None:
        result, files = self.run_fixture(r"""
local log=require 'ws.log'
return {init=function()
 log.set_format('{fields}')
 log.set_output(nil,{type='file',filename='logs/age.log',interval='none',max_bytes=0,max_files=10,max_age_days=1})
 assert(log.get_config().output.max_age_days==1)
 assert(log.info(nil,'value','CURRENT'));print('LOG_OK')
end}
""",files={'logs/age.log.1':'OLD','logs/age.log.2':'RECENT','logs/age.log.11':'EXCESS','logs/age.log.notes':'KEEP_NOTES','logs/other.log.1':'KEEP_OTHER'},
            old_files=('logs/age.log.1','logs/age.log.notes','logs/other.log.1'))
        self.assert_success(result)
        self.assertNotIn('logs/age.log.1',files)
        self.assertNotIn('logs/age.log.11',files)
        self.assertEqual(files['logs/age.log.2'],'RECENT')
        self.assertEqual(files['logs/age.log.notes'],'KEEP_NOTES')
        self.assertEqual(files['logs/other.log.1'],'KEEP_OTHER')
        self.assertIn('CURRENT',files['logs/age.log'])

    def test_expired_current_file_is_removed_after_calendar_rotation(self) -> None:
        result, files = self.run_fixture(r"""
local log=require 'ws.log'
return {init=function()
 log.set_format('{fields}')
 log.set_output(nil,{type='file',filename='logs/expired.log',interval='day',max_bytes=0,max_files=5,max_age_days=1})
 assert(log.info(nil,'value','CURRENT'));print('LOG_OK')
end}
""",files={'logs/expired.log':'EXPIRED'},old_files=('logs/expired.log',))
        self.assert_success(result)
        self.assertNotIn('logs/expired.log.1',files)
        self.assertIn('CURRENT',files['logs/expired.log'])

    def test_age_cleanup_is_disabled_by_default_and_validates_input(self) -> None:
        result, files = self.run_fixture(r"""
local log=require 'ws.log'
return {init=function()
 log.set_format('{fields}')
 log.set_output(nil,{type='file',filename='logs/retained.log',interval='none',max_bytes=0,max_files=5})
 assert(log.get_config().output.max_age_days==0)
 local before=log.get_config().config_version
 for _,value in ipairs({-1,36501,1.5,'7'}) do
  assert(not pcall(log.set_output,nil,{type='file',filename='logs/bad.log',max_age_days=value}))
 end
 assert(not pcall(log.set_output,nil,{type='console',max_age_days=1}))
 assert(log.get_config().config_version==before)
 assert(log.info(nil,'value','CURRENT'));print('LOG_OK')
end}
""",files={'logs/retained.log.1':'OLD'},old_files=('logs/retained.log.1',))
        self.assert_success(result)
        self.assertEqual(files['logs/retained.log.1'],'OLD')
        self.assertNotIn('logs/bad.log',files)

    def test_calendar_rotation_uses_existing_file_mtime(self) -> None:
        for interval in ("day", "hour"):
            with self.subTest(interval=interval):
                result, files = self.run_fixture(r'''
local log = require "ws.log"
return {init=function()
    assert(log.set_format("{fields}"))
    assert(log.set_output(nil,{type="file",filename="logs/calendar.log",max_bytes=0,interval="INTERVAL",max_files=2}))
    assert(log.info(nil,"value","CURRENT_PERIOD"))
    print("LOG_OK")
end}
'''.replace("INTERVAL", interval), files={"logs/calendar.log": "OLD_PERIOD\n"}, old_files=("logs/calendar.log",))
                self.assert_success(result)
                self.assertEqual(files["logs/calendar.log.1"], "OLD_PERIOD\n")
                self.assertIn("CURRENT_PERIOD", files["logs/calendar.log"])
                self.assertNotIn("OLD_PERIOD", files["logs/calendar.log"])

    def test_output_path_collisions_are_rejected(self) -> None:
        result, files = self.run_fixture(r'''
local log = require "ws.log"
return {init=function()
    assert(log.set_format("{fields}"))
    assert(log.set_output(nil,{type="file",filename="logs/unique.log",interval="none"}))
    assert(not pcall(log.set_output,"other",{type="file",filename="logs/unique.log"}))
    assert(not pcall(log.set_output,"other",{type="file",filename="logs/../logs/unique.log"}))
    assert(not pcall(log.set_output,"other",{type="file",filename="logs/unique.log.1"}))
    assert(log.info(nil,"value","ORIGINAL_ROUTE"))
    print("LOG_OK")
end}
''')
        self.assert_success(result)
        self.assertIn("ORIGINAL_ROUTE", files["logs/unique.log"])

    @unittest.skipUnless(hasattr(os, "mkfifo"), "FIFO paths require a POSIX filesystem")
    def test_nonregular_file_destination_is_rejected_without_blocking(self) -> None:
        result, _ = self.run_fixture(r'''
local log = require "ws.log"
return {init=function()
    local ok, err = pcall(log.set_output,nil,{type="file",filename="logs/pipe"})
    assert(not ok and type(err) == "string")
    assert(log.info(nil,"value","AFTER_FIFO_REJECTION"))
    print("LOG_OK")
end}
''', fifos=("logs/pipe",))
        self.assert_success(result)
        self.assertIn("AFTER_FIFO_REJECTION", result.stderr)

    def test_rotation_failure_reports_error_and_preserves_current_file(self) -> None:
        result, files = self.run_fixture(r'''
local log = require "ws.log"
return {init=function()
    assert(log.set_format("{fields}"))
    assert(log.set_output(nil,{type="file",filename="logs/failure.log",max_bytes=1,interval="none",max_files=1}))
    local ok, err = log.info(nil,"value","MUST_NOT_OVERWRITE")
    assert(ok == nil and type(err) == "string" and err:find("LOG_IO",1,true),tostring(err))
    assert(log.set_output(nil,{type="console",stream="stdout"}))
    assert(log.info(nil,"value","RECOVERED_ROUTE"))
    print("LOG_OK")
end}
''', files={"logs/failure.log": "KEEP_CURRENT\n"}, blocked_archives=("logs/failure.log.1",))
        self.assert_success(result)
        self.assertEqual(files["logs/failure.log"], "KEEP_CURRENT\n")
        self.assertIn("RECOVERED_ROUTE", result.stdout)
        self.assertEqual(files["logs/failure.log.1/keep"], "not a log archive")

    def test_closed_console_pipe_returns_io_error_without_terminating_runtime(self) -> None:
        result, _ = self.run_fixture(r'''
local log = require "ws.log"
local module = require "ws.module"
return {init=function()
    module.sleep(10)
    assert(log.set_output("broken",{type="console",stream="stdout"}))
    local ok, err = log.info("broken","value","CLOSED_PIPE")
    assert(ok == nil and type(err) == "string" and err:find("LOG_IO",1,true),tostring(err))
    -- The failed record may leave no pending stdio bytes. Either a successful
    -- flush or another explicit IO error is valid; neither may kill ws.
    ok, err = log.flush("broken")
    assert(ok == true or (ok == nil and type(err) == "string" and err:find("LOG_IO",1,true)))
    assert(log.info(nil,"value","PIPE_ERROR_CAUGHT"))
end}
''', closed_stdout=True)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("PIPE_ERROR_CAUGHT", result.stderr)


def main() -> int:
    global BINARY
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--binary", type=Path, default=BINARY)
    arguments = parser.parse_args()
    BINARY = arguments.binary.resolve()
    if not BINARY.is_file():
        parser.error(f"runtime binary does not exist: {BINARY}")
    suite = unittest.defaultTestLoader.loadTestsFromTestCase(LogScenarios)
    result = unittest.TextTestRunner(verbosity=2).run(suite)
    return 0 if result.wasSuccessful() else 1


if __name__ == "__main__":
    raise SystemExit(main())
