#!/usr/bin/env python3
"""Black-box tests for ws-owned Lua testing and optional report generation."""
from __future__ import annotations

from build_paths import default_binary
import argparse
import json
from pathlib import Path
import subprocess
import tempfile
import time
import unittest

ROOT = Path(__file__).resolve().parents[1]
BINARY = default_binary()


class TestingScenarios(unittest.TestCase):
    maxDiff = None

    def setUp(self) -> None:
        self.temporary = tempfile.TemporaryDirectory(prefix="ws-testing-")
        self.directory = Path(self.temporary.name)
        self.addCleanup(self.temporary.cleanup)
        for name in ("app", "db", "other", "config", "__ws_test_driver"):
            self.write(f"modules/{name}/package.wd", f'return {{module="{name}"}}\n')
            self.write(f"modules/{name}/main.lua", "return {}\n")
        self.write("modules/app/main.lua", 'error("PRODUCTION_ENTRY_MUST_NOT_RUN_IN_UNIT")\n')
        self.write("modules/app/repository.lua", "return {price=1}\n")
        self.write("modules/app/logic.lua", 'local repo=require "repository";return {price=repo.price}\n')
        self.write("modules/other/secret.lua", "return {secret=99}\n")
        self.write("modules/public/package.wd", "return {public=true}\n")
        self.write("modules/public/utils.lua", "return {steal=function() return require 'app.repository' end,\n"
                   "mock=function(t) return t:mock_import('app.repository',{}) end}\n")
        self.runtime()
        self.manifest()

    def write(self, relative: str, text: str) -> Path:
        path = self.directory / relative
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding="utf-8")
        return path

    def runtime(self, *, shared: str = "{}") -> None:
        modules = ",".join(f'{name}={{entry_script="{name}/main.lua"}}' for name in ("app", "db", "other", "config"))
        self.write("runtime.lua", 'return {source_root="modules",modules={' + modules +
                   '},shared=' + shared + ',start={{name="app"}}}\n')

    def manifest(self, entries: str = '{file="app/suite.test.lua",mode="unit"}', *, defaults: str = "") -> None:
        defaults = defaults or "timeout_ms=1000,boot_timeout_ms=1000,collect_timeout_ms=1000,cleanup_timeout_ms=600"
        self.write("ws.test.lua", 'return {runtime="runtime.lua",defaults={' + defaults + '},files={' + entries + '}}\n')

    def run_ws(self, *arguments: str, command: str = "test", timeout: float = 12) -> subprocess.CompletedProcess[str]:
        return subprocess.run([str(BINARY), command, "--config", "ws.test.lua", *arguments],
                              cwd=self.directory, capture_output=True, text=True, timeout=timeout, check=False)

    def assert_status(self, result: subprocess.CompletedProcess[str], status: int) -> str:
        output = result.stdout + result.stderr
        self.assertEqual(result.returncode, status, output)
        return output

    def report(self, *arguments: str, status: int = 0, command: str = "test") -> tuple[dict, str]:
        result = self.run_ws("--report-dir", "report", *arguments, command=command)
        output = self.assert_status(result, status)
        self.assertTrue((self.directory / "report/index.html").is_file(), output)
        return json.loads((self.directory / "report/summary.json").read_text()), output

    def test_unit_uses_real_owner_and_default_does_not_write_report(self) -> None:
        self.write("modules/app/suite.test.lua", r'''
local test=require "ws.test"
local module=require "ws.module"
return test.suite{name="owner",cases={test.case("private",function(t)
    t:eq(module.self(),"app")
    t:eq(require("repository").price,1)
    module.sleep(1)
    print("REAL_OWNER_OK")
end)}}
''')
        before = sorted(str(path.relative_to(self.directory)) for path in self.directory.rglob("*"))
        output = self.assert_status(self.run_ws(), 0)
        self.assertIn("REAL_OWNER_OK", output)
        self.assertIn("PASS", output)
        self.assertNotIn("PRODUCTION_ENTRY_MUST_NOT_RUN", output)
        self.assertEqual(before, sorted(str(path.relative_to(self.directory)) for path in self.directory.rglob("*")))
        self.assertFalse(list(self.directory.rglob("summary.json")))

    def test_ws_default_manifest_and_runtime_with_explicit_lua_priority_and_fallback(self) -> None:
        self.write("modules/app/suite.test.lua", 'local test=require "ws.test";return test.suite{name="defaults",cases={test.case("defaults",function(t)t:eq(1,1)end)}}\n')
        legacy_runtime = (self.directory / "runtime.lua").read_text()
        self.write("runtime.ws", "local marker: integer = 1\n" + legacy_runtime)
        self.write("runtime.lua", 'error("EXPLICIT_LEGACY_RUNTIME_SELECTED")\n')
        implicit = 'return {files={{file="app/suite.test.lua",mode="unit"}}}\n'
        self.write("ws.tests.ws", "local marker: string = 'ws'\n" + implicit)
        result = subprocess.run([str(BINARY), "test"], cwd=self.directory, capture_output=True, text=True, timeout=12)
        self.assertIn("1 passed", self.assert_status(result, 0))
        self.assertIn("EXPLICIT_LEGACY_RUNTIME_SELECTED", self.assert_status(self.run_ws(), 2))
        (self.directory / "ws.tests.ws").unlink()
        (self.directory / "runtime.ws").unlink()
        self.write("runtime.lua", legacy_runtime)
        self.write("ws.test.lua", implicit)
        result = subprocess.run([str(BINARY), "test"], cwd=self.directory, capture_output=True, text=True, timeout=12)
        self.assertIn("1 passed", self.assert_status(result, 0))

    def test_list_and_filter_do_not_run_other_cases(self) -> None:
        self.write("modules/app/suite.test.lua", '''local test=require "ws.test"
return test.suite{name="selection",cases={
 test.case("one",function() print("RAN_ONE") end),
 test.case("two",function() error("RAN_TWO") end)}}\n''')
        output = self.assert_status(self.run_ws("--list"), 0)
        self.assertIn("app/suite.test.lua::one", output)
        self.assertNotIn("RAN_ONE", output)
        self.assert_status(self.run_ws("--filter", "*::one"), 0)
        self.assert_status(self.run_ws("--filter", "*::does-not-exist"), 2)

    def test_mock_keeps_identity_and_preserves_private_permissions(self) -> None:
        self.write("modules/app/suite.test.lua", r'''
local test=require "ws.test"
return test.suite{name="imports",before_each=function(t)
    local replacement={price=12}
    t:mock_import("repository",replacement)
    t:raises(function() t:mock_import("app.repository",{}) end,"TEST_IMPORT_CONFLICT")
    t.subject=require "logic"
    t:eq(require("repository"),replacement)
end,cases={test.case("boundaries",function(t)
    t:eq(t.subject.price,12)
    t:raises(function() require "other.secret" end,"IMPORT_NOT_ALLOWED")
    t:raises(function() require("public.utils").steal() end,"IMPORT_NOT_ALLOWED")
    t:raises(function() require("public.utils").mock(t) end,"IMPORT_NOT_ALLOWED")
end)}}
''')
        self.assert_status(self.run_ws(), 0)

    def test_mock_rejects_already_loaded_source_during_setup(self) -> None:
        self.write("modules/app/suite.test.lua", r'''
local test=require "ws.test"
return test.suite{name="late import",before_each=function(t)
    require "repository"
    t:raises(function() t:mock_import("repository",{}) end,"TEST_IMPORT_ALREADY_LOADED")
end,cases={test.case("loaded",function(t) t:eq(require("repository").price,1) end)}}
''')
        self.assert_status(self.run_ws(), 0)

    def test_swallowed_assertion_stays_failed_and_expected_error_passes(self) -> None:
        self.write("modules/app/suite.test.lua", r'''
local test=require "ws.test"
return test.suite{name="assertions",cases={
 test.case("sticky",function(t) pcall(function() t:eq(1,2) end);print("AFTER_CAUGHT_ASSERT") end),
 test.case("expected",function(t) t:raises(function() error("business failure") end,"business failure") end),
 test.case("raises cannot hide assert",function(t) pcall(function() t:raises(function() t:eq(1,2) end) end) end)}}
''')
        report, output = self.report(status=1)
        self.assertIn("AFTER_CAUGHT_ASSERT", output)
        states = {item["id"].split("::")[-1]: item["status"] for item in report["results"]}
        self.assertEqual(states["expected"], "PASS")
        self.assertNotEqual(states["sticky"], "PASS")
        self.assertNotEqual(states["raises cannot hide assert"], "PASS")

    def test_before_failure_runs_after_and_all_defer_in_reverse_order(self) -> None:
        self.write("modules/app/suite.test.lua", r'''
local test=require "ws.test"
return test.suite{name="cleanup",before_each=function(t)
 t:defer(function() print("DEFER_FIRST") end)
 t:defer(function() print("DEFER_SECOND");error("defer failure") end)
 error("setup failure")
end,after_each=function() print("AFTER_SETUP_FAILURE") end,
cases={test.case("setup fails",function() print("BODY_MUST_NOT_RUN") end)}}
''')
        output = self.assert_status(self.run_ws(), 1)
        self.assertNotIn("BODY_MUST_NOT_RUN", output)
        self.assertLess(output.index("AFTER_SETUP_FAILURE"), output.index("DEFER_SECOND"))
        self.assertLess(output.index("DEFER_SECOND"), output.index("DEFER_FIRST"))
        self.assertIn("setup failure", output)
        self.assertIn("defer failure", output)

    def test_raw_comparison_and_rendering_do_not_call_metamethods(self) -> None:
        self.write("modules/app/suite.test.lua", r'''
local test=require "ws.test"
local effects=0
local mt={__eq=function() effects=effects+1;return true end,
 __tostring=function() effects=effects+1;error("METAMETHOD_MUST_NOT_RUN") end}
return test.suite{name="raw",after_each=function(t) t:eq(effects,0) end,
 cases={test.case("raw eq",function(t) t:eq(setmetatable({},mt),setmetatable({},mt)) end),
 test.case("raw deep",function(t) t:deep_eq(setmetatable({x=1},mt),setmetatable({x=1},mt)) end)}}
''')
        report, output = self.report(status=1)
        self.assertNotIn("METAMETHOD_MUST_NOT_RUN", output)
        states = {item["id"].split("::")[-1]: item["status"] for item in report["results"]}
        self.assertEqual(states["raw eq"], "FAIL")
        self.assertEqual(states["raw deep"], "PASS")

    def test_skip_is_reported_without_overriding_earlier_failure(self) -> None:
        self.write("modules/app/suite.test.lua", r'''
local test=require "ws.test"
return test.suite{name="skip",cases={
 test.case("static",function() error("STATIC_SKIP_BODY") end,{skip="disabled"}),
 test.case("dynamic",function(t) t:skip("not needed") end),
 test.case("failed then skipped",function(t) pcall(function() t:fail("already failed") end);t:skip("cannot hide") end)}}
''')
        report, output = self.report(status=1)
        self.assertNotIn("STATIC_SKIP_BODY", output)
        states = {item["id"].split("::")[-1]: item["status"] for item in report["results"]}
        self.assertEqual(states["static"], "SKIP")
        self.assertEqual(states["dynamic"], "SKIP")
        self.assertNotEqual(states["failed then skipped"], "SKIP")

    def test_cpu_timeout_does_not_prevent_next_case(self) -> None:
        self.write("modules/app/suite.test.lua", r'''
local test=require "ws.test"
return test.suite{name="timeout",cases={
 test.case("loop",function() while true do end end,{timeout_ms=80}),
 test.case("next",function(t) t:eq(1,1);print("NEXT_CASE_RAN") end)}}
''')
        started = time.monotonic()
        report, output = self.report(status=1)
        self.assertLess(time.monotonic()-started, 5)
        self.assertIn("NEXT_CASE_RAN", output)
        self.assertEqual(report["results"][0]["status"], "TIMEOUT")
        self.assertEqual(report["results"][1]["status"], "PASS")

    def test_collection_loop_is_bounded(self) -> None:
        self.manifest(defaults="timeout_ms=100,boot_timeout_ms=1000,collect_timeout_ms=80,cleanup_timeout_ms=300")
        self.write("modules/app/suite.test.lua", "while true do end\n")
        started = time.monotonic()
        output = self.assert_status(self.run_ws(), 1)
        self.assertLess(time.monotonic()-started, 5)
        self.assertIn("TIMEOUT", output)

    def test_manifest_and_runtime_lua_are_also_under_watchdog(self) -> None:
        for filename in ("ws.test.lua", "runtime.lua"):
            with self.subTest(filename=filename):
                self.runtime()
                self.manifest()
                self.write(filename, "while true do end\n")
                started = time.monotonic()
                result = self.run_ws(timeout=9)
                self.assertIn(result.returncode, (1, 2), result.stdout+result.stderr)
                self.assertLess(time.monotonic()-started, 8)
                self.assertIn("TIMEOUT", result.stdout+result.stderr)

    def test_background_error_and_task_leak_are_failures(self) -> None:
        self.write("modules/app/suite.test.lua", r'''
local test=require "ws.test"
local module=require "ws.module"
return test.suite{name="background",cases={
 test.case("child error",function()
    module.spawn_child(function() error("BACKGROUND_FAILURE") end);module.sleep(1)
 end),
 test.case("child leak",function()
    module.spawn_child(function() while true do module.sleep(10) end end)
 end)}}
''')
        report, output = self.report(status=1)
        self.assertIn("BACKGROUND_FAILURE", output)
        self.assertNotEqual(report["results"][0]["status"], "PASS")
        self.assertEqual(report["results"][1]["status"], "LEAK")

    def test_case_processes_reset_globals_and_logger(self) -> None:
        self.write("modules/app/suite.test.lua", r'''
local test=require "ws.test"
local log=require "ws.log"
return test.suite{name="isolation",cases={
 test.case("change",function() _G.case_value=123;log.set_level("error") end),
 test.case("clean",function(t) t:eq(rawget(_G,"case_value"),nil);t:truthy(log.is_enabled("","info")) end)}}
''')
        self.assert_status(self.run_ws(), 0)

    def test_integration_starts_fixture_in_order_and_uses_real_rpc(self) -> None:
        self.write("modules/db/main.lua", '''local module=require "ws.module"
return {init=function() module.sleep(1) end,dispatch=function(cmd)
 if cmd=="error" then error("expected db failure") end;return 17 end}\n''')
        self.write("modules/app/main.lua", '''local module=require "ws.module"
return {init=function() assert(module.call("db","lua","value")==17) end,
 dispatch=function(cmd) return module.call("db","lua",cmd)+1 end}\n''')
        self.write("modules/__ws_test_driver/suite.test.lua", r'''
local test=require "ws.test"
local module=require "ws.module"
return test.suite{name="RPC",cases={test.case("real rpc",function(t)
 t:eq(module.call_timeout(100,"app","lua","value"),18)
 t:raises(function() module.call("app","lua","error") end,"HANDLER_ERROR")
end)}}
''')
        self.manifest('{file="__ws_test_driver/suite.test.lua",mode="integration",start={{name="db"},{name="app"}}}')
        self.assert_status(self.run_ws(), 0)

    def test_optional_report_escapes_error_and_print_cannot_fake_result(self) -> None:
        self.write("modules/app/suite.test.lua", r'''
local test=require "ws.test"
return test.suite{name="HTML",cases={test.case("unsafe <script>",function(t)
 print("PASS fake-result");t:fail("<script>alert('bad')</script>")
end)}}
''')
        report, _ = self.report(status=1)
        self.assertEqual(report["schema_version"], 1)
        self.assertEqual(report["results"][0]["status"], "FAIL")
        html = (self.directory / "report/index.html").read_text()
        self.assertNotIn("<script>alert('bad')</script>", html)
        self.assertNotIn("https://cdn", html)

    def test_conf_fixture_write_reload_and_old_snapshot(self) -> None:
        self.runtime(shared='{app_config={publisher="config"}}')
        self.write("testdata/app.yaml", "limit: 10\n")
        self.write("modules/config/main.lua", r'''
local conf=require "ws.conf"
return {init=function()
 local defaults={limit=1}
 local ok,err,file=conf.load("app.yaml",defaults)
 assert(ok,err);assert(file:publish("app_config"));assert(file:watch({interval_ms=10}))
end}
''')
        self.write("modules/__ws_test_driver/suite.test.lua", r'''
local test=require "ws.test"
local shared=require "ws.shared"
return test.suite{name="reload",cases={test.case("watch",function(t)
 local live=shared.open("app_config");local old=live:snapshot()
 t:defer(function() old:close() end)
 t:eq(old:get("limit"),10)
 t:write_file("app.yaml","limit: 20\n")
 t:eventually(function() return live:get("limit")==20 end,{timeout_ms=300})
 t:eq(old:get("limit"),10)
 t:raises(function() t:write_file("../escape.yaml","bad") end)
end)}}
''')
        self.manifest('{file="__ws_test_driver/suite.test.lua",mode="integration",start={{name="config"}},'
                      'files={{from="testdata/app.yaml",to="app.yaml"}}}')
        self.assert_status(self.run_ws(), 0)
        self.assertEqual((self.directory / "testdata/app.yaml").read_text(), "limit: 10\n")
        self.assertFalse((self.directory / "escape.yaml").exists())

    def test_benchmark_repeats_and_default_has_no_report(self) -> None:
        self.write("modules/app/suite.test.lua", r'''
local test=require "ws.test"
return test.suite{name="benchmark",before_each=function(t) t.subject=require "repository";print("BENCH_SETUP") end,
benchmarks={test.bench("micro",function(t) return t.subject.price end,
 {warmup_ms=0,measure_ms=10,repeats=2})}}
''')
        output = self.assert_status(self.run_ws(command="bench"), 0)
        self.assertEqual(output.count("BENCH_SETUP"), 2)
        self.assertFalse(list(self.directory.rglob("summary.json")))
        report, _ = self.report(command="bench")
        self.assertEqual(len(report["results"]), 2)
        for item in report["results"]:
            self.assertGreater(item["benchmark"]["operations"], 0)
            self.assertGreater(item["benchmark"]["ns_per_op"], 0)

    def test_micro_benchmark_rejects_async_side_effects(self) -> None:
        self.write("modules/app/suite.test.lua", r'''
local test=require "ws.test"
local module=require "ws.module"
return test.suite{name="bad benchmark",benchmarks={test.bench("spawn",function()
 module.spawn_child(function() print("BACKGROUND_MUST_NOT_START") end)
end,{warmup_ms=0,measure_ms=5,repeats=1})}}
''')
        output = self.assert_status(self.run_ws(command="bench"), 1)
        self.assertNotIn("BACKGROUND_MUST_NOT_START", output)

    def test_production_cannot_require_test_library(self) -> None:
        self.write("modules/ws/package.wd", "return {public=true}\n")
        self.write("modules/ws/test.lua", 'print("FORBIDDEN_LOCAL_TEST_LIBRARY_EXECUTED");return {}\n')
        self.write("modules/app/main.lua", 'local test=require "ws.test";return {}\n')
        result = subprocess.run([str(BINARY), "runtime.lua"], cwd=self.directory,
                                capture_output=True, text=True, timeout=8, check=False)
        output = self.assert_status(result, 1)
        self.assertIn("TEST_MODE_REQUIRED", output)
        self.assertNotIn("FORBIDDEN_LOCAL_TEST_LIBRARY_EXECUTED", result.stdout)

    def test_test_and_bench_commands_allow_test_suffix_and_test_library(self) -> None:
        self.write("modules/app/helper.test.lua", "return {value=42}\n")
        self.write("modules/app/pricing.test.lua", r'''
local test=require "ws.test"
local helper=require "helper.test"
return test.suite{name="test suffix",cases={test.case("unit",function(t)
 t:eq(helper.value,42);print("TEST_SUFFIX_ALLOWED")
end)},benchmarks={test.bench("micro",function() return helper.value end,
 {warmup_ms=0,measure_ms=1,repeats=1})}}
''')
        self.manifest('{file="app/pricing.test.lua",mode="unit"}')
        output = self.assert_status(self.run_ws(), 0)
        self.assertIn("TEST_SUFFIX_ALLOWED", output)
        self.assertIn("PASS", output)
        output = self.assert_status(self.run_ws(command="bench"), 0)
        self.assertIn("PASS", output)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--binary", type=Path, default=BINARY)
    arguments, remaining = parser.parse_known_args()
    BINARY = arguments.binary.resolve()
    unittest.main(argv=[__file__, *remaining])
