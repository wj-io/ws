#!/usr/bin/env python3
"""Black-box logging contracts, output routing, rolling files and failure recovery."""

from __future__ import annotations

import argparse
from pathlib import Path
import os
import subprocess
import tempfile
import time
import unittest


ROOT = Path(__file__).resolve().parents[1]
BINARY = ROOT / "build/bin/ws"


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
    ) -> tuple[subprocess.CompletedProcess[str], dict[str, str]]:
        with tempfile.TemporaryDirectory(prefix="ws-log-") as temporary:
            directory = Path(temporary)
            actual_sources = sources or {"app/main.lua": code}
            for relative, text in actual_sources.items():
                target = directory / "modules" / relative
                target.parent.mkdir(parents=True, exist_ok=True)
                target.write_text(text, encoding="utf-8")
                package = directory / "modules" / relative.split("/", 1)[0] / "package.lua"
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
            config = directory / "runtime.lua"
            config.write_text(
                'return {source_root="modules",modules={'
                + definitions
                + "},start={"
                + starts
                + "}}\n",
                encoding="utf-8",
            )
            result = subprocess.run(
                [str(BINARY), "--max-steps", "100000", str(config)],
                cwd=directory,
                capture_output=True,
                text=True,
                timeout=12,
                check=False,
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
local log = require "runtime.log"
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
local log = require "runtime.log"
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
local log = require "runtime.log"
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
        self.assertIn(r"\n", lines[0])
        self.assertIn(r"\r", lines[0])
        self.assertNotIn("\0", result.stderr)
        self.assertLessEqual(len(lines[1].encode("utf-8")), 16 * 1024)
        self.assertIn("trunc", lines[1].lower())

    def test_format_global_values_caller_location_and_configuration_validation(self) -> None:
        code = r'''
local log = require "runtime.log"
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

    def test_multiple_module_identity_and_ordinary_coroutine_identity(self) -> None:
        result, _ = self.run_fixture(r'''
local log = require "runtime.log"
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
local log = require "runtime.log"
local module = require "runtime.module"
return {init=function()
    _G.scope = "APP_SCOPE"
    assert(log.set_format("{sys.moduleid}|{global.scope}|{fields}"))
    assert(log.set_level("debug"))
    assert(log.debug(nil,"value","APP_VALUE"))
    module.call("other","lua","write")
    print("LOG_OK")
end}
''',
            "other/main.lua": r'''
local log = require "runtime.log"
return {dispatch=function()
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
local log = require "runtime.log"
local ok, err = pcall(log.info,nil,"forbidden",true)
assert(not ok and tostring(err):find("PREPARE_EFFECT_FORBIDDEN",1,true))
ok, err = pcall(log.set_level,"debug")
assert(not ok and tostring(err):find("PREPARE_EFFECT_FORBIDDEN",1,true))
return {init=function() print("LOG_OK") end}
''')
        self.assert_success(result)
        self.assertEqual(result.stderr, "")

    def test_logger_configuration_survives_module_vm_restart(self) -> None:
        result, files = self.run_fixture("", sources={
            "app/main.lua": r'''
local log = require "runtime.log"
local module = require "runtime.module"
return {init=function()
    assert(log.set_format("{sys.moduleid}|{sys.incarnation}|{fields}"))
    assert(log.set_level("debug"))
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
    assert(module.status("other").incarnation ~= original)
    module.call("other","lua","AFTER_RESTART")
    print("LOG_OK")
end}
''',
            "other/main.lua": r'''
local log = require "runtime.log"
return {dispatch=function(marker)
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
local log = require "runtime.log"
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
local log = require "runtime.log"
return {init=function()
    assert(log.set_format("{fields}"))
    assert(log.set_output(nil,{type="file",filename="logs/append.log",interval="none",max_bytes=0}))
    assert(log.info(nil,"value","BEFORE_BAD_CONFIG"))
    assert(not pcall(log.set_output,nil,{type="file",filename="missing/never.log"}))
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

    def test_size_rotation_retention_and_oversized_record(self) -> None:
        result, files = self.run_fixture(r'''
local log = require "runtime.log"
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
local log = require "runtime.log"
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
local log = require "runtime.log"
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
local log = require "runtime.log"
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

    def test_calendar_rotation_uses_existing_file_mtime(self) -> None:
        for interval in ("day", "hour"):
            with self.subTest(interval=interval):
                result, files = self.run_fixture(r'''
local log = require "runtime.log"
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
local log = require "runtime.log"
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

    def test_rotation_failure_reports_error_and_preserves_current_file(self) -> None:
        result, files = self.run_fixture(r'''
local log = require "runtime.log"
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
