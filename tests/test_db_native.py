#!/usr/bin/env python3
"""Native ws.mysql / ws.redis modules: config, pool, worker and protocol smoke tests."""
from __future__ import annotations

import argparse
from pathlib import Path
import socket
import subprocess
import sys
import tempfile
import threading
import time
import unittest

from build_paths import default_binary, default_build_dir

ROOT = Path(__file__).resolve().parents[1]

APP = '''local module=require("ws.module")
local record Startup
  mysql_port: integer
  redis_port: integer
end
return {init=function(args:Startup)
 local mysql_name=module.load("ws.mysql",{args={section="custom_mysql"}})
 local redis_name=module.load("ws.redis",{args={section="custom_redis"}})
 local msection=module.call(mysql_name,"lua","config") as {string:any}
 print("MYSQL_SECTION="..tostring(msection.section)..","..tostring(msection.pool_max)..","..tostring(msection.pool_min))
 local rsection=module.call(redis_name,"lua","config") as {string:any}
 print("REDIS_SECTION="..tostring(rsection.section)..","..tostring(rsection.pool_max))
 local mchanged,mchange_err=module.call(mysql_name,"lua","configure",{section="other"} as {string:any})
 print("MYSQL_SECTION_CHANGE="..tostring(mchanged)..","..tostring(mchange_err))
 local mcfg={host="127.0.0.1",port=args.mysql_port,user="u",password="p",database="db",charset="utf8mb4",pool_validate_interval_ms=0} as {string:any}
 local mc,me=module.call(mysql_name,"lua","configure",mcfg)
 print("MYSQL_CONFIGURE="..tostring(mc)..","..tostring(me))
 local rcfg={host="127.0.0.1",port=args.redis_port,mode="standalone",protocol=3,pool_validate_interval_ms=0} as {string:any}
 local rc,re=module.call(redis_name,"lua","configure",rcfg)
 print("REDIS_CONFIGURE="..tostring(rc)..","..tostring(re))
 local r,e=module.call(mysql_name,"lua","query","SELECT 1")
 if r==nil then print("MYSQL_ERROR="..tostring(e)) else
   local result=r as {string:any}
   local rows=result.rows as {any}
   local row=rows[1] as {string:any}
   print("MYSQL_VALUE="..tostring(row["1"]))
 end
 local big,big_error=module.call(mysql_name,"lua","query","SELECT big")
 if big==nil then print("MYSQL_BIG_ERROR="..tostring(big_error)) else
   local big_result=big as {string:any}
   local big_rows=big_result.rows as {any}
   local first=big_rows[1] as {string:any}
   print("MYSQL_BIG="..tostring(#(first["payload"] as string))..","..#big_rows)
 end
 local ms=module.call(mysql_name,"lua","stats") as {string:any}
 print("MYSQL_STATS="..tostring(ms.created)..","..tostring(ms.idle)..","..tostring(ms.pool_min)..","..tostring(ms.pool_max))
 local set,set_error=module.call(redis_name,"lua","command","SET",{"a","1"})
 print("REDIS_SET="..tostring(set)..","..tostring(set_error))
 local get,get_error=module.call(redis_name,"lua","command","GET",{"a"})
 print("REDIS_GET="..tostring(get)..","..tostring(get_error))
 local rs=module.call(redis_name,"lua","stats") as {string:any}
 print("REDIS_STATS="..tostring(rs.created)..","..tostring(rs.idle))

 local inserted=module.call(mysql_name,"lua","insert","users",{
   {column="name",value="a'b"},
   {column="data",type="blob",value="\0\1\2"},
   {column="note",type="null"},
 } as {string:any}) as {string:any}
 print("MYSQL_INSERT="..tostring(inserted and inserted.affected_rows))
 local updated=module.call(mysql_name,"lua","update","users",{
   {column="name",value="bob"},
 } as {string:any},{
   {column="id",value=7},
 } as {string:any}) as {string:any}
 print("MYSQL_UPDATE="..tostring(updated and updated.affected_rows))
 local selected=module.call(mysql_name,"lua","select","users",{"id","name"},{
   {column="id",value=7},
 } as {string:any},{max_rows=10} as {string:any}) as {string:any}
 print("MYSQL_SELECT_ROWS="..tostring(selected and #(selected.rows as {any})))
 local all_rows=module.call(mysql_name,"lua","select","users") as {string:any}
 print("MYSQL_SELECT_ALL="..tostring(all_rows and #(all_rows.rows as {any})))
 local filtered=module.call(mysql_name,"lua","select","users",nil,{
   {column="id",value=7},
 } as {string:any}) as {string:any}
 print("MYSQL_SELECT_NIL_COLUMNS="..tostring(filtered ~= nil))
 local created=module.call(mysql_name,"lua","create_table","users2",{
   {name="id",type="bigint",primary=true,auto_increment=true},
   {name="name",type="varchar(64)",null=false},
   {name="data",type="blob"},
   {name="kind",type="varchar(16)",default="normal"},
 } as {string:any},{if_not_exists=true} as {string:any})
 print("MYSQL_CREATE="..tostring(created ~= nil))
 local bad,bad_error=module.call(mysql_name,"lua","create_table","bad",{
   {name="x",type="int; drop table bad"},
 } as {string:any})
 print("MYSQL_BAD_TYPE="..tostring(bad)..","..tostring(bad_error))
 local quoted=module.call(mysql_name,"lua","select","users`; DROP TABLE x --",{"id"},{} as {string:any})
 print("MYSQL_QUOTED="..tostring(quoted ~= nil))
end}
'''


