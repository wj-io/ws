#!/usr/bin/env python3
"""Built-in system-module startup, aliases and reserved-name boundaries."""
from __future__ import annotations

from build_paths import default_binary
import argparse
from collections import deque
import errno
import json
from pathlib import Path
import queue
import socket
import subprocess
import tempfile
import threading
import time
import unittest

import test_telnet_debug as telnet

BINARY = default_binary()


class SystemModules(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory(prefix="ws-system-modules-")
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name).resolve()
        self.output = deque(maxlen=1000)
        self.events = queue.Queue()

    def require_default_port(self):
        with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as probe:
            probe.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
            try:
                probe.bind(("127.0.0.1", 32323))
            except OSError as error:
                if error.errno == errno.EADDRINUSE:
                    self.skipTest("the user's loopback port 32323 is already in use")
                raise

    def configuration(self, reserved_name=None):
        app = self.root / "modules/app"
        app.mkdir(parents=True)
        (app / "package.wd").write_text('return {module="app"}\n')
        (app / "main.lua").write_text('''local module=require("ws.module")
return {init=function()
 local ok,e=pcall(require,"ws.admin")
 assert(not ok and tostring(e):find("ADMIN_FORBIDDEN"))
 print("APP_READY")
end,dispatch=function() return "pong" end}
''')
        name = reserved_name or "app"
        config = self.root / "runtime.lua"
        config.write_text('return {source_root="modules",modules={[' + json.dumps(name)
                          + ']={entry_script="app/main.lua"}},start={{name='
                          + json.dumps(name) + '}}}\n')
        return config

    def collect(self):
        for line in self.process.stdout:
            self.output.append(line)
            self.events.put(line)

    def stop(self):
        if self.process.poll() is None:
            self.process.terminate()
            try:
                self.process.wait(timeout=3)
            except subprocess.TimeoutExpired:
                self.process.kill()
                self.process.wait(timeout=3)
        self.reader.join(timeout=1)
        self.process.stdout.close()

    def start(self, arguments):
        self.require_default_port()
        self.process = subprocess.Popen([str(BINARY), *map(str, arguments)], cwd=self.root,
                                        text=True, stdout=subprocess.PIPE,
                                        stderr=subprocess.STDOUT, bufsize=1)
        self.reader = threading.Thread(target=self.collect, daemon=True)
        self.reader.start()
        self.addCleanup(self.stop)
        deadline = time.monotonic() + 12
        while time.monotonic() < deadline:
            try:
                line = self.events.get(timeout=0.1)
            except queue.Empty:
                if self.process.poll() is not None:
                    self.fail("system module exited: " + "".join(self.output))
                continue
            address = telnet.listening_address(line)
            if address is not None:
                self.assertEqual(address, ("127.0.0.1", 32323))
                client = telnet.Terminal(32323)
                self.addCleanup(client.close)
                return client
        self.fail("system module did not listen: " + "".join(self.output))

    def test_configless_alias_uses_default_port_and_has_admin(self):
        # A configless system module must not capture or compile arbitrary cwd
        # business sources merely to start its trusted shipped implementation.
        (self.root / "unrelated.ws").write_text('this is deliberately invalid WS source\n')
        client = self.start(["--mod", "telnet_debug"])
        self.assertIn("READY", client.command("status ws.telnet_debug"))
        self.assertIn("stats=false", client.command("list"))
        self.assertNotIn("ERROR", client.command("log level warn"))
        output = client.command('exec ws.telnet_debug -- global cli_value:integer=41; '
                                'local m=require("ws.module"); m.sleep(5); '
                                'print("CONFIGLESS="..m.self()); return cli_value+1')
        self.assertIn("CONFIGLESS=ws.telnet_debug", output)
        self.assertIn("42", output)
        self.assertIn("41", client.command("exec ws.telnet_debug -- print(cli_value)"))
        self.assertIn("READY c.counter", client.command("load c.counter"))
        native = client.command('exec c.counter -- local m=require("ws.module"); '
                                'print("BARE_NATIVE="..m.self()); '
                                'return m.call("c.counter","lua","add",9)')
        self.assertIn("BARE_NATIVE=c.counter", native)
        self.assertIn("9", native)
        self.assertIn("READY ws.counter", client.command("load ws.counter"))

    def test_canonical_mod_with_config_executes_in_target_vm(self):
        config = self.configuration()
        client = self.start(["--mod", "ws.telnet_debug", config])
        self.assertIn("READY", client.command("status app"))
        self.assertIn("warn", client.command("log level warn") + client.command("log config"))
        output = client.command('exec app -- global cli_value:integer=73; '
                                'local m=require("ws.module"); m.sleep(5); '
                                'print("TARGET="..m.self()); return cli_value')
        self.assertIn("TARGET=app", output)
        self.assertIn("73", output)
        self.assertIn("73", client.command("exec app -- print(cli_value)"))
        self.assertIn("ADMIN_FORBIDDEN", client.command('exec app -- local a=require("ws.admin")'))

    def test_repeated_aliases_initialize_one_canonical_singleton(self):
        client = self.start(["--mod", "telnet_debug", "--mod", "ws.telnet_debug"])
        listing = client.command("list")
        self.assertEqual(listing.count("ws.telnet_debug state="), 1, listing)
        self.assertEqual(sum(telnet.LISTENING_MESSAGE in line for line in self.output), 1)

    def test_startup_failure_exits_with_a_live_business_task(self):
        with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as occupied:
            occupied.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
            try:
                occupied.bind(("127.0.0.1", 32323))
            except OSError as error:
                if error.errno == errno.EADDRINUSE:
                    self.skipTest("the user's loopback port 32323 is already in use")
                raise
            occupied.listen(1)
            config = self.configuration()
            (self.root / "modules/app/main.lua").write_text('''local module=require("ws.module")
return {init=function()
 module.spawn_child(function() while true do module.sleep(10) end end)
 print("APP_LIVE_CHILD")
end}
''')
            result = subprocess.run([str(BINARY), "--mod", "telnet_debug", str(config)],
                                    cwd=self.root, text=True, capture_output=True, timeout=5)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("ws.telnet_debug", result.stdout + result.stderr)
        self.assertNotIn(telnet.LISTENING_MESSAGE, result.stdout + result.stderr)

    def test_config_cannot_claim_a_reserved_system_name(self):
        for name in ("telnet_debug", "ws.telnet_debug"):
            with self.subTest(name=name):
                case = self.root / name
                case.mkdir()
                original = self.root
                self.root = case
                try:
                    config = self.configuration(reserved_name=name)
                    result = subprocess.run([str(BINARY), str(config)], cwd=self.root,
                                            text=True, capture_output=True, timeout=10)
                finally:
                    self.root = original
                self.assertNotEqual(result.returncode, 0)
                self.assertIn("SYSTEM_MODULE_NAME_RESERVED", result.stdout + result.stderr)

    def test_unknown_mod_is_rejected_before_startup(self):
        result = subprocess.run([str(BINARY), "--mod", "telnet_debug", "--mod", "not_a_system_module"], cwd=self.root,
                                text=True, capture_output=True, timeout=10)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("SYSTEM_MODULE_UNKNOWN", result.stdout + result.stderr)
        self.assertNotIn(telnet.LISTENING_MESSAGE, result.stdout + result.stderr)


if __name__ == "__main__":
    arguments = argparse.ArgumentParser()
    arguments.add_argument("--binary", type=Path, default=BINARY)
    options, remaining = arguments.parse_known_args()
    BINARY = options.binary.resolve()
    unittest.main(argv=[__file__, *remaining])
