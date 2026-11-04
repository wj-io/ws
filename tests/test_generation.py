#!/usr/bin/env python3
"""Real single-binary ws gen acceptance tests; no external generator tools."""
from __future__ import annotations

from build_paths import default_binary
import argparse
import json
import os
from pathlib import Path
import signal
import subprocess
import sys
import tempfile
import threading
import time
import unittest

ROOT = Path(__file__).resolve().parents[1]
BINARY = default_binary()


class GenerationScenarios(unittest.TestCase):
    def setUp(self) -> None:
        self.temporary = tempfile.TemporaryDirectory(prefix="ws-gen-")
        self.project = Path(self.temporary.name).resolve()

    def tearDown(self) -> None:
        self.temporary.cleanup()

    def write(self, path: str, text: str) -> None:
        target = self.project / path
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_text(text, encoding="utf-8")

    def package(self, directory: str, owner: str) -> None:
        self.write(directory + "/package.wd", "return {module=" + json.dumps(owner) + "}\n")

    def gen(self, *arguments: str, code: int = 0, environment: dict | None = None) -> dict:
        process = subprocess.run([str(BINARY), "gen", "--project", str(self.project), "--json", *arguments],
                                 capture_output=True, text=True, timeout=15, check=False, env=environment)
        self.assertEqual(process.returncode, code, process.stdout + process.stderr)
        self.assertEqual(process.stderr, "", process.stderr)
        report = json.loads(process.stdout)
        self.assertEqual(report["schema_version"], 1)
        self.assertEqual(report["success"], code == 0)
        return report

    def test_discovery_order_filters_and_list_do_not_execute(self) -> None:
        for directory, owner in (("z", "alpha"), ("a", "zeta")):
            self.package(directory, owner)
            self.write(directory + "/job.gen.ws", 'error("MUST_NOT_EXECUTE")\n')
        self.write("public/package.wd", "return {public=true}\n")
        self.write("public/job.gen.ws", 'error("MUST_NOT_EXECUTE")\n')
        self.write("web/node_modules/dependency/ignored.gen.ws", '--ws:gen dependency-command-must-not-run\n')
        report = self.gen("--list")
        self.assertEqual([entry["module"] for entry in report["entries"]], ["@public", "alpha", "zeta"])
        self.assertEqual([entry["status"] for entry in report["entries"]], ["SELECTED", "SELECTED", "SELECTED"])
        self.assertFalse((self.project / ".ws-gen").exists())
        selected = self.gen("--list", "--module", "alpha", "--module", "zeta", "--path", "z")
        self.assertEqual([entry["entry"] for entry in selected["entries"]], ["z/job.gen.ws"])
        self.gen("--module", "missing", "--list", code=2)

    def test_check_then_execute_io_arguments_package_cwd_and_environment(self) -> None:
        self.package("app", "catalog")
        # Generation must work before this ordinary business dependency exists.
        self.write("app/main.ws", 'local generated=require("generated")\nreturn generated\n')
        self.write("app/schema.gen.ws", '''
local file = assert(io.open("generated.ws", "w"))
file:write("return {answer=42}\\n")
file:close()
assert(arg[0] == "app/schema.gen.ws")
assert(arg[1] == "a space;$(unused)")
assert(arg[2] == "--help")
assert(os.getenv("WS_GEN_MODULE") == "catalog")
assert(os.getenv("WS_GEN_ENTRY") == arg[0])
assert(os.getenv("WS_GEN_PROJECT") ~= nil)
print("GEN_OK")
''')
        checked = self.gen("--check")
        self.assertEqual(checked["entries"][0]["status"], "CHECKED")
        self.assertFalse((self.project / "app/generated.ws").exists())
        report = self.gen("--", "a space;$(unused)", "--help")
        entry = report["entries"][0]
        self.assertEqual(entry["status"], "PASSED")
        self.assertEqual(entry["stdout"], "GEN_OK\n")
        self.assertEqual(entry["package_directory"], "app")
        self.assertEqual((self.project / "app/generated.ws").read_text(), "return {answer=42}\n")
        self.assertFalse((self.project / "generated.ws").exists())

    def test_private_public_display_name_does_not_change_scope_or_worker_environment(self) -> None:
        self.package("private", "@public")
        self.write("public/package.wd", "return {public=true}\n")
        for directory in ("private", "public"):
            self.write(directory + "/job.gen.ws", 'print(os.getenv("WS_GEN_MODULE"))\n')
        report = self.gen()
        entries = {entry["entry"]: entry for entry in report["entries"]}
        private = entries["private/job.gen.ws"]
        public = entries["public/job.gen.ws"]
        self.assertEqual(private["module"], "@public")
        self.assertFalse(private["public"])
        self.assertEqual(private["stdout"], "@public\n")
        self.assertEqual(public["module"], "@public")
        self.assertTrue(public["public"])
        self.assertEqual(public["stdout"], "\n")

    def test_all_selected_tools_compile_before_any_execution(self) -> None:
        self.package("app", "app")
        self.write("app/01.gen.ws", 'local f=assert(io.open("marker", "w")); f:write("wrong"); f:close()\n')
        self.write("app/02.gen.ws", 'local bad: integer = "wrong"\nprint(bad)\n')
        report = self.gen(code=1)
        self.assertFalse((self.project / "app/marker").exists())
        self.assertTrue(report["compile"]["diagnostics"])
        self.assertTrue(all(entry["status"] == "NOT_RUN" for entry in report["entries"]))

    def test_runtime_error_stops_later_generators_and_preserves_prior_writes(self) -> None:
        self.package("app", "app")
        self.write("app/01.gen.ws", 'local f=assert(io.open("written", "w")); f:write("kept"); f:close(); error("EXPECTED_FAILURE")\n')
        self.write("app/02.gen.ws", 'local f=assert(io.open("must-not-exist", "w")); f:close()\n')
        report = self.gen(code=1)
        self.assertEqual([entry["status"] for entry in report["entries"]], ["FAILED", "NOT_RUN"])
        self.assertIn("EXPECTED_FAILURE", report["entries"][0]["stderr"])
        self.assertEqual((self.project / "app/written").read_text(), "kept")
        self.assertFalse((self.project / "app/must-not-exist").exists())

    def test_tool_profile_rejects_process_dynamic_loading_and_business_apis(self) -> None:
        self.package("app", "app")
        for source in ('os.execute("ignored")', 'io.popen("ignored")', 'load("return 1")',
                       'local m=require("ws.module"); m.sleep(1)'):
            with self.subTest(source=source):
                self.write("app/job.gen.ws", source + "\n")
                report = self.gen("--check", code=1)
                self.assertTrue(report["compile"]["diagnostics"])

    def test_helpers_are_captured_with_normal_package_permissions(self) -> None:
        self.package("app", "app")
        self.write("public/package.wd", "return {public=true}\n")
        self.write("public/helper.ws", 'local function value(): integer return 42 end\nreturn {value=value}\n')
        self.write("app/job.gen.ws", 'local helper=require("public.helper")\nassert(helper.value()==42)\n')
        self.gen()
        self.package("private", "other")
        self.write("private/helper.ws", "return {value=42}\n")
        self.write("app/job.gen.ws", 'local helper=require("private.helper")\nprint(helper.value)\n')
        self.gen("--check", code=1)

    def test_timeout_memory_and_output_limits(self) -> None:
        self.package("app", "app")
        self.write("app/job.gen.ws", "while true do end\n")
        timed = self.gen("--timeout-ms", "100", code=2)
        self.assertEqual(timed["entries"][0]["status"], "TIMEOUT")
        self.assertLess(timed["entries"][0]["elapsed_ms"], 5000)
        self.write("app/job.gen.ws", 'while true do io.write(string.rep("x",8192)) end\n')
        flooding = self.gen("--timeout-ms", "100", code=2)["entries"][0]
        self.assertEqual(flooding["status"], "TIMEOUT")
        self.assertLess(flooding["elapsed_ms"], 5000)
        self.assertGreater(flooding["stdout_bytes"], 65536)
        self.assertTrue(flooding["stdout_truncated"])
        self.assertEqual(len(flooding["stdout"]), 65536)
        self.write("app/job.gen.ws", 'local values: {string} = {}\nwhile true do values[#values+1] = string.rep("x", 1024*1024) end\n')
        memory = self.gen("--memory-mb", "16", code=2)
        self.assertEqual(memory["entries"][0]["status"], "MEMORY_LIMIT")
        self.write("app/job.gen.ws", 'io.write(string.rep("x",100000))\nio.stderr:write("error stream")\n')
        output = self.gen()["entries"][0]
        self.assertEqual(output["stdout_bytes"], 100000)
        self.assertTrue(output["stdout_truncated"])
        self.assertEqual(len(output["stdout"]), 65536)
        self.assertEqual(output["stderr"], "error stream")

    def test_build_does_not_run_or_publish_tools_and_production_rejects_tool_entry(self) -> None:
        self.package("app", "app")
        self.write("app/main.ws", "return {init=function() end}\n")
        self.write("app/job.gen.ws", 'local f=assert(io.open("marker", "w")); f:close()\n')
        process = subprocess.run([str(BINARY), "build", "--project", str(self.project), "--json"],
                                 capture_output=True, text=True, timeout=15, check=False)
        self.assertEqual(process.returncode, 0, process.stdout + process.stderr)
        self.assertFalse((self.project / "app/marker").exists())
        self.assertFalse(any(entry["path"].endswith(".gen.lua") for entry in json.loads(process.stdout)["files"]))
        rejected = subprocess.run([str(BINARY), "check", "--project", str(self.project), "--json", "app/job.gen.ws"],
                                  capture_output=True, text=True, timeout=15, check=False)
        self.assertEqual(rejected.returncode, 1, rejected.stdout + rejected.stderr)

    def test_selectors_and_generator_symlinks_are_not_followed(self) -> None:
        self.package("app", "app")
        self.write("app/job.gen.ws", 'print("OK")\n')
        self.gen("--path", "missing", code=2)
        self.gen("--path", "app/package.wd", code=2)
        (self.project / "app/linked.gen.ws").symlink_to(self.project / "app/job.gen.ws")
        self.gen("--list", code=2)

    def test_concurrent_metadata_changes_never_execute_with_a_mixed_owner_plan(self) -> None:
        self.package("app", "first")
        self.write("app/job.gen.ws", 'print(os.getenv("WS_GEN_MODULE"))\n')
        stop = threading.Event()

        def change_metadata() -> None:
            turn = 0
            while not stop.is_set():
                pending = self.project / "app/.package.pending"
                pending.write_text(('return {module="first"}\n', 'return {module="second"}\n', 'return {public=true}\n')[turn % 3])
                pending.replace(self.project / "app/package.wd")
                turn += 1
                time.sleep(0.001)

        worker = threading.Thread(target=change_metadata)
        worker.start()
        try:
            for _ in range(8):
                process = subprocess.run([str(BINARY), "gen", "--project", str(self.project), "--json"],
                                         capture_output=True, text=True, timeout=10, check=False)
                self.assertIn(process.returncode, (0, 2), process.stdout + process.stderr)
                report = json.loads(process.stdout)
                if process.returncode == 0:
                    # The generation is pinned before workers run. Its package
                    # declaration, selected plan and worker environment agree.
                    captured = (self.project / ".ws-gen/current/app/package.wd").read_text()
                    module = "@public" if "public=true" in captured else "first" if '"first"' in captured else "second"
                    self.assertEqual(report["entries"][0]["module"], module)
                    self.assertEqual(report["entries"][0]["stdout"].strip(), "" if module == "@public" else module)
                else:
                    self.assertTrue(report["diagnostics"] or report["compile"])
                    self.assertTrue(all(item["status"] == "NOT_RUN" for item in report["entries"]))
        finally:
            stop.set(); worker.join(timeout=2)

    def test_interrupt_reaps_worker_and_stops_remaining_tools(self) -> None:
        self.package("app", "app")
        self.write("app/01.gen.ws", "while true do end\n")
        self.write("app/02.gen.ws", 'local f=assert(io.open("marker", "w")); f:close()\n')
        process = subprocess.Popen([str(BINARY), "gen", "--project", str(self.project), "--json"], stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
        try:
            deadline = time.monotonic() + 8
            while not (self.project / ".ws-gen/current").exists() and process.poll() is None and time.monotonic() < deadline:
                time.sleep(0.01)
            self.assertIsNone(process.poll())
            time.sleep(0.05)
            process.send_signal(signal.SIGINT)
            stdout, stderr = process.communicate(timeout=5)
            self.assertEqual(process.returncode, 130, stdout + stderr)
            self.assertEqual(json.loads(stdout)["entries"][0]["status"], "CANCELLED")
            self.assertFalse((self.project / "app/marker").exists())
        finally:
            if process.poll() is None:
                process.kill(); process.communicate(timeout=5)

    def test_directive_arguments_environment_cwd_and_no_implicit_shell(self) -> None:
        self.package("app", "catalog")
        self.write("capture.py", 'import json,os,sys\nfrom pathlib import Path\nPath("observed.json").write_text(json.dumps({"args":sys.argv[1:],"cwd":os.getcwd(),"env":{key:os.getenv(key) for key in ("WSFILE","WSLINE","WSMODULE","WSPACKAGE","WSROOT","DOLLAR")}}))\nprint("DIRECTIVE_OK")\n')
        command = json.dumps(sys.executable) + r' "$WSROOT/capture.py" "space one" "$WS_GEN_TEST_VALUE" "$WS_GEN_TEST_UNSET" "${DOLLAR}HOME" "\u4e2d" "\x41" "\101" "" | >'
        self.write("app/sub/main.ws", '-- ordinary code need not compile before generation\n--ws:gen ' + command + '\nthis is not valid WS source ???\n')
        environment = dict(os.environ, WS_GEN_TEST_VALUE="expanded spaces;$literal")
        environment.pop("WS_GEN_TEST_UNSET", None)
        checked = self.gen("--check", "--path", "app/sub/main.ws", environment=environment)
        self.assertIsNone(checked["compile"])
        self.assertFalse((self.project / "app/sub/observed.json").exists())
        result = self.gen("--path", "app/sub/main.ws", "--", "$WSFILE", environment=environment)
        entry = result["entries"][0]
        self.assertEqual(entry["kind"], "directive")
        self.assertEqual(entry["line"], 2)
        self.assertEqual(entry["argv"][0], sys.executable)
        observed = json.loads((self.project / "app/sub/observed.json").read_text())
        self.assertEqual(observed["args"], ["space one", "expanded spaces;$literal", "", "$HOME", "中", "A", "A", "", "|", ">", "$WSFILE"])
        self.assertEqual(observed["cwd"], str(self.project / "app/sub"))
        self.assertEqual(observed["env"], {"WSFILE":"main.ws", "WSLINE":"2", "WSMODULE":"catalog", "WSPACKAGE":str(self.project / "app"), "WSROOT":str(self.project), "DOLLAR":"$"})
        self.assertEqual(entry["stdout"], "DIRECTIVE_OK\n")

    def test_scanner_ignores_pseudo_directives_and_old_slash_spelling(self) -> None:
        self.write("main.ws", r'''local quoted = "--ws:gen /bin/sh -c \"exit 91\""
local long = [=[
--ws:gen /bin/sh -c "exit 92"
]=]
-- --ws:gen /bin/sh -c "exit 93"
--[==[
--ws:gen /bin/sh -c "exit 94"
]==]
//ws:gen /bin/sh -c "exit 95"
--ws:generate /bin/sh -c "exit 96"
  --ws:gen /bin/echo REAL
''')
        entries = self.gen("--list")["entries"]
        self.assertEqual(len(entries), 1)
        self.assertEqual(entries[0]["line"], 11)
        self.assertEqual(entries[0]["argv"], ["/bin/echo", "REAL"])
        self.assertEqual(entries[0]["module"], "")
        self.assertFalse(entries[0]["public"])
        self.assertEqual(self.gen()["entries"][0]["stdout"], "REAL\n")

    def test_all_directive_syntax_is_validated_before_any_execution(self) -> None:
        self.write("main.ws", '--ws:gen /bin/sh -c "echo wrong > marker"\n--ws:gen /bin/echo "unterminated\n')
        self.gen("--check", code=2)
        self.gen(code=2)
        self.assertFalse((self.project / "marker").exists())
        for invalid in ('', '""', '/bin/echo "\\x00"', '/bin/echo "${BROKEN"'):
            with self.subTest(invalid=invalid):
                self.write("main.ws", "--ws:gen " + invalid + "\n")
                self.gen("--check", code=2)

    def test_directive_nonzero_exit_is_failure_not_a_lua_heap_limit(self) -> None:
        self.write("later.ws", '--ws:gen /bin/sh -c "echo wrong > marker"\n')
        for code in (2, 125):
            with self.subTest(code=code):
                self.write("first.ws", f'--ws:gen /bin/sh -c "exit {code}"\n')
                result = self.gen(code=1)
                self.assertEqual(result["entries"][0]["status"], "FAILED")
                self.assertEqual(result["entries"][0]["exit_code"], code)
                self.assertEqual(result["entries"][1]["status"], "NOT_RUN")
                self.assertFalse((self.project / "marker").exists())

    def test_external_timeout_and_output_are_supervised(self) -> None:
        self.write("main.ws", '--ws:gen /bin/sh -c "sleep 30 & wait"\n')
        timed = self.gen("--timeout-ms", "100", code=2)["entries"][0]
        self.assertEqual(timed["status"], "TIMEOUT")
        self.assertLess(timed["elapsed_ms"], 5000)
        script = 'import sys\nwhile True: sys.stdout.buffer.write(b"x"*8192)\n'
        self.write("main.ws", '--ws:gen ' + json.dumps(sys.executable) + ' -c ' + json.dumps(script) + '\n')
        flooding = self.gen("--timeout-ms", "500", code=2)["entries"][0]
        self.assertEqual(flooding["status"], "TIMEOUT")
        self.assertTrue(flooding["stdout_truncated"])
        self.assertEqual(len(flooding["stdout"]), 65536)

    def test_self_directive_and_explicit_run_target_suppress_legacy_auto_only(self) -> None:
        self.package("app", "app")
        body = 'local f=assert(io.open("count", "a"))\nf:write("one\\n")\nf:close()\n'
        self.write("app/self.gen.ws", '--ws:gen ws run $WSFILE\n' + body)
        listed = self.gen("--list")
        self.assertEqual(len(listed["entries"]), 1)
        self.assertEqual(listed["entries"][0]["kind"], "directive")
        self.assertEqual(listed["entries"][0]["argv"][0], str(BINARY))
        self.gen()
        self.assertEqual((self.project / "app/count").read_text(), "one\n")
        (self.project / "app/self.gen.ws").unlink()
        (self.project / "app/count").unlink()
        self.write("app/tools/schema.gen.ws", body)
        self.write("app/main.ws", '--ws:gen ws run tools/schema.gen.ws\n--ws:gen ws run tools/schema.gen.ws\n')
        entries = self.gen("--list")["entries"]
        self.assertEqual([entry["entry"] for entry in entries], ["app/main.ws", "app/main.ws"])
        self.assertEqual([entry["line"] for entry in entries], [1, 2])
        self.gen()
        self.assertEqual((self.project / "app/count").read_text(), "one\none\n")

    def test_directive_discovery_limits_and_test_source_comments(self) -> None:
        self.write("unit.test.ws", '--ws:gen /bin/echo TEST_TOOL\nerror("test body must not run")\n')
        self.assertEqual(self.gen("--path", "unit.test.ws")["entries"][0]["stdout"], "TEST_TOOL\n")
        self.write("too-large.ws", "-" * (4 * 1024 * 1024 + 1))
        self.gen("--list", code=2)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--binary", type=Path, default=BINARY)
    args = parser.parse_args()
    BINARY = args.binary.resolve()
    unittest.main(argv=[__file__], verbosity=2)
