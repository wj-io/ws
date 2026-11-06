#!/usr/bin/env python3
"""Native WCP VM/ByteBuf lifecycle and protocol integration tests."""
import argparse
import unittest
import test_net
from pathlib import Path
GO_REFERENCE = None


class WCPCases(unittest.TestCase):
    run_fixture = test_net.NetworkScenarios.run_fixture

    def test_echo_fragment_cow_empty_multilink_reconnect(self):
        self.run_fixture({'app': r'''
local m=require 'ws.module';local w=require 'ws.wcp';local b=require 'ws.bytebuf'
return {init=function()
 local l=assert(w.listen('127.0.0.1',0));local port=l:local_address().port
 m.spawn_child(function()
  local s=assert(l:accept(2000));assert(s:peer_address().port>0)
  for i=1,3 do local buf,e,id=s:recv(5000);assert(buf,e);assert(s:send(buf,id));buf:close() end
 end)
 local c,e=w.connect('127.0.0.1',port);assert(c,e)
 local output=b.from(string.rep('z',75000));assert(c:send(output,7));output:set_int(0,88,1);output:close()
 local input,ie,id=c:recv(5000);assert(input,ie);assert(id==7 and input:to_string()==string.rep('z',75000));assert(not pcall(function()input:write('bad')end));input:close()
 m.sleep(80);assert(c:reconnect(2000));assert(c:stats().state=='READY')
 output=b.from('');assert(c:send(output,0));output:close();input,ie,id=c:recv(2000);assert(input,ie);assert(id==0 and input:readable_bytes()==0);input:close()
 output=b.from('tail');assert(c:send(output,3));output:close();input,ie,id=c:recv(2000);assert(input,ie);assert(id==3 and input:to_string()=='tail');input:close()
 c:close();l:close();m.sleep(5);assert(require('ws.net').stats().pending==0);print('NET_CASE_OK')
end}
'''})

    def test_reliable_loss_duplicate_and_reorder(self):
        import socket
        import threading
        import select
        import time
        with socket.socket(socket.AF_INET,socket.SOCK_DGRAM) as reserve:
            reserve.bind(('127.0.0.1',0));server_port=reserve.getsockname()[1]
        with socket.socket(socket.AF_INET,socket.SOCK_DGRAM) as proxy:
            proxy.bind(('127.0.0.1',0));proxy_port=proxy.getsockname()[1]
            stop=threading.Event();dropped=set();counter=[0];max_size=[0]
            def command(data):
                pos=0
                for _ in range(3):
                    while pos<len(data):
                        byte=data[pos];pos+=1
                        if not byte&128:break
                return data[pos+1] if pos+1<len(data) else -1
            def pump():
                client=None;pending=[]
                while not stop.is_set():
                    ready,_,_=select.select([proxy],[],[],0.002)
                    if ready:
                        data,addr=proxy.recvfrom(65535);max_size[0]=max(max_size[0],len(data))
                        reverse=addr[1]==server_port
                        if not reverse:client=addr
                        target=client if reverse else ('127.0.0.1',server_port)
                        if target is None:continue
                        cmd=command(data)
                        if cmd==1 and reverse not in dropped:dropped.add(reverse);continue
                        counter[0]+=1
                        pending.append((time.monotonic()+(0.015 if counter[0]%5==0 else 0),data,target))
                        if counter[0]%4==0:pending.append((time.monotonic()+0.003,data,target))
                    now=time.monotonic();due=[x for x in pending if x[0]<=now];pending=[x for x in pending if x[0]>now]
                    for _,data,target in due:proxy.sendto(data,target)
            thread=threading.Thread(target=pump,daemon=True);thread.start()
            try:
                self.run_fixture({'app': r'''
local m=require 'ws.module';local w=require 'ws.wcp';local b=require 'ws.bytebuf'
return {init=function()
 local l=assert(w.listen('127.0.0.1',SERVER_PORT));local done=false
 m.spawn_child(function()
  local peer=assert(l:accept(2000));local input,e=peer:recv(6000);assert(input,e)
  assert(input:to_string()==string.rep('r',80000));assert(peer:send(input));input:close();done=true
 end)
 local c=assert(w.connect('127.0.0.1',PROXY_PORT));local payload=b.from(string.rep('r',80000))
 assert(c:send(payload));payload:close();local input,e=c:recv(6000);assert(input,e)
 assert(input:to_string()==string.rep('r',80000));input:close();assert(c:stats().retransmits>0);assert(done)
 c:close();l:close();print('NET_CASE_OK')
end}
'''.replace('SERVER_PORT',str(server_port)).replace('PROXY_PORT',str(proxy_port))})
            finally:
                stop.set();thread.join(1)
            self.assertEqual(dropped,{False,True})
            self.assertLessEqual(max_size[0],1200)

    def test_go_reference_bidirectional(self):
        if GO_REFERENCE is None:self.skipTest('optional: --go-reference CHECKOUT enables real Go interoperability')
        import subprocess, tempfile, os, socket
        with tempfile.TemporaryDirectory(prefix='ws-wcp-interop-') as temporary:
            root=Path(temporary);peer=root/'peer'
            env=dict(os.environ,GOTOOLCHAIN='local',GOPROXY='off',GOSUMDB='off')
            subprocess.run(['go','build','-o',str(peer),str(Path(__file__).resolve().parent/'fixtures/wcp_peer.go')],cwd=GO_REFERENCE,env=env,check=True,capture_output=True)
            go_server=subprocess.Popen([str(peer),'server','127.0.0.1:0'],stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True)
            try:
                port=int(go_server.stdout.readline().strip().rsplit(':',1)[1])
                self.run_fixture({'app':r'''
local w=require 'ws.wcp';local b=require 'ws.bytebuf'
return {init=function()
 local c=assert(w.connect('127.0.0.1',GO_PORT));local data=b.from(string.rep('w',70000));assert(c:send(data));data:close()
 local response,e=c:recv(8000);assert(response,e);assert(response:to_string()==string.rep('w',70000));response:close()
 c:close();print('NET_CASE_OK')
end}
'''.replace('GO_PORT',str(port))})
            finally:
                go_server.terminate();go_server.communicate(timeout=3)
            with socket.socket(socket.AF_INET,socket.SOCK_DGRAM) as reserve:
                reserve.bind(('127.0.0.1',0));port=reserve.getsockname()[1]
            app=root/'app';app.mkdir();(app/'package.wd').write_text('return {module="app"}')
            (app/'main.lua').write_text(r'''
local w=require 'ws.wcp';local m=require 'ws.module'
return {init=function()
 local l=assert(w.listen('127.0.0.1',WS_PORT));local s=assert(l:accept(4000))
 local data,e=s:recv(8000);assert(data,e);assert(s:send(data));data:close()
 m.sleep(300);l:close();print('GO_PEER_OK')
end}
'''.replace('WS_PORT',str(port)))
            (root/'runtime.lua').write_text('return {source_root=".",modules={app={entry_script="app/main.lua"}},start={{name="app"}}}')
            server=subprocess.Popen([str(test_net.BINARY),'runtime.lua'],cwd=root,stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True)
            try:
                result=subprocess.run([str(peer),'client','127.0.0.1:'+str(port)],capture_output=True,text=True,timeout=12)
                output,error=server.communicate(timeout=12)
                self.assertEqual(result.returncode,0,result.stdout+result.stderr+error)
                self.assertIn('GO_WCP_OK',result.stdout);self.assertEqual(server.returncode,0,output+error)
            finally:
                if server.poll() is None:server.kill();server.communicate()

    def test_wait_busy_timeouts_and_close(self):
        self.run_fixture({'app': r'''
local m=require 'ws.module';local w=require 'ws.wcp'
return {init=function()
 local l=assert(w.listen('127.0.0.1',0));local x,e=l:accept(5);assert(not x and e=='TIMEOUT',e)
 local c=assert(w.connect('127.0.0.1',l:local_address().port));local s=assert(l:accept(1000))
 local done=false;m.spawn_child(function()local data,err=s:recv(1000);assert(not data and err=='WCP_CLOSED',err);done=true end)
 m.sleep(1);x,e=s:recv(5);assert(not x and e=='WCP_BUSY',e)
 s:close();s:close();m.sleep(10);assert(done)
 x,e=c:recv(5);assert(not x and e=='TIMEOUT',e);c:close();l:close();print('NET_CASE_OK')
end}
'''})

    def test_latest_lossy_and_transactional_queue_failure(self):
        self.run_fixture({'app': r'''
local m=require 'ws.module';local w=require 'ws.wcp';local b=require 'ws.bytebuf'
return {init=function()
 local opts={pacing=false,max_message_bytes=2000,send_queue_bytes=2000,receive_bytes=4000,
 links={{id=1,policy='latest'},{id=2,policy='lossy'}}}
 local l=assert(w.listen('127.0.0.1',0,opts));local c=assert(w.connect('127.0.0.1',l:local_address().port,opts));local s=assert(l:accept(1000))
 local old=b.from('old');assert(c:send(old,1));old:close()
 local large=b.from(string.rep('x',1200));local ok,e=c:send(large,1);assert(not ok and e=='WCP_MESSAGE_TOO_LARGE',e);large:close()
 local data,err,id=s:recv(1000);assert(data,err);assert(id==1 and data:to_string()=='old');data:close()
 local one=b.from('one');local two=b.from('two');assert(c:send(one,1));assert(c:send(two,1));one:close();two:close()
 data,err,id=s:recv(1000);assert(data,err);assert(data:to_string()=='two' and id==1);data:close()
 local bytes=b.from('lossy');assert(c:send(bytes,2));bytes:close();data,err,id=s:recv(1000);assert(data,err);assert(id==2);data:close()
 c:close();l:close();print('NET_CASE_OK')
end}
'''})

    def test_invalid_options_logged_and_prepare_guard(self):
        output=self.run_fixture({'app': r'''
local w=require 'ws.wcp'
assert(not pcall(function()w.listen('127.0.0.1',0)end))
return {init=function()
 for _,opts in ipairs({{mtu=1},{typo=true},{links={{id=0},{id=0}}},{links={{id=2,policy='unknown'}}}}) do
  assert(not pcall(function()w.listen('127.0.0.1',0,opts)end))
 end
 local l=assert(w.listen('127.0.0.1',0));assert(not pcall(l.close,{}));l:close()
 for i=1,100 do assert(not pcall(w.listen,'127.0.0.1',0,{mtu=1})) end
 print('NET_CASE_OK')
end}
'''})
        self.assertIn('ws.wcp',output)
        self.assertIn('WCP_ARGUMENT_OR_EXECUTION',output)
        self.assertIn('WCP_FAILURES_SUPPRESSED',output)
        self.assertLessEqual(output.count('WCP_ARGUMENT_OR_EXECUTION'),32)

    def test_log_failure_preserves_original_exception(self):
        import test_log
        test_log.BINARY=test_net.BINARY
        result,_=test_log.LogScenarios.run_fixture(self,r'''
local w=require 'ws.wcp';local log=require 'ws.log';local m=require 'ws.module'
return {init=function()
 m.sleep(10);assert(log.set_output('ws.wcp',{type='console',stream='stdout'}))
 local ok,err=pcall(w.listen,'127.0.0.1',0,{mtu=1})
 assert(not ok and tostring(err):find('WCP_ARGUMENT',1,true))
 assert(log.info(nil,'value','WCP_ORIGINAL_PRESERVED'))
end}
''',closed_stdout=True)
        self.assertEqual(result.returncode,0,result.stderr)
        self.assertIn('WCP_ORIGINAL_PRESERVED',result.stderr)
        self.assertIn('log_delivery_failed',result.stderr)

    def test_unreachable_connect_cleans_candidate_and_logs(self):
        output=self.run_fixture({'app': r'''
local w=require 'ws.wcp';local n=require 'ws.net'
return {init=function()
 local reserve=assert(n.udp_bind('127.0.0.1',0));local p=reserve:local_address().port
 local s,e=w.connect('127.0.0.1',p,{handshake_ms=50},200);assert(not s and e=='WCP_HANDSHAKE_TIMEOUT',e)
 reserve:close();assert(n.stats().sockets==0 and n.stats().pending==0);print('NET_CASE_OK')
end}
'''})
        self.assertIn('WCP_HANDSHAKE_TIMEOUT',output)

    def test_module_stop_releases_native_objects_without_gc(self):
        self.run_fixture({'app': r'''
local w=require 'ws.wcp';local m=require 'ws.module';local n=require 'ws.net'
return {init=function()
 m.sleep(10);assert(n.stats().sockets==0);m.stop('worker');m.sleep(10)
 print('NET_CASE_OK')
end}
''','worker':r'''
local w=require 'ws.wcp';local m=require 'ws.module'
return {init=function()
 _G.listener=assert(w.listen('127.0.0.1',0));m.spawn_child(function()_G.listener:accept(10000)end)
end}
'''})


if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--binary',type=str);p.add_argument('--go-reference',type=Path);args,remaining=p.parse_known_args()
    GO_REFERENCE=args.go_reference
    if args.binary:
        from pathlib import Path
        test_net.BINARY=Path(args.binary).resolve()
    unittest.main(argv=[__file__,*remaining])