def free_port():
    with socket.socket() as probe:
        probe.bind(("127.0.0.1", 0))
        return probe.getsockname()[1]


def le(value, width):
    return int(value).to_bytes(width, "little")


def packet(sequence, payload):
    return le(len(payload), 3) + bytes([sequence]) + payload


def lenenc(value):
    if value < 251:
        return bytes([value])
    if value < 65536:
        return b"\xfc" + le(value, 2)
    if value < 16777216:
        return b"\xfd" + le(value, 3)
    return b"\xfe" + le(value, 8)


def lenenc_string(value):
    return lenenc(len(value)) + value


def ok_packet(sequence, affected=0, insert=0, status=2, warnings=0):
    return packet(sequence, b"\x00" + lenenc(affected) + lenenc(insert) + le(status, 2) + le(warnings, 2))


class FakeMySQL:
    def __init__(self, port=0):
        self.socket = socket.socket()
        self.socket.bind(("127.0.0.1", port))
        self.socket.listen(8)
        self.port = self.socket.getsockname()[1]
        self.queries = []
        self.lock = threading.Lock()
        threading.Thread(target=self._loop, daemon=True).start()

    def _loop(self):
        while True:
            try:
                client, _ = self.socket.accept()
            except OSError:
                return
            threading.Thread(target=self._handle, args=(client,), daemon=True).start()

    @staticmethod
    def _packet(client):
        header = b""
        while len(header) < 4:
            chunk = client.recv(4 - len(header))
            if not chunk:
                raise EOFError
            header += chunk
        length = int.from_bytes(header[:3], "little")
        sequence = header[3]
        payload = b""
        while len(payload) < length:
            chunk = client.recv(length - len(payload))
            if not chunk:
                raise EOFError
            payload += chunk
        return sequence, payload

    def _handle(self, client):
        try:
            with client:
                nonce = b"12345678abcdefghijkl"
                capabilities = 0x000AA20D
                handshake = (b"\x0a" + b"8.0.36-fake\x00" + le(42, 4) + nonce[:8] + b"\x00" +
                             le(capabilities & 0xFFFF, 2) + bytes([45]) + le(2, 2) +
                             le((capabilities >> 16) & 0xFFFF, 2) + bytes([21]) + b"\x00" * 10 +
                             nonce[8:20] + b"\x00" + b"mysql_native_password\x00")
                client.sendall(packet(0, handshake))
                self._packet(client)
                client.sendall(ok_packet(2))
                while True:
                    _, payload = self._packet(client)
                    if not payload:
                        return
                    command = payload[0]
                    if command == 0x01:
                        return
                    if command == 0x1F:
                        client.sendall(ok_packet(1))
                    elif command == 0x02:
                        client.sendall(ok_packet(1))
                    elif command == 0x03:
                        self._query(client, payload[1:].decode("utf-8", "replace"))
                    else:
                        client.sendall(ok_packet(1))
        except (EOFError, OSError):
            return

    def _query(self, client, sql):
        with self.lock:
            self.queries.append(sql)
        text = sql.strip().lower()
        if text.startswith("select"):
            if text == "select 1":
                columns, rows = [b"1"], [[b"1"]]
            elif text == "select big":
                columns, rows = [b"payload"], [[b"x" * 30000] for _ in range(5)]
            else:
                columns, rows = [b"a", b"b"], [[b"x", b"2"], [b"y", None]]
            sequence = 1
            client.sendall(packet(sequence, lenenc(len(columns))))
            sequence += 1
            for name in columns:
                payload = (lenenc_string(b"def") + lenenc_string(b"") + lenenc_string(b"") +
                           lenenc_string(b"") + lenenc_string(name) + lenenc_string(b"") +
                           b"\x0c" + le(45, 2) + le(1024, 4) + bytes([0xFD]) + le(0, 2) +
                           b"\x00\x00\x00")
                client.sendall(packet(sequence, payload))
                sequence += 1
            client.sendall(packet(sequence, b"\xfe" + le(0, 2) + le(2, 2)))
            sequence += 1
            for row in rows:
                payload = b"".join(lenenc_string(value) if value is not None else b"\xfb" for value in row)
                client.sendall(packet(sequence, payload))
                sequence += 1
            client.sendall(packet(sequence, b"\xfe" + le(0, 2) + le(2, 2)))
            return
        client.sendall(ok_packet(1, affected=3, insert=7))

    def close(self):
        try:
            self.socket.close()
        except OSError:
            pass


