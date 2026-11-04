#!/usr/bin/env python3
"""Bounded HTTP/1.1 parsing, routing and connection lifecycle integration tests."""
from __future__ import annotations

import argparse
from collections import deque
import json
from pathlib import Path
import queue
import socket
import struct
import subprocess
import tempfile
import threading
import time
import unittest

from build_paths import default_binary, default_build_dir

BINARY = default_binary()
BUILD = default_build_dir()


def lua(value):
    if isinstance(value, dict):
        return "{" + ",".join("[" + json.dumps(k) + "]=" + lua(v) for k, v in value.items()) + "}"
    if isinstance(value, list):
        return "{" + ",".join(lua(v) for v in value) + "}"
    if isinstance(value, bool):
        return str(value).lower()
    if value is None:
        return "nil"
    return json.dumps(value)


class Connection:
    def __init__(self, port):
        self.socket = socket.create_connection(("127.0.0.1", port), timeout=3)
        self.socket.settimeout(3)
        self.pending = b""

    def close(self):
        self.socket.close()

    def send(self, data):
        self.socket.sendall(data)

    def response(self, *, head=False):
        while b"\r\n\r\n" not in self.pending:
            data = self.socket.recv(4096)
            if not data:
                raise EOFError(self.pending)
            self.pending += data
        header, self.pending = self.pending.split(b"\r\n\r\n", 1)
        lines = header.split(b"\r\n")
        status = int(lines[0].split()[1])
        fields = {}
        for line in lines[1:]:
            name, value = line.split(b":", 1)
            fields[name.lower().decode()] = value.strip().decode()
        length = 0 if head or status < 200 or status in (204, 304) else int(fields.get("content-length", 0))
        while len(self.pending) < length:
            data = self.socket.recv(4096)
            if not data:
                raise EOFError(self.pending)
            self.pending += data
        body, self.pending = self.pending[:length], self.pending[length:]
        return status, fields, body


