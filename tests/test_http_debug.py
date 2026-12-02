#!/usr/bin/env python3
"""Real HTTP management, source permissions and embedded React integration."""
from __future__ import annotations
import argparse
from collections import deque
from concurrent.futures import ThreadPoolExecutor
import http.client
import json
from pathlib import Path
import queue
import socket
import errno
import re
import resource
import signal
import subprocess
import tempfile
import threading
import time
import unittest
from build_paths import default_binary

BINARY = default_binary()


def lua(value):
    """Encode plain fixture data without executing configuration source."""
    if isinstance(value,dict):
        return '{'+','.join('['+json.dumps(key)+']='+lua(item) for key,item in value.items())+'}'
    if isinstance(value,list):
        return '{'+','.join(map(lua,value))+'}'
    if isinstance(value,bool):
        return 'true' if value else 'false'
    return json.dumps(value)


class HttpDebug(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory(prefix="ws-http-debug-")
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.lines = deque(maxlen=300)
        self.events = queue.Queue()

    def start(self, *, token=None, host="127.0.0.1", cli=False, options=None,
              conf_text=None, conf_format="yaml", conf_reader="open", preload=None,
              include_default_args=True, expect_failure=False, app_shutdown_failure=False,
              file_size_limit=None, profile_workload=False):
        if cli and conf_text is None:
            with socket.socket() as probe:
                try: probe.bind(("127.0.0.1",32324))
                except OSError as problem:
                    if problem.errno==errno.EADDRINUSE:self.skipTest("user's port 32324 already in use")
                    raise
        app = self.root / "modules/app"
        app.mkdir(parents=True)
        (app / "package.wd").write_text('return {module="app"}\n')
        arguments = {"port":0,"host":host} if include_default_args else {}
        if token is not None:arguments['token']=token
        arguments.update(options or {})
        configuration_load=''
        if conf_text is not None:
            self.conf_path=self.root/('debug.'+conf_format)
            self.conf_path.write_text(conf_text)
            filename=json.dumps(self.conf_path.name)
            if preload is None:
                if conf_reader=='open':configuration_load='settings=assert(conf.open('+filename+'))'
                else:configuration_load='local loaded,problem,handle=conf.load('+filename+',{});assert(loaded,problem);settings=assert(handle)'
        (app / "main.lua").write_text('''local m=require("ws.module")
local conf=require("ws.conf")
local settings
local profile_rounds,profile_idle_rounds,profile_block_idle=0,0,false
local function profile_hotspot()
 local total=0
 for i=1,120000 do total=total+i%13 end
 return total
end
return {init=function()
 assert(m.caller()==nil)
 local admin_ok,err=pcall(require,"ws.admin"); assert(not admin_ok and tostring(err):find("ADMIN_FORBIDDEN"))
 local first=m.now_ms(); m.sleep(2); assert(m.now_ms()>=first)
 CONFIGURATION_LOAD
 m.load("ws.http_debug",{args=OPTIONS})
 PROFILE_WORKLOAD
 print("APP_READY")
end,dispatch=function(cmd)
 if cmd=="profile_block" then
  local finish=m.now_ms()+350
  repeat profile_hotspot() until m.now_ms()>=finish
  profile_block_idle=debug.gethook()==nil
  return true
 end
 if cmd=="profile_probe" then return {rounds=profile_rounds,idle=profile_idle_rounds,block_idle=profile_block_idle} end
 if cmd=="caller" then return m.caller() end
 if cmd=="reload_conf" then assert(settings,"configuration was not opened");return settings:reload(true) end
 if cmd=="restart_debug" then return m.restart("ws.http_debug") end
 return "pong"
end,SHUTDOWN}
'''.replace('OPTIONS',lua(arguments)).replace('CONFIGURATION_LOAD',configuration_load)
            .replace('PROFILE_WORKLOAD', """m.spawn_child(function()
  -- This task and ordinary coroutine both predate the first collection.
  local work=coroutine.create(function() while true do profile_hotspot();coroutine.yield() end end)
  while true do
   if debug.gethook()==nil then profile_idle_rounds=profile_idle_rounds+1 end
   assert(coroutine.resume(work));profile_rounds=profile_rounds+1;m.sleep(3)
  end
 end)""" if profile_workload else '')
            .replace('SHUTDOWN', 'shutdown=function() error("SHUTDOWN_PRIVATE_CAUSE") end' if app_shutdown_failure else ''))
        config = self.root / "runtime.lua"
        configuration={'source_root':'modules','modules':{'app':{'entry_script':'app/main.lua','max_payload_bytes':2097152,'mq_bytes':16777216}},'start':[{'name':'app'}]}
        if preload=='runtime':configuration['conf_files']=[self.conf_path.name]
        config.write_text('return '+lua(configuration)+'\n')
        command=['--mod','http_debug','--mod','ws.http_debug'] if cli else []
        if not cli or preload=='runtime':command.append(str(config))
        if preload=='cli':command=['--conf',self.conf_path.name,*command]
        def limit_regular_files():
            signal.signal(signal.SIGXFSZ,signal.SIG_IGN)
            resource.setrlimit(resource.RLIMIT_FSIZE,(file_size_limit,file_size_limit))
        self.process = subprocess.Popen([str(BINARY), *command], cwd=self.root, text=True,
                                        stdout=subprocess.PIPE, stderr=subprocess.STDOUT, bufsize=1,
                                        preexec_fn=limit_regular_files if file_size_limit is not None else None)
        def collect():
            for line in self.process.stdout:
                self.lines.append(line)
                self.events.put(line)
        self.reader=threading.Thread(target=collect,daemon=True);self.reader.start()
        self.addCleanup(self.stop)
        self.token=arguments.get('token')
        if expect_failure:
            code=self.process.wait(timeout=10)
            self.reader.join(timeout=1)
            self.assertNotEqual(code,0,''.join(self.lines))
            self.assertFalse(any('http_debug listening' in line for line in self.lines),''.join(self.lines))
            return
        self.wait_for_listener()

    def wait_for_listener(self):
        """Consume a fresh startup log, including a new listener after restart."""
        deadline=time.monotonic()+10
        while time.monotonic()<deadline:
            try: line=self.events.get(timeout=.1)
            except queue.Empty:
                if self.process.poll() is not None: self.fail(''.join(self.lines))
                continue
            if 'http_debug listening' in line:
                match=re.search(r'port[= :]+(\d+)',line)
                if match:
                    self.port=int(match.group(1))
                    return
        self.fail('did not listen: '+''.join(self.lines))

    def stop(self):
        if self.process.poll() is None:
            self.process.terminate()
            try:self.process.wait(timeout=3)
            except subprocess.TimeoutExpired:self.process.kill();self.process.wait(timeout=3)
        self.reader.join(timeout=1);self.process.stdout.close()

    def request(self,path,body=None,headers=None,method=None,auth=True):
        h={'X-WS-Debug-Request':'1','Connection':'close'}
        if auth and self.token:h['Authorization']='Bearer '+self.token
        if body is not None:h['Content-Type']='application/json'
        h.update(headers or {})
        connection=http.client.HTTPConnection('127.0.0.1',self.port,timeout=5)
        connection.request(method or ('POST' if body is not None else 'GET'),path,
                           body=json.dumps(body,ensure_ascii=False).encode() if body is not None else None,headers=h)
        response=connection.getresponse();data=response.read();result=(response.status,{k.lower():v for k,v in response.getheaders()},data)
        connection.close();return result

    def api(self,path,body=None,**kwargs):
        status,headers,data=self.request('/api/v1'+path,body,**kwargs)
        return status,json.loads(data)

    def test_profile_deadline_samples_exact_vm_and_uninstalls_idle_hooks(self):
        self.start(profile_workload=True)
        def probe():
            values=self.execute_in_app('local m=require("ws.module");local p=m.call("app","lua","profile_probe") as {string:integer};return p.rounds,p.idle')['values']
            return {"rounds":int(values[0]),"idle":int(values[1])}
        time.sleep(.03)
        before=probe()
        self.assertGreater(before['idle'],0)
        _,state=self.api('/state')
        target=next(row for row in state['data']['modules'] if row['name']=='app')
        request={'op':'start','instance':'app','expected_incarnation':target['incarnation'],'duration_ms':200}
        for invalid in (0,99,1000001,2**40):
            self.assertEqual(self.api('/profile',{**request,'duration_ms':invalid})[0],400)
        self.assertEqual(self.api('/profile',{**request,'expected_incarnation':target['incarnation']+1})[0],409)
        _,idle=self.api('/profile');self.assertEqual(idle['data']['state'],'idle')
        status,accepted=self.api('/profile',request)
        self.assertEqual(status,200,accepted)
        session=accepted['data']['id']
        self.assertEqual(self.api('/profile',request)[0],409)
        # No polling or browser timer: the host must stop on its own deadline.
        time.sleep(.4)
        status,outcome=self.api('/profile',{'op':'result','id':session})
        self.assertEqual(status,200,outcome)
        data=outcome['data'];profile=data['profile']
        self.assertEqual(data['state'],'complete');self.assertEqual(data['stop_reason'],'DURATION')
        self.assertEqual(data['remaining_ms'],0)
        self.assertGreater(profile['observed_samples'],0)
        self.assertEqual(profile['unit'],'lua_instruction_samples')
        self.assertEqual(profile['sampling_strategy'],'bounded-reservoir')
        self.assertTrue(profile['function_metrics_available'])
        self.assertEqual(profile['mode'],'lua-samples-calls')
        hotspot=next(frame for frame in profile['frames'] if frame['name']=='profile_hotspot')
        self.assertGreater(hotspot['entered_calls'],0)
        self.assertGreater(hotspot['completed'],0)
        self.assertGreater(hotspot['observed_elapsed_ns'],0)
        self.assertGreaterEqual(hotspot['observed_cpu_ns'],hotspot['observed_self_cpu_ns'])
        if profile['thread_cpu_available']:
            self.assertGreater(profile['selected_cpu_ns'],0)
            self.assertGreater(hotspot['observed_self_cpu_ns'],0)
        self.assertLess(profile['duration_ns'],500000000)
        frames=profile['speedscope']['shared']['frames']
        self.assertTrue(any('profile_hotspot' in frame['name'] for frame in frames),frames)
        samples=profile['speedscope']['profiles'][0]['samples']
        self.assertTrue(samples);self.assertLessEqual(len(samples),128)
        self.assertTrue(all(0<=frame<len(frames) for stack in samples for frame in stack))
        # The only sampled coroutine metadata must belong to the bound VM.
        metadata={row['id']:row for row in profile['coroutines']}
        for sample in profile['sample_metadata']:
            self.assertEqual(metadata[sample['coroutine']]['module'],'app')
            self.assertEqual(metadata[sample['coroutine']]['incarnation'],target['incarnation'])
        after=probe();time.sleep(.04);later=probe()
        self.assertGreater(later['idle'],after['idle'],'sampling hook leaked after deadline')
        self.assertEqual(later['rounds']-after['rounds'],later['idle']-after['idle'])
        frozen=self.api('/profile',{'op':'result','id':session})[1]['data']['profile']
        self.assertEqual(frozen,profile,'result must freeze at deadline')
        self.assertEqual(self.api('/profile',{'op':'stop','id':session+1})[0],409)
        status,again=self.api('/profile',{**request,'duration_ms':1000000})
        self.assertEqual(status,200,again)
        self.assertEqual(again['data']['duration_ms'],1000000)
        next_id=again['data']['id'];self.assertGreater(next_id,session)
        _,stopped=self.api('/profile',{'op':'stop','id':next_id})
        self.assertEqual(stopped['data']['stop_reason'],'STOPPED')
        self.assertEqual(self.api('/profile',{'op':'result','id':session})[0],409)

    def test_profile_function_metrics_can_be_disabled_and_option_is_strict(self):
        self.start(profile_workload=True)
        _,state=self.api('/state');target=next(row for row in state['data']['modules'] if row['name']=='app')
        request={'op':'start','instance':'app','expected_incarnation':target['incarnation'],'duration_ms':100}
        self.assertEqual(self.api('/profile',{**request,'function_metrics':'true'})[0],400)
        status,accepted=self.api('/profile',{**request,'function_metrics':False})
        self.assertEqual(status,200,accepted)
        self.assertFalse(accepted['data']['function_metrics'])
        time.sleep(.2)
        _,result=self.api('/profile',{'op':'result','id':accepted['data']['id']})
        profile=result['data']['profile']
        self.assertEqual(profile['mode'],'lua-samples')
        self.assertFalse(profile['function_metrics_available'])
        self.assertTrue(profile['speedscope']['profiles'][0]['samples'])
        self.assertTrue(all(frame['entered_calls']==0 for frame in profile['frames']))
        if profile['thread_cpu_available']:self.assertGreater(profile['selected_cpu_ns'],0)

    def test_profile_rejection_logs_only_safe_operation_metadata(self):
        self.start()
        self.route_http_errors()
        status,result=self.api('/profile',{'op':'start','instance':'app','expected_incarnation':1,
                                          'duration_ms':0,'token':'PROFILE_SECRET_NEVER_LOG'})
        self.assertEqual(status,400,result)
        self.assertFalse(result['error']['uncertain'])
        logs=self.http_errors()
        self.assertIn('operation_failed',logs)
        self.assertIn('/api/v1/profile',logs)
        self.assertNotIn('PROFILE_SECRET_NEVER_LOG',logs)

    def test_profile_deadline_unhooks_cpu_bound_lua_before_task_returns(self):
        self.start(profile_workload=True)
        _,state=self.api('/state');target=next(row for row in state['data']['modules'] if row['name']=='app')
        self.api('/profile',{'op':'start','instance':'app','expected_incarnation':target['incarnation'],'duration_ms':100})
        self.execute_in_app('local m=require("ws.module");m.send("app","lua","profile_block")')
        # This RPC only completes after the CPU-bound dispatch returns.
        probe=self.execute_in_app('local m=require("ws.module");local p=m.call("app","lua","profile_probe") as {string:any};return p.block_idle')
        self.assertEqual(probe['values'],['true'],probe)
        _,result=self.api('/profile',{'op':'result','id':1})
        self.assertEqual(result['data']['stop_reason'],'DURATION',result)
        self.assertLess(result['data']['profile']['duration_ns'],250000000)

    def test_profile_empty_waiting_vm_and_get_security_do_not_start_collection(self):
        self.start()
        _,state=self.api('/state');target=next(row for row in state['data']['modules'] if row['name']=='app')
        self.assertEqual(self.api('/profile',headers={'Origin':'http://evil.invalid'})[0],403)
        self.assertEqual(self.api('/profile',{'op':'start','instance':'app','expected_incarnation':target['incarnation'],'duration_ms':100},headers={'Content-Type':'text/plain'})[0],415)
        _,idle=self.api('/profile');self.assertEqual(idle['data']['state'],'idle')
        self.api('/profile',{'op':'start','instance':'app','expected_incarnation':target['incarnation'],'duration_ms':100})
        time.sleep(.2)
        _,result=self.api('/profile',{'op':'result','id':1})
        self.assertEqual(result['data']['profile']['speedscope']['profiles'][0]['samples'],[])

    def test_profile_stops_on_target_restart_and_preserves_security_checks(self):
        self.start(token='profile-private-token',profile_workload=True)
        self.assertEqual(self.api('/profile',auth=False)[0],401)
        _,state=self.api('/state');target=next(row for row in state['data']['modules'] if row['name']=='app')
        _,accepted=self.api('/profile',{'op':'start','instance':'app','expected_incarnation':target['incarnation'],'duration_ms':10000})
        self.assertEqual(self.api('/modules/restart',{'name':'app'})[0],200)
        deadline=time.monotonic()+3
        while time.monotonic()<deadline:
            _,state=self.api('/profile')
            if state['data']['state']=='complete':break
            time.sleep(.01)
        self.assertEqual(state['data']['stop_reason'],'TARGET_CHANGED',state)
        _,data=self.api('/profile',{'op':'result','id':accepted['data']['id']})
        self.assertEqual(data['data']['incarnation'],target['incarnation'])

    def wait_for_terminal(self, text):
        deadline=time.monotonic()+2
        while time.monotonic()<deadline:
            if any(text in line for line in self.lines):return
            try:self.events.get(timeout=.05)
            except queue.Empty:pass
        self.fail('terminal did not contain '+repr(text)+': '+''.join(self.lines))

    def route_http_errors(self):
        self.error_log=self.root/'http_debug-errors.log'
        status,result=self.api('/log',{'op':'configure','config':{
            'format':'{sys.level}|{sys.name}|{sys.moduleid}|{fields}',
            'names':{'http_debug':{'level':'error','output':{'type':'file',
                'filename':str(self.error_log),'interval':'none','max_bytes':0}}}}})
        self.assertEqual(status,200,result)

    def http_errors(self):
        return self.error_log.read_text() if self.error_log.exists() else ''

    @staticmethod
    def unused_port():
        with socket.socket() as probe:
            probe.bind(('127.0.0.1',0))
            return probe.getsockname()[1]

    def execute_in_app(self, source):
        status,result=self.api('/exec',{'instance':'app','source':source})
        self.assertEqual(status,200,result)
        self.assertTrue(result['data']['ok'],result)
        return result['data']

    def assert_client_limit(self, maximum):
        """Hold completed keep-alive requests so the next connection must be rejected."""
        clients=[]
        try:
            for _ in range(maximum):
                client=http.client.HTTPConnection('127.0.0.1',self.port,timeout=2)
                clients.append(client)
                client.request('GET','/api/v1/meta',headers={'X-WS-Debug-Request':'1'})
                response=client.getresponse();response.read()
                self.assertEqual(response.status,200)
            extra=http.client.HTTPConnection('127.0.0.1',self.port,timeout=2)
            clients.append(extra)
            with self.assertRaises((http.client.RemoteDisconnected,ConnectionResetError,BrokenPipeError)):
                extra.request('GET','/api/v1/meta',headers={'X-WS-Debug-Request':'1'})
                extra.getresponse()
        finally:
            for client in clients:client.close()

    def restart_debug(self, token):
        """Submit once from the business VM; the old transport may close before replying."""
        try:
            self.execute_in_app('local m=require("ws.module"); return m.call("app","lua","restart_debug")')
        except (http.client.RemoteDisconnected,ConnectionResetError,BrokenPipeError):
            pass
        self.wait_for_listener()
        self.token=token

    def test_configless_cli_aliases_use_one_debug_vm(self):
        (self.root/'unrelated.ws').write_text('deliberately invalid WS source')
        self.start(cli=True)
        self.assertEqual(self.port,32324)
        status,state=self.api('/state');self.assertEqual(status,200,state)
        self.assertEqual([row['name'] for row in state['data']['modules']],['ws.http_debug'])
        self.assertFalse(state['data']['stats']['enabled'])

    def test_embedded_assets_version_and_default_stats(self):
        self.start()
        status,headers,body=self.request('/')
        self.assertEqual(status,200);self.assertIn(b'app.js',body)
        self.assertIn("frame-ancestors 'none'",headers['content-security-policy'])
        for path in ('/app.js','/app.css','/licenses.txt'):
            self.assertEqual(self.request(path)[0],200)
        status,meta=self.api('/meta');self.assertEqual(status,200)
        self.assertEqual(meta['data']['version'],(Path(__file__).resolve().parents[1]/'VERSION').read_text().strip())
        status,state=self.api('/state');self.assertEqual(status,200)
        self.assertFalse(state['data']['stats']['enabled'])
        self.assertFalse(state['data']['capabilities']['hot_update']['supported'])
        self.assertIsInstance(state['data']['modules'],list)
        self.assertTrue(any(row['name']=='app' for row in state['data']['modules']))
        self.assertNotIn('lua_heap_bytes',next(row for row in state['data']['modules'] if row['name']=='app'))

    def test_auth_host_origin_and_simple_request_blocked(self):
        self.start(token='abcdefghijklmnop')
        self.assertEqual(self.api('/meta',auth=False)[0],200)
        self.assertEqual(self.api('/state',auth=False)[0],401)
        self.assertEqual(self.api('/state',headers={'Host':'evil.example'})[0],403)
        self.assertEqual(self.api('/stats',{'enabled':True},headers={'Origin':'https://evil.example'})[0],403)
        self.assertEqual(self.api('/stats',{'enabled':True},headers={'X-WS-Debug-Request':''})[0],403)
        self.assertEqual(self.api('/stats',{'enabled':True},headers={'Content-Type':'text/plain'})[0],415)
        self.assertFalse(self.api('/state')[1]['data']['stats']['enabled'])
        self.assertNotIn('abcdefghijklmnop',''.join(self.lines))

    def test_yaml_section_overrides_load_args_and_keeps_http_security_checks(self):
        port=self.unused_port()
        self.start(token='argument-token-123',options={'host':'127.0.0.2','port':0,'max_clients':1,'allowed_hosts':['argument.example']},
                   conf_text=f'''http_debug:
  host: 127.0.0.1
  port: {port}
  max_clients: 2
  token: section-token-123
  allowed_hosts: [section.example]
''')
        self.token='section-token-123'
        self.assertEqual(self.port,port)
        self.assertEqual(self.api('/state',auth=False)[0],401)
        self.assertEqual(self.api('/state',headers={'Authorization':'Bearer argument-token-123'})[0],401)
        status,state=self.api('/state');self.assertEqual(status,200,state)
        self.assertEqual(state['data']['server']['host'],'127.0.0.1')
        allowed={'Host':f'section.example:{port}','Origin':f'http://section.example:{port}'}
        self.assertEqual(self.api('/state',headers=allowed)[0],200)
        self.assertEqual(self.api('/state',headers={'Host':f'argument.example:{port}'})[0],403)
        self.assertEqual(self.api('/state',headers={**allowed,'Origin':'https://evil.example'})[0],403)
        self.assertNotIn('section-token-123',''.join(self.lines))
        self.assert_client_limit(2)

    def test_ini_load_publishes_unbound_http_section_without_explicit_args(self):
        self.start(include_default_args=False,conf_reader='load',conf_format='ini',conf_text='''[http_debug]
host=127.0.0.1
port=0
token=ini-section-token
allowed_hosts=first.example,second.example
''')
        self.token='ini-section-token'
        self.assertEqual(self.api('/state',auth=False)[0],401)
        self.assertEqual(self.api('/state')[0],200)
        for host in ('first.example','second.example'):
            self.assertEqual(self.api('/state',headers={'Host':f'{host}:{self.port}'})[0],200)
        self.assertEqual(self.api('/state',headers={'Host':f'other.example:{self.port}'})[0],403)

    def test_missing_http_section_keeps_args_and_default_host(self):
        self.start(include_default_args=False,options={'port':0,'max_clients':2,'token':'argument-token-123','allowed_hosts':['argument.example']},
                   conf_text='telnet_debug:\n  port: 2323\n  max_clients: 5\n  token: sibling-section-token\n')
        self.assertEqual(self.api('/state')[1]['data']['server']['host'],'127.0.0.1')
        self.assertEqual(self.api('/state',auth=False)[0],401)
        self.assertEqual(self.api('/state',headers={'Host':f'argument.example:{self.port}'})[0],200)
        self.assert_client_limit(2)

    def assert_invalid_section(self, text, error):
        port=self.unused_port()
        self.start(options={'port':port},conf_text=text,expect_failure=True)
        self.assertRegex(''.join(self.lines),error)
        with self.assertRaises(OSError):
            socket.create_connection(('127.0.0.1',port),timeout=.3)

    def test_invalid_cached_type_is_rejected_before_http_bind(self):
        self.assert_invalid_section('http_debug:\n  port: not-an-integer\n',r'CONF_PARSE')

    def test_unknown_cached_option_is_rejected_before_http_bind(self):
        self.assert_invalid_section('http_debug:\n  unexpected_option: true\n',r'unknown http_debug option')

    def test_cached_non_loopback_host_requires_a_secure_token_before_bind(self):
        self.assert_invalid_section('http_debug:\n  host: 0.0.0.0\n  token: short\n',r'non-loopback http_debug requires a token')

    def test_invalid_cached_allowed_hosts_are_rejected_before_http_bind(self):
        self.assert_invalid_section('http_debug:\n  allowed_hosts: ["bad/host"]\n',r'invalid allowed_hosts')

    def test_conf_reload_waits_for_restart_and_deleted_section_restores_original_args(self):
        argument_port=self.unused_port()
        self.start(token='argument-token-123',options={'port':argument_port,'max_clients':1,'allowed_hosts':['argument.example']},
                   conf_text='http_debug:\n  port: 0\n  max_clients: 2\n  token: first-section-token\n  allowed_hosts: [first.example]\n')
        self.token='first-section-token'
        self.wait_for_terminal('APP_READY')
        first_port=self.port
        initial=next(row for row in self.api('/state')[1]['data']['modules'] if row['name']=='ws.http_debug')
        next_port=self.unused_port()
        self.conf_path.write_text(f'http_debug:\n  port: {next_port}\n  max_clients: 3\n  token: next-section-token\n  allowed_hosts: [next.example]\n')
        reloaded=self.execute_in_app('local m=require("ws.module"); return m.call("app","lua","reload_conf")')
        self.assertIn('true',reloaded['values'])
        self.assertEqual(self.api('/state')[1]['data']['server']['port'],first_port)
        self.assertEqual(self.api('/state',headers={'Authorization':'Bearer next-section-token'})[0],401)
        self.execute_in_app('local m=require("ws.module"); return m.load("ws.http_debug",{args={port=1,token="ignored-token"}})')
        unchanged=next(row for row in self.api('/state')[1]['data']['modules'] if row['name']=='ws.http_debug')
        self.assertEqual(unchanged['incarnation'],initial['incarnation'])
        self.assertEqual(sum('http_debug listening' in line for line in self.lines),1)
        self.assertEqual(self.api('/state',headers={'Host':f'first.example:{first_port}'})[0],200)
        self.restart_debug('next-section-token')
        self.assertEqual(self.port,next_port)
        status,state=self.api('/state');self.assertEqual(status,200,state)
        replaced=next(row for row in state['data']['modules'] if row['name']=='ws.http_debug')
        self.assertGreater(replaced['incarnation'],initial['incarnation'])
        self.assertEqual(self.api('/state',headers={'Authorization':'Bearer first-section-token'})[0],401)
        self.assertEqual(self.api('/state',headers={'Host':f'next.example:{next_port}'})[0],200)
        self.assertEqual(self.api('/state',headers={'Host':f'first.example:{next_port}'})[0],403)
        with self.assertRaises(OSError):socket.create_connection(('127.0.0.1',first_port),timeout=.3)
        self.conf_path.write_text('other:\n  enabled: true\n')
        self.execute_in_app('local m=require("ws.module"); return m.call("app","lua","reload_conf")')
        self.restart_debug('argument-token-123')
        self.assertEqual(self.port,argument_port)
        self.assertEqual(self.api('/state')[0],200)
        self.assertEqual(self.api('/state',headers={'Authorization':'Bearer next-section-token'})[0],401)
        self.assertEqual(self.api('/state',headers={'Host':f'argument.example:{argument_port}'})[0],200)
        self.assertEqual(self.api('/state',headers={'Host':f'next.example:{argument_port}'})[0],403)
        self.assert_client_limit(1)

    def test_cli_conf_preloads_http_section_before_configless_mod_start(self):
        self.start(cli=True,preload='cli',conf_text='http_debug:\n  port: 0\n  token: preload-cli-token\n')
        self.token='preload-cli-token'
        self.assertEqual(self.api('/state',auth=False)[0],401)
        status,state=self.api('/state');self.assertEqual(status,200,state)
        self.assertEqual([row['name'] for row in state['data']['modules']],['ws.http_debug'])

    def test_runtime_conf_files_preload_http_section_before_mod_start(self):
        self.start(cli=True,preload='runtime',conf_text='http_debug:\n  port: 0\n  token: preload-runtime-token\n')
        self.token='preload-runtime-token'
        self.assertEqual(self.api('/state',auth=False)[0],401)
        self.assertEqual(self.api('/state')[0],200)
        self.wait_for_terminal('APP_READY')
        self.assertEqual(sum('http_debug listening' in line for line in self.lines),1)

    def test_stats_logs_load_lifecycle_and_ws_exec(self):
        self.start()
        self.assertTrue(self.api('/stats',{'enabled':True})[1]['data']['enabled'])
        status,sample=self.api('/cpu',{'interval_ms':50});self.assertEqual(status,200)
        self.assertIsInstance(sample['data']['modules'],list)
        self.assertEqual(self.api('/log',{'op':'set_level','level':'warn'})[0],200)
        self.assertEqual(self.api('/log?op=get_config')[0],200)
        status,loaded=self.api('/modules/load',{'name':'ws.counter'})
        self.assertEqual(status,200,loaded);self.assertEqual(loaded['data']['name'],'ws.counter')
        status,result=self.api('/exec',{'instance':'app','source':'global web_value:integer=41; print("hello网页"); return web_value+1'})
        self.assertEqual(status,200,result);self.assertTrue(result['data']['ok']);self.assertIn('hello网页',result['data']['output'])
        self.assertIn('42',result['data']['values'])
        status,again=self.api('/exec',{'instance':'app','source':'return web_value'})
        self.assertEqual(status,200,again);self.assertIn('41',again['data']['values'])
        for action in ('stop','restart'):
            status,result=self.api('/modules/'+action,{'name':'ws.counter'})
            self.assertEqual(status,200,result)
        self.assertEqual(self.api('/modules/stop',{'name':'ws.http_debug'})[0],400)
        self.assertEqual(self.api('/hot-update',{'instance':'app'})[0],501)
        self.assertEqual(self.api('/stats',{'enabled':False})[0],200)
        self.assertTrue(all(row['cpu_percent'] is None for row in self.api('/cpu',{'interval_ms':50})[1]['data']['modules']))

    def test_print_is_captured_and_echoed_to_running_terminal(self):
        self.start()
        source='local module=require("ws.module"); print("当前实例",module.self()); return module.self()'
        status,result=self.api('/exec',{'instance':'ws.http_debug','source':source})
        self.assertEqual(status,200,result);self.assertTrue(result['data']['ok'],result)
        self.assertIn('当前实例\tws.http_debug',result['data']['output'])
        self.wait_for_terminal('当前实例\tws.http_debug')
        status,captured=self.api('/exec',{'instance':'app','source':'print("CAPTURE_WITHOUT_TEE"); return "RETURN_WITHOUT_TEE"','options':{'echo_print':False}})
        self.assertEqual(status,200,captured);self.assertTrue(captured['data']['ok'])
        self.assertIn('CAPTURE_WITHOUT_TEE',captured['data']['output'])
        self.assertTrue(any('RETURN_WITHOUT_TEE' in value for value in captured['data']['values']))
        script=self.root/'inspect.ws'
        script.write_text('print("TEE_FILE_BARRIER"); return "FILE_RETURN_WITHOUT_TEE"')
        status,file_result=self.api('/exec-file',{'instance':'app','filename':'inspect.ws'})
        self.assertEqual(status,200,file_result);self.assertTrue(file_result['data']['ok'])
        self.wait_for_terminal('TEE_FILE_BARRIER')
        terminal=''.join(self.lines)
        self.assertNotIn('CAPTURE_WITHOUT_TEE',terminal)
        self.assertNotIn('RETURN_WITHOUT_TEE',terminal)
        self.assertNotIn('FILE_RETURN_WITHOUT_TEE',terminal)

    def test_require_only_script_succeeds_without_output_in_the_debug_vm(self):
        self.start()
        snapshot=self.api('/state')[1]['data']['modules']
        for row in snapshot:
            if row['state']!='READY':continue
            with self.subTest(instance=row['name']):
                status,result=self.api('/exec',{'instance':row['name'],'expected_incarnation':row['incarnation'],
                    'source':'local module = require("ws.module")'})
                self.assertEqual(status,200,result)
                self.assertTrue(result['data']['ok'],result)
                self.assertEqual(result['data']['incarnation'],row['incarnation'])
                self.assertEqual(result['data']['output'],'')
                self.assertEqual(result['data']['values'],[])
                self.assertFalse(result['data']['truncated'])
        status,state=self.api('/state')
        self.assertEqual(status,200,state)
        self.assertFalse(state['data']['stats']['enabled'])

    def test_snapshot_execution_supports_system_native_and_multiple_instances(self):
        self.start()
        for body in ({'name':'c.counter'},{'name':'ws.counter','instance_mode':'multiple','id':11},{'name':'ws.counter','instance_mode':'multiple','id':12}):
            status,result=self.api('/modules/load',body)
            self.assertEqual(status,200,result)
        snapshot=self.api('/state')[1]['data']['modules']
        targets=[row for row in snapshot if row['state']=='READY']
        self.assertEqual({row['name'] for row in targets},{'app','ws.http_debug','c.counter','ws.counter#11','ws.counter#12'})
        source='local m=require("ws.module"); print("BATCH_HTTP",m.self()); if m.self()=="ws.counter#11" then error("EXPECTED_TARGET_FAILURE") end; return m.self()'
        def execute(row):
            status,result=self.api('/exec',{'instance':row['name'],'expected_incarnation':row['incarnation'],'source':source,'options':{'max_output_bytes':16384}})
            return row['name'],status,result
        with ThreadPoolExecutor(max_workers=4) as pool:
            results=list(pool.map(execute,targets))
        for name,status,result in results:
            self.assertEqual(status,200,result)
            self.assertIn(name,result['data']['output'],result)
            if name=='ws.counter#11':
                self.assertFalse(result['data']['ok']);self.assertIn('EXPECTED_TARGET_FAILURE',result['data']['error'])
            else:
                self.assertTrue(result['data']['ok'],result)
                self.assertTrue(any(name in value for value in result['data']['values']))
        self.assertFalse(self.api('/state')[1]['data']['stats']['enabled'])

    def test_expected_incarnation_prevents_executing_in_another_vm_generation(self):
        self.start()
        info=next(row for row in self.api('/state')[1]['data']['modules'] if row['name']=='app')
        status,first=self.api('/exec',{'instance':'app','expected_incarnation':info['incarnation'],'source':'global guarded_value:integer=1; return guarded_value'})
        self.assertEqual(status,200,first);self.assertTrue(first['data']['ok'])
        status,changed=self.api('/exec',{'instance':'app','expected_incarnation':info['incarnation']+1,'source':'global guarded_value:integer=2; print("WRONG_VM_MUST_NOT_EXECUTE")'})
        self.assertEqual(status,409,changed);self.assertEqual(changed['error']['code'],'ADMIN_INSTANCE_CHANGED')
        self.assertFalse(changed['error']['uncertain'])
        status,actual=self.api('/exec',{'instance':'app','source':'return guarded_value','options':{'echo_print':False}})
        self.assertEqual(status,200,actual);self.assertIn('1',actual['data']['values'])
        self.assertNotIn('WRONG_VM_MUST_NOT_EXECUTE',''.join(self.lines))

    def test_http_failures_are_logged_with_safe_metadata_without_request_secrets(self):
        self.start(token='AUTHENTICATION_PRIVATE_SECRET')
        self.route_http_errors()
        snapshot=self.api('/state')[1]['data']['modules']
        incarnation=next(row['incarnation'] for row in snapshot if row['name']=='app')
        self.assertEqual(self.api('/state?token=QUERY_PRIVATE_SECRET',auth=False)[0],401)
        self.assertEqual(self.api('/state',headers={'Authorization':'Bearer HEADER_PRIVATE_SECRET'})[0],401)
        self.assertEqual(self.api('/state',headers={'Host':'HOST_PRIVATE_SECRET.example'})[0],403)
        self.assertEqual(self.api('/stats',{'enabled':True},headers={'Origin':'https://ORIGIN_PRIVATE_SECRET.example'})[0],403)
        self.assertEqual(self.api('/state',headers={'X-WS-Debug-Request':''})[0],403)
        self.assertEqual(self.request('/PATH_PRIVATE_SECRET?token=QUERY_PRIVATE_SECRET')[0],404)
        self.assertEqual(self.api('/stats',{'enabled':True},method='METHOD_PRIVATE_SECRET')[0],405)
        self.assertEqual(self.api('/stats',{'enabled':True},headers={'Content-Type':'text/plain'})[0],415)
        self.assertEqual(self.api('/stats',[])[0],400)
        self.assertEqual(self.api('/hot-update',{'instance':'app','token':'HOT_UPDATE_PRIVATE_SECRET'})[0],501)
        self.assertEqual(self.api('/stats',{'enabled':'BODY_PRIVATE_SECRET'})[0],400)
        self.assertEqual(self.api('/log',{'op':'LOG_OPERATION_PRIVATE_SECRET'})[0],400)
        status,missing=self.api('/modules/load',{'name':'ws.missing_http_log_fixture',
            'args':{'password':'ARGS_PRIVATE_SECRET'}})
        self.assertEqual(status,400,missing)
        status,changed=self.api('/exec',{'instance':'app','expected_incarnation':incarnation+1,
            'source':'error("SCRIPT_PRIVATE_SECRET")','options':{'echo_print':False}})
        self.assertEqual(status,409,changed);self.assertFalse(changed['error']['uncertain'])
        status,execution=self.api('/exec',{'instance':'app','expected_incarnation':incarnation,
            'source':'error("EXECUTION_PRIVATE_CAUSE")','options':{'echo_print':False}})
        self.assertEqual(status,200,execution);self.assertFalse(execution['data']['ok'])
        status,oversized=self.api('/exec',{'instance':'app',
            'source':'for i=1,64 do print(string.rep(string.char(1),4096)) end',
            'options':{'max_output_bytes':524288,'echo_print':False}})
        self.assertEqual(status,507,oversized);self.assertTrue(oversized['error']['uncertain'])
        self.assertEqual(self.api('/state')[0],200)
        text=self.http_errors()
        for code in ('AUTH_REQUIRED','HOST_FORBIDDEN','ORIGIN_FORBIDDEN','NOT_FOUND',
                     'REQUEST_HEADER_REQUIRED','METHOD_NOT_ALLOWED','JSON_REQUIRED',
                     'INVALID_REQUEST','HOT_UPDATE_UNAVAILABLE','OPERATION_FAILED',
                     'ADMIN_INSTANCE_CHANGED','EXECUTION_FAILED','RESPONSE_LIMIT'):
            self.assertIn('code='+json.dumps(code),text)
        self.assertIn('error|http_debug|ws.http_debug|',text)
        self.assertIn('method="POST" route="/api/v1/exec"',text)
        self.assertIn('route="<unmatched>"',text)
        self.assertIn('target="app"',text);self.assertIn('incarnation='+str(incarnation),text)
        self.assertIn('expected_incarnation='+str(incarnation+1),text)
        self.assertIn('status=507 uncertain=true',text)
        self.assertNotIn('_PRIVATE_',text)
        self.assertNotIn('string.rep',text)

    def test_http_observed_lifecycle_errors_are_deduplicated_without_raw_causes(self):
        self.start(app_shutdown_failure=True)
        self.route_http_errors()
        old=next(row for row in self.api('/state')[1]['data']['modules'] if row['name']=='app')
        status,result=self.api('/modules/restart',{'name':'app'})
        self.assertEqual(status,200,result)
        deadline=time.monotonic()+5
        while True:
            row=next(row for row in self.api('/state')[1]['data']['modules'] if row['name']=='app')
            if row['state']=='READY' and row['incarnation']!=old['incarnation'] and row.get('shutdown_error'):break
            self.assertLess(time.monotonic(),deadline,row);time.sleep(.01)
        (self.root/'modules/app/main.lua').write_text('NOT VALID LUA SOURCE_PRIVATE_SECRET')
        self.assertEqual(self.api('/modules/restart',{'name':'app'})[0],200)
        deadline=time.monotonic()+5
        while True:
            row=next(row for row in self.api('/state')[1]['data']['modules'] if row['name']=='app')
            if row.get('restart_error') and not row['restart_pending']:break
            self.assertLess(time.monotonic(),deadline,row);time.sleep(.01)
        self.api('/exec',{'instance':'app','source':'local m=require("ws.module");m.fail("MODULE_PRIVATE_CAUSE")',
            'options':{'echo_print':False}})
        deadline=time.monotonic()+5
        while True:
            row=next(row for row in self.api('/state')[1]['data']['modules'] if row['name']=='app')
            if row['state']=='FAILED':break
            self.assertLess(time.monotonic(),deadline,row);time.sleep(.01)
        for _ in range(3):self.assertEqual(self.api('/state')[0],200)
        text=self.http_errors()
        for code in ('SHUTDOWN_FAILED','RESTART_FAILED','MODULE_FAILED'):
            self.assertEqual(text.count('code='+json.dumps(code)),1,text)
        self.assertIn('target="app"',text);self.assertNotIn('_PRIVATE_',text)

    def test_http_logger_failure_preserves_the_response_and_server(self):
        self.start(file_size_limit=256)
        self.route_http_errors()
        status,state=self.api('/log?op=status');self.assertEqual(status,200,state)
        before=state['data']['result']['io_errors']
        status,result=self.api('/stats',{'enabled':'INVALID_PRIVATE_ARGUMENT'})
        self.assertEqual(status,400,result);self.assertEqual(result['error']['code'],'OPERATION_FAILED')
        self.assertTrue(result['error']['uncertain'])
        self.assertEqual(self.api('/stats',{'enabled':'INVALID_PRIVATE_ARGUMENT'})[0],400)
        status,state=self.api('/log?op=status');self.assertEqual(status,200,state)
        self.assertGreaterEqual(state['data']['result']['io_errors'],before+2)
        self.assertLessEqual(self.error_log.stat().st_size,256)
        self.assertEqual(self.api('/state')[0],200)
        self.assertNotIn('INVALID_PRIVATE_ARGUMENT',self.http_errors())

    def test_http_module_load_accepts_telnet_alias_without_reinitializing(self):
        self.start()
        status,result=self.api('/modules/load',{'name':'telnet_debug','args':{'port':0}})
        self.assertEqual(status,200,result);self.assertEqual(result['data']['name'],'ws.telnet_debug')
        first=next(row for row in self.api('/state')[1]['data']['modules'] if row['name']=='ws.telnet_debug')
        status,result=self.api('/modules/load',{'name':'ws.telnet_debug','args':{'port':0}})
        self.assertEqual(status,200,result);self.assertEqual(result['data']['name'],'ws.telnet_debug')
        rows=[row for row in self.api('/state')[1]['data']['modules'] if row['name']=='ws.telnet_debug']
        self.assertEqual(len(rows),1);self.assertEqual(rows[0]['incarnation'],first['incarnation'])
        result=self.execute_in_app('local m=require("ws.module");return (m.call("ws.telnet_debug","lua","status") as {string:any}).port')
        with socket.create_connection(('127.0.0.1',int(result['values'][0])),timeout=2) as client:
            banner=b''
            while b'ws> ' not in banner:banner+=client.recv(4096)
            self.assertIn(b'WS telnet_debug',banner)
        self.assertEqual(sum('telnet_debug listening' in line for line in self.lines),1)

    def test_spoofed_mq_request_is_denied_without_extra_transport_vm(self):
        self.start()
        status,identity=self.api('/exec',{'instance':'app','source':'local m=require("ws.module"); local who=m.call("app","lua","caller") as {string:any}; return who.name==m.self(), who.incarnation'})
        self.assertEqual(status,200,identity);self.assertTrue(identity['data']['ok']);self.assertIn('true',identity['data']['values'])
        source='local m=require("ws.module"); local r=m.call("ws.http_debug","lua","http_request",{method="POST",path="/api/v1/stats",headers={host="127.0.0.1",["x-ws-debug-request"]="1"},body="{}"}) as {string:any}; return r.status'
        status,result=self.api('/exec',{'instance':'app','source':source})
        self.assertEqual(status,200,result);self.assertFalse(result['data']['ok'],result);self.assertIn('ADMIN_FORBIDDEN',result['data']['error'])
        modules=self.api('/state')[1]['data']['modules']
        self.assertFalse(any(row['name'].startswith('ws.http_server#') for row in modules))
        self.assertFalse(self.api('/state')[1]['data']['stats']['enabled'])


    def test_json_object_validation_and_uncertain_oversized_response(self):
        self.start()
        self.assertEqual(self.api('/stats',[])[0],400)
        self.assertEqual(self.api('/modules/load',{'name':'ws.counter','args':[]})[0],400)
        source='global output_mutated:boolean=true; for i=1,64 do print(string.rep(string.char(1),4096)) end'
        status,result=self.api('/exec',{'instance':'app','source':source,'options':{'max_output_bytes':524288}})
        self.assertEqual(status,507,result);self.assertTrue(result['error']['uncertain'])
        status,result=self.api('/exec',{'instance':'app','source':'return output_mutated'})
        self.assertEqual(status,200,result);self.assertIn('true',result['data']['values'])


    def register_debug_tools(self):
        source='''local tools=require("ws.debug")
local m=require("ws.module")
local calls: integer = 0
tools.register({name="cache",title="缓存工具",commands={
 {name="stats",handler=function(args: table): table calls=calls+1;return {calls=calls,instance=m.self()} end},
 {name="evict",mutating=true,params={{name="key",type="string",required=true}},handler=function(args: table): table return args end},
 {name="wait",handler=function(args: table): table m.sleep(10);return {done=true} end},
 {name="fail",handler=function(args: table): table error("PRIVATE_SENTINEL_SECRET");return {} end},
 {name="loop",handler=function(args: table): table while true do end;return {} end},
 {name="bad",handler=function(args: table): any return function() end end},
},page={sections={{type="metrics",command="stats"}}}})
return true'''
        status,result=self.api('/exec',{'instance':'app','source':source,'options':{'echo_print':False}})
        self.assertEqual(status,200,result)
        self.assertTrue(result['data']['ok'],result)
        status,result=self.api('/tools')
        self.assertEqual(status,200,result)
        provider=next(p for p in result['data']['providers'] if p['instance']=='app')
        self.assertEqual(provider['tools'][0]['commands'][0]['params'],[])
        return {'instance':'app','tool':'cache','command':'stats','args':{},'expected_incarnation':provider['incarnation']}

    def test_debug_tools_shared_callback_arguments_confirmation_and_yield(self):
        self.start(token='private-test-token')
        body=self.register_debug_tools()
        for count in (1,2):
            status,result=self.api('/tools/call',body)
            self.assertEqual(status,200,result)
            self.assertEqual(result['data']['data'],{'calls':count,'instance':'app'})
        status,result=self.api('/tools/call',{**body,'command':'evict','args':{'key':'hello'}})
        self.assertNotEqual(status,200,result)
        status,result=self.api('/tools/call',{**body,'command':'evict','args':{'key':'hello'},'confirmed':True})
        self.assertEqual(status,200,result)
        self.assertEqual(result['data']['data'],{'key':'hello'})
        for args in ({'key':123},{'key':'ok','extra':'bad'},{}):
            self.assertNotEqual(self.api('/tools/call',{**body,'command':'evict','args':args,'confirmed':True})[0],200)
        status,result=self.api('/tools/call',{**body,'command':'wait'})
        self.assertEqual(status,200,result)
        self.assertTrue(result['data']['data']['done'])
        self.assertEqual(self.api('/tools',auth=False)[0],401)
        self.assertEqual(self.api('/tools/call',body,auth=False)[0],401)

    def test_debug_tools_errors_budgets_privacy_and_stale_generation(self):
        self.start()
        body=self.register_debug_tools()
        for command in ('fail','bad','missing','loop'):
            status,result=self.api('/tools/call',{**body,'command':command,'options':{'instruction_limit':2000}})
            self.assertNotEqual(status,200,result)
            self.assertNotIn('PRIVATE_SENTINEL_SECRET',json.dumps(result))
        status,result=self.api('/tools/call',{**body,'expected_incarnation':body['expected_incarnation']+1})
        self.assertEqual(status,409,result)
        self.assertFalse(result['error']['uncertain'])
        self.assertEqual(result['error']['code'],'ADMIN_INSTANCE_CHANGED')
        self.assertEqual(self.api('/tools/call',{key:value for key,value in body.items() if key!='expected_incarnation'})[0],400)
        self.assertEqual(self.api('/tools/call',body)[0],200)
        status,result=self.api('/exec',{'instance':'app','source':'local t=require("ws.debug"); return pcall(t.list)'})
        self.assertEqual(status,200,result)
        # admin.exec does not grant its target module management authority.
        self.assertIn('false',result['data']['values'][0])
        self.wait_for_terminal('[error] [ws.debug]')
        self.assertNotIn('PRIVATE_SENTINEL_SECRET',''.join(self.lines))

    def test_debug_tools_unregister_and_restart_remove_old_directory(self):
        self.start()
        body=self.register_debug_tools()
        status,result=self.api('/exec',{'instance':'app','source':'local t=require("ws.debug"); return t.unregister("cache"),t.unregister("cache")'})
        self.assertEqual(status,200,result)
        self.assertEqual(result['data']['values'],['true','false'])
        self.assertNotEqual(self.api('/tools/call',body)[0],200)
        self.assertEqual(self.api('/tools')[1]['data']['providers'][0]['tools'],[])
        self.register_debug_tools()
        self.assertEqual(self.api('/modules/restart',{'name':'app'})[0],200)
        deadline=time.monotonic()+5
        while time.monotonic()<deadline:
            providers=self.api('/tools')[1]['data']['providers']
            if not any(p['instance']=='app' and p['tools'] for p in providers):break
            time.sleep(.02)
        else:self.fail('old tools survived restart')
        self.assertNotEqual(self.api('/tools/call',body)[0],200)


    def test_start_named_multiple_returns_actual_instance(self):
        self.start()
        status,result=self.api('/modules/load',{'name':'c.counter','instance_mode':'multiple','args':{'initial':5}})
        self.assertEqual(status,200,result)
        status,result=self.api('/modules/start',{'name':'c.counter','instance_name':'counter-east'})
        self.assertEqual(status,200,result)
        self.assertEqual(result['data']['name'],'counter-east')
        self.assertEqual(result['data']['status']['name'],'counter-east')
        result=self.execute_in_app('local m=require("ws.module");return m.call("counter-east","lua","get")')
        self.assertEqual(result['values'],['5'])
        self.assertNotEqual(self.api('/modules/start',{'name':'c.counter','instance_name':'counter-east'})[0],200)


if __name__=='__main__':
    parser=argparse.ArgumentParser();parser.add_argument('--binary',type=Path,default=BINARY)
    args,rest=parser.parse_known_args();BINARY=args.binary.resolve()
    unittest.main(argv=[__file__,*rest])
