#!/usr/bin/env python3
"""Real WS test discovery, strict isolated builds and owner/fixture semantics."""
from __future__ import annotations

from build_paths import default_binary
import argparse
import json
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parent.parent
BINARY = default_binary()


class DiscoveryTests(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory(prefix="ws-discovery-")
        self.addCleanup(self.temporary.cleanup)
        self.directory = Path(self.temporary.name)
        self.project = self.directory / "source"
        self.project.mkdir()
        self.write("app/package.wd", 'return {module="app"}\n')
        self.write("app/main.ws", 'error("PRODUCTION_MAIN_MUST_NOT_RUN")\n')
        self.write("app/logic.ws", 'local record Logic value:function():integer end\n'
                   'function Logic.value():integer return 42 end\nreturn Logic\n')

    def write(self, path, source):
        target = self.project / path
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_text(source)
        return target

    def suite(self, path, case="works", body='t:eq(module.self(), "app")'):
        return self.write(path, 'local test=require "ws.test"\nlocal module=require "ws.module"\n'
                          'local type T=require "ws.types"\nreturn test.suite{name="discovery",cases={'
                          f'test.case({json.dumps(case)},function(t:T.WsTestContext) {body} end)'
                          '}}\n')

    def run_ws(self, *arguments, command="test", timeout=20):
        return subprocess.run([str(BINARY), command, "--project", str(self.project), *arguments],
                              cwd=self.directory, capture_output=True, text=True, timeout=timeout)

    def outcome(self, result, expected=0):
        text = result.stdout + result.stderr
        self.assertEqual(result.returncode, expected, text)
        self.assertNotIn("PRODUCTION_MAIN_MUST_NOT_RUN", text)
        return text

    def test_default_builds_and_runs_private_owner_without_runtime_or_main(self):
        self.suite("app/one.test.ws", body='local logic=require "logic";t:eq(logic.value(),42);print("AUTO_UNIT_OK")')
        text = self.outcome(self.run_ws())
        self.assertIn("AUTO_UNIT_OK", text)
        self.assertIn("1 passed", text)
        self.assertTrue((self.project / ".ws-test/current/.ws-build.json").is_file())
        self.assertFalse(list(self.directory.rglob("summary.json")))

    def test_sorted_repeatable_module_and_path_selectors(self):
        self.suite("app/z.test.ws", "z")
        self.suite("app/a.test.ws", "a")
        self.write("other/package.wd", 'return {module="other"}')
        self.suite("other/b.test.ws", "b", 't:eq(module.self(),"other")')
        text = self.outcome(self.run_ws("--list"))
        listed = [line for line in text.splitlines() if "::" in line]
        self.assertEqual(listed, sorted(listed))
        self.assertEqual(len(listed), 3)
        text = self.outcome(self.run_ws("--module", "app", "--path", "app/a.test.ws"))
        self.assertIn("a.test.ws::a", text)
        self.assertNotIn("z.test.ws::z", text)
        text = self.outcome(self.run_ws("--module", "app", "--module", "other", "--path", "app/a.test.ws", "--path", "other"))
        self.assertIn("2 passed", text)
        self.assertIn("TEST_UNKNOWN_MODULE", self.outcome(self.run_ws("--module", "typo"), 2))
        self.assertIn("[no tests]", self.outcome(self.run_ws("--path", "app/main.ws")))

    def test_nested_inheritance_and_public_tests_are_not_privileged(self):
        self.suite("app/nested/deep.test.ws")
        self.assertIn("1 passed", self.outcome(self.run_ws("--path", "app/...")))
        self.write("public/package.wd", 'return {public=true}')
        self.suite("public/rejected.test.ws")
        self.assertIn("INVALID_TEST_OWNER", self.outcome(self.run_ws(), 2))
        self.assertIn("1 passed", self.outcome(self.run_ws("--module", "app")))

    def test_helper_table_exports_are_skipped_and_tests_can_import_them(self):
        self.write("app/helper.test.ws", "return {answer=42}\n")
        text = self.outcome(self.run_ws())
        self.assertIn("[no tests]", text)
        self.suite("app/one.test.ws", body='local helper=require "helper.test";t:eq(helper.answer,42)')
        self.assertIn("1 passed", self.outcome(self.run_ws()))
        self.assertIn("NO_TESTS", self.outcome(self.run_ws("--filter", "*::absent"), 2))

    def test_no_tests_is_success_but_explicit_filter_is_failure(self):
        self.assertIn("[no tests]", self.outcome(self.run_ws()))
        self.outcome(self.run_ws("--filter", "*"), 2)
        self.outcome(self.run_ws("--module", "app"))
        self.outcome(self.run_ws("--path", "../outside"), 2)

    def test_unselected_test_type_error_does_not_block_selected_module(self):
        self.suite("app/one.test.ws", body='print("CASE_EXECUTED");t:eq(1,1)')
        self.write("other/package.wd", 'return {module="other"}')
        self.write("other/broken.test.ws", 'local n:integer="wrong"\nreturn {n=n}\n')
        self.assertIn("1 passed", self.outcome(self.run_ws("--module", "app")))
        failed = self.outcome(self.run_ws(), 2)
        self.assertIn("TEST_BUILD_FAILED", failed)
        self.assertNotIn("CASE_EXECUTED", failed)

    def test_plain_sources_cannot_import_test_code(self):
        self.write("app/helper.test.ws", "return {answer=42}\n")
        self.write("app/ordinary.ws", 'return require "helper.test"\n')
        self.suite("app/one.test.ws", body='local ordinary=require "ordinary";t:eq(ordinary.answer,42)')
        text = self.outcome(self.run_ws(), 2)
        self.assertIn("TEST_BUILD_FAILED", text)

    def test_config_file_overrides_supply_integration_fixtures_and_ignore_production_root(self):
        self.write("app/main.ws", 'return {dispatch=function(command:string,value:integer):integer\n'
                   'assert(command=="double");return value*2 end}\n')
        self.write("__ws_test_driver/package.wd", 'return {module="__ws_test_driver"}')
        self.suite("__ws_test_driver/rpc.test.ws", body='t:eq(module.call("app","lua","double",21),42)')
        config = self.directory / "ws.tests.ws"
        (self.directory / "runtime.ws").write_text('return {source_root="not-used-production-root",modules={app={entry_script="app/main.ws"}},start={{name="app"}}}')
        config.write_text('return {runtime="runtime.ws",source_root="does-not-exist",files={{file="__ws_test_driver/rpc.test.ws",mode="integration",start={{name="app"}}}}}')
        text = self.outcome(self.run_ws("--config", str(config), "--report-dir", "report"))
        self.assertIn("1 passed", text)
        summary = json.loads((self.directory / "report/summary.json").read_text())
        self.assertEqual(summary["passed"], 1)

    def test_optional_default_configuration_and_collect_watchdog(self):
        self.write("ws.tests.ws", 'return {defaults={collect_timeout_ms=80}}')
        self.write("app/hang.test.ws", "while true do end\nreturn {}\n")
        text = self.outcome(self.run_ws(), 1)
        self.assertIn("TIMEOUT", text)

    def test_bench_automatic_discovery_preserves_reports(self):
        self.write("app/math.test.ws", 'local test=require "ws.test"\nreturn test.suite{name="bench",benchmarks={'
                   'test.bench("sum",function():integer return 2+3 end,{warmup_ms=0,measure_ms=1,repeats=1})}}')
        self.assertIn("1 passed", self.outcome(self.run_ws("--report-dir", "report", command="bench")))
        self.assertTrue((self.directory / "report/index.html").is_file())

    def test_metadata_is_not_executed_and_symlink_candidates_are_rejected(self):
        self.suite("app/one.test.ws")
        self.write("app/package.wd", 'error("METADATA_EXECUTED")')
        text = self.outcome(self.run_ws(), 2)
        self.assertIn("INVALID_PACKAGE_DECLARATION", text)
        self.assertNotIn("METADATA_EXECUTED", text)
        self.write("app/package.wd", 'return {module="app"}')
        (self.project / "app/alias.test.ws").symlink_to("one.test.ws")
        self.assertIn("TEST_DISCOVERY_SOURCE", self.outcome(self.run_ws(), 2))

    def test_hidden_and_dependency_sources_follow_compiler_capture_policy(self):
        self.suite("app/one.test.ws")
        self.write("app/.hidden.test.ws", 'local wrong:integer="bad"\nreturn {}')
        self.write(".hidden/nested.test.ws", 'error("HIDDEN_TEST_EXECUTED")')
        self.write("app/web/node_modules/dependency/ignored.test.ws", 'error("DEPENDENCY_TEST_EXECUTED")')
        text = self.outcome(self.run_ws())
        self.assertIn("1 passed", text)
        self.assertNotIn("HIDDEN_TEST_EXECUTED", text)
        self.assertNotIn("DEPENDENCY_TEST_EXECUTED", text)

    def test_explicit_manifest_cannot_treat_ordinary_ws_or_its_lua_artifact_as_a_suite(self):
        self.write("app/ordinary.ws", "return {}\n")
        output = self.directory / "compiled"
        built = subprocess.run([str(BINARY), "build", "--test", "--project", str(self.project),
                                "--out", str(output), "app/ordinary.ws"],
                               capture_output=True, text=True, timeout=20)
        self.assertEqual(built.returncode, 0, built.stdout + built.stderr)
        runtime = self.directory / "runtime.ws"
        runtime.write_text('return {source_root=' + json.dumps(str(output / "current")) +
                           ',modules={app={entry_script="app/ordinary.ws"}}}\n')
        config = self.directory / "ws.tests.ws"
        for filename in ("app/ordinary.ws", "app/ordinary.lua"):
            with self.subTest(filename=filename):
                config.write_text('return {runtime="runtime.ws",files={{file=' + json.dumps(filename) +
                                  ',mode="unit"}}}\n')
                result = subprocess.run([str(BINARY), "test", "--config", str(config)],
                                        cwd=self.directory, capture_output=True, text=True, timeout=20)
                self.assertIn("INVALID_TEST_SOURCE_NAME", self.outcome(result, 2))


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--binary", type=Path, default=BINARY)
    arguments, remaining = parser.parse_known_args()
    BINARY = arguments.binary.resolve()
    unittest.main(argv=[__file__, *remaining])