class HttpServer(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory(prefix="ws-http-")
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name)
        self.output = deque(maxlen=300)
        self.events = queue.Queue()

    def start(self, *, options=None, routes=None, owned=False, same_owner_sibling=False):
        options = {"host": "127.0.0.1", "port": 0, **(options or {})}
        if routes is None:
            routes = [{"method": "*", "path": "/", "prefix": True, "target": "app"}]
        options["routes"] = routes
        app = self.root / "modules/app"
        app.mkdir(parents=True)
        (app / "package.wd").write_text('return {module="app"}')
        (app / "main.lua").write_text('''local m=require("ws.module")
local b=require("ws.bytebuf")
local server
return {init=function()
 local admin_ok,admin_error=pcall(require,"ws.admin")
 assert(not admin_ok and tostring(admin_error):find("ADMIN_FORBIDDEN"))
 local args=''' + lua(options) + '''
 ''' + ('args.owner={name=m.self(),incarnation=m.status().incarnation}' if owned else '') + '''
 server=m.load("ws.http_server",{instance_mode="multiple",args=args})
 ''' + ('''local sibling_args={}
 for key,value in pairs(args) do sibling_args[key]=value end
 sibling_args.port=0
 local sibling=m.load("ws.http_server",{instance_mode="multiple",args=sibling_args})
 print("HTTP_SIBLING_PORT="..m.call(sibling,"lua","status").port)
 assert(m.status(server).state=="READY" and not m.call(server,"lua","status").closed)
 ''' if same_owner_sibling else '') + '''
 local spoof_ok=pcall(m.call,server,"lua","http_request",{})
 assert(not spoof_ok,"HTTP RPC forwarding must be unavailable")
 local info=m.call(server,"lua","status")
 print("HTTP_PORT="..info.port)
end,dispatch=function(command,r)
 assert(command=="http_request")
 if r.path=="/throw" then error("private handler failure") end
 if r.path=="/slow" then m.sleep(350);return {body="done"} end
 if r.path=="/bad-header" then return {headers={x="x\\r\\ny: injected"},body="bad"} end
 if r.path=="/framing" then return {headers={["Content-Length"]="0"},body="bad"} end
 if r.path=="/large" then return {body=string.rep("x",8192)} end
 if r.path=="/large-header" then return {headers={x=string.rep("x",70000)}} end
 if r.path=="/owner-stop" then m.spawn_child(function() m.sleep(50);m.stop(m.self()) end);return {body="stopping"} end
 if r.path=="/owner-restart" then m.spawn_child(function() m.sleep(50);m.restart(m.self()) end);return {body="restart accepted"} end
 if r.path=="/identity" then return {body=tostring(m.status().incarnation).."|"..server} end
 if r.path=="/bytes" then return {body=b.from("BYTEBUF")} end
 if r.path=="/204" then return {status=204,body="hidden"} end
 if r.path=="/205" then return {status=205,body="hidden"} end
 if r.path=="/304" then return {status=304,body="hidden"} end
 if r.path=="/inspect" then return {body=r.method.."|"..r.target.."|"..r.query.."|"..(r.headers["x-test"] or "").."|"..(r.trailers["x-check"] or "").."|"..r.peer.host.."|"..r.request_id} end
 return {status=200,headers={["Content-Type"]="text/plain"},body=r.body~="" and r.body or "OK"}
end}
''')
        config = self.root / "runtime.lua"
        config.write_text('return {source_root="modules",modules={app={entry_script="app/main.lua",max_payload_bytes=2097152,mq={max_bytes=16777216}}},start={{name="app"}}}')
        self.process = subprocess.Popen([str(BINARY), str(config)], cwd=self.root, text=True,
                                        stdout=subprocess.PIPE, stderr=subprocess.STDOUT, bufsize=1)
        self.addCleanup(self.stop)
        self.reader = threading.Thread(target=self.collect, daemon=True)
        self.reader.start()
        deadline = time.monotonic() + 12
        while time.monotonic() < deadline:
            try:
                value = self.events.get(timeout=.1)
            except queue.Empty:
                if self.process.poll() is not None:
                    self.fail("server exited: " + "".join(self.output))
                continue
            if value.startswith("HTTP_PORT="):
                self.port = int(value.split("=", 1)[1])
                self.assertGreater(self.port, 0)
                self.assertTrue(any('message="http_server listening"' in line and f"port={self.port}" in line for line in self.output), self.output)
                return
        self.fail("server did not become ready: " + "".join(self.output))

    def collect(self):
        for value in self.process.stdout:
            self.output.append(value)
            self.events.put(value)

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
        connection = Connection(self.port)
        self.addCleanup(connection.close)
        return connection

    def request(self, path="/", *, method="GET", body=b"", extra=b"", connection=None):
        connection = connection or self.connect()
        connection.send(method.encode() + b" " + path.encode() + b" HTTP/1.1\r\nHost: localhost\r\nContent-Length: " + str(len(body)).encode() + b"\r\n" + extra + b"\r\n" + body)
        return connection.response(head=method == "HEAD")

    def test_fragmented_request_duplicate_headers_and_pipeline(self):
        self.start()
        connection = self.connect()
        request = b"POST /inspect?q=1 HTTP/1.1\r\nHost: localhost\r\nX-Test: a\r\nX-Test: b\r\nContent-Length: 3\r\n\r\nabc"
        for offset in range(0, len(request), 3):
            connection.send(request[offset:offset + 3])
        status, _, body = connection.response()
        self.assertEqual(status, 200)
        self.assertEqual(body, b"POST|/inspect?q=1|q=1|a, b||127.0.0.1|1")
        connection.send(b"GET / HTTP/1.1\r\nHost: x\r\n\r\nGET /bytes HTTP/1.1\r\nHost: x\r\nConnection: close\r\n\r\n")
        self.assertEqual(connection.response()[2], b"OK")
        self.assertEqual(connection.response()[2], b"BYTEBUF")
        self.assertEqual(connection.socket.recv(1), b"")

    def test_chunked_extensions_trailers_and_continue(self):
        self.start()
        connection = self.connect()
        connection.send(b"POST /inspect HTTP/1.1\r\nHost: x\r\nTransfer-Encoding: chunked\r\nExpect: 100-continue\r\n\r\n")
        self.assertEqual(connection.response()[0], 100)
        connection.send(b'3;name="a;\\\"b"\r\nabc\r\n2\r\nde\r\n0\r\nX-Check: done\r\n\r\n')
        self.assertEqual(connection.response()[2], b"POST|/inspect|||done|127.0.0.1|1")
        connection.send(b"POST / HTTP/1.1\r\nHost: x\r\nTransfer-Encoding: chunked\r\n\r\n3\r\nabc\r\n0\r\n\r\n")
        self.assertEqual(connection.response()[2], b"abc")

    def test_ambiguous_framing_invalid_syntax_and_host_close(self):
        self.start()
        requests = [
            (b"Host: x\r\nContent-Length: 0\r\nTransfer-Encoding: chunked\r\n", 400),
            (b"Host: x\r\nContent-Length: 0\r\nContent-Length: 0\r\n", 400),
            (b"Host: x\r\nContent-Length: 0, 0\r\n", 400),
            (b"Host: x\r\nTransfer-Encoding: gzip, chunked\r\n", 501),
            (b"Host: x\r\nTransfer-Encoding: chunked\r\nTransfer-Encoding: chunked\r\n", 400),
            (b"Host: x\r\nHost: x\r\n", 400),
            (b"", 400), (b"Host: x:y\r\n", 400),
            (b"Host: x\r\nBad : value\r\n", 400),
            (b"Host: x\r\n folded\r\n", 400),
            (b"Host: x\r\nExpect: magic\r\n", 417),
            (b"Host: x\r\nConnection: Upgrade\r\nUpgrade: websocket\r\n", 501),
        ]
        for headers, expected in requests:
            with self.subTest(headers=headers):
                connection = self.connect()
                connection.send(b"GET / HTTP/1.1\r\n" + headers + b"\r\n")
                self.assertEqual(connection.response()[0], expected)
                self.assertEqual(connection.socket.recv(1), b"")
        connection = self.connect()
        connection.send(b"GET / HTTP/1.1\nHost: x\n\n")
        self.assertEqual(connection.response()[0], 400)
        self.assertEqual(self.request()[0], 200)

    def test_head_and_no_body_status_keep_pipeline_synchronized(self):
        self.start()
        connection = self.connect()
        _, fields, body = self.request("/bytes", method="HEAD", connection=connection)
        self.assertEqual(fields["content-length"], "7")
        self.assertEqual(body, b"")
        for path in ("/204", "/205", "/304"):
            status, fields, body = self.request(path, connection=connection)
            self.assertEqual(status, int(path[1:]))
            self.assertEqual(body, b"")
            if path != "/205":
                self.assertNotIn("content-length", fields)
        self.assertEqual(self.request(connection=connection)[2], b"OK")

    def test_body_chunk_trailer_header_limits_and_recovery(self):
        self.start(options={"max_body_bytes": 5, "max_headers": 3, "max_line_bytes": 64, "max_trailers": 1})
        self.assertEqual(self.request(body=b"123456")[0], 413)
        malformed = [
            (b"POST / HTTP/1.1\r\nHost: x\r\nTransfer-Encoding: chunked\r\n\r\n6\r\n", 413),
            (b"POST / HTTP/1.1\r\nHost: x\r\nTransfer-Encoding: chunked\r\n\r\n1\r\naXX", 400),
            (b"POST / HTTP/1.1\r\nHost: x\r\nTransfer-Encoding: chunked\r\n\r\n0\r\nHost: bad\r\n\r\n", 400),
            (b"POST / HTTP/1.1\r\nHost: x\r\nTransfer-Encoding: chunked\r\n\r\n0\r\nX: a\r\nY: b\r\n\r\n", 431),
            (b"GET / HTTP/1.1\r\nHost: x\r\nA: a\r\nB: b\r\nC: c\r\n\r\n", 431),
            (b"GET / HTTP/1.1\r\nHost: x\r\nX: " + b"x" * 65 + b"\r\n\r\n", 431),
        ]
        for request, status in malformed:
            with self.subTest(request=request):
                connection = self.connect()
                connection.send(request)
                self.assertEqual(connection.response()[0], status)
        self.assertEqual(self.request(body=b"12345")[2], b"12345")

    def test_header_and_body_deadlines_do_not_reset_on_each_byte(self):
        self.start(options={"header_timeout_ms": 180, "body_timeout_ms": 180})
        connection = self.connect()
        started = time.monotonic()
        connection.send(b"GET / HTTP/1.1\r\nHost: ")
        for _ in range(2):
            time.sleep(.065)
            connection.send(b"x")
        self.assertEqual(connection.response()[0], 408)
        self.assertLess(time.monotonic() - started, .6)
        connection = self.connect()
        connection.send(b"POST / HTTP/1.1\r\nHost: x\r\nContent-Length: 5\r\n\r\na")
        time.sleep(.1)
        connection.send(b"b")
        self.assertEqual(connection.response()[0], 408)
        self.assertEqual(self.request()[0], 200)

    def test_handler_errors_timeout_invalid_response_and_connection_reset(self):
        self.start(options={"request_timeout_ms": 60, "max_response_bytes": 100})
        self.assertEqual(self.request("/throw")[0], 502)
        self.assertEqual(self.request("/slow")[0], 504)
        self.assertEqual(self.request("/bad-header")[0], 500)
        self.assertEqual(self.request("/framing")[0], 500)
        self.assertEqual(self.request("/large")[0], 500)
        self.assertEqual(self.request("/large-header")[0], 500)
        connection = self.connect()
        connection.send(b"GET /large HTTP/1.1\r\nHost: x\r\n\r\n")
        connection.socket.setsockopt(socket.SOL_SOCKET, socket.SO_LINGER, struct.pack("ii", 1, 0))
        connection.close()
        self.assertEqual(self.request()[2], b"OK")

    def test_routes_http10_max_requests_and_default_empty_routes(self):
        self.start(options={"max_requests": 2}, routes=[{"path": "/api", "prefix": True, "target": "app"}])
        self.assertEqual(self.request("/api")[0], 200)
        self.assertEqual(self.request("/api/v1")[0], 200)
        self.assertEqual(self.request("/apix")[0], 404)
        connection = self.connect()
        connection.send(b"GET /api HTTP/1.0\r\n\r\n")
        self.assertEqual(connection.response()[2], b"OK")
        self.assertEqual(connection.socket.recv(1), b"")
        connection = self.connect()
        self.assertEqual(self.request("/api", connection=connection)[0], 200)
        self.assertEqual(self.request("/api", connection=connection)[1]["connection"], "close")
        self.assertEqual(connection.socket.recv(1), b"")

    def test_empty_router(self):
        self.start(routes=[])
        self.assertEqual(self.request()[0], 404)

    def test_owner_stop_closes_idle_connection_and_listener(self):
        self.start(owned=True)
        idle = self.connect()
        self.assertEqual(self.request("/owner-stop")[2], b"stopping")
        self.assertEqual(idle.socket.recv(1), b"")
        deadline = time.monotonic() + 2
        while time.monotonic() < deadline and self.process.poll() is None:
            time.sleep(.02)
        self.assertIsNotNone(self.process.poll(), self.output)
        with self.assertRaises(OSError):
            socket.create_connection(("127.0.0.1", self.port), timeout=.3)

    def test_owner_restart_reloads_owned_adapter_on_the_same_port(self):
        with socket.socket() as reservation:
            reservation.bind(("127.0.0.1", 0))
            fixed_port = reservation.getsockname()[1]
        self.start(owned=True, options={"port": fixed_port})
        before = self.request("/identity")[2]
        idle = self.connect()
        self.assertEqual(self.request("/owner-restart")[2], b"restart accepted")
        deadline = time.monotonic() + 10
        last = None
        while time.monotonic() < deadline:
            try:
                status, _, last = self.request("/identity")
                if status == 200 and last != before:
                    break
            except (OSError, EOFError):
                pass
            if self.process.poll() is not None:
                self.fail("owner restart failed: " + "".join(self.output))
            time.sleep(.01)
        else:
            self.fail(f"owner did not reload same-port listener: {last!r}\n" + "".join(self.output))
        self.assertEqual(self.port, fixed_port)
        self.assertNotEqual(last.split(b"|", 1)[0], before.split(b"|", 1)[0])
        self.assertEqual(idle.socket.recv(1), b"")
        self.assertEqual(self.request()[0], 200)

    def test_same_owner_same_generation_listeners_do_not_retire_each_other(self):
        self.start(owned=True, same_owner_sibling=True)
        sibling = next(int(line.split("=", 1)[1]) for line in self.output if line.startswith("HTTP_SIBLING_PORT="))
        self.assertNotEqual(sibling, self.port)
        self.assertEqual(self.request()[0], 200)
        connection = Connection(sibling)
        self.addCleanup(connection.close)
        self.assertEqual(self.request(connection=connection)[0], 200)
        self.assertEqual(self.request()[0], 200)

    def test_max_clients_and_idle_timeout_release_capacity(self):
        self.start(options={"max_clients": 1, "idle_timeout_ms": 180})
        first = self.connect()
        # A status request is not needed: the first TCP connect was enqueued
        # before the second one and the accept loop reserves its client slot.
        time.sleep(.025)
        rejected = self.connect()
        self.assertEqual(rejected.socket.recv(1), b"")
        self.assertEqual(first.socket.recv(1), b"")
        self.assertEqual(self.request()[2], b"OK")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--binary", type=Path, default=BINARY)
    parser.add_argument("--build", type=Path, default=BUILD)
    args, remaining = parser.parse_known_args()
    BINARY = args.binary.resolve()
    BUILD = args.build.resolve()
    unittest.main(argv=[__file__, *remaining])
