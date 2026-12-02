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
        while True:
            # A line redraw repeats the prompt; it is not command completion.
            self.buffer=self.buffer.replace(b"\r\x1b[2K"+prompt,b"\r\x1b[2K")
            if prompt in self.buffer:break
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

    def start(self, *, script_root=False, module_path_override=None, options=None,
              conf_text=None, conf_format="yaml", conf_reader="open",
              include_default_args=True, expect_failure=False):
        options = {**({"host": "127.0.0.1", "port": 0} if include_default_args else {}), **(options or {})}
        preload = ""
        if conf_text is not None:
            self.conf_path = self.root / ("terminal." + conf_format)
            self.conf_path.write_text(conf_text)
            filename = json.dumps(self.conf_path.name)
            if conf_reader == "open":
                preload = "settings=assert(conf.open(" + filename + "))"
            else:
                preload = "local loaded,problem,handle=conf.load(" + filename + ",{});assert(loaded,problem);settings=assert(handle)"
        modules = self.root / "modules"
        for name in ("app", "other"):
            directory = modules / name
            directory.mkdir(parents=True)
            (directory / "package.wd").write_text('return {module="' + name + '"}')
        (modules / "app/helper.lua").write_text('return {value="PRIVATE_HELPER_OK"}')
        (modules / "other/secret.lua").write_text('return {value="MUST_NOT_LEAK"}')
        (modules / "other/main.lua").write_text("return {dispatch=function() return 1 end}")
        (modules / "app/main.lua").write_text('''local m=require("ws.module")
local conf=require("ws.conf")
local settings
return {init=function()
 local ok,e=pcall(require,"ws.admin");assert(not ok and tostring(e):find("ADMIN_FORBIDDEN"))
 ''' + preload + '''
 local target=m.load("ws.telnet_debug",{args=''' + self.lua_table(options) + '''})
 local info=m.call(target,"lua","status")
 print("TELNET_PORT="..info.port)
end,dispatch=function(command)
 if command=="ping" then return "pong" end
 if command=="reload_conf" then assert(settings,"configuration was not opened");return settings:reload(true) end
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
        if expect_failure:
            code = self.process.wait(timeout=10)
            self.reader.join(timeout=1)
            self.assertNotEqual(code, 0, "".join(self.output))
            self.assertFalse(any(listening_address(line) is not None for line in self.output), "".join(self.output))
            return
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

    def terminal_options(self, client):
        output = client.command('exec app -- local m=require("ws.module"); local s=m.call("ws.telnet_debug","lua","status") as {string:any}; '
                                'print("TERMINAL_OPTIONS",s.host,s.port,s.max_clients,s.auth_required,s.max_line_bytes,s.max_output_bytes)')
        self.assertIn("OK incarnation=", output)
        found = re.search(r"TERMINAL_OPTIONS\t([^\r\n]+)", output)
        self.assertIsNotNone(found, output)
        host, port, clients, auth, line, maximum = found.group(1).split("\t")
        return {"host": host, "port": int(port), "max_clients": int(clients), "auth_required": auth == "true",
                "max_line_bytes": int(line), "max_output_bytes": int(maximum)}

    @staticmethod
    def unused_port():
        with socket.socket() as probe:
            probe.bind(("127.0.0.1", 0))
            return probe.getsockname()[1]

    def restart_terminal(self, client):
        client.socket.sendall(b"restart ws.telnet_debug\r\n")
        while client.socket.recv(4096):
            pass
        deadline = time.monotonic() + 10
        while time.monotonic() < deadline:
            try:
                line = self.events.get(timeout=.1)
            except queue.Empty:
                if self.process.poll() is not None:
                    self.fail("terminal restart exited: " + "".join(self.output))
                continue
            address = listening_address(line)
            if address is not None:
                self.port = address[1]
                return self.connect()
        self.fail("terminal did not bind after restart: " + "".join(self.output))

    def test_conf_open_section_supplies_default_options_and_new_token(self):
        self.start(include_default_args=False, conf_text="telnet_debug:\n  port: 0\n  max_clients: 3\n  token: section-only-token\n")
        client = self.connect()
        self.assertIn("authentication required", client.banner)
        self.assertIn("authenticated", client.command("auth section-only-token"))
        status = self.terminal_options(client)
        self.assertEqual(status["max_clients"], 3)
        self.assertEqual(status["host"], "127.0.0.1")
        self.assertTrue(status["auth_required"])
        self.assertNotIn("section-only-token", "".join(self.output))

    def test_conf_load_ini_section_overrides_explicit_arguments(self):
        section_port = self.unused_port()
        self.start(options={"host": "127.0.0.2", "port": 1, "max_clients": 1, "token": "original-argument-token"},
                   conf_reader="load", conf_format="ini",
                   conf_text=f"[telnet_debug]\nhost=127.0.0.1\nport={section_port}\nmax_clients=3\ntoken=section-priority-token\n")
        self.assertEqual(self.port, section_port)
        client = self.connect()
        self.assertIn("authentication failed", client.command("auth original-argument-token"))
        self.assertIn("authenticated", client.command("auth section-priority-token"))
        status = self.terminal_options(client)
        self.assertEqual(status["host"], "127.0.0.1")
        self.assertEqual(status["max_clients"], 3)

    def test_missing_telnet_section_ignores_http_section_and_keeps_args_and_defaults(self):
        self.start(options={"max_line_bytes": 4096},
                   conf_text="http_debug:\n  port: 1\n  token: http-only-token\n")
        client = self.connect()
        status = self.terminal_options(client)
        self.assertEqual(status["max_clients"], 4)
        self.assertEqual(status["max_line_bytes"], 4096)
        self.assertEqual(status["max_output_bytes"], 65536)
        self.assertFalse(status["auth_required"])

    def test_invalid_cached_conf_section_is_not_ignored_as_missing(self):
        port = self.unused_port()
        self.start(options={"port": port}, conf_text="telnet_debug:\n  port: not-an-integer\n", expect_failure=True)
        with self.assertRaises(OSError):
            socket.create_connection(("127.0.0.1", port), timeout=.3)
        self.assertRegex("".join(self.output), r"CONF_|invalid telnet")

    def test_unknown_section_option_is_rejected_before_binding(self):
        self.start(conf_text="telnet_debug:\n  port: 0\n  unexpected_option: true\n", expect_failure=True)
        self.assertIn("unknown telnet option", "".join(self.output))

    def test_conf_reload_applies_only_after_restart_and_preserves_original_load_args(self):
        self.start(options={"max_clients": 2, "token": "original-argument-token"},
                   conf_text="telnet_debug:\n  port: 0\n  max_clients: 3\n  token: first-section-token\n")
        client = self.connect()
        self.assertIn("authenticated", client.command("auth first-section-token"))
        original_port = self.port
        next_port = self.unused_port()
        self.conf_path.write_text(f"telnet_debug:\n  port: {next_port}\n  max_clients: 5\n  token: next-section-token\n")
        reloaded = client.command('exec app -- local m=require("ws.module"); return m.call("app","lua","reload_conf")')
        self.assertIn("OK incarnation=", reloaded)
        before = self.terminal_options(client)
        self.assertEqual(before["port"], original_port)
        self.assertEqual(before["max_clients"], 3)
        repeated = client.command('exec app -- local m=require("ws.module"); return m.load("ws.telnet_debug")')
        self.assertIn("OK incarnation=", repeated)
        self.assertEqual(self.terminal_options(client), before)
        self.assertEqual(sum(listening_address(line) is not None for line in self.output), 1)
        client = self.restart_terminal(client)
        self.assertEqual(self.port, next_port)
        self.assertIn("authenticated", client.command("auth next-section-token"))
        self.assertEqual(self.terminal_options(client)["max_clients"], 5)
        self.conf_path.write_text("other:\n  enabled: true\n")
        reloaded = client.command('exec app -- local m=require("ws.module"); return m.call("app","lua","reload_conf")')
        self.assertIn("OK incarnation=", reloaded)
        client = self.restart_terminal(client)
        self.assertIn("authenticated", client.command("auth original-argument-token"))
        restored = self.terminal_options(client)
        self.assertEqual(restored["max_clients"], 2)
        self.assertEqual(restored["host"], "127.0.0.1")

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

        def incarnation(status):
            match = re.search(r"incarnation=(\d+)", status)
            self.assertIsNotNone(match, status)
            return int(match.group(1))

        def await_restart(previous):
            deadline = time.monotonic() + 10
            last = ""
            while time.monotonic() < deadline:
                last = client.command("status ws.counter")
                if "state=READY" in last and "restart_pending=false" in last and incarnation(last) != previous:
                    return
                if "restart_pending=false" in last and "restart_error=" in last:
                    self.fail("counter restart preparation failed: " + last)
                time.sleep(0.01)
            self.fail("counter restart did not reach a new READY VM: " + last)

        previous = incarnation(client.command("status ws.counter"))
        self.assertIn("restart accepted", client.command("restart ws.counter"))
        await_restart(previous)
        previous = incarnation(client.command("status ws.counter"))
        self.assertIn("stop accepted", client.command("stop ws.counter"))
        deadline = time.monotonic() + 3
        while time.monotonic() < deadline:
            if "CLOSED" in client.command("status ws.counter"):
                break
        else:
            self.fail("counter failed to drain")
        self.assertIn("restart accepted", client.command("restart ws.counter"))
        await_restart(previous)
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
        # Character-mode Telnet Enter may send CR-NUL or just CR.
        for suffix in (b"\r\x00", b"\r"):
            client.socket.sendall(b"stats status" + suffix)
            self.assertIn("false", client.until())
        # A delayed NVT suffix must not submit a second (empty) command.
        client.socket.sendall(b"\x00")
        client.socket.settimeout(0.1)
        with self.assertRaises(socket.timeout):
            client.socket.recv(4096)
        client.socket.settimeout(8)
        self.assertIn("READY", client.command("status app"))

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


    def test_debug_tools_share_http_and_terminal_callbacks(self):
        self.start()
        client=self.connect()
        source='local t=require("ws.debug"); local calls:integer=0; t.register({name="cache",commands={{name="stats",handler=function(args:table):table calls=calls+1;return {calls=calls} end},{name="drop",mutating=true,params={{name="key",type="string",required=true}},handler=function(args:table):table return args end}}}); return true'
        self.assertIn('true',client.command('exec app -- '+source))
        self.assertIn('cache',client.command('tools app'))
        self.assertIn('"calls":1',client.command('tool app cache stats'))
        self.assertIn('DEBUG_CONFIRM_REQUIRED',client.command('tool app cache drop --key hello'))
        self.assertIn('"key":"hello world"',client.command('tool app cache drop --key "hello world" --confirm'))
        output=client.command('exec app -- local m=require("ws.module"); local name=m.load("ws.http_debug",{args={port=0}}); local s=m.call(name,"lua","status") as {string:any}; print("HTTP_PORT="..tostring(s.port))')
        port=int(re.search(r'HTTP_PORT=(\d+)',output).group(1))
        import http.client
        connection=http.client.HTTPConnection('127.0.0.1',port,timeout=5)
        try:
            connection.request('GET','/api/v1/tools',headers={'X-WS-Debug-Request':'1'})
            response=connection.getresponse();payload=json.loads(response.read())
            self.assertEqual(response.status,200,payload)
            provider=next(p for p in payload['data']['providers'] if p['instance']=='app')
        finally:connection.close()
        body={'instance':'app','expected_incarnation':provider['incarnation'],'tool':'cache','command':'stats','args':{}}
        connection=http.client.HTTPConnection('127.0.0.1',port,timeout=5)
        try:
            connection.request('POST','/api/v1/tools/call',json.dumps(body),headers={'X-WS-Debug-Request':'1','Content-Type':'application/json'})
            response=connection.getresponse();payload=json.loads(response.read())
            self.assertEqual(response.status,200,payload)
            self.assertEqual(payload['data']['data']['calls'],2)
        finally:connection.close()

    def test_history_arrows_draft_editing_and_sensitive_source_exclusion(self):
        self.start()
        client=self.connect()
        def receive(terminal=client):
            terminal.socket.settimeout(.08)
            output=terminal.buffer;terminal.buffer=b""
            try:
                while True:output+=terminal.socket.recv(4096)
            except socket.timeout:pass
            finally:terminal.socket.settimeout(8)
            return output.decode(errors='replace')
        client.command('status app')
        client.command('list')
        client.socket.sendall(b'\x1b[');client.socket.sendall(b'A\r\n')
        self.assertIn('READY',receive())
        client.socket.sendall(b'\x1bOA\x1bOA\r\n')
        self.assertIn('app state=READY',receive())
        # Draft survives visiting history and returning to its end.
        client.socket.sendall(b'stats status\x1b[A\x1b[B\r\n')
        self.assertIn('false',receive())
        client.command('history clear')
        client.command('exec app -- return "SECRET_SCRIPT"')
        client.socket.sendall(b'\x1b[A\r\n')
        self.assertNotIn('SECRET_SCRIPT',receive())
        client.command('exec app',prompt=b'...> ')
        client.command('return "SECRET_MULTILINE"',prompt=b'...> ')
        client.command('.end')
        client.socket.sendall(b'\x1b[A\r\n')
        self.assertNotIn('SECRET_MULTILINE',receive())
        other=self.connect()
        other.socket.sendall(b'\x1b[A\r\n')
        self.assertNotIn('SECRET',receive(other))


    def test_start_named_native_multiple_uses_registered_definition(self):
        self.start()
        client=self.connect()
        self.assertIn('c.counter#1',client.command('exec app -- local m=require("ws.module"); return m.load("c.counter",{instance_mode="multiple"})'))
        self.assertIn('start accepted counter-east',client.command('start c.counter counter-east'))
        self.assertIn('READY',client.command('status counter-east'))
        self.assertIn('7',client.command('exec app -- local m=require("ws.module"); return m.call("counter-east","lua","add",7)'))
        self.assertIn('0',client.command('exec app -- local m=require("ws.module"); return m.call("c.counter#1","lua","get")'))
        self.assertIn('INSTANCE_NAME_CONFLICT',client.command('start c.counter counter-east'))


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--binary", type=Path, default=BINARY)
    parser.add_argument("--build", type=Path, default=BUILD)
    args, rest = parser.parse_known_args()
    BINARY, BUILD = args.binary.resolve(), args.build.resolve()
    unittest.main(argv=[__file__, *rest])
