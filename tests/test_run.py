#!/usr/bin/env python3
"""Standalone strict WS scripts, real I/O and supervised process limits."""
from __future__ import annotations

from build_paths import default_binary
import argparse
import json
import errno
import fcntl
import os
from pathlib import Path
import pty
import select
import signal
import subprocess
import sys
import tempfile
import termios
import time
import unittest

ROOT = Path(__file__).resolve().parents[1]
BINARY = default_binary()


class ScriptScenarios(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory(prefix="ws-script-")
        self.addCleanup(self.temporary.cleanup)
        self.directory = Path(self.temporary.name).resolve()
        self.project = self.directory / "source"
        self.project.mkdir()

    def write(self, relative, source):
        path = self.project / relative
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(source)
        return path

    def run_ws(self, *arguments, expected=0, input=None, timeout=15):
        result = subprocess.run([str(BINARY), "run", *map(str, arguments)],
                                cwd=self.directory, input=input, capture_output=True,
                                text=True, timeout=timeout)
        self.assertEqual(result.returncode, expected, result.stdout + result.stderr)
        return result

    def test_no_metadata_hello_and_helper_preserve_cwd_and_canonical_arg_zero(self):
        self.write("helper.ws", "return {answer=42}\n")
        script = self.write("hello.ws", '''
local helper = require "helper"
assert(helper.answer == 42)
local out = assert(io.open("created.txt", "w"))
out:write(arg[0])
out:close()
print("HELLO", helper.answer)
''')
        result = self.run_ws(script)
        self.assertIn("HELLO\t42", result.stdout)
        self.assertEqual((self.directory / "created.txt").read_text(), str(script))
        self.assertFalse((self.project / "created.txt").exists())
        self.assertFalse((self.project / "package.wd").exists())
        self.assertTrue((self.project / ".ws-run/current/.ws-build.json").is_file())

    def test_arguments_after_file_are_unchanged_with_optional_separator(self):
        script = self.write("args.ws", "for i=1,#arg do print(arg[i]) end\n")
        arguments = ["a space;$(unused)", "--help", "--timeout-ms", "0", "中文"]
        for separator in ([], ["--"]):
            with self.subTest(separator=separator):
                result = self.run_ws(script, *separator, *arguments)
                self.assertEqual(result.stdout.splitlines(), arguments)

    def test_explicit_project_anchors_relative_file_and_permits_owned_helpers(self):
        self.write("app/package.wd", 'return {module="app"}\n')
        self.write("app/helper.ws", "return {answer=42}\n")
        self.write("app/main.ws", 'local helper=require "helper";print(helper.answer)\n')
        self.assertEqual(self.run_ws("--project", self.project, "app/main.ws").stdout, "42\n")

    def test_run_configuration_table_never_starts_services_or_other_generators(self):
        self.write("unused.gen.ws", 'local f=assert(io.open("GEN_MUST_NOT_RUN", "w"));f:close()\n')
        script = self.write("runtime.ws", '--ws:gen ws run unused.gen.ws\n'
                            'return {modules={app={entry_script="missing.ws"}},start={{name="app"}}}\n')
        self.run_ws(script)
        self.assertFalse((self.directory / "GEN_MUST_NOT_RUN").exists())

    def test_gen_entry_is_allowed_but_generator_imports_are_not(self):
        script = self.write("schema.gen.ws", 'local file=assert(io.open("generated.txt", "w"));file:write("ok");file:close()\n')
        self.run_ws(script)
        self.assertEqual((self.directory / "generated.txt").read_text(), "ok")
        self.write("helper.gen.ws", "return {answer=42}\n")
        script.write_text('local helper=require "helper.gen";print(helper.answer)\n')
        failed = self.run_ws(script, expected=1)
        self.assertIn("RUN_COMPILE_FAILED", failed.stderr)

    def test_type_errors_prevent_every_side_effect_and_keep_source_diagnostics(self):
        script = self.write("invalid.ws", '''
local file=assert(io.open("MUST_NOT_EXECUTE", "w"));file:close()
local value:integer="invalid"
print(value)
''')
        failed = self.run_ws(script, expected=1)
        self.assertIn("invalid.ws", failed.stderr)
        self.assertIn("TYPE_ERROR", failed.stderr)
        self.assertFalse((self.directory / "MUST_NOT_EXECUTE").exists())

    def test_runtime_error_is_one_and_stdio_is_inherited(self):
        script = self.write("error.ws", 'print("BEFORE_ERROR");error("EXPECTED_SCRIPT_ERROR")\n')
        result = self.run_ws(script, expected=1)
        self.assertIn("BEFORE_ERROR", result.stdout)
        self.assertIn("EXPECTED_SCRIPT_ERROR", result.stderr)
        script.write_text('local value=assert(io.read("*l"));io.stderr:write("ERR:"..value.."\\n");print(value)\n')
        result = self.run_ws(script, input="input text\n")
        self.assertEqual(result.stdout, "input text\n")
        self.assertEqual(result.stderr, "ERR:input text\n")

    def test_output_streams_are_not_report_buffers_or_truncated(self):
        script = self.write("output.ws", 'io.write(string.rep("x", 200000));io.stderr:write(string.rep("e", 100000))\n')
        result = self.run_ws(script)
        self.assertEqual(result.stdout, "x" * 200000)
        self.assertEqual(result.stderr, "e" * 100000)

    def test_test_declaration_metadata_and_symlink_entries_are_rejected(self):
        for name in ("unit.test.ws", "legacy_test.ws", "types.wd", "types.d.ws", "package.wd", "legacy.lua"):
            with self.subTest(name=name):
                script = self.write(name, "return {}\n")
                self.assertIn("RUN_SOURCE", self.run_ws(script, expected=2).stderr)
                script.unlink()
        target = self.write("target.ws", "return {}\n")
        alias = self.project / "alias.ws"
        alias.symlink_to(target)
        self.assertIn("RUN_SOURCE", self.run_ws(alias, expected=2).stderr)

    def test_native_business_api_and_cross_module_access_are_not_available(self):
        script = self.write("main.ws", 'local module=require "ws.module";print(module.self())\n')
        self.assertIn("RUN_COMPILE_FAILED", self.run_ws(script, expected=1).stderr)
        self.write("app/package.wd", 'return {module="app"}\n')
        self.write("other/package.wd", 'return {module="other"}\n')
        self.write("other/private.ws", "return {answer=42}\n")
        self.write("app/main.ws", 'local other=require "other.private";print(other.answer)\n')
        self.assertIn("RUN_COMPILE_FAILED", self.run_ws("--project", self.project, "app/main.ws", expected=1).stderr)

    def test_invalid_options_and_outside_project_fail_without_execution(self):
        script = self.write("hello.ws", 'print("RUN_MUST_NOT_EXECUTE")\n')
        for options in (("--timeout-ms", "99"), ("--timeout-ms", "3600001"), ("--memory-mb", "15"),
                        ("--memory-mb", "1025"), ("--json",), ("--unknown",)):
            with self.subTest(options=options):
                result = self.run_ws(*options, script, expected=2)
                self.assertNotIn("RUN_MUST_NOT_EXECUTE", result.stdout)
        self.run_ws(expected=2)
        outside = self.directory / "outside.ws"
        outside.write_text('print("RUN_MUST_NOT_EXECUTE")\n')
        self.assertIn("RUN_PATH", self.run_ws("--project", self.project, outside, expected=2).stderr)
        self.assertIn("Usage: ws run", self.run_ws("--help").stdout)

    def test_wall_timeout_covers_busy_lua_and_blocked_stdin(self):
        script = self.write("busy.ws", "while true do end\n")
        start = time.monotonic()
        self.assertIn("RUN_TIMEOUT", self.run_ws("--timeout-ms", "300", script, expected=2).stderr)
        self.assertLess(time.monotonic() - start, 5)
        script.write_text('io.read("*a")\n')
        with subprocess.Popen([str(BINARY), "run", "--timeout-ms", "300", str(script)],
                              cwd=self.directory, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                              stderr=subprocess.PIPE, text=True) as process:
            process.wait(timeout=5)
            self.assertEqual(process.returncode, 2)
            self.assertIn("RUN_TIMEOUT", process.stderr.read())

    def test_script_lua_heap_limit_is_resource_failure(self):
        script = self.write("memory.ws", "local values:{string}={}\nwhile true do values[#values+1]=string.rep('x',1048576) end\n")
        failed = self.run_ws("--memory-mb", "16", script, expected=2)
        self.assertIn("RUN_MEMORY_LIMIT", failed.stderr)

    def test_cancellation_forwards_signal_reaps_child_and_preserves_live_output(self):
        script = self.write("cancel.ws", 'print("SCRIPT_READY");while true do end\n')
        for number in (signal.SIGINT, signal.SIGTERM):
            with self.subTest(signal=number), subprocess.Popen([str(BINARY), "run", str(script)],
                    cwd=self.directory, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True) as process:
                self.assertEqual(process.stdout.readline(), "SCRIPT_READY\n")
                process.send_signal(number)
                out, err = process.communicate(timeout=5)
                self.assertEqual(process.returncode, 128 + number, out + err)

    def test_interactive_tty_input_handoff_and_foreground_restoration(self):
        script = self.write("terminal.ws", 'print("PTY_READY");local line=assert(io.read("*l"));print("PTY:"..line)\n')
        master, slave = pty.openpty()
        self.addCleanup(os.close, master)
        self.addCleanup(os.close, slave)

        def controlling_terminal():
            os.setsid()
            fcntl.ioctl(0, termios.TIOCSCTTY, 0)

        wrapper = ('import os,subprocess,sys; '
                   'r=subprocess.run([sys.argv[1],"run",sys.argv[2]]); '
                   'print("FG_RESTORED="+str(os.tcgetpgrp(0)==os.getpgrp()),flush=True); '
                   'sys.exit(r.returncode)')
        with subprocess.Popen([sys.executable, "-c", wrapper, str(BINARY), str(script)],
                              cwd=self.directory, stdin=slave, stdout=slave, stderr=slave,
                              preexec_fn=controlling_terminal) as process:
            output = bytearray()
            deadline = time.monotonic() + 10
            submitted = False
            while time.monotonic() < deadline:
                if select.select([master], [], [], 0.1)[0]:
                    try:
                        chunk = os.read(master, 8192)
                    except OSError as exc:
                        if exc.errno == errno.EIO:
                            break
                        raise
                    if not chunk:
                        break
                    output.extend(chunk)
                    if not submitted and b"PTY_READY" in output:
                        os.write(master, b"terminal-input\n")
                        submitted = True
                if process.poll() is not None and b"FG_RESTORED=" in output:
                    break
            if process.poll() is None:
                process.kill()
            process.wait(timeout=5)
            text = output.decode(errors="replace")
            self.assertEqual(process.returncode, 0, text)
            self.assertIn("PTY:terminal-input", text)
            self.assertIn("FG_RESTORED=True", text)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--binary", type=Path, default=BINARY)
    arguments, remaining = parser.parse_known_args()
    BINARY = arguments.binary.resolve()
    unittest.main(argv=[__file__, *remaining])
