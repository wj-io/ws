#!/usr/bin/env python3
"""Compile and execute the WS terminal parser without opening any sockets."""
from build_paths import default_binary
import argparse
import json
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
BINARY = default_binary()


class TelnetParserTests(unittest.TestCase):
    def test_help_overview_details_permissions_and_no_command_side_effects(self):
        source = r'''
local commands = require("commands")
local admin = require("ws.admin")
local type P = require("types")

local options: P.Options = {host="127.0.0.1",port=0,max_clients=1,idle_timeout_ms=1000,
   write_timeout_ms=1000,max_line_bytes=2048,max_output_bytes=8192,token="HELP_TOKEN_MUST_NOT_APPEAR"}
local session: P.Session = {authenticated=true,auth_failures=0,multiline_lines={},multiline_bytes=0}
local locked: P.Session = {authenticated=false,auth_failures=0,multiline_lines={},multiline_bytes=0}

local function text(line: string, current: P.Session): string
   local result, closed = commands.handle(current,line,options)
   assert(not closed)
   assert(not result:find("HELP_TOKEN_MUST_NOT_APPEAR",1,true))
   return result
end

local function contains(value: string, expected: string)
   assert(value:find(expected,1,true),expected .. " missing from " .. value)
end

local function init()
   local before = admin.stats_status()
   local overview = text("help",session)
   local names: {string} = {"help","auth","quit","list","status","stats","memory","cpu","log","load","start","stop","restart","exec","execfile"}
   for _, name in ipairs(names) do
      contains(overview,"  " .. name)
      local details = text("help " .. name,session)
      contains(details,"示例")
      contains(details,"权限")
      contains(details,name)
   end
   contains(text("help help",locked),"help [COMMAND]")
   contains(text("help auth",locked),"3 次")
   contains(text("help quit",locked),"不停止进程")
   local public_overview = text("help",locked)
   assert(not public_overview:find("  restart",1,true))
   contains(public_overview,"AUTH_REQUIRED")
   contains(text("help restart",locked),"AUTH_REQUIRED")
   contains(text("help no_such_command",session),"unknown help topic: no_such_command")
   contains(text("help no_such_command",locked),"unknown help topic")
   local valid, problem = pcall(commands.handle,session,"help cpu extra",options)
   assert(not valid and tostring(problem):find("help [COMMAND]",1,true))
   contains(text('help "cpu"',session),"默认 1000 毫秒")
   local logs = text("help log",session)
   for _, command in ipairs({"status","config","level","enable","configure","mute","unmute","mutes","reset","reload","config_status","flush"}) do
      contains(logs,"log " .. command)
   end
   local execution = text("help exec",session)
   contains(execution,".end");contains(execution,".abort");contains(execution,"64 KiB")
   contains(execution,"max_output_bytes=8192");contains(execution,"max_line_bytes=2048")
   contains(text("help restart",session),"只表示接纳")
   contains(text("help stop",session),"不代表已排空或关闭")
   assert(session.authenticated and not locked.authenticated and locked.auth_failures == 0)
   assert(session.multiline_target == nil and #session.multiline_lines == 0)
   local after = admin.stats_status()
   assert(before.enabled == after.enabled and before.generation == after.generation)
   print("TELNET_HELP_OK")
end

return {init=init}
'''
        with tempfile.TemporaryDirectory(prefix="ws-telnet-help-") as temporary:
            root = Path(temporary)
            project = root / "source"
            project.mkdir()
            for name in ("commands.ws", "types.wd"):
                shutil.copyfile(ROOT / "modules/ws/telnet_debug" / name, project / name)
            (project / "package.wd").write_text('return {module="help"}\n')
            (project / "main.ws").write_text(source)
            built = root / "built"
            compiled = subprocess.run([str(BINARY), "build", "--project", str(project), "--out", str(built), "main.ws"],
                                      text=True, capture_output=True, timeout=20)
            self.assertEqual(compiled.returncode, 0, compiled.stdout + compiled.stderr)
            configuration = root / "runtime.lua"
            configuration.write_text('return {source_root=' + json.dumps(str(built / "current")) +
                                     ',admin_modules={"help"},modules={help={entry_script="main.ws"}},start={{name="help"}}}\n')
            completed = subprocess.run([str(BINARY), str(configuration)], cwd=root,
                                       text=True, capture_output=True, timeout=15)
            self.assertEqual(completed.returncode, 0, completed.stdout + completed.stderr)
            self.assertIn("TELNET_HELP_OK", completed.stdout)

    def test_incremental_nvt_limits_editing_and_output(self):
        source = r'''
local parser = require("terminal")
local function line(text: string): string
   local state = parser.new()
   local result, problem = parser.feed(state, text, 100)
   assert(problem == nil and #result == 1)
   return result[1].value
end
assert(line("one\r\n") == "one")
assert(line("one\n") == "one")
assert(line("one\r") == "one")
assert(line("one\r\0") == "one")
assert(line("ab" .. string.char(8) .. "c\n") == "ac")
assert(line("ab" .. string.char(127) .. "c\n") == "ac")
assert(line("ab" .. string.char(21) .. "c\n") == "c")
assert(line("中😀" .. string.char(8) .. "x\n") == "中x")
local state = parser.new()
local first = parser.feed(state, "one\r", 100)
assert(#first == 1 and first[1].kind == "line" and first[1].value == "one")
local next_events = parser.feed(state, "\ntwo\r\0", 100)
assert(#next_events == 1 and next_events[1].value == "two")
assert(state.line == "")
local last = parser.feed(state, "three\r", 100)
assert(#last == 1 and last[1].value == "three")
assert(#parser.feed(state, "\0", 100) == 0)
assert(#parser.feed(state, "four\r", 100) == 1)
assert(#parser.feed(state, "\n", 100) == 0)
-- History is bounded, connection-local and excludes authentication/scripts.
local h=parser.new()
h.history_enabled=true
for index=1,105 do parser.feed(h,"status item" .. tostring(index) .. "\n",100) end
assert(#h.history==100 and h.history[1]=="status item6")
parser.feed(h,"draft",100)
parser.feed(h,string.char(27).."[",100)
parser.feed(h,"A",100)
assert(h.line=="status item105")
parser.feed(h,string.char(27).."OB",100)
assert(h.line=="draft")
parser.feed(h,string.char(21).."auth SECRET\n",100)
parser.feed(h,"exec app\nSECRET_SOURCE\n.end\n",100)
assert(h.history[#h.history]=="status item105")
assert(h.history_bytes<=65536)
local untouched=parser.new()
parser.feed(untouched,string.char(27).."[A",100)
assert(untouched.line=="" and #untouched.history==0)
local iac = string.char(255)
state = parser.new()
assert(#parser.feed(state, iac, 100) == 0)
assert(#parser.feed(state, string.char(253), 100) == 0)
local refused = parser.feed(state, string.char(42), 100)
assert(#refused == 1 and refused[1].kind == "reply" and refused[1].value == string.char(255, 252, 42))
refused = parser.feed(state, string.char(255, 251, 43), 100)
assert(#refused == 1 and refused[1].value == string.char(255, 254, 43))
assert(#parser.feed(state, string.char(255, 252, 43, 255, 254, 42), 100) == 0)
local literal = parser.feed(state, iac .. iac .. "\n", 100)
assert(#literal == 1 and literal[1].value == iac)
for split = 0, 7 do
   state = parser.new()
   local input = string.char(255, 250, 24, 1, 255, 240) .. "x\n"
   local a = parser.feed(state, input:sub(1, split), 100)
   local b = parser.feed(state, input:sub(split + 1), 100)
   assert(#a + #b == 1)
   assert(state.line == "" and state.state == 0)
end
state = parser.new()
local _, too_long = parser.feed(state, "12345", 4)
assert(too_long == "LINE_LIMIT")
state = parser.new()
local _, too_much = parser.feed(state, string.char(255, 250) .. string.rep("x", 1025), 100)
assert(too_much == "SUBNEGOTIATION_LIMIT")
local encoded, clipped = parser.encode("a\nb\r\nc\r" .. iac .. string.char(27) .. "[31m", 100)
assert(not clipped)
assert(encoded == "a\r\nb\r\nc\r\0" .. iac .. iac .. "\\x1b[31m")
encoded, clipped = parser.encode("abc" .. iac, 4)
assert(clipped and encoded == "abc")
encoded, clipped = parser.encode(string.rep("x", 10000), 1024)
assert(clipped and #encoded == 1024)
encoded, clipped = parser.encode("a😀b", 3)
assert(clipped and encoded == "a")
print("TELNET_PARSER_OK")
'''
        with tempfile.TemporaryDirectory(prefix="ws-telnet-parser-") as temporary:
            project = Path(temporary)
            for name in ("terminal.ws", "types.wd"):
                shutil.copyfile(ROOT / "modules/ws/telnet_debug" / name, project / name)
            (project / "package.wd").write_text('return {module="parser"}\n')
            (project / "main.ws").write_text(source)
            completed = subprocess.run([str(BINARY), "run", "--project", str(project), str(project / "main.ws")],
                                       text=True, capture_output=True, timeout=15)
            self.assertEqual(completed.returncode, 0, completed.stdout + completed.stderr)
            self.assertIn("TELNET_PARSER_OK", completed.stdout)


if __name__ == "__main__":
    arguments = argparse.ArgumentParser()
    arguments.add_argument("--binary", type=Path, default=BINARY)
    options, remaining = arguments.parse_known_args()
    BINARY = options.binary.resolve()
    unittest.main(argv=[__file__, *remaining])
