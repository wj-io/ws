#!/usr/bin/env python3
"""Lifecycle, artifact and profiler boundaries for the native test runner."""
from __future__ import annotations

from build_paths import default_binary
import argparse
import json
import sys
from pathlib import Path
import subprocess
import tempfile
import threading
import time
import unittest

ROOT = Path(__file__).resolve().parents[1]
BINARY = default_binary()


class TestingEdges(unittest.TestCase):
    def setUp(self) -> None:
        self.temporary = tempfile.TemporaryDirectory(prefix="ws-testing-edges-")
        self.directory = Path(self.temporary.name)
        self.addCleanup(self.temporary.cleanup)
        for name in ("app", "config", "__ws_test_driver"):
            self.write(f"modules/{name}/package.wd", f'return {{module="{name}"}}\n')
            self.write(f"modules/{name}/main.lua", "return {}\n")
        self.runtime()
        self.manifest()

    def write(self, name: str, text: str) -> Path:
        path = self.directory / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text)
        return path

    def runtime(self, *, shared: str = "{}", config_options: str = "") -> None:
        self.write("runtime.lua", 'return {source_root="modules",modules={'
                   'app={entry_script="app/main.lua"},config={entry_script="config/main.lua"'
                   + config_options + '}},shared=' + shared + ',start={}}\n')

    def manifest(self, entry: str = '{file="app/suite.test.lua",mode="unit"}') -> None:
        self.write("ws.test.lua", 'return {runtime="runtime.lua",defaults={'
                   'collect_timeout_ms=5000,boot_timeout_ms=1000,timeout_ms=1000,'
                   'cleanup_timeout_ms=600},files={' + entry + '}}\n')

    def run_ws(self, *arguments: str, timeout: float = 12) -> subprocess.CompletedProcess[str]:
        return subprocess.run([str(BINARY), "test", "--config", "ws.test.lua", *arguments],
                              cwd=self.directory, capture_output=True, text=True,
                              timeout=timeout, check=False)

    def assert_exit(self, result: subprocess.CompletedProcess[str], expected: int) -> str:
        output = result.stdout + result.stderr
        self.assertEqual(result.returncode, expected, output)
        return output

    def shared_fixture(self) -> None:
        self.runtime(shared='{values={publisher="config"}}')
        self.write("modules/config/main.lua", '''local shared=require "ws.shared"
return {init=function() shared.writer("values"):publish({nested={answer=42}},0) end}
''')
        self.manifest('{file="app/suite.test.lua",mode="unit",start={{name="config"}}}')

    def test_snapshot_and_view_retention_are_detected(self) -> None:
        self.shared_fixture()
        self.write("modules/app/suite.test.lua", '''local test=require "ws.test"
local shared=require "ws.shared"
local keep={}
return test.suite{name="leases",cases={
 test.case("snapshot",function() keep.snapshot=shared.open("values"):snapshot() end),
 test.case("view",function() keep.view=shared.open("values"):get("nested") end),
 test.case("closed",function(t)
  local snapshot <close> = shared.open("values"):snapshot()
  t:eq(snapshot:get("nested","answer"),42)
 end)}}
''')
        output = self.assert_exit(self.run_ws("--report-dir", "report"), 1)
        report = json.loads((self.directory / "report/summary.json").read_text())
        statuses = {item["id"].split("::")[-1]: item["status"] for item in report["results"]}
        self.assertEqual(statuses, {"snapshot": "LEAK", "view": "LEAK", "closed": "PASS"}, output)

    def test_fixture_first_init_failure_is_sticky_even_with_restart(self) -> None:
        self.runtime(shared='{marker={publisher="config"}}',
                     config_options=',auto_restart=true,restart={min_delay_ms=1,max_delay_ms=1,max_attempts=3}')
        self.write("modules/config/main.lua", '''local shared=require "ws.shared"
return {init=function()
 local writer=shared.writer("marker")
 if writer:version()==0 then writer:publish({first=true},0);error("FIRST_INIT_EDGE") end
 print("RESTART_BECAME_READY")
end}
''')
        self.write("modules/app/suite.test.lua", '''local test=require "ws.test"
return test.suite{name="boot",cases={test.case("must not run",function() print("BODY_AFTER_BOOT_ERROR") end)}}
''')
        self.manifest('{file="app/suite.test.lua",mode="unit",start={{name="config"}}}')
        output = self.assert_exit(self.run_ws(), 1)
        self.assertIn("ERROR", output)
        self.assertNotIn("BODY_AFTER_BOOT_ERROR", output)

    def test_close_and_finalizer_failures_are_reported(self) -> None:
        self.write("modules/app/suite.test.lua", '''local test=require "ws.test"
local module=require "ws.module"
local keep={}
return test.suite{name="close",cases={
 test.case("finalizer",function()
  keep.object=setmetatable({}, {__gc=function() error("FINALIZER_EDGE") end})
 end),
 test.case("closing leaked child",function()
  module.spawn_child(function()
   local guard <close> = setmetatable({}, {__close=function() error("CLOSE_EDGE") end})
   module.sleep(10000)
  end)
  module.sleep(1)
 end)}}
''')
        output = self.assert_exit(self.run_ws("--report-dir", "report"), 1)
        records = json.loads((self.directory / "report/summary.json").read_text())["results"]
        self.assertEqual(records[0]["status"], "ERROR", output)
        self.assertEqual(records[1]["status"], "LEAK", output)
        full = "\n".join(path.read_text() for path in (self.directory / "report/cases").rglob("summary.json"))
        self.assertIn("FINALIZER_EDGE", full)
        self.assertIn("CLOSE_EDGE", full)

    def test_handled_business_warning_is_not_a_finalizer_failure(self) -> None:
        self.write("modules/app/suite.test.lua", '''local test=require "ws.test"
return test.suite{name="warnings",cases={test.case("handled",function()
 warn("error in handled request; business recovered")
end)}}
''')
        self.assert_exit(self.run_ws(), 0)

    def test_cleanup_cpu_loop_is_bounded_and_next_case_runs(self) -> None:
        self.write("modules/app/suite.test.lua", '''local test=require "ws.test"
return test.suite{name="cleanup",after_each=function(t)
 if t.hang then while true do end end
end,cases={test.case("hang",function(t) t.hang=true end),
test.case("next",function() print("NEXT_AFTER_CLEANUP_TIMEOUT") end)}}
''')
        output = self.assert_exit(self.run_ws(), 1)
        self.assertIn("TIMEOUT", output)
        self.assertIn("NEXT_AFTER_CLEANUP_TIMEOUT", output)

    def test_ordinary_coroutine_profile_exports_valid_structure(self) -> None:
        self.write("modules/app/suite.test.lua", '''local test=require "ws.test"
local function work(n) local total=0;for i=1,n do total=total+i end;return total end
return test.suite{name="coroutines",cases={test.case("nested",function(t)
 local child=coroutine.create(function() coroutine.yield(work(10000));return work(10000) end)
 t:eq(select(1,coroutine.resume(child)),true)
 t:eq(select(1,coroutine.resume(child)),true)
 local wrapped=coroutine.wrap(function() return work(10000) end)
 t:truthy(wrapped()>0)
end)}}
''')
        self.assert_exit(self.run_ws("--profile", "calls", "--report-dir", "profile"), 0)
        path = self.directory / "profile/cases/case-1/profiles/case-1.profile.json"
        profile = json.loads(path.read_text())
        self.assertIsInstance(profile["frames"], list)
        self.assertIsInstance(profile["invocations"], list)
        self.assertIsInstance(profile["traceEvents"], list)
        self.assertGreaterEqual(len({item["coroutine"] for item in profile["invocations"]}), 2)
        for item in profile["invocations"]:
            self.assertGreaterEqual(item["duration_ns"], 0)
            self.assertIn(item["status"], ("complete", "tail_replaced", "incomplete"))
            self.assertLess(item["frame"], len(profile["frames"]))

    def test_source_change_after_plan_is_not_silently_accepted(self) -> None:
        self.write("modules/app/suite.test.lua", '''local test=require "ws.test"
local sum=0;for i=1,100000000 do sum=sum+i end
return test.suite{name="source",cases={test.case("one",function(t) t:truthy(sum>0) end)}}
''')
        target = self.directory / "modules/app/repository.lua"
        self.write("modules/app/repository.lua", "return {value=1}\n")
        def edit() -> None:
            time.sleep(0.12)
            target.write_text("return {value=2}\n")
        thread = threading.Thread(target=edit)
        thread.start()
        try:
            output = self.assert_exit(self.run_ws(), 1)
        finally:
            thread.join()
        self.assertIn("SOURCE_CHANGED", output)

    def test_report_write_failure_returns_infrastructure_error(self) -> None:
        self.write("modules/app/suite.test.lua", '''local test=require "ws.test"
return test.suite{name="report",cases={test.case("one",function() end)}}
''')
        self.write("not-a-directory", "occupied\n")
        output = self.assert_exit(self.run_ws("--report-dir", "not-a-directory"), 2)
        self.assertIn("REPORT", output)

    def test_profile_without_report_does_not_write_files(self) -> None:
        self.write("modules/app/suite.test.lua", '''local test=require "ws.test"
return test.suite{name="no report",cases={test.case("one",function(t)
 local sum=0;for i=1,20000 do sum=sum+i end;t:truthy(sum>0)
end)}}
''')
        before = sorted(str(path.relative_to(self.directory)) for path in self.directory.rglob("*"))
        output = self.assert_exit(self.run_ws("--profile", "lua-samples"), 0)
        self.assertIn("profile", output)
        self.assertEqual(before, sorted(str(path.relative_to(self.directory)) for path in self.directory.rglob("*")))

    def baseline_report(self, name: str, values: list[float], *, cpu: str = "test-cpu", version: str = "build-1", provider: str = "wsio-1") -> dict:
        environment = {key: "fixed" for key in (
            "os", "os_release", "arch", "compiler", "cflags", "cppflags", "ldflags", "gc_policy", "log_policy", "load_generator",
            "ws_version", "lua_base", "vm_build_id", "vm_abi", "host_abi", "compiler_abi")}
        environment.update(schema_version=1, cpu_model=cpu, worker_count=1, profile="off", random_seed=1,
                           ws_binary_fingerprint=version, wsio_binary_fingerprint=provider)
        scenario = dict(file="app/suite.test.lua", mode="unit", config_fingerprint="configuration", dataset_fingerprint="data",
                        random_seed=1, kind="micro", warmup_ms=0, measure_ms=10, concurrency=1)
        report = dict(schema_version=1, environment=environment, results=[
            dict(id=f"app/suite.test.lua::bench::one [repeat={index}]", status="PASS", scenario=scenario,
                 benchmark=dict(kind="micro", ns_per_op=value, operations=1000, ops_per_second=1e9/value))
            for index, value in enumerate(values, 1)])
        self.write(f"{name}/summary.json", json.dumps(report, ensure_ascii=False))
        return report

    def report_cli(self, *arguments: str) -> subprocess.CompletedProcess[str]:
        return subprocess.run([str(BINARY), "report", *arguments], cwd=self.directory,
                              capture_output=True, text=True, timeout=8, check=False)

    def test_report_comparison_uses_repetition_median_and_is_opt_in(self) -> None:
        self.baseline_report("baseline", [99, 100, 101])
        self.baseline_report("current", [20, 130, 131])
        before = sorted(str(path.relative_to(self.directory)) for path in self.directory.rglob("*"))
        output = self.assert_exit(self.report_cli("current", "--baseline", "baseline"), 0)
        self.assertIn("COMPARABLE", output)
        self.assertIn("+30.000%", output)
        self.assertEqual(before, sorted(str(path.relative_to(self.directory)) for path in self.directory.rglob("*")))
        self.assert_exit(self.report_cli("current", "--baseline", "baseline", "--report-dir", "comparison"), 0)
        report = json.loads((self.directory / "comparison/summary.json").read_text())
        self.assertEqual(report["comparison"]["items"][0]["current"]["median"], 130)
        self.assertEqual(report["comparison"]["items"][0]["current"]["minimum"], 20)

    def test_report_gate_and_inconclusive_have_distinct_exit_codes(self) -> None:
        self.baseline_report("baseline", [99, 100, 101])
        self.baseline_report("current", [129, 130, 131])
        self.assertIn("REGRESSION", self.assert_exit(self.report_cli(
            "current", "--baseline", "baseline", "--max-regression-percent", "5", "--min-regression-ns", "10"), 1))
        self.baseline_report("few", [100, 101])
        self.assertIn("INCONCLUSIVE", self.assert_exit(self.report_cli("few", "--baseline", "baseline"), 3))
        self.baseline_report("other", [100, 100, 100], cpu="other-cpu")
        self.assert_exit(self.report_cli("other", "--baseline", "baseline"), 3)
        self.baseline_report("upgrade", [100, 100, 100], version="build-2")
        self.assert_exit(self.report_cli("upgrade", "--baseline", "baseline"), 3)
        self.assert_exit(self.report_cli("upgrade", "--baseline", "baseline", "--compare-variable", "runtime"), 0)

    def test_report_comparison_tracks_provider_bytes_and_requires_legacy_metadata(self) -> None:
        self.baseline_report("baseline", [100, 100, 100])
        self.baseline_report("changed-provider", [100, 100, 100], provider="wsio-2")
        output = self.assert_exit(self.report_cli("changed-provider", "--baseline", "baseline"), 3)
        self.assertIn("wsio_binary_fingerprint", output)
        self.assert_exit(self.report_cli("changed-provider", "--baseline", "baseline", "--compare-variable", "runtime"), 0)
        legacy = self.baseline_report("legacy", [100, 100, 100])
        del legacy["environment"]["wsio_binary_fingerprint"]
        self.write("legacy/summary.json", json.dumps(legacy))
        self.assert_exit(self.report_cli("legacy", "--baseline", "baseline"), 3)
        self.assert_exit(self.report_cli("legacy", "--baseline", "baseline", "--compare-variable", "runtime"), 3)

    def test_report_environment_hashes_executable_relative_provider_without_loading_parent(self) -> None:
        self.write("modules/app/suite.test.lua", 'local test=require "ws.test"\nreturn test.suite{name="identity",cases={test.case("one",function() end)}}\n')
        self.assert_exit(self.run_ws("--report-dir", "identity-report"), 0)
        summary = json.loads((self.directory / "identity-report/summary.json").read_text())
        suffix = "dylib" if sys.platform == "darwin" else "so"
        provider = BINARY.resolve().parent.parent / "lib" / ("libwsio." + suffix)
        expected = 14695981039346656037
        for byte in provider.read_bytes():
            expected = ((expected ^ byte) * 1099511628211) & ((1 << 64) - 1)
        self.assertEqual(summary["environment"]["wsio_binary_fingerprint"], f"{expected:016x}")

    def test_offline_report_parser_rejects_code_duplicate_keys_and_invalid_json(self) -> None:
        invalid = ["return {schema_version=1}", '{"schema_version":1,"schema_version":1,"results":[]}',
                   '{"schema_version":1,"results":[],"x":01}', '{"schema_version":1,"results":[],"x":1e999}',
                   '{"schema_version":1,"results":[],"x":"\\uD800"}', '{"schema_version":1,"results":[null]}']
        for text in invalid:
            with self.subTest(text=text):
                self.write("invalid.json", text)
                self.assert_exit(self.report_cli("invalid.json"), 2)

    def test_offline_report_preserves_unicode_null_and_blocks_script_artifact(self) -> None:
        report = dict(schema_version=1, note="中文😀", absent=None,
                      results=[dict(id="script", status="PASS", artifact="javascript:alert(1)")])
        self.write("input.json", json.dumps(report, ensure_ascii=False))
        self.assert_exit(self.report_cli("input.json", "--report-dir", "output"), 0)
        parsed = json.loads((self.directory / "output/summary.json").read_text())
        self.assertEqual(parsed["note"], "中文😀")
        self.assertIsNone(parsed["absent"])
        self.assertNotIn('href="javascript:', (self.directory / "output/index.html").read_text())

    def test_absolute_tmp_report_directory_is_supported(self) -> None:
        self.write("input.json", '{"schema_version":1,"results":[]}')
        with tempfile.TemporaryDirectory(prefix="ws-report-edge-", dir="/tmp") as temporary:
            output = Path(temporary) / "nested"
            self.assert_exit(self.report_cli("input.json", "--report-dir", str(output)), 0)
            self.assertTrue((output / "index.html").is_file())


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--binary", type=Path, default=BINARY)
    arguments, remaining = parser.parse_known_args()
    BINARY = arguments.binary.resolve()
    unittest.main(argv=[__file__, *remaining])
