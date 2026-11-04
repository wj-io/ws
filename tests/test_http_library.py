#!/usr/bin/env python3
"""HTTP is a VM-local component: callbacks, multiple listeners and ownership."""
from __future__ import annotations

import argparse
from collections import deque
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
from test_http_server import Connection

ROOT = Path(__file__).resolve().parents[1]
BINARY = default_binary()
BUILD = default_build_dir()

SOURCE = '''local http=require("ws.http")
local m=require("ws.module")
local bytebuf=require("ws.bytebuf")
local type H=require("ws.http")
local type T=require("ws.types")
local first:H.Server
local second:H.Server
local borrowed:T.WsByteBuf
local transferred:T.WsByteBuf
local invalid:T.WsByteBuf
local shared:integer
local function handle(request:H.Request):H.Response
 assert(m.caller()==nil,"direct HTTP callback must not become an MQ request")
 local helper=require("helper")
 shared=shared+1
 if request.path=="/identity" then return {body=m.self().."|"..helper.value.."|"..#m.list("ws.http_server")} end
 if request.path=="/yield" then m.sleep(25);return {body="yielded"} end
 if request.path=="/count" then return {body=tostring(shared)} end
 if request.path=="/borrow" then return {body=borrowed} end
 if request.path=="/borrow-check" then return {body=borrowed:to_string()} end
 if request.path=="/transfer" then transferred=bytebuf.from("OWNED");return {body=transferred,close_body=true} end
 if request.path=="/transfer-check" then local ok=pcall(function():integer return transferred:readable_bytes() end);return {body=ok and "OPEN" or "CLOSED"} end
 if request.path=="/invalid-transfer" then invalid=bytebuf.from("INVALID");return {body=invalid,close_body=true,headers={x="a\\r\\nb"}} end
 if request.path=="/invalid-check" then local ok=pcall(function():integer return invalid:readable_bytes() end);return {body=ok and "OPEN" or "CLOSED"} end
 if request.path=="/invalid-borrow" then return {body=borrowed,headers={x="a\\r\\nb"}} end
 if request.path=="/write-transfer" then transferred=bytebuf.from(string.rep("x",524288));return {body=transferred,close_body=true} end
 if request.path=="/close-first" then m.spawn_child(function() m.sleep(25);assert(first:close());assert(not first:close());print("FIRST_CLOSED") end);return {body="closing"} end
 if request.path=="/closed-status" then return {body=tostring(first:status().closed)} end
 if request.path=="/finish" then m.spawn_child(function() m.sleep(25);second:close();m.sleep(25);print("MODULE_ALIVE_AFTER_CLOSE") end);return {body="finishing"} end
 return {body=request.body~="" and request.body or "OK"}
end
return {init=function()
 local allowed=pcall(function():table return require("ws.admin") as table end);assert(not allowed)
 borrowed=bytebuf.from("BORROW")
 first=http.listen({host="127.0.0.1",port=0},handle)
 second=http.listen({host="127.0.0.1",port=0},handle)
 assert(first:status().port~=second:status().port)
 print("HTTP_LOCAL_PORTS="..first:status().port..","..second:status().port)
end}
'''


