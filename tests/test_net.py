#!/usr/bin/env python3
"""Real-runtime loopback and cross-VM ByteBuf acceptance tests."""
from __future__ import annotations

from build_paths import default_binary
import argparse
import json
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
BINARY = default_binary()


class NetworkScenarios(unittest.TestCase):
    maxDiff = None

    def run_fixture(self, sources: dict[str, str], *, extra: dict[str, str] | None = None,
                    shared: str = "{}", options: str = "") -> str:
        with tempfile.TemporaryDirectory(prefix="ws-network-") as temporary:
            directory = Path(temporary)
            definitions = []
            for name, code in sources.items():
                module = directory / "modules" / name
                module.mkdir(parents=True)
                (module / "package.wd").write_text(f'return {{module="{name}"}}\n')
                (module / "main.lua").write_text(code)
                definitions.append(f'{name}={{entry_script="{name}/main.lua"{(extra or {}).get(name, "")}}}')
            (directory / "runtime.lua").write_text('return {source_root="modules",modules={'
                + ",".join(definitions) + '},shared=' + shared + ',start={'
                + ",".join('{name="' + name + '"}' for name in sources) + '}' + options + '}\n')
            result = subprocess.run([str(BINARY), "--max-steps", "1000000", "runtime.lua"],
                cwd=directory, capture_output=True, text=True, timeout=15, check=False)
            output = result.stdout + result.stderr
            self.assertEqual(result.returncode, 0, output)
            self.assertIn("NET_CASE_OK", result.stdout, output)
            return output

    def test_tcp_echo_shutdown_eof_and_addresses(self):
        self.run_fixture({"app": r'''
local m=require "ws.module";local n=require "ws.net";local b=require "ws.bytebuf"
return {init=function()
 local listener=assert(n.tcp_listen("127.0.0.1",0))
 local address=assert(listener:local_address());assert(address.port>0)
 m.spawn_child(function()
  local stream,err,peer=listener:accept(1000);assert(stream,err);assert(peer.port>0)
  listener:close()
  local input,e=stream:read(64,1000);assert(input,e);assert(input:to_string()=="hello")
  local count,we=stream:write(input,1000);assert(count==5,we);input:close()
  local ended,ee=stream:read(64,1000);assert(ended==nil and ee=="EOF")
  stream:close()
 end)
 local client,e=n.tcp_connect("127.0.0.1",address.port,1000);assert(client,e)
 assert(client:peer_address().port==address.port)
 local output=b.from("hello");assert(client:write(output,1000)==5);output:close()
 assert(client:shutdown_write())
 local input,re=client:read(64,1000);assert(input,re);assert(input:to_string()=="hello");input:close()
 local ended,ee=client:read(64,1000);assert(ended==nil and ee=="EOF");client:close()
 print("NET_CASE_OK")
end}
'''})

    def test_tcp_reads_are_bounded_and_do_not_consume_write_source(self):
        self.run_fixture({"app": r'''
local m=require "ws.module";local n=require "ws.net";local b=require "ws.bytebuf"
return {init=function()
 local listener=assert(n.tcp_listen("127.0.0.1",0));local port=listener:local_address().port
 m.spawn_child(function()
  local stream=assert(listener:accept(1000));listener:close();local text=""
  while #text<9 do local part,e=stream:read(2,1000);assert(part,e);assert(part:readable_bytes()<=2);text=text..part:to_string();part:close() end
  assert(text=="abcdefghi");stream:close()
 end)
 local client=assert(n.tcp_connect("127.0.0.1",port,1000));local data=b.from("abcdefghi")
 assert(client:write(data,1000)==9);assert(data:reader_index()==0 and data:readable_bytes()==9)
 data:close();client:close();m.sleep(5);print("NET_CASE_OK")
end}
'''})

    def test_accept_and_read_timeouts_release_pending_operations(self):
        self.run_fixture({"app": r'''
local m=require "ws.module";local n=require "ws.net"
return {init=function()
 local listener=assert(n.tcp_listen("127.0.0.1",0));local port=listener:local_address().port
 local missing,err=listener:accept(10);assert(missing==nil and err=="TIMEOUT",err)
 m.spawn_child(function() local stream=assert(listener:accept(1000));listener:close();m.sleep(50);stream:close() end)
 local client=assert(n.tcp_connect("127.0.0.1",port,1000))
 local input,e=client:read(16,10);assert(input==nil and e=="TIMEOUT",e);client:close()
 m.sleep(60);assert(n.stats().pending==0);print("NET_CASE_OK")
end}
'''})

    def test_close_while_wait_and_same_direction_busy(self):
        self.run_fixture({"app": r'''
local m=require "ws.module";local n=require "ws.net"
return {init=function()
 local listener=assert(n.tcp_listen("127.0.0.1",0));local finished=false
 m.spawn_child(function() local stream,e=listener:accept(1000);assert(stream==nil and e~=nil);finished=true end)
 m.sleep(1)
 local stream,e=listener:accept(10);assert(stream==nil and e=="NET_BUSY",e)
 listener:close();listener:close();m.sleep(5);assert(finished)
 assert(n.stats().pending==0 and n.stats().sockets==0);print("NET_CASE_OK")
end}
'''})

    def test_udp_connected_echo_empty_and_truncated_datagrams(self):
        self.run_fixture({"app": r'''
local m=require "ws.module";local n=require "ws.net";local b=require "ws.bytebuf"
return {init=function()
 local server=assert(n.udp_bind("127.0.0.1",0));local port=server:local_address().port
 local client=assert(n.udp_connect("127.0.0.1",port));assert(client:peer_address().port==port)
 local empty=b.from("");assert(client:send(empty,1000)==0);empty:close()
 local input,e,peer,truncated=server:recvfrom(64,1000)
 assert(input,e);assert(input:readable_bytes()==0 and not truncated);input:close()
 local payload=b.from("abcdef");assert(server:sendto(payload,peer.host,peer.port,1000)==6);payload:close()
 local reply,re,rpeer,cut=client:recvfrom(3,1000)
 assert(reply,re);assert(reply:to_string()=="abc" and cut and rpeer.port==port);reply:close()
 client:close();server:close();assert(n.stats().sockets==0);print("NET_CASE_OK")
end}
'''})

    def test_prepare_and_unmanaged_coroutines_cannot_create_or_wait(self):
        self.run_fixture({"app": r'''
local m=require "ws.module";local n=require "ws.net"
local ok,why=pcall(n.tcp_listen,"127.0.0.1",0);assert(not ok and tostring(why):find("PREPARE"))
return {init=function()
 local listener=assert(n.tcp_listen("127.0.0.1",0))
 local co=coroutine.create(function() listener:accept(10) end)
 local success,err=coroutine.resume(co);assert(not success and tostring(err):find("NO_MANAGED_TASK"))
 listener:close();print("NET_CASE_OK")
end}
'''})

    def test_cross_module_bytebuf_snapshot_is_readonly_and_survives_source_close(self):
        self.run_fixture({"reader": r'''
local keep
return {dispatch=function(op,value)
 if op=="keep" then keep=value;return true end
 assert(op=="read");assert(keep:to_string()=="snapshot")
 local ok=pcall(function() keep:write("x") end);assert(not ok)
 local result=keep;keep=nil;return result
end}
''', "client": r'''
local m=require "ws.module";local b=require "ws.bytebuf"
return {init=function()
 local data=b.from("snapshot");assert(m.send("reader","lua","keep",data))
 data:clear();data:write("changed");data:close()
 local result=m.call("reader","lua","read");assert(result:to_string()=="snapshot");result:close()
 collectgarbage("collect");local stats=b.stats();assert(stats.pins==0);print("NET_CASE_OK")
end}
'''})

    def test_bytebuf_snapshot_survives_publisher_vm_failure_and_restart(self):
        self.run_fixture({"reader": r'''
local value
return {dispatch=function(op,v) if op=="keep" then value=v;return true end return value:to_string() end}
''', "publisher": r'''
local m=require "ws.module";local b=require "ws.bytebuf";local s=require "ws.shared"
return {init=function()
 local writer=s.writer("generation")
 if writer:version()==0 then writer:publish({started=true},0);m.send("reader","lua","keep",b.from("stable"));m.fail("restart snapshot test") end
end}
''', "client": r'''
local m=require "ws.module"
return {init=function()
 m.sleep(30);assert(m.status("publisher").state=="READY")
 assert(m.call("reader","lua","read")=="stable");print("NET_CASE_OK")
end}
'''}, extra={"publisher": ',auto_restart=true,restart={min_delay_ms=1,max_delay_ms=1,max_attempts=3}'},
            shared='{generation={publisher="publisher"}}')

    def test_stop_cancels_pending_accept_and_allows_module_drain(self):
        self.run_fixture({"server": r'''
local m=require "ws.module";local n=require "ws.net"
return {init=function()
 local listener=assert(n.tcp_listen("127.0.0.1",0))
 m.spawn_child(function() local _,e=listener:accept(10000);assert(e~=nil);listener:close() end)
end}
''', "client": r'''
local m=require "ws.module"
return {init=function()
 m.sleep(5);assert(m.stop("server"))
 for _=1,100 do if m.status("server").state=="CLOSED" then print("NET_CASE_OK");return end;m.sleep(2) end
 error("module.stop did not cancel pending network wait")
end}
'''})

    def test_bytebuf_pool_trim_and_range_errors_release_native_storage(self):
        self.run_fixture({"app": r'''
local b=require "ws.bytebuf"
return {init=function()
 local baseline=b.stats().views
 local data=b.alloc(8);data:write_int(42,4,"be",false);assert(data:read_int(4,"be",false)==42)
 local ok=pcall(function() data:read_int(1,"be",false) end);assert(not ok)
 data:clear();data:write("abcdef");local view=data:slice(1,3);assert(view:to_string()=="bcd")
 data:clear();data:write("xxxxxx");assert(view:to_string()=="bcd")
 local pair=b.compose({view,view});assert(pair:to_string()=="bcdbcd")
 pair:close();view:close();data:close();collectgarbage("collect");b.trim()
 local stats=b.stats();assert(stats.views==baseline and stats.pins==0 and stats.cached_bytes==0)
 print("NET_CASE_OK")
end}
'''})

    def run_suite(self, code: str, command: str = "test") -> tuple[subprocess.CompletedProcess[str], dict]:
        with tempfile.TemporaryDirectory(prefix="ws-network-suite-") as temporary:
            directory = Path(temporary)
            module = directory / "modules/app"
            module.mkdir(parents=True)
            (module / "package.wd").write_text('return {module="app"}\n')
            (module / "main.lua").write_text("return {}\n")
            (module / "network.test.lua").write_text(code)
            (directory / "runtime.lua").write_text('return {source_root="modules",modules={app={entry_script="app/main.lua"}},start={}}\n')
            (directory / "ws.test.lua").write_text('return {runtime="runtime.lua",defaults={timeout_ms=1000,cleanup_timeout_ms=500},files={{file="app/network.test.lua",mode="unit"}}}\n')
            result = subprocess.run([str(BINARY), command, "--config", "ws.test.lua", "--report-dir", "report"],
                cwd=directory, capture_output=True, text=True, timeout=15, check=False)
            report = directory / "report/summary.json"
            return result, json.loads(report.read_text()) if report.exists() else {}

    def test_test_executor_detects_socket_and_bytebuf_leaks_and_allows_cleanup(self):
        result, report = self.run_suite(r'''
local test=require "ws.test";local net=require "ws.net";local b=require "ws.bytebuf"
local retained={}
return test.suite{name="network resources",cases={
 test.case("socket",function() retained.socket=assert(net.tcp_listen("127.0.0.1",0)) end),
 test.case("buffer",function() retained.buffer=b.from("leaked") end),
 test.case("closed",function()
  local listener <close> = assert(net.tcp_listen("127.0.0.1",0))
  local data <close> = b.from("released")
 end),
 test.case("predicate",function(t)
  t:eventually(function()
   local ok,e=pcall(net.udp_bind,"127.0.0.1",0)
   assert(not ok and tostring(e):find("TEST_PREDICATE_YIELD"));return true
  end)
 end),
}}
''')
        output = result.stdout + result.stderr
        self.assertEqual(result.returncode, 1, output)
        statuses = {item["id"].split("::")[-1]: item["status"] for item in report.get("results", [])}
        self.assertEqual(statuses, {"socket": "LEAK", "buffer": "LEAK", "closed": "PASS", "predicate": "PASS"}, output)

    def test_micro_benchmark_rejects_network_creation_before_side_effects(self):
        result, _ = self.run_suite(r'''
local test=require "ws.test";local net=require "ws.net"
return test.suite{name="network micro guard",benchmarks={test.bench("network forbidden",function()
 net.tcp_listen("127.0.0.1",0)
 error("NETWORK_SIDE_EFFECT_WAS_ALLOWED")
end,{warmup_ms=0,measure_ms=5,repeats=1})}}
''', "bench")
        output = result.stdout + result.stderr
        self.assertEqual(result.returncode, 1, output)
        self.assertNotIn("NETWORK_SIDE_EFFECT_WAS_ALLOWED", output)

    def test_network_backpressure_rejects_before_acceptance_and_releases_capacity(self):
        self.run_fixture({"app": r'''
local n=require "ws.net";local b=require "ws.bytebuf"
return {init=function()
 local listener=assert(n.tcp_listen("127.0.0.1",0))
 local denied,e=n.udp_bind("127.0.0.1",0);assert(denied==nil and e=="NET_LIMIT",e)
 listener:close()
 local socket=assert(n.udp_bind("127.0.0.1",0));local a=socket:local_address()
 local large=b.from("12345");local count,why=socket:sendto(large,a.host,a.port,100)
 assert(count==nil and why=="NET_LIMIT",why);large:close()
 assert(n.stats().pending==0 and n.stats().write_bytes==0)
 local small=b.from("1234");assert(socket:sendto(small,a.host,a.port,100)==4);small:close()
 local reply=assert(socket:recvfrom(16,100));assert(reply:to_string()=="1234");reply:close();socket:close()
 print("NET_CASE_OK")
end}
'''}, options=',network={max_sockets_per_owner=1,max_write_bytes=4,max_write_bytes_per_owner=4,max_write_bytes_per_socket=4}')

    def test_native_owner_budget_failure_can_be_caught_without_leaking(self):
        self.run_fixture({"app": r'''
local b=require "ws.bytebuf"
return {init=function()
 local baseline=b.stats().owner_views
 local ok,e=pcall(b.alloc,65536);assert(not ok and tostring(e):find("BUF_OWNER_BUDGET"),e)
 assert(b.stats().owner_views==baseline)
 local data=b.from("still running");assert(data:to_string()=="still running");data:close()
 collectgarbage("collect");assert(b.stats().owner_views==baseline)
 print("NET_CASE_OK")
end}
'''}, options=',bytebuf={owner_bytes=65536}')


def main() -> int:
    global BINARY
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--binary", type=Path, default=BINARY)
    args = parser.parse_args()
    BINARY = args.binary.resolve()
    if not BINARY.is_file():
        parser.error(f"runtime binary does not exist: {BINARY}")
    result = unittest.TextTestRunner(verbosity=2).run(unittest.defaultTestLoader.loadTestsFromTestCase(NetworkScenarios))
    return 0 if result.wasSuccessful() else 1


if __name__ == "__main__":
    raise SystemExit(main())
