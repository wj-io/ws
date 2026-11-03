#!/usr/bin/env python3
"""Compile and execute the WS terminal parser without opening any sockets."""
from build_paths import default_binary
import argparse
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
BINARY = default_binary()


class TelnetParserTests(unittest.TestCase):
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
assert(line("ab" .. string.char(8) .. "c\n") == "ac")
assert(line("ab" .. string.char(127) .. "c\n") == "ac")
assert(line("ab" .. string.char(21) .. "c\n") == "c")
assert(line("中😀" .. string.char(8) .. "x\n") == "中x")
local state = parser.new()
local first = parser.feed(state, "one\r", 100)
assert(#first == 0)
local next_events = parser.feed(state, "\ntwo\r\0", 100)
assert(#next_events == 1 and next_events[1].value == "one")
assert(state.line == "two")
local last = parser.feed(state, "\n", 100)
assert(#last == 1 and last[1].value == "two")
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
