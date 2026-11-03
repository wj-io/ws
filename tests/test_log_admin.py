#!/usr/bin/env python3
"""Real-process acceptance of bounded concurrent log administration."""
from build_paths import default_binary
from contextlib import contextmanager
import argparse
import json
from pathlib import Path
import socket
import subprocess
import tempfile
import time
import unittest

ROOT = Path(__file__).resolve().parents[1]
BINARY = default_binary()


class LogAdminScenarios(unittest.TestCase):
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
    def server(self, iterations=1200):
        with tempfile.TemporaryDirectory(prefix="ws-log-admin-") as temporary:
            directory = Path(temporary)
            module = directory / "modules/worker"
            module.mkdir(parents=True)
            (module / "package.wd").write_text('return {module="worker"}\n')
            (module / "main.lua").write_text('''local module = require "ws.module"
local log = require "ws.log"
return {init=function()
    for i=1,1200 do log.info("business", "tick", i); module.sleep(10) end
end}
'''.replace('1,1200', f'1,{iterations}'))
            config = directory / "runtime.lua"
            config.write_text('return {source_root="modules",modules={worker={entry_script="worker/main.lua"}},start={{name="worker"}}}')
            socket_path = directory / "admin.sock"
            baseline = directory / "logging.yaml"
            baseline.write_text('level: info\n')
            process = subprocess.Popen([str(BINARY), "--admin-socket", str(socket_path), "--log-config", str(baseline),
                                        "--log-watch-ms", "0", str(config)], cwd=directory,
                                       stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, text=True)
            try:
                deadline = time.monotonic() + 4
                while not socket_path.exists():
                    if process.poll() is not None:
                        self.fail(f"ws failed: {process.returncode}\n{process.communicate()[1]}")
                    self.assertLess(time.monotonic(), deadline)
                    time.sleep(.005)
                yield directory, socket_path, baseline, process
            finally:
                if process.poll() is None:
                    process.terminate()
                try:
                    process.communicate(timeout=3)
                except subprocess.TimeoutExpired:
                    process.kill()
                    process.communicate()

    def command(self, directory, socket_path, *arguments, ok=True):
        result = subprocess.run([str(BINARY), "log", "--socket", str(socket_path), *map(str, arguments)],
                                cwd=directory, capture_output=True, text=True, timeout=5)
        self.assertEqual(result.returncode, 0 if ok else 2, result.stdout + result.stderr)
        return json.loads(result.stdout)

    def test_runtime_switch_named_level_mute_and_expiry(self):
        with self.server() as (directory, sock, _baseline, process):
            self.assertTrue(self.command(directory, sock, "status")["ok"])
            self.command(directory, sock, "disable")
            self.assertFalse(self.command(directory, sock, "config")["result"]["enabled"])
            self.command(directory, sock, "enable")
            self.command(directory, sock, "level", "warn", "--name", "business")
            self.assertEqual(self.command(directory, sock, "config")["result"]["names"]["business"]["level"], "warn")
            self.command(directory, sock, "level", "inherit", "--name", "business")
            mute = self.command(directory, sock, "mute", "--duration-ms", "200", "--name", "business", "--module", "worker", "--level", "info")["result"]
            self.assertGreater(mute, 0)
            rules = self.command(directory, sock, "mutes")["result"]
            self.assertEqual(rules[0]["rule"], {"name": "business", "module": "worker", "level": "info"})
            self.assertTrue(self.command(directory, sock, "unmute", "--id", mute)["result"])
            self.assertFalse(self.command(directory, sock, "unmute", "--id", mute)["result"])
            self.command(directory, sock, "mute", "--duration-ms", "40")
            time.sleep(.08)
            self.assertEqual(self.command(directory, sock, "status")["result"]["mutes"], 0)
            self.assertIsNone(process.poll())

    def test_overlay_file_config_reload_and_invalid_candidate(self):
        with self.server() as (directory, sock, baseline, process):
            overlay = directory / "patch.yaml"
            overlay.write_text('enabled: false\nrate_limit:\n  enabled: true\n  rate: 5\n  burst: 2\n')
            self.command(directory, sock, "configure", "--file", overlay)
            config = self.command(directory, sock, "config")["result"]
            self.assertFalse(config["enabled"])
            self.assertEqual(config["rate_limit"]["rate"], 5)
            self.assertTrue(self.command(directory, sock, "status")["result"]["runtime_overrides"])
            overlay.write_text('level: invalid\n')
            rejected = self.command(directory, sock, "configure", "--file", overlay, ok=False)
            self.assertFalse(rejected["ok"])
            self.assertEqual(self.command(directory, sock, "config")["result"]["config_version"], config["config_version"])
            baseline.write_text('level: error\n')
            self.command(directory, sock, "reload")
            self.assertFalse(self.command(directory, sock, "config")["result"]["enabled"], "reload preserves runtime overlay")
            self.command(directory, sock, "reset")
            config = self.command(directory, sock, "config")["result"]
            self.assertTrue(config["enabled"])
            self.assertEqual(config["level"], "error")
            self.assertTrue(self.command(directory, sock, "file-status")["ok"])
            self.assertIsNone(process.poll())

    def test_control_runs_during_collection_and_second_profile_is_rejected(self):
        with self.server() as (directory, sock, _baseline, process):
            profile = subprocess.Popen([str(BINARY), "monitor", "--socket", str(sock), "--profile", "runtime", "--duration-ms", "1200"],
                                       cwd=directory, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
            try:
                time.sleep(.1)
                started = time.monotonic()
                self.assertTrue(self.command(directory, sock, "status")["ok"])
                self.assertLess(time.monotonic() - started, .7, "short command waited for profile completion")
                rejected = subprocess.run([str(BINARY), "monitor", "--socket", str(sock), "--profile", "runtime", "--duration-ms", "20"],
                                          cwd=directory, capture_output=True, text=True, timeout=3)
                self.assertEqual(rejected.returncode, 2, rejected.stdout + rejected.stderr)
                self.assertIn("ADMIN_BUSY", rejected.stderr)
                output, error = profile.communicate(timeout=3)
                self.assertEqual(profile.returncode, 0, output + error)
                self.assertIn("stop=DURATION", output)
                self.assertIsNone(process.poll())
            finally:
                if profile.poll() is None:
                    profile.kill()
                    profile.communicate()

    def test_fragmented_idle_client_does_not_block_controls(self):
        with self.server() as (directory, sock, _baseline, process):
            with socket.socket(socket.AF_UNIX) as stalled:
                stalled.connect(str(sock))
                stalled.sendall(b"\x00\x00")
                self.assertTrue(self.command(directory, sock, "status")["ok"])
                self.assertTrue(self.command(directory, sock, "disable")["ok"])
            self.assertIsNone(process.poll())

    def test_control_states_close_before_logger_on_natural_exit(self):
        with self.server(iterations=30) as (directory, sock, _baseline, process):
            self.assertTrue(self.command(directory, sock, "config")["ok"])
            self.command(directory, sock, "level", "warn")
            _output, error = process.communicate(timeout=3)
            self.assertEqual(process.returncode, 0, error)
            self.assertFalse(sock.exists())

    def test_cli_rejects_unrelated_options_before_connect(self):
        for options in [("mute", "--duration-ms", "0"), ("unmute", "--id", "0"), ("status", "--name", "x"),
                        ("level", "inherit"), ("configure",), ("status", "--duration-ms", "1")]:
            result = subprocess.run([str(BINARY), "log", "--socket", "/tmp/ws-no-such-log-socket", *options], capture_output=True, text=True)
            self.assertEqual(result.returncode, 2)
            self.assertIn("invalid ws log", result.stderr)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--binary", type=Path, default=BINARY)
    arguments, remaining = parser.parse_known_args()
    BINARY = arguments.binary.resolve()
    unittest.main(argv=[__file__, *remaining])
