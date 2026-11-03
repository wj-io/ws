#!/usr/bin/env python3
"""Real ws processes attached to a small DAP client, without VSCode installed."""

from __future__ import annotations

from build_paths import default_binary
import argparse
from contextlib import contextmanager
import json
import os
from pathlib import Path
import socket
import subprocess
import sys
import tempfile
import time
import unittest

ROOT = Path(__file__).resolve().parents[1]
BINARY = default_binary()

BUSINESS = '''local module = require "ws.module"
local outside = {nested={count=7}}
local function helper(x)
    local result = x + 1
    return result
end
local function run()
    local current = outside
    local answer = helper(current.nested.count) -- BREAK
    current.nested.count = answer
    module.sleep(20)
    print("DEBUG_DONE", answer)
end
return {init=run}
'''


class DapClient:
    def __init__(self, connection):
        self.connection = connection
        connection.settimeout(6)
        self.buffer = b""
        self.sequence = 0
        self.events = []
        self.hello = json.loads(self.line().removeprefix(b"WSDBG1 "))

    def line(self):
        while b"\n" not in self.buffer:
            data = self.connection.recv(65536)
            if not data:
                raise EOFError("ws closed debug channel")
            self.buffer += data
        result, self.buffer = self.buffer.split(b"\n", 1)
        return result

    def receive(self):
        while b"\r\n\r\n" not in self.buffer:
            data = self.connection.recv(65536)
            if not data:
                raise EOFError("ws closed debug channel")
            self.buffer += data
        header, remaining = self.buffer.split(b"\r\n\r\n", 1)
        length = int(dict(line.split(b":", 1) for line in header.split(b"\r\n"))[b"Content-Length"])
        while len(remaining) < length:
            data = self.connection.recv(65536)
            if not data:
                raise EOFError("truncated DAP message")
            remaining += data
        result = json.loads(remaining[:length])
        self.buffer = remaining[length:]
        return result

    def request(self, command, arguments=None, success=True):
        self.sequence += 1
        request = {"seq": self.sequence, "type": "request", "command": command,
                   "arguments": arguments or {}}
        data = json.dumps(request, ensure_ascii=False).encode()
        self.connection.sendall(f"Content-Length: {len(data)}\r\n\r\n".encode() + data)
        while True:
            response = self.receive()
            if response["type"] == "event":
                self.events.append(response)
                continue
            if response.get("request_seq") != self.sequence:
                raise AssertionError(response)
            if response["success"] is not success:
                raise AssertionError(response)
            return response.get("body", {}) if success else response

    def event(self, name):
        for index, event in enumerate(self.events):
            if event["event"] == name:
                return self.events.pop(index)
        while True:
            event = self.receive()
            if event["type"] == "event" and event["event"] == name:
                return event
            self.events.append(event)

    def configure(self, source, line):
        capabilities = self.request("initialize", {"adapterID": "ws-lua", "linesStartAt1": True,
                                                    "columnsStartAt1": True, "pathFormat": "path"})
        assert capabilities["supportsConfigurationDoneRequest"]
        assert not capabilities["supportsSetVariable"]
        self.request("attach")
        self.event("initialized")
        result = self.request("setBreakpoints", {"source": {"path": str(source)},
                                                  "breakpoints": [{"line": line}]})
        assert result["breakpoints"][0]["verified"]
        self.request("configurationDone")


