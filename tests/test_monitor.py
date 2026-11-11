#!/usr/bin/env python3
"""Real-process acceptance for opt-in, bounded online diagnostics."""

from __future__ import annotations

from build_paths import default_binary
import argparse
from contextlib import contextmanager
import json
from pathlib import Path
import stat
import socket as unix_socket
import struct
import subprocess
import tempfile
import time
import unittest


ROOT = Path(__file__).resolve().parents[1]
BINARY = default_binary()

BUSY = """
local module = require 'ws.module'
local function slow_function(n)
    local x = 1
    for i = 1, n do x = (x + i) % 1000003 end
    return x
end
"""


class OnlineMonitorScenarios(unittest.TestCase):
    maxDiff = None

    def test_coroutine_observation_oom_uses_active_protected_frame(self):
        driver = BINARY.parents[1] / "tests/test_runtime_faults"
        self.assertTrue(driver.is_file(), "build the test_runtime_faults target first")
        with tempfile.TemporaryDirectory(prefix="ws-of-") as temporary:
            directory = Path(temporary)
            (directory / "package.wd").write_text('return {module="worker"}')
            (directory / "main.lua").write_text('''local m=require "ws.module"
return {init=function()
  local co=coroutine.create(function() return 7 end)
  assert(coroutine.resume(co))
  m.spawn_child(function() m.sleep(0) end)
end}
''')
            config=directory / "runtime.lua"
            config.write_text('return {source_root=".",modules={worker={entry_script="main.lua"}},start={{name="worker"}}}')
            sock=directory / "a.sock"
            result=subprocess.run([str(driver),str(config),str(sock)],stdout=subprocess.PIPE,
                                  stderr=subprocess.DEVNULL,text=True,timeout=30)
            self.assertEqual(result.returncode,0,result.stdout)
            self.assertIn("allocation failures",result.stdout)
            self.assertFalse(sock.exists())

    @contextmanager
    def server(self, body: str):
        with tempfile.TemporaryDirectory(prefix="ws-monitor-") as temporary:
            directory = Path(temporary)
            sources = directory / "modules" / "worker"
            sources.mkdir(parents=True)
            (sources / "package.wd").write_text('return {module="worker"}\n')
            (sources / "main.lua").write_text(BUSY + body)
            config = directory / "runtime.lua"
            config.write_text('return {source_root="modules",modules={worker={entry_script="worker/main.lua"}},start={{name="worker"}}}\n')
            socket = directory / "admin.sock"
            process = subprocess.Popen(
                [str(BINARY), "--admin-socket", str(socket), str(config)],
                cwd=directory,
                stdout=subprocess.PIPE,
                stderr=subprocess.PIPE,
                text=True,
            )
            try:
                deadline = time.monotonic() + 4
                while not socket.exists():
                    if process.poll() is not None:
                        output, error = process.communicate()
                        self.fail(f"server exited before socket: {process.returncode}\n{output}\n{error}")
                    self.assertLess(time.monotonic(), deadline, "admin socket did not appear")
                    time.sleep(0.005)
                self.assertEqual(stat.S_IMODE(socket.stat().st_mode), 0o600)
                yield directory, socket, process
            finally:
                if process.poll() is None:
                    process.terminate()
                    try:
                        process.communicate(timeout=2)
                    except subprocess.TimeoutExpired:
                        process.kill()
                        process.communicate(timeout=2)
                else:
                    process.communicate()

    def monitor(self, directory: Path, socket: Path, *options: str):
        return subprocess.run(
            [str(BINARY), "monitor", "--socket", str(socket), *options],
            cwd=directory,
            capture_output=True,
            text=True,
            timeout=12,
            check=False,
        )

    def assert_ok(self, result: subprocess.CompletedProcess[str]):
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn("online profile:", result.stdout)

    def test_removed_log_protocol_is_rejected(self):
        with self.server("return {init=function() for i=1,500 do module.sleep(10) end end}") as (directory, path, _process):
            # The internal codec uses native uint32 string lengths; transport
            # frames use network byte order. Send the former action=log frame.
            def string(value):
                data = value.encode()
                return b"\x05" + struct.pack("=I", len(data)) + data

            payload = b"\x06" + string("action") + string("log") + string("op") + string("set_enabled") + string("enabled") + b"\x01\x07"
            with unix_socket.socket(unix_socket.AF_UNIX) as client:
                client.settimeout(3)
                client.connect(str(path))
                client.sendall(struct.pack("!I", len(payload)) + payload)
                response = bytearray()
                while True:
                    chunk = client.recv(4096)
                    if not chunk:
                        break
                    response.extend(chunk)
                self.assertIn(b"INVALID_ADMIN_ACTION", response)
            self.assert_ok(self.monitor(directory, path, "--duration-ms", "20"))

    def test_fragmented_client_does_not_block_collection(self):
        with self.server("return {init=function() for i=1,500 do module.sleep(10) end end}") as (directory, path, _process):
            with unix_socket.socket(unix_socket.AF_UNIX) as stalled:
                stalled.connect(str(path))
                stalled.sendall(b"\x00\x00")
                self.assert_ok(self.monitor(directory, path, "--duration-ms", "20"))

    def test_second_collection_is_rejected_without_stopping_first(self):
        with self.server("return {init=function() for i=1,500 do module.sleep(10) end end}") as (directory, path, _process):
            profile = subprocess.Popen([str(BINARY), "monitor", "--socket", str(path), "--duration-ms", "1200"],
                                       cwd=directory, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
            try:
                time.sleep(.15)
                rejected = self.monitor(directory, path, "--duration-ms", "20")
                self.assertEqual(rejected.returncode, 2, rejected.stdout + rejected.stderr)
                self.assertIn("ADMIN_BUSY", rejected.stderr)
                output, error = profile.communicate(timeout=3)
                self.assertEqual(profile.returncode, 0, output + error)
                self.assertIn("stop=DURATION", output)
            finally:
                if profile.poll() is None:
                    profile.kill()
                    profile.communicate()

    def test_cli_validation_and_existing_path(self):
        result = subprocess.run([str(BINARY), "monitor", "--help"], capture_output=True, text=True)
        self.assertIn("--max-cpu-percent", result.stdout)
        for args in (
            ["--duration-ms", "0"],
            ["--max-profile-mb", "0"],
            ["--max-cpu-percent", "nan"],
            ["--profile", "invalid"],
        ):
            result = subprocess.run([str(BINARY), "monitor", "--socket", "/tmp/ws-no-such-socket", *args], capture_output=True, text=True)
            self.assertEqual(result.returncode, 2, result.stdout + result.stderr)
        with tempfile.TemporaryDirectory(prefix="ws-monitor-path-") as temporary:
            directory = Path(temporary)
            existing = directory / "admin.sock"
            existing.write_text("keep this file")
            result = subprocess.run([str(BINARY), "--admin-socket", str(existing), "missing.lua"], capture_output=True, text=True)
            self.assertEqual(result.returncode, 2)
            self.assertIn("ADMIN_SOCKET_EXISTS", result.stderr)
            self.assertEqual(existing.read_text(), "keep this file")

    def test_default_monitor_creates_no_report(self):
        with self.server("return {init=function() for i=1,400 do module.sleep(10) end end}") as (directory, socket, process):
            before = set(directory.rglob("*"))
            result = self.monitor(directory, socket, "--profile", "runtime", "--duration-ms", "30")
            self.assert_ok(result)
            self.assertEqual(set(directory.rglob("*")), before)
            self.assertIsNone(process.poll())

    def test_busy_lua_can_start_and_stop_sampling(self):
        with self.server("return {init=function() slow_function(800000000) end}") as (directory, socket, process):
            report = directory / "sample-report"
            started = time.monotonic()
            result = self.monitor(directory, socket, "--duration-ms", "60", "--report-dir", str(report))
            self.assert_ok(result)
            self.assertLess(time.monotonic() - started, 4)
            self.assertIsNone(process.poll(), "service must continue after diagnostic session")
            summary = json.loads((report / "summary.json").read_text())
            profile = summary["results"][0]["profile"]
            self.assertEqual(profile["mode"], "lua-samples")
            self.assertGreater(profile["observed_samples"], 0)
            self.assertEqual(profile["speedscope"]["profiles"][0]["unit"], "none")
            self.assertTrue((report / "index.html").is_file())
            self.assertTrue(any((report / "exports").glob("*.speedscope.json")))

    def test_calls_report_has_completed_and_observed_functions(self):
        body = "return {init=function() for i=1,300 do slow_function(300000); module.sleep(5) end end}"
        with self.server(body) as (directory, socket, process):
            report = directory / "calls-report"
            result = self.monitor(directory, socket, "--profile", "calls", "--duration-ms", "100", "--profile-filter", "worker/main.lua:*", "--report-dir", str(report))
            self.assert_ok(result)
            profile = json.loads((report / "summary.json").read_text())["results"][0]["profile"]
            self.assertNotIn("speedscope", profile)
            frames = [f for f in profile["frames"] if f["file"] == "worker/main.lua"]
            self.assertTrue(frames)
            self.assertTrue(any(f["observed_running_ns"] > 0 for f in frames))
            self.assertTrue(any(i["status"] == "complete" for i in profile["invocations"]))
            self.assertIsNone(process.poll())

    def test_existing_nested_coroutine_can_be_sampled(self):
        body = "return {init=function() local co=coroutine.create(function() slow_function(800000000) end); assert(coroutine.resume(co)) end}"
        with self.server(body) as (directory, socket, process):
            report = directory / "nested-report"
            result = self.monitor(directory, socket, "--duration-ms", "30", "--report-dir", str(report))
            self.assert_ok(result)
            profile = json.loads((report / "summary.json").read_text())["results"][0]["profile"]
            self.assertGreater(profile["observed_samples"], 0)
            self.assertEqual(profile["unknown_coroutines"], 0)
            self.assertIsNone(process.poll())

    def test_slow_threshold_separates_completed_and_incomplete(self):
        with self.server("return {init=function() slow_function(800000000) end}") as (directory, socket, process):
            report = directory / "slow-report"
            result = self.monitor(directory, socket, "--duration-ms", "50", "--slow-ms", "1", "--report-dir", str(report))
            self.assert_ok(result)
            self.assertIn("mode=calls", result.stdout)
            self.assertIn("slow functions >= 1 ms", result.stdout)
            profile = json.loads((report / "summary.json").read_text())["results"][0]["profile"]
            self.assertEqual(profile["slow_threshold_ms"], 1)
            self.assertTrue(profile["slow_functions"])
            self.assertTrue(any(f["max_incomplete_ns"] >= 1000000 for f in profile["slow_functions"]))
            self.assertIsNone(process.poll())

    def test_memory_guards_refuse_without_stopping_service(self):
        with self.server("return {init=function() for i=1,500 do module.sleep(10) end end}") as (directory, socket, process):
            for args, reason in (
                (["--max-profile-mb", "1"], "PROFILE_MEMORY_LIMIT"),
                (["--max-rss-mb", "1"], "RSS_LIMIT"),
            ):
                result = self.monitor(directory, socket, "--duration-ms", "20", *args)
                self.assertEqual(result.returncode, 3, result.stdout + result.stderr)
                self.assertIn(reason, result.stderr)
                self.assertIsNone(process.poll())
            self.assert_ok(self.monitor(directory, socket, "--profile", "runtime", "--duration-ms", "20"))

    def test_cpu_guard_stops_collection_and_next_session_works(self):
        body = "return {init=function() module.sleep(1100); slow_function(800000000) end}"
        with self.server(body) as (directory, socket, process):
            time.sleep(0.65)  # Establish a low-CPU baseline before the busy phase.
            report = directory / "cpu-report"
            result = self.monitor(directory, socket, "--duration-ms", "3000", "--max-cpu-percent", "20", "--report-dir", str(report))
            self.assert_ok(result)
            self.assertIn("CPU_LIMIT", result.stdout)
            profile = json.loads((report / "summary.json").read_text())["results"][0]["profile"]
            self.assertEqual(profile["status"], "PARTIAL")
            self.assertEqual(profile["stop_reason"], "CPU_LIMIT")
            self.assertGreater(profile["observed_process_cpu_percent"], 20)
            self.assertIsNone(process.poll())
            self.assert_ok(self.monitor(directory, socket, "--profile", "runtime", "--duration-ms", "20"))

    def test_rss_growth_stops_without_building_large_snapshot(self):
        body = "return {init=function() module.sleep(1300); local data=string.rep('x',96*1024*1024); for i=1,700 do module.sleep(10) end; return #data end}"
        with self.server(body) as (directory, socket, process):
            baseline = directory / "rss-baseline"
            self.assert_ok(self.monitor(directory, socket, "--profile", "runtime", "--duration-ms", "20", "--report-dir", str(baseline)))
            first = json.loads((baseline / "summary.json").read_text())["results"][0]["profile"]
            rss_limit_mb = first["observed_rss_bytes"] // (1024*1024) + 32
            report = directory / "rss-report"
            result = self.monitor(directory, socket, "--profile", "calls", "--duration-ms", "3000", "--max-rss-mb", str(rss_limit_mb), "--report-dir", str(report))
            self.assert_ok(result)
            self.assertIn("RSS_LIMIT", result.stdout)
            profile = json.loads((report / "summary.json").read_text())["results"][0]["profile"]
            self.assertEqual(profile["stop_reason"], "RSS_LIMIT")
            self.assertEqual(profile["status"], "PARTIAL")
            self.assertTrue(profile["snapshot_omitted_for_memory"])
            self.assertNotIn("frames", profile)
            self.assertIsNone(process.poll())
            self.assert_ok(self.monitor(directory, socket, "--profile", "runtime", "--duration-ms", "20"))

    def test_disconnected_client_releases_session(self):
        with self.server("return {init=function() slow_function(800000000) end}") as (directory, socket, process):
            client = subprocess.Popen([str(BINARY), "monitor", "--socket", str(socket), "--duration-ms", "5000"], cwd=directory, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
            try:
                time.sleep(0.2)
                client.terminate()
                client.communicate(timeout=2)
            finally:
                if client.poll() is None:
                    client.kill()
                    client.communicate()
            time.sleep(0.05)
            self.assert_ok(self.monitor(directory, socket, "--profile", "runtime", "--duration-ms", "30"))
            self.assertIsNone(process.poll())

    def test_normal_shutdown_unlinks_own_socket(self):
        with self.server("return {init=function() module.sleep(100) end}") as (_directory, socket, process):
            output, error = process.communicate(timeout=3)
            self.assertEqual(process.returncode, 0, output + error)
            self.assertFalse(socket.exists())


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--binary", type=Path, default=BINARY)
    arguments, remaining = parser.parse_known_args()
    BINARY = arguments.binary.resolve()
    unittest.main(argv=[__file__, *remaining])
