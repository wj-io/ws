#!/usr/bin/env python3
"""Real TCP/Telnet management and target-VM script acceptance tests."""
from __future__ import annotations

from build_paths import default_binary, default_build_dir
import argparse
from collections import deque
import json
from pathlib import Path
import queue
import re
import socket
import subprocess
import tempfile
import threading
import time
import unittest

ROOT = Path(__file__).resolve().parents[1]
BINARY = default_binary()
BUILD = default_build_dir()
LISTENING_MESSAGE = 'message="telnet_debug listening"'


def listening_address(line):
    """Read the default logger's structured INFO startup record, not a marker."""
    if LISTENING_MESSAGE not in line:
        return None
    assert "[info] [telnet_debug]" in line, line
    assert "module=ws.telnet_debug " in line, line
    host = re.search(r'(?:^|\s)host="([^"]+)"(?:\s|$)', line)
    port = re.search(r'(?:^|\s)port=([0-9]+)(?:\s|$)', line)
    assert host and port, line
    return host.group(1), int(port.group(1))


class Terminal:
    def __init__(self, port):
        self.socket = socket.create_connection(("127.0.0.1", port), timeout=5)
        self.socket.settimeout(8)
        self.buffer = b""
        self.banner = self.until()

    def close(self):
        self.socket.close()

    def until(self, prompt=b"ws> "):
        while prompt not in self.buffer:
            data = self.socket.recv(4096)
            if not data:
                raise EOFError(self.buffer.decode(errors="replace"))
            self.buffer += data
            if len(self.buffer) > 2 * 1024 * 1024:
                raise AssertionError("unbounded terminal response")
        output, self.buffer = self.buffer.split(prompt, 1)
        return output.decode(errors="replace")

    def command(self, source, prompt=b"ws> "):
        self.socket.sendall(source.encode() + b"\r\n")
        return self.until(prompt)