class DebuggerScenarios(unittest.TestCase):
    maxDiff = None

    @contextmanager
    def server(self, body=BUSINESS, extra=(), wait=True, listener=None):
        with tempfile.TemporaryDirectory(prefix="ws-dap-") as temporary:
            directory = Path(temporary).resolve()
            source_dir = directory / "modules" / "worker"
            source_dir.mkdir(parents=True)
            (source_dir / "package.wd").write_text('return {module="worker"}\n')
            source = source_dir / "main.lua"
            source.write_text(body)
            config = directory / "runtime.lua"
            config.write_text('return {source_root="modules",modules={worker={entry_script="worker/main.lua"}},start={{name="worker"}}}\n')
            own_listener = listener is None
            if own_listener:
                listener = socket.socket(socket.AF_UNIX)
                path = directory / "debug.sock"
                listener.bind(str(path))
                path.chmod(0o600)
                listener.listen(4)
                listener.settimeout(5)
            else:
                path = Path(listener.getsockname())
            arguments = [str(BINARY), "--debug-connect", str(path)]
            if wait:
                arguments.append("--debug-wait")
            process = subprocess.Popen(arguments + list(extra) + [str(config)], cwd=directory,
                                       stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
            client = None
            try:
                connection, _ = listener.accept()
                client = DapClient(connection)
                self.assertEqual(client.hello["pid"], process.pid)
                self.assertEqual(client.hello["configuration"], str(config))
                self.assertEqual(client.hello["protocol"], 1)
                yield source, process, client, directory
            finally:
                if client:
                    client.connection.close()
                if process.poll() is None:
                    process.terminate()
                    try:
                        process.communicate(timeout=2)
                    except subprocess.TimeoutExpired:
                        process.kill()
                        process.communicate(timeout=2)
                else:
                    output, error = process.communicate()
                    if process.returncode:
                        print(f"ws exited {process.returncode}:\n{output}\n{error}", file=sys.stderr)
                if own_listener:
                    listener.close()

    def stopped(self, client):
        event = client.event("stopped")
        self.assertTrue(event["body"]["allThreadsStopped"])
        return event["body"]["threadId"]

    def test_breakpoint_inspection_capture_and_steps(self):
        with self.server() as (source, process, client, _):
            self.assertIsNone(process.poll(), "debug-wait must block entry load")
            client.configure(source, 9)
            thread = self.stopped(client)
            self.assertTrue(any(item["id"] == thread for item in client.request("threads")["threads"]))
            stack = client.request("stackTrace", {"threadId": thread})["stackFrames"]
            self.assertEqual(stack[0]["line"], 9)
            source_reference = stack[0]["source"]["sourceReference"]
            source.write_text("this was edited after the VM captured it\n")
            self.assertEqual(client.request("source", {"sourceReference": source_reference})["content"], BUSINESS)
            scopes = client.request("scopes", {"frameId": stack[0]["id"]})["scopes"]
            self.assertEqual([item["name"] for item in scopes], ["Locals", "Upvalues", "Globals"])
            local_ref = scopes[0]["variablesReference"]
            variables = client.request("variables", {"variablesReference": local_ref})["variables"]
            current = next(item for item in variables if item["name"] == "current")
            nested = client.request("variables", {"variablesReference": current["variablesReference"]})["variables"][0]
            count = client.request("variables", {"variablesReference": nested["variablesReference"]})["variables"][0]
            self.assertEqual((count["name"], count["value"]), ("count", "7"))
            self.assertIn("readOnly", count["presentationHint"]["attributes"])
            self.assertFalse(client.request("evaluate", {"expression": "os.exit()", "frameId": stack[0]["id"]}, success=False)["success"])
            client.request("setBreakpoints", {"source": {"path": str(source)}, "breakpoints": []})
            client.request("stepIn", {"threadId": thread})
            self.assertEqual(self.stopped(client), thread)
            helper = client.request("stackTrace", {"threadId": thread})["stackFrames"][0]
            self.assertEqual(helper["line"], 4)
            stale = client.request("variables", {"variablesReference": local_ref}, success=False)
            self.assertIn("STALE_VARIABLE_REFERENCE", stale["message"])
            client.request("stepOut", {"threadId": thread})
            self.assertEqual(self.stopped(client), thread)
            caller = client.request("stackTrace", {"threadId": thread})["stackFrames"][0]
            self.assertEqual(caller["line"], 10)
            client.request("next", {"threadId": thread})
            self.assertEqual(self.stopped(client), thread)
            self.assertEqual(client.request("stackTrace", {"threadId": thread})["stackFrames"][0]["line"], 11)
            client.request("continue", {"threadId": thread})
            output, error = process.communicate(timeout=5)
            self.assertEqual(process.returncode, 0, output + error)
            self.assertIn("DEBUG_DONE\t8", output)

    def test_sleeping_pause_freezes_logical_deadline(self):
        body = '''local module = require "ws.module"
return {init=function()
    module.sleep(600)
    print("SLEEP_FINISHED")
end}
'''
        with self.server(body) as (source, process, client, _):
            client.request("initialize", {"adapterID": "ws-lua"})
            client.request("attach"); client.event("initialized")
            client.request("configurationDone")
            time.sleep(0.1)  # all tasks are now suspended in module.sleep
            requested = time.monotonic()
            client.request("pause", {"threadId": 1})
            thread = self.stopped(client)
            self.assertLess(time.monotonic() - requested, 0.3,
                            "pause must not wait for a sleeping task to wake")
            time.sleep(0.7)  # exceeds the original sleep deadline
            self.assertIsNone(process.poll())
            resumed = time.monotonic()
            client.request("continue", {"threadId": thread})
            output, error = process.communicate(timeout=5)
            self.assertEqual(process.returncode, 0, output + error)
            self.assertGreater(time.monotonic() - resumed, 0.3,
                               "paused time must not consume sleep duration")
            self.assertIn("SLEEP_FINISHED", output)

    def test_embedded_ws_and_lua_sources_use_reference_without_project_path(self):
        body = '''local text = require "example.text"
local compat = require "example.compat"
return {init=function()
    local result = text.greet("debug")
    local other = compat.label(result)
    print("LIB_DEBUG_DONE", other)
end}
'''
        with self.server(body) as (source, process, client, _):
            client.configure(source, 4)
            thread = self.stopped(client)
            client.request("setBreakpoints", {"source": {"path": str(source)}, "breakpoints": []})
            client.request("stepIn", {"threadId": thread})
            self.assertEqual(self.stopped(client), thread)
            frame = client.request("stackTrace", {"threadId": thread})["stackFrames"][0]
            self.assertEqual(frame["line"], 4)
            embedded = frame["source"]
            self.assertEqual(embedded["name"], "lualib/example/text.ws")
            self.assertNotIn("path", embedded)
            self.assertGreater(embedded["sourceReference"], 0)
            captured = client.request("source", {"sourceReference": embedded["sourceReference"]})
            self.assertEqual(captured["mimeType"], "text/x-ws")
            self.assertEqual(captured["content"], (ROOT / "lualib/example/text.ws").read_text())
            client.request("stepOut", {"threadId": thread})
            self.assertEqual(self.stopped(client), thread)
            caller = client.request("stackTrace", {"threadId": thread})["stackFrames"][0]
            self.assertEqual(caller["line"], 5)
            client.request("stepIn", {"threadId": thread})
            self.assertEqual(self.stopped(client), thread)
            frame = client.request("stackTrace", {"threadId": thread})["stackFrames"][0]
            self.assertEqual(frame["line"], 4)
            embedded = frame["source"]
            self.assertEqual(embedded["name"], "lualib/example/compat.lua")
            self.assertNotIn("path", embedded)
            captured = client.request("source", {"sourceReference": embedded["sourceReference"]})
            self.assertEqual(captured["mimeType"], "text/x-lua")
            self.assertEqual(captured["content"], (ROOT / "lualib/example/compat.lua").read_text())
            client.request("continue", {"threadId": thread})
            output, error = process.communicate(timeout=5)
            self.assertEqual(process.returncode, 0, output + error)
            self.assertIn("LIB_DEBUG_DONE\tcompat:hello debug (2)", output)

    def test_nested_ordinary_coroutine_and_rejected_breakpoint_transaction(self):
        body = '''local module = require "ws.module"
return {init=function()
    module.spawn_child(function()
        local co = coroutine.create(function()
            local item = {count=19}
            print("COROUTINE_DONE", item.count)
        end)
        assert(coroutine.resume(co))
    end)
end}
'''
        with self.server(body) as (source, process, client, _):
            client.configure(source, 6)
            thread = self.stopped(client)
            names = [item["name"] for item in client.request("threads")["threads"]]
            self.assertGreaterEqual(len(names), 3)
            self.assertTrue(any("task 2" in name for name in names))
            frame = client.request("stackTrace", {"threadId": thread})["stackFrames"][0]
            self.assertEqual(frame["line"], 6)
            scopes = client.request("scopes", {"frameId": frame["id"]})["scopes"]
            values = client.request("variables", {"variablesReference": scopes[0]["variablesReference"]})["variables"]
            self.assertTrue(any(value["name"] == "item" and value["type"] == "table" for value in values))
            client.request("stackTrace", {"threadId": (1 << 32) + thread}, success=False)
            client.request("setBreakpoints", {"source": {"path": str(source)},
                                               "breakpoints": [{"line": 0}]}, success=False)
            client.request("continue", {"threadId": thread})
            output, error = process.communicate(timeout=5)
            self.assertEqual(process.returncode, 0, output + error)
            self.assertIn("COROUTINE_DONE\t19", output)

    def test_disconnect_and_peer_loss_resume(self):
        for explicit in (True, False):
            with self.subTest(explicit=explicit), self.server() as (source, process, client, _):
                client.configure(source, 9)
                self.stopped(client)
                if explicit:
                    client.request("disconnect", {"terminateDebuggee": True})
                else:
                    client.connection.close()
                output, error = process.communicate(timeout=5)
                self.assertEqual(process.returncode, 0, output + error)
                self.assertIn("DEBUG_DONE", output)

    def test_breakpoint_failure_preserves_all_sources(self):
        body = '''return {init=function()
    for i=1,2 do
        local number = i
        print("TRANSACTION", number)
    end
end}
'''
        with self.server(body) as (source, process, client, _):
            client.configure(source, 4)
            thread = self.stopped(client)
            client.request("setBreakpoints", {"source": {"path": str(source.parent / "unused.lua")},
                                               "breakpoints": [{"line": 1}]})
            client.request("setBreakpoints", {"source": {"path": str(source)},
                                               "breakpoints": [{"line": 0}]}, success=False)
            client.request("continue", {"threadId": thread})
            thread = self.stopped(client)  # the original line must still stop iteration 2
            client.request("setBreakpoints", {"source": {"path": str(source)}, "breakpoints": []})
            client.request("continue", {"threadId": thread})
            output, error = process.communicate(timeout=5)
            self.assertEqual(process.returncode, 0, output + error)
            self.assertEqual(output.count("TRANSACTION"), 2)

    def test_oversized_protocol_header_detaches_before_business_load(self):
        with self.server() as (_, process, client, _):
            client.connection.sendall(b"Content-Length: 1048577\r\n\r\n")
            output, error = process.communicate(timeout=5)
            self.assertEqual(process.returncode, 0, output + error)
            self.assertIn("DEBUG_DONE", output)

    def test_coroutines_and_multiple_processes_are_independent(self):
        with tempfile.TemporaryDirectory(prefix="ws-dap-many-") as temporary:
            listener = socket.socket(socket.AF_UNIX)
            path = Path(temporary).resolve() / "listener.sock"
            listener.bind(str(path)); path.chmod(0o600); listener.listen(4); listener.settimeout(5)
            try:
                with self.server(listener=listener) as (source_a, process_a, a, _), self.server(listener=listener) as (source_b, process_b, b, _):
                    a.configure(source_a, 9); self.stopped(a)
                    b.configure(source_b, 9); thread_b = self.stopped(b)
                    b.request("continue", {"threadId": thread_b})
                    output, error = process_b.communicate(timeout=4)
                    self.assertEqual(process_b.returncode, 0, output + error)
                    self.assertIsNone(process_a.poll(), "a separate ws must remain paused")
                    a.request("disconnect")
                    output, error = process_a.communicate(timeout=4)
                    self.assertEqual(process_a.returncode, 0, output + error)
            finally:
                listener.close()

    def test_cli_rejects_missing_and_insecure_listener(self):
        result = subprocess.run([str(BINARY), "--debug-connect", "/tmp/ws-no-such-debug.sock", "missing.lua"], capture_output=True, text=True)
        self.assertEqual(result.returncode, 2)
        self.assertIn("DEBUG_", result.stderr)
        result = subprocess.run([str(BINARY), "--debug-wait", "missing.lua"], capture_output=True, text=True)
        self.assertEqual(result.returncode, 2)
        with tempfile.TemporaryDirectory(prefix="ws-dap-insecure-") as temporary:
            path = Path(temporary) / "open.sock"
            listener = socket.socket(socket.AF_UNIX)
            try:
                listener.bind(str(path)); path.chmod(0o666); listener.listen()
                result = subprocess.run([str(BINARY), "--debug-connect", str(path), "missing.lua"], capture_output=True, text=True)
                self.assertEqual(result.returncode, 2)
                self.assertIn("DEBUG_SOCKET_MUST_BE_OWNER_ONLY", result.stderr)
            finally:
                listener.close()


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--binary", type=Path, default=BINARY)
    options, remaining = parser.parse_known_args()
    BINARY = options.binary.resolve()
    unittest.main(argv=[__file__, *remaining])
