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

 module.call(redis_name,"lua","set","high",{type="binary",value="\0\1\2"} as {string:any})
 local high=module.call(redis_name,"lua","get","high") as string
 print("REDIS_HIGH_GET="..tostring(high and #high))
 local hset_count=module.call(redis_name,"lua","hset","h1",{
   {field="f",value={type="binary",value="\0\3"} as {string:any}},
 } as {string:any})
 print("REDIS_HSET="..tostring(hset_count))
 local hash_pairs=module.call(redis_name,"lua","hgetall","h1") as {any}
 local pair=hash_pairs[1] as {string:any}
 print("REDIS_HGETALL="..tostring(#hash_pairs)..","..tostring(#(pair["value"] as string)))
 print("REDIS_EXISTS="..tostring(module.call(redis_name,"lua","exists","high")))
 print("REDIS_EXPIRE="..tostring(module.call(redis_name,"lua","expire","high",10)))
 print("REDIS_TTL="..tostring(module.call(redis_name,"lua","ttl","high")))
 print("REDIS_INCR="..tostring(module.call(redis_name,"lua","incr","counter")))
 module.call(redis_name,"lua","lpush","l1",{"a","b"})
 print("REDIS_LRANGE="..tostring(#(module.call(redis_name,"lua","lrange","l1",0,-1) as {any})))
 module.call(redis_name,"lua","sadd","s1",{"x","y"})
 print("REDIS_SISMEMBER="..tostring(module.call(redis_name,"lua","sismember","s1","x")))
 module.call(redis_name,"lua","zadd","z1",{{score=1.5,member="m"}} as {string:any})
 print("REDIS_ZSCORE="..tostring(module.call(redis_name,"lua","zscore","z1","m")))
 print("REDIS_ZRANGE="..tostring(#(module.call(redis_name,"lua","zrange","z1",0,-1) as {any})))
 print("REDIS_DEL="..tostring(module.call(redis_name,"lua","del","high")))
 module.call(redis_name,"lua","hset","h2",{{field="a",value="1"},{field="b",value="2"}} as {string:any})
 print("REDIS_HGET="..tostring(module.call(redis_name,"lua","hget","h2","a")))
 print("REDIS_HDEL="..tostring(module.call(redis_name,"lua","hdel","h2",{"a"})))
 module.call(redis_name,"lua","rpush","l2",{"c"})
 print("REDIS_RPOP="..tostring(module.call(redis_name,"lua","rpop","l2")))
 print("REDIS_LLEN="..tostring(module.call(redis_name,"lua","llen","l2")))
 module.call(redis_name,"lua","sadd","s2",{"m"})
 print("REDIS_SMEMBERS="..tostring(#(module.call(redis_name,"lua","smembers","s2") as {any})))
 print("REDIS_SCARD="..tostring(module.call(redis_name,"lua","scard","s2")))
 print("REDIS_SREM="..tostring(module.call(redis_name,"lua","srem","s2",{"m"})))
 module.call(redis_name,"lua","zadd","z2",{{score=2,member="n"}} as {string:any})
 print("REDIS_ZCARD="..tostring(module.call(redis_name,"lua","zcard","z2")))
 print("REDIS_ZREM="..tostring(module.call(redis_name,"lua","zrem","z2",{"n"})))
 print("REDIS_INCR_DELTA="..tostring(module.call(redis_name,"lua","incr","counter",2)))
 print("REDIS_SET_OPT="..tostring(module.call(redis_name,"lua","set","opt","1",{ex=60,nx=true} as {string:any})))
 module.call(redis_name,"lua","rpush","l3",{"x","y"})
 print("REDIS_LPOP_COUNT="..tostring(#(module.call(redis_name,"lua","lpop","l3",2) as {any})))
 module.call(redis_name,"lua","set",{type="binary",value="bin\0key"} as {string:any},"v")
 print("REDIS_BINARY_KEY="..tostring(module.call(redis_name,"lua","get",{type="binary",value="bin\0key"} as {string:any})))
 local hexpire=module.call(redis_name,"lua","hexpire","h1",60,{"f"},{nx=true} as {string:any}) as {any}
 print("REDIS_HEXPIRE="..tostring(#hexpire))
 local httl=module.call(redis_name,"lua","httl","h1",{"f"}) as {any}
 print("REDIS_HTTL="..tostring(httl[1]))
 module.call(redis_name,"lua","hpexpire","h1",60000,{"f"})
 module.call(redis_name,"lua","hexpireat","h1",2000000000,{"f"})
 module.call(redis_name,"lua","hpexpireat","h1",2000000000000,{"f"})
 local hpttl=module.call(redis_name,"lua","hpttl","h1",{"f"}) as {any}
 print("REDIS_HPTTL="..tostring(hpttl[1]))
 local hpersist=module.call(redis_name,"lua","hpersist","h1",{"f"}) as {any}
 print("REDIS_HPERSIST="..tostring(hpersist[1]))
 local get_ttl=module.call(redis_name,"lua","get","opt",{with_ttl=true} as {string:any}) as {string:any}
 print("REDIS_GET_TTL="..tostring(get_ttl.has_value)..","..tostring(get_ttl.value)..","..tostring(get_ttl.ttl))
 local hget_ttl=module.call(redis_name,"lua","hget","h1","f",{with_ttl=true} as {string:any}) as {string:any}
 print("REDIS_HGET_TTL="..tostring(hget_ttl.has_value)..","..tostring(hget_ttl.ttl))
 local hgetall_ttl=module.call(redis_name,"lua","hgetall","h1",{with_ttl=true} as {string:any}) as {any}
 print("REDIS_HGETALL_TTL="..tostring((hgetall_ttl[1] as {string:any})["ttl"]))
 local hset_ttl=module.call(redis_name,"lua","hset","h3",{
   {field="a",value="1"},
   {field="b",value="2",ttl=120},
 } as {string:any},{ttl=60} as {string:any})
 print("REDIS_HSET_TTL="..tostring(hset_ttl))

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
        self.hashes = {}
        self.lists = {}
        self.sets = {}
        self.zsets = {}
        self.commands = []
        self.lock = threading.Lock()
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

    @staticmethod
    def _bulk(value):
        return b"$" + str(len(value)).encode() + b"\r\n" + value + b"\r\n"

    @staticmethod
    def _array(items):
        return b"*" + str(len(items)).encode() + b"\r\n" + b"".join(items)

    @staticmethod
    def _integer(value):
        return b":" + str(value).encode() + b"\r\n"

    def _reply(self, args):
        command = args[0].upper()
        with self.lock:
            self.commands.append(list(args))
            if command == b"SET":
                self.values[args[1]] = args[2]
                return b"+OK\r\n"
            if command == b"GET":
                value = self.values.get(args[1])
                return b"$-1\r\n" if value is None else self._bulk(value)
            if command == b"DEL":
                removed = 0
                for store in (self.values, self.hashes, self.lists, self.sets, self.zsets):
                    if args[1] in store:
                        del store[args[1]]
                        removed += 1
                return self._integer(removed)
            if command == b"EXISTS":
                found = any(args[1] in store for store in (self.values, self.hashes, self.lists, self.sets, self.zsets))
                return self._integer(1 if found else 0)
            if command == b"EXPIRE":
                return self._integer(1)
            if command == b"TTL":
                return self._integer(123)
            if command in (b"INCR", b"INCRBY"):
                delta = 1 if command == b"INCR" else int(args[2])
                value = int(self.values.get(args[1], b"0")) + delta
                self.values[args[1]] = str(value).encode()
                return self._integer(value)
            if command == b"HSET":
                store = self.hashes.setdefault(args[1], {})
                added = 0
                for index in range(2, len(args), 2):
                    if args[index] not in store:
                        added += 1
                    store[args[index]] = args[index + 1]
                return self._integer(added)
            if command == b"HGET":
                store = self.hashes.get(args[1], {})
                value = store.get(args[2])
                return b"$-1\r\n" if value is None else self._bulk(value)
            if command == b"HGETALL":
                store = self.hashes.get(args[1], {})
                items = []
                for field, value in store.items():
                    items.extend((self._bulk(field), self._bulk(value)))
                return self._array(items)
            if command == b"HDEL":
                store = self.hashes.get(args[1], {})
                removed = 0
                for field in args[2:]:
                    if field in store:
                        del store[field]
                        removed += 1
                return self._integer(removed)
            if command in (b"LPUSH", b"RPUSH"):
                store = self.lists.setdefault(args[1], [])
                if command == b"LPUSH":
                    for value in args[2:]:
                        store.insert(0, value)
                else:
                    store.extend(args[2:])
                return self._integer(len(store))
            if command in (b"LPOP", b"RPOP"):
                store = self.lists.get(args[1], [])
                count = int(args[2]) if len(args) > 2 else 1
                values = []
                for _ in range(min(count, len(store))):
                    values.append(store.pop(0 if command == b"LPOP" else -1))
                if len(args) > 2:
                    return self._array([self._bulk(value) for value in values])
                return b"$-1\r\n" if not values else self._bulk(values[0])
            if command == b"LRANGE":
                store = self.lists.get(args[1], [])
                start_index, stop_index = int(args[2]), int(args[3])
                if stop_index < 0:
                    stop_index = len(store) + stop_index
                return self._array([self._bulk(value) for value in store[start_index:stop_index + 1]])
            if command == b"LLEN":
                return self._integer(len(self.lists.get(args[1], [])))
            if command in (b"SADD", b"SREM"):
                store = self.sets.setdefault(args[1], set())
                if command == b"SADD":
                    before = len(store)
                    store.update(args[2:])
                    return self._integer(len(store) - before)
                removed = 0
                for member in args[2:]:
                    if member in store:
                        store.remove(member)
                        removed += 1
                return self._integer(removed)
            if command == b"SMEMBERS":
                return self._array([self._bulk(value) for value in sorted(self.sets.get(args[1], set()))])
            if command == b"SISMEMBER":
                return self._integer(1 if args[2] in self.sets.get(args[1], set()) else 0)
            if command == b"SCARD":
                return self._integer(len(self.sets.get(args[1], set())))
            if command == b"ZADD":
                store = self.zsets.setdefault(args[1], {})
                added = 0
                for index in range(2, len(args), 2):
                    member = args[index + 1]
                    if member not in store:
                        added += 1
                    store[member] = args[index]
                return self._integer(added)
            if command == b"ZREM":
                store = self.zsets.get(args[1], {})
                removed = 0
                for member in args[2:]:
                    if member in store:
                        del store[member]
                        removed += 1
                return self._integer(removed)
            if command == b"ZSCORE":
                value = self.zsets.get(args[1], {}).get(args[2])
                return b"$-1\r\n" if value is None else self._bulk(value)
            if command == b"ZRANGE":
                store = self.zsets.get(args[1], {})
                ordered = [member for member, _ in sorted(store.items(), key=lambda item: float(item[1]))]
                start_index, stop_index = int(args[2]), int(args[3])
                if stop_index < 0:
                    stop_index = len(ordered) + stop_index
                return self._array([self._bulk(value) for value in ordered[start_index:stop_index + 1]])
            if command == b"ZCARD":
                return self._integer(len(self.zsets.get(args[1], {})))
            if command in (b"HEXPIRE", b"HPEXPIRE", b"HEXPIREAT", b"HPEXPIREAT", b"HTTL", b"HPTTL", b"HPERSIST"):
                try:
                    marker = next(index for index, value in enumerate(args) if value.upper() == b"FIELDS")
                    count = int(args[marker + 1])
                except (StopIteration, IndexError, ValueError):
                    return b"-ERR syntax\r\n"
                value = 1 if command == b"HPERSIST" else (-1 if command in (b"HTTL", b"HPTTL") else 1)
                return self._array([self._integer(value) for _ in range(count)])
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
        self.assertEqual(runtime.lines_until("REDIS_HIGH_GET="), "REDIS_HIGH_GET=3")
        self.assertEqual(runtime.lines_until("REDIS_HSET="), "REDIS_HSET=1")
        self.assertEqual(runtime.lines_until("REDIS_HGETALL="), "REDIS_HGETALL=1,2")
        self.assertEqual(runtime.lines_until("REDIS_EXISTS="), "REDIS_EXISTS=1")
        self.assertEqual(runtime.lines_until("REDIS_EXPIRE="), "REDIS_EXPIRE=true")
        self.assertEqual(runtime.lines_until("REDIS_TTL="), "REDIS_TTL=123")
        self.assertEqual(runtime.lines_until("REDIS_INCR="), "REDIS_INCR=1")
        self.assertEqual(runtime.lines_until("REDIS_LRANGE="), "REDIS_LRANGE=2")
        self.assertEqual(runtime.lines_until("REDIS_SISMEMBER="), "REDIS_SISMEMBER=true")
        self.assertEqual(runtime.lines_until("REDIS_ZSCORE="), "REDIS_ZSCORE=1.5")
        self.assertEqual(runtime.lines_until("REDIS_ZRANGE="), "REDIS_ZRANGE=1")
        self.assertEqual(runtime.lines_until("REDIS_DEL="), "REDIS_DEL=1")
        self.assertEqual(runtime.lines_until("REDIS_HGET="), "REDIS_HGET=1")
        self.assertEqual(runtime.lines_until("REDIS_HDEL="), "REDIS_HDEL=1")
        self.assertEqual(runtime.lines_until("REDIS_RPOP="), "REDIS_RPOP=c")
        self.assertEqual(runtime.lines_until("REDIS_LLEN="), "REDIS_LLEN=0")
        self.assertEqual(runtime.lines_until("REDIS_SMEMBERS="), "REDIS_SMEMBERS=1")
        self.assertEqual(runtime.lines_until("REDIS_SCARD="), "REDIS_SCARD=1")
        self.assertEqual(runtime.lines_until("REDIS_SREM="), "REDIS_SREM=1")
        self.assertEqual(runtime.lines_until("REDIS_ZCARD="), "REDIS_ZCARD=1")
        self.assertEqual(runtime.lines_until("REDIS_ZREM="), "REDIS_ZREM=1")
        self.assertEqual(runtime.lines_until("REDIS_INCR_DELTA="), "REDIS_INCR_DELTA=3")
        self.assertEqual(runtime.lines_until("REDIS_SET_OPT="), "REDIS_SET_OPT=OK")
        self.assertEqual(runtime.lines_until("REDIS_LPOP_COUNT="), "REDIS_LPOP_COUNT=2")
        self.assertEqual(runtime.lines_until("REDIS_BINARY_KEY="), "REDIS_BINARY_KEY=v")
        self.assertEqual(runtime.lines_until("REDIS_HEXPIRE="), "REDIS_HEXPIRE=1")
        self.assertEqual(runtime.lines_until("REDIS_HTTL="), "REDIS_HTTL=-1")
        self.assertEqual(runtime.lines_until("REDIS_HPTTL="), "REDIS_HPTTL=-1")
        self.assertEqual(runtime.lines_until("REDIS_HPERSIST="), "REDIS_HPERSIST=1")
        self.assertEqual(runtime.lines_until("REDIS_GET_TTL="), "REDIS_GET_TTL=true,1,123")
        self.assertEqual(runtime.lines_until("REDIS_HGET_TTL="), "REDIS_HGET_TTL=true,-1")
        self.assertEqual(runtime.lines_until("REDIS_HGETALL_TTL="), "REDIS_HGETALL_TTL=-1")
        self.assertEqual(runtime.lines_until("REDIS_HSET_TTL="), "REDIS_HSET_TTL=2")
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
        with redis.lock:
            redis_commands = list(redis.commands)
        self.assertIn([b"SET", b"high", b"\x00\x01\x02"], redis_commands)
        self.assertIn([b"HSET", b"h1", b"f", b"\x00\x03"], redis_commands)
        self.assertIn([b"ZADD", b"z1", b"1.5", b"m"], redis_commands)
        self.assertIn([b"HEXPIRE", b"h1", b"60", b"NX", b"FIELDS", b"1", b"f"], redis_commands)
        self.assertIn([b"HTTL", b"h1", b"FIELDS", b"1", b"f"], redis_commands)
        self.assertIn([b"HPEXPIREAT", b"h1", b"2000000000000", b"FIELDS", b"1", b"f"], redis_commands)
        self.assertIn([b"GET", b"opt"], redis_commands)
        self.assertIn([b"TTL", b"opt"], redis_commands)
        self.assertIn([b"HGET", b"h1", b"f"], redis_commands)
        self.assertIn([b"HTTL", b"h1", b"FIELDS", b"1", b"f"], redis_commands)
        self.assertIn([b"HEXPIRE", b"h3", b"60", b"FIELDS", b"1", b"a"], redis_commands)
        self.assertIn([b"HEXPIRE", b"h3", b"120", b"FIELDS", b"1", b"b"], redis_commands)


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