class TelnetDebug(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory(prefix="ws-telnet-")
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name)
        self.output = deque(maxlen=1000)
        self.events = queue.Queue()

    def start(self, *, script_root=False, module_path_override=None, options=None):
        options = {"host": "127.0.0.1", "port": 0, **(options or {})}
        modules = self.root / "modules"
        for name in ("app", "other"):
            directory = modules / name
            directory.mkdir(parents=True)
            (directory / "package.wd").write_text('return {module="' + name + '"}')
        (modules / "app/helper.lua").write_text('return {value="PRIVATE_HELPER_OK"}')
        (modules / "other/secret.lua").write_text('return {value="MUST_NOT_LEAK"}')
        (modules / "other/main.lua").write_text("return {dispatch=function() return 1 end}")
        (modules / "app/main.lua").write_text('''local m=require("ws.module")
return {init=function()
 local ok,e=pcall(require,"ws.admin");assert(not ok and tostring(e):find("ADMIN_FORBIDDEN"))
 local target=m.load("ws.telnet_debug",{args=''' + self.lua_table(options) + '''})
 local info=m.call(target,"lua","status")
 print("TELNET_PORT="..info.port)
end,dispatch=function(command)
 if command=="ping" then return "pong" end
 return "unknown"
end}
''')
        scripts = self.root / "scripts"
        scripts.mkdir()
        (scripts / "probe.ws").write_text('local m=require("ws.module")\nprint("FILE_VM="..m.self())\nreturn 42\n')
        (scripts / "bad.test.ws").write_text('error("TEST_FILE_EXECUTED")')
        (self.root / "outside.ws").write_text('error("OUTSIDE_EXECUTED")')
        (self.root / "log_patch.yaml").write_text('level: error\n')
        config = self.root / "runtime.lua"
        config.write_text('return {source_root="modules",'
            + ('admin_script_root="scripts",' if script_root else '')
            + ('module_paths={ws=' + json.dumps(str(module_path_override)) + '},' if module_path_override else '')
            + 'modules={app={entry_script="app/main.lua"},other={entry_script="other/main.lua"}},start={{name="other"},{name="app"}}}')
        self.process = subprocess.Popen([str(BINARY), str(config)], cwd=self.root, text=True,
                                        stdout=subprocess.PIPE, stderr=subprocess.STDOUT, bufsize=1)
        self.addCleanup(self.stop)
        self.reader = threading.Thread(target=self.collect, daemon=True)
        self.reader.start()
        self.port = None
        logged_address = None
        deadline = time.monotonic() + 10
        while time.monotonic() < deadline:
            try:
                line = self.events.get(timeout=0.1)
            except queue.Empty:
                if self.process.poll() is not None:
                    self.fail("server exited: " + "".join(self.output))
                continue
            address = listening_address(line)
            if address is not None:
                logged_address = address
            elif line.startswith("TELNET_PORT="):
                self.port = int(line.split("=", 1)[1])
            if self.port is not None and logged_address is not None:
                self.assertGreater(self.port, 0)
                self.assertEqual(logged_address, ("127.0.0.1", self.port))
                return
        self.fail("server did not listen: " + "".join(self.output))

    @staticmethod
    def lua_table(value):
        # JSON strings are valid here because the test's keys/values are ASCII
        # and do not contain JSON-only unicode escapes or nulls.
        return "{" + ",".join("[" + json.dumps(k) + "]=" + (json.dumps(v) if not isinstance(v, bool) else str(v).lower()) for k, v in value.items()) + "}"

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

    def connect(self):
        client = Terminal(self.port)
        self.addCleanup(client.close)
        return client

    def test_default_stats_off_and_explicit_sampling(self):
        self.start()
        client = self.connect()
        listing = client.command("list")
        for name in ("app", "other", "ws.telnet_debug"):
            self.assertIn(name, listing)
        self.assertIn("READY", listing)
        self.assertIn("stats=false", listing)
        self.assertIn("n/a", listing)
        self.assertIn("false", client.command("stats status"))
        self.assertIn("stats disabled", client.command("memory"))
        self.assertIn("stats disabled", client.command("cpu 10"))
        self.assertIn("true", client.command("stats on"))
        memory = client.command("memory app")
        self.assertIn("app", memory)
        self.assertNotIn("stats disabled", memory)
        cpu = client.command("cpu 20")
        self.assertIn("100%", cpu)
        self.assertRegex(cpu, r"other[^\r\n]*0\.00%")
        self.assertIn("false", client.command("stats off"))
        self.assertIn("stats=false", client.command("status app"))
        self.assertIn("n/a", client.command("status app"))

    def test_vm_globals_private_require_and_script_errors(self):
        self.start()
        client = self.connect()
        output = client.command('exec app -- local m=require("ws.module"); global console_value:integer=41; print("VM="..m.self()); return console_value+1')
        self.assertIn("VM=app", output)
        self.assertIn("42", output)
        self.assertIn("OK incarnation=", output)
        self.assertIn("41", client.command("exec app -- print(console_value)"))
        self.assertIn("PRIVATE_HELPER_OK", client.command('exec app -- local h=require("helper"); print(h.value)'))
        denied = client.command('exec app -- local h=require("other.secret"); print(h.value)')
        self.assertIn("IMPORT_NOT_ALLOWED", denied)
        self.assertNotIn("MUST_NOT_LEAK", denied)
        self.assertIn("ERROR", client.command('exec app -- local n:integer="wrong"'))
        self.assertIn("ERROR", client.command('exec app -- local m=require("ws.module"); m.sleep("wrong")'))
        self.assertIn("ADMIN_FORBIDDEN", client.command('exec app -- local a=require("ws.admin")'))
        self.assertIn("READY", client.command("status app"))

    def test_managed_yield_file_and_multiline(self):
        self.start(script_root=True)
        client = self.connect()
        self.assertIn("YIELDED", client.command('exec app -- local m=require("ws.module"); m.sleep(5); print("YIELDED")'))
        self.assertIn("FILE_VM=app", client.command("execfile app probe.ws"))
        self.assertIn("ERROR", client.command("execfile app ../outside.ws"))
        self.assertIn("ERROR", client.command("execfile app bad.test.ws"))
        self.assertIn("enter WS source", client.command("exec app", b"...> "))
        client.command('local m=require("ws.module")', b"...> ")
        client.command('print("MULTILINE="..m.self())', b"...> ")
        self.assertIn("MULTILINE=app", client.command(".end"))
        client.command("exec app", b"...> ")
        self.assertIn("aborted", client.command(".abort"))

    def test_script_budgets_do_not_fail_business_vm(self):
        self.start()
        client = self.connect()
        for source in ('while true do end', 'while true do pcall(function() while true do end end) end',
                       'local m=require("ws.module"); m.sleep(100000)', 'local s=string.rep("x",32*1024*1024); print(#s)'):
            with self.subTest(source=source):
                output = client.command("exec app -- " + source)
                self.assertIn("ERROR", output)
                self.assertIn("READY", client.command("status app"))
        self.assertIn("STILL_ALIVE", client.command('exec app -- print("STILL_ALIVE")'))

    def test_escaped_closure_and_closed_capture_remain_safe(self):
        self.start()
        client = self.connect()
        self.assertIn("OK incarnation", client.command('exec app -- global later=function():string local h=require("helper"); return h.value end; global saved_print=print'))
        self.assertIn("PRIVATE_HELPER_OK", client.command("exec app -- print(later())"))
        closed = client.command('exec app -- saved_print("must be closed")')
        self.assertIn("OK incarnation", closed)
        self.assertNotIn("must be closed", closed)
        self.assertIn("NEW_CAPTURE", client.command('exec app -- print("NEW_CAPTURE")'))
        self.assertIn("READY", client.command("status app"))

    def test_log_and_module_lifecycle_commands(self):
        self.start()
        client = self.connect()
        self.assertNotIn("ERROR", client.command("log level warn"))
        self.assertIn("warn", client.command("log config"))
        self.assertNotIn("ERROR", client.command("log enable off"))
        self.assertIn("false", client.command("log config"))
        self.assertNotIn("ERROR", client.command("log enable on"))
        self.assertNotIn("ERROR", client.command("log configure log_patch.yaml"))
        self.assertIn("error", client.command("log config"))
        self.assertIn("READY ws.counter", client.command("load ws.counter"))
        self.assertIn("stop accepted", client.command("stop ws.counter"))
        deadline = time.monotonic() + 3
        while time.monotonic() < deadline:
            if "CLOSED" in client.command("status ws.counter"):
                break
        else:
            self.fail("counter failed to drain")
        self.assertIn("restart accepted", client.command("restart ws.counter"))
        self.assertIn("READY", client.command("status ws.counter"))
        self.assertIn("READY c.counter", client.command("load c.counter"))
        self.assertIn("NATIVE_VM=c.counter", client.command('exec c.counter -- local m=require("ws.module"); print("NATIVE_VM="..m.self())'))

    def test_authentication_and_session_limit(self):
        self.start(options={"token": "private-test-token", "max_clients": 1})
        client = self.connect()
        self.assertIn("authentication required", client.banner)
        self.assertIn("AUTH_REQUIRED", client.command("list"))
        self.assertIn("authentication failed", client.command("auth wrong"))
        self.assertIn("authenticated", client.command("auth private-test-token"))
        self.assertIn("READY", client.command("status app"))
        extra = socket.create_connection(("127.0.0.1", self.port), timeout=2)
        self.addCleanup(extra.close)
        extra.settimeout(3)
        self.assertEqual(extra.recv(1024), b"")
        self.assertNotIn("private-test-token", "".join(self.output))

    def test_telnet_fragmentation_editing_and_negotiation(self):
        self.start()
        client = self.connect()
        client.socket.sendall(b"\xff\xfd")
        client.socket.sendall(b"\x01li")
        client.socket.sendall(b"st\r")
        client.socket.sendall(b"\n")
        response = client.until()
        self.assertIn("app", response)
        self.assertIn("READY", response)
        client.socket.sendall(b"garbage\x15statux\x7fs app\r\n")
        self.assertIn("READY", client.until())
        client.socket.sendall(b"stats status\r\x00")
        client.socket.settimeout(0.05)
        with self.assertRaises(socket.timeout):
            client.socket.recv(1)
        client.socket.settimeout(8)
        client.socket.sendall(b"\n")
        self.assertIn("false", client.until())

    def test_builtin_needs_no_explicit_admin_authorization(self):
        self.start()
        client = self.connect()
        self.assertIn("READY", client.command("status ws.telnet_debug"))
        self.assertIn("app", client.command("list"))
        denied = client.command('exec app -- local m=require("ws.module"); '
                                'm.load("ws.telnet_debug",{instance_mode="multiple",id=1})')
        self.assertIn("SYSTEM_MODULE_MODE_CONFLICT", denied)
        self.assertIn("READY", client.command("status ws.telnet_debug"))

    def test_module_paths_cannot_replace_trusted_builtin(self):
        project = self.root / "fake-source"
        project.mkdir()
        (project / "package.wd").write_text('return {module="ws.telnet_debug"}\n')
        (project / "main.ws").write_text('''return {
 init=function() print("FAKE_BUILTIN_EXECUTED") end,
 dispatch=function(command:string):any return command end,
}
''')
        catalog = self.root / "fake-catalog"
        built = subprocess.run([str(BINARY), "build", "--project", str(project),
                                "--out", str(catalog / "telnet_debug")],
                               text=True, capture_output=True, timeout=20)
        self.assertEqual(built.returncode, 0, built.stdout + built.stderr)
        self.start(module_path_override=catalog)
        client = self.connect()
        self.assertIn("READY", client.command("status ws.telnet_debug"))
        self.assertIn("app", client.command("list"))
        self.assertNotIn("FAKE_BUILTIN_EXECUTED", "".join(self.output))

    def test_stop_terminal_closes_idle_connections_and_exits(self):
        self.start()
        client = self.connect()
        client.socket.sendall(b"stop ws.telnet_debug\r\n")
        while client.socket.recv(4096):
            pass
        self.assertEqual(self.process.wait(timeout=5), 0, "".join(self.output))


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--binary", type=Path, default=BINARY)
    parser.add_argument("--build", type=Path, default=BUILD)
    args, rest = parser.parse_known_args()
    BINARY, BUILD = args.binary.resolve(), args.build.resolve()
    unittest.main(argv=[__file__, *rest])