class HttpLibrary(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory(prefix="ws-http-library-")
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name)
        app = self.root / "sources/app"
        app.mkdir(parents=True)
        (app / "package.wd").write_text('return {module="app"}')
        (app / "helper.ws").write_text('return {value="PRIVATE_HELPER"}')
        (app / "main.ws").write_text(SOURCE)
        built = subprocess.run([str(BINARY), "build", "--project", str(self.root / "sources"),
                                "--out", str(self.root / "compiled"), "app/main.ws"],
                               capture_output=True, text=True, timeout=30)
        self.assertEqual(built.returncode, 0, built.stdout + built.stderr)
        configuration = self.root / "runtime.lua"
        configuration.write_text('return {source_root="compiled/current",modules={app={entry_script="app/main.lua"}},start={{name="app"}}}')
        self.process = subprocess.Popen([str(BINARY), str(configuration)], cwd=self.root,
                                        stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, bufsize=1)
        self.addCleanup(self.stop)
        self.events = queue.Queue()
        self.output = deque(maxlen=100)
        self.reader = threading.Thread(target=self.collect, daemon=True)
        self.reader.start()
        deadline = time.monotonic() + 10
        while time.monotonic() < deadline:
            try:
                value = self.events.get(timeout=.1)
            except queue.Empty:
                if self.process.poll() is not None:
                    self.fail("HTTP component exited: " + "".join(self.output))
                continue
            if value.startswith("HTTP_LOCAL_PORTS="):
                self.first, self.second = map(int, value.partition("=")[2].split(","))
                return
        self.fail("listener did not become ready: " + "".join(self.output))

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

    def connect(self, port=None):
        client = Connection(port or self.first)
        self.addCleanup(client.close)
        return client

    def request(self, path="/", port=None):
        client = self.connect(port)
        client.send(b"GET " + path.encode() + b" HTTP/1.1\r\nHost: x\r\nConnection: close\r\n\r\n")
        return client.response()

    def test_callbacks_share_business_vm_private_require_and_can_yield(self):
        self.assertEqual(self.request("/identity")[2], b"app|PRIVATE_HELPER|0")
        self.assertEqual(self.request("/yield", self.second)[2], b"yielded")
        self.assertEqual(self.request("/count")[2], b"3")
        self.assertEqual(self.request("/count", self.second)[2], b"4")

    def test_bytebuf_borrow_transfer_and_invalid_header_cleanup(self):
        self.assertEqual(self.request("/borrow")[2], b"BORROW")
        self.assertEqual(self.request("/borrow-check")[2], b"BORROW")
        self.assertEqual(self.request("/transfer")[2], b"OWNED")
        self.assertEqual(self.request("/transfer-check")[2], b"CLOSED")
        self.assertEqual(self.request("/invalid-transfer")[0], 500)
        self.assertEqual(self.request("/invalid-check")[2], b"CLOSED")
        self.assertEqual(self.request("/invalid-borrow")[0], 500)
        self.assertEqual(self.request("/borrow-check")[2], b"BORROW")
        connection = self.connect()
        connection.send(b"GET /write-transfer HTTP/1.1\r\nHost: x\r\n\r\n")
        connection.socket.setsockopt(socket.SOL_SOCKET, socket.SO_LINGER, struct.pack("ii", 1, 0))
        connection.close()
        deadline = time.monotonic() + 2
        while time.monotonic() < deadline:
            if self.request("/transfer-check", self.second)[2] == b"CLOSED":
                break
            time.sleep(.02)
        else:
            self.fail("transferred ByteBuf remained open after socket reset")

    def test_close_is_idempotent_closes_clients_and_keeps_other_listener_alive(self):
        idle = self.connect()
        self.assertEqual(self.request("/close-first")[2], b"closing")
        self.assertEqual(idle.socket.recv(1), b"")
        with self.assertRaises(OSError):
            socket.create_connection(("127.0.0.1", self.first), timeout=.3)
        self.assertEqual(self.request("/closed-status", self.second)[2], b"true")
        self.assertEqual(self.request("/identity", self.second)[2], b"app|PRIVATE_HELPER|0")
        self.assertEqual(self.request("/finish", self.second)[2], b"finishing")
        deadline = time.monotonic() + 2
        while time.monotonic() < deadline:
            if any("MODULE_ALIVE_AFTER_CLOSE" in value for value in self.output):
                return
            time.sleep(.02)
        self.fail("closing HTTP listeners stopped their business module")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--binary", type=Path, default=BINARY)
    parser.add_argument("--build", type=Path, default=BUILD)
    args, remaining = parser.parse_known_args()
    BINARY, BUILD = args.binary.resolve(), args.build.resolve()
    unittest.main(argv=[__file__, *remaining])