class FakeRedis:
    def __init__(self, port=0):
        self.values = {}
        self.socket = socket.socket()
        self.socket.bind(("127.0.0.1", port))
        self.socket.listen(8)
        self.port = self.socket.getsockname()[1]
        threading.Thread(target=self._loop, daemon=True).start()

    def _loop(self):
        while True:
            try:
                client, _ = self.socket.accept()
            except OSError:
                return
            threading.Thread(target=self._handle, args=(client,), daemon=True).start()

    @staticmethod
    def _line(client):
        data = b""
        while not data.endswith(b"\r\n"):
            chunk = client.recv(1)
            if not chunk:
                raise EOFError
            data += chunk
        return data[:-2]

    def _command(self, client):
        first = self._line(client)
        if not first.startswith(b"*"):
            return None
        count = int(first[1:])
        args = []
        for _ in range(count):
            length = int(self._line(client)[1:])
            data = b""
            while len(data) < length + 2:
                data += client.recv(length + 2 - len(data))
            args.append(data[:length])
        return args

    def _reply(self, args):
        command = args[0].upper()
        if command == b"SET":
            self.values[args[1]] = args[2]
            return b"+OK\r\n"
        if command == b"GET":
            value = self.values.get(args[1])
            if value is None:
                return b"$-1\r\n"
            return b"$" + str(len(value)).encode() + b"\r\n" + value + b"\r\n"
        return b"-ERR unknown command\r\n"

    def _handle(self, client):
        try:
            with client:
                while True:
                    args = self._command(client)
                    if args is None:
                        return
                    command = args[0].upper()
                    if command == b"HELLO":
                        client.sendall(b"%2\r\n$7\r\nversion\r\n$5\r\n7.4.0\r\n$5\r\nproto\r\n:3\r\n")
                    elif command == b"AUTH":
                        client.sendall(b"+OK\r\n")
                    elif command == b"SELECT":
                        client.sendall(b"+OK\r\n")
                    elif command == b"PING":
                        client.sendall(b"+PONG\r\n")
                    elif command == b"RESET":
                        client.sendall(b"+RESET\r\n")
                    else:
                        client.sendall(self._reply(args))
        except (EOFError, OSError):
            return

    def close(self):
        try:
            self.socket.close()
        except OSError:
            pass


class Runtime:
    def __init__(self, binary, build, mysql_port, redis_port):
        self.root = Path(tempfile.mkdtemp(prefix="ws-db-native-"))
        app = self.root / "sources/app"
        app.mkdir(parents=True)
        (app / "package.wd").write_text('return {module="app"}')
        (app / "main.ws").write_text(APP)
        built = subprocess.run([str(binary), "build", "--project", str(self.root / "sources"),
                                "--out", str(self.root / "compiled"), "app/main.ws"],
                               capture_output=True, text=True, timeout=60)
        if built.returncode:
            raise AssertionError(built.stdout + built.stderr)
        (self.root / "app.ini").write_text(
            "[mysql]\nhost=127.0.0.1\nport=1\nuser=u\npassword=p\ndatabase=db\ncharset=utf8mb4\npool_max=2\n"
            "[redis]\nhost=127.0.0.1\nport=2\nprotocol=3\npool_max=2\n"
            "[custom_mysql]\npool_max=7\npool_min=2\n"
            "[custom_redis]\npool_max=9\n")
        # System modules need no runtime definition: the trusted executable-
        # relative catalog supplies ws.mysql/ws.redis and the app loads them.
        self.root.joinpath("runtime.lua").write_text(
            'return {conf_files={"app.ini"},source_root="compiled/current",modules={'
            'app={entry_script="app/main.lua",startup_args={mysql_port=%d,redis_port=%d},max_payload_bytes=8388608}},'
            'start={{name="app"}}}'
            % (mysql_port, redis_port))
        self.process = subprocess.Popen([str(binary), str(self.root / "runtime.lua")], cwd=self.root,
                                        stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        self.output = []

    def lines_until(self, prefix, timeout=10):
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            line = self.process.stdout.readline()
            if not line:
                break
            self.output.append(line)
            if line.startswith(prefix):
                return line.strip()
        raise AssertionError("missing " + prefix + ": " + "".join(self.output))

    def close(self):
        if self.process.poll() is None:
            self.process.terminate()
            try:
                self.process.wait(timeout=5)
            except subprocess.TimeoutExpired:
                self.process.kill()
                self.process.wait(timeout=5)
        if self.process.stdout is not None:
            self.process.stdout.close()


class NativeDatabaseTest(unittest.TestCase):
    def test_mysql_and_redis_modules(self):
        mysql = FakeMySQL()
        self.addCleanup(mysql.close)
        redis = FakeRedis()
        self.addCleanup(redis.close)
        runtime = Runtime(BINARY, BUILD, mysql.port, redis.port)
        self.addCleanup(runtime.close)
        self.assertEqual(runtime.lines_until("MYSQL_SECTION="), "MYSQL_SECTION=custom_mysql,7,2")
        self.assertEqual(runtime.lines_until("REDIS_SECTION="), "REDIS_SECTION=custom_redis,9")
        self.assertEqual(runtime.lines_until("MYSQL_SECTION_CHANGE="), "MYSQL_SECTION_CHANGE=nil,MYSQL_SECTION")
        self.assertEqual(runtime.lines_until("MYSQL_CONFIGURE="), "MYSQL_CONFIGURE=true,nil")
        self.assertEqual(runtime.lines_until("REDIS_CONFIGURE="), "REDIS_CONFIGURE=true,nil")
        self.assertEqual(runtime.lines_until("MYSQL_VALUE="), "MYSQL_VALUE=1")
        self.assertEqual(runtime.lines_until("MYSQL_BIG="), "MYSQL_BIG=30000,5")
        self.assertEqual(runtime.lines_until("MYSQL_STATS="), "MYSQL_STATS=2,2,2,7")
        self.assertEqual(runtime.lines_until("REDIS_SET="), "REDIS_SET=OK,nil")
        self.assertEqual(runtime.lines_until("REDIS_GET="), "REDIS_GET=1,nil")
        self.assertEqual(runtime.lines_until("REDIS_STATS="), "REDIS_STATS=1,1")
        self.assertEqual(runtime.lines_until("MYSQL_INSERT="), "MYSQL_INSERT=3")
        self.assertEqual(runtime.lines_until("MYSQL_UPDATE="), "MYSQL_UPDATE=3")
        self.assertEqual(runtime.lines_until("MYSQL_SELECT_ROWS="), "MYSQL_SELECT_ROWS=2")
        self.assertEqual(runtime.lines_until("MYSQL_SELECT_ALL="), "MYSQL_SELECT_ALL=2")
        self.assertEqual(runtime.lines_until("MYSQL_SELECT_NIL_COLUMNS="), "MYSQL_SELECT_NIL_COLUMNS=true")
        self.assertEqual(runtime.lines_until("MYSQL_CREATE="), "MYSQL_CREATE=true")
        self.assertEqual(runtime.lines_until("MYSQL_BAD_TYPE="), "MYSQL_BAD_TYPE=nil,MYSQL_ARGUMENT")
        self.assertEqual(runtime.lines_until("MYSQL_QUOTED="), "MYSQL_QUOTED=true")
        with mysql.lock:
            queries = list(mysql.queries)
        joined = "\n".join(queries)
        self.assertIn("INSERT INTO `users` (`name`, `data`, `note`) VALUES", joined)
        self.assertIn("X'000102'", joined)
        self.assertIn("UPDATE `users` SET `name` = 'bob' WHERE `id` = 7", joined)
        self.assertIn("SELECT `id`, `name` FROM `users` WHERE `id` = 7", joined)
        self.assertIn("SELECT * FROM `users`", joined)
        self.assertIn("SELECT * FROM `users` WHERE `id` = 7", joined)
        self.assertIn("CREATE TABLE IF NOT EXISTS `users2`", joined)
        self.assertIn("`name` varchar(64) NOT NULL", joined)
        self.assertIn("PRIMARY KEY (`id`)", joined)
        self.assertIn("`kind` varchar(16) DEFAULT 'normal'", joined)
        self.assertIn("FROM `users``; DROP TABLE x --`", joined)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--binary", default=str(default_binary()))
    parser.add_argument("--build", default=str(default_build_dir()))
    global BINARY, BUILD
    args, remaining = parser.parse_known_args()
    BINARY = Path(args.binary).resolve()
    BUILD = Path(args.build).resolve()
    unittest.main(argv=[sys.argv[0]] + remaining)


if __name__ == "__main__":
    BINARY = default_binary()
    BUILD = default_build_dir()
    main()
