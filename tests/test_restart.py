#!/usr/bin/env python3
"""Restart exactly one live VM with original args and a freshly prepared source snapshot."""
from __future__ import annotations
import argparse
from collections import deque
from concurrent.futures import ThreadPoolExecutor
import http.client
import json
from pathlib import Path
import queue
import re
import subprocess
import tempfile
import threading
import time
import unittest
from build_paths import default_binary

BINARY=default_binary()
ROOT=Path(__file__).resolve().parents[1]

MAIN='''local m=require("ws.module")
local v=require("version")
local type T=require("ws.types")
local record Args
 initial:integer
 tag:string
 debug:boolean
 buffer:T.WsByteBuf|nil
end
local original:integer
local tag:string
local count:integer
local saved:string
local function init(args:Args)
 original=args.initial;tag=args.tag;count=0;saved="none"
 local buffer=args.buffer
 if buffer is T.WsByteBuf then saved=buffer:to_string() end
 args.initial=-999;args.tag="mutated-init-argument"
 if args.debug then m.load("ws.http_debug",{args={host="127.0.0.1",port=0}}) end
 print("RESTART_READY",m.self(),v.label,original,tag)
end
local function dispatch(command:string):any
 if command=="describe" then return v.label.."|"..tostring(original).."|"..tag.."|"..tostring(count).."|"..saved end
 if command=="bump" then count=count+1;return count end
 if command=="hold" then m.sleep(60000);return "OLD_CALL_MUST_NOT_COMPLETE" end
 if command=="fail" then m.fail("RESTART_TEST_FAILURE") end
 if command=="self_restart" then m.restart(m.self());m.sleep(60000);return "OLD_SELF_MUST_NOT_COMPLETE" end
 error("unknown command")
end
return {init=init,dispatch=dispatch}
'''


class RestartScenarios(unittest.TestCase):
 def setUp(self):
  tmp=tempfile.TemporaryDirectory(prefix="ws-restart-")
  self.addCleanup(tmp.cleanup);self.root=Path(tmp.name).resolve()
  self.project=self.root/'sources';self.output=self.root/'published'
  self.lines=deque(maxlen=200);self.events=queue.Queue()
  for name in ('app','room'):
   folder=self.project/name;folder.mkdir(parents=True)
   (folder/'package.wd').write_text('return {module='+json.dumps(name)+'}\n')
   (folder/'main.ws').write_text(MAIN)
   self.version(name,name+'-v1')

 def version(self,name,label):
  (self.project/name/'version.ws').write_text('return {label='+json.dumps(label)+'}\n')

 def shutdown_source(self,reason):
  # A separate VM witnesses ordering and exactly-once shutdown, including yield.
  source=MAIN.replace('original=args.initial;', '''if v.label=="after-shutdown" then
  assert(m.call("room#12","lua","bump")==3,"NEW_INIT_BEFORE_OLD_SHUTDOWN")
 end
 original=args.initial;''')
  callback='''local function shutdown(reason:string)
 assert(reason=='''+json.dumps(reason)+''')
 assert(v.label=="app-v1","SHUTDOWN_MUST_USE_OLD_CAPTURE")
 assert(m.call("room#12","lua","bump")==1)
 m.sleep(60)
 assert(m.call("room#12","lua","bump")==2)
end
return {init=init,dispatch=dispatch,shutdown=shutdown}
'''
  return source.replace('return {init=init,dispatch=dispatch}',callback)

 def build(self):
  result=subprocess.run([str(BINARY),'build','--project',str(self.project),'--out',str(self.output),
                         'app/main.ws','room/main.ws'],capture_output=True,text=True,timeout=30)
  self.assertEqual(result.returncode,0,result.stdout+result.stderr)

 def start(self,auto_compile=True,restart_caches=None,auto_restart=False,shutdown_timeout_ms=None,shutdown_export=None):
  self.build()
  configuration=self.root/'runtime.lua'
  registrations=[]
  for name in ('app','room'):
   fields='project_root="sources"'
   if restart_caches and name in restart_caches:fields+=',build_root='+json.dumps(restart_caches[name])
   registrations.append(name+'={'+fields+'}')
  sources='restart_sources={'+','.join(registrations)+'},' if auto_compile else ''
  policy='auto_restart=true,restart={min_delay_ms=10,max_delay_ms=20,max_attempts=3},' if auto_restart else ''
  if shutdown_timeout_ms is not None:policy+='shutdown_timeout_ms='+str(shutdown_timeout_ms)+','
  if shutdown_export is not None:policy+='shutdown_export='+json.dumps(shutdown_export)+','
  configuration.write_text('return {source_root="published/current",'+sources+
   'modules={app={'+policy+'entry_script="app/main.ws",startup_args={initial=7,tag="app-original",debug=true}},'
   'room={entry_script="room/main.ws",instance_mode="multiple",startup_args={initial=3,tag="default",debug=false}}},start={{name="app"}}}\n')
  self.process=subprocess.Popen([str(BINARY),str(configuration)],cwd=self.root,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True,bufsize=1)
  def collect():
   for line in self.process.stdout:self.lines.append(line);self.events.put(line)
  self.reader=threading.Thread(target=collect,daemon=True);self.reader.start();self.addCleanup(self.stop)
  end=time.monotonic()+12
  while time.monotonic()<end:
   try:line=self.events.get(timeout=.1)
   except queue.Empty:
    if self.process.poll() is not None:self.fail(''.join(self.lines))
    continue
   if 'http_debug listening' in line:
    match=re.search(r'port[= :]+(\d+)',line)
    if match:self.port=int(match.group(1));break
  else:self.fail('no HTTP listener: '+''.join(self.lines))
  self.wait('app',lambda x:x['state']=='READY')

 def stop(self):
  if self.process.poll() is None:
   self.process.terminate()
   try:self.process.wait(timeout=15)
   except subprocess.TimeoutExpired:self.process.kill();self.process.wait(timeout=5)
  self.reader.join(timeout=1);self.process.stdout.close()

 def api(self,path,body=None):
  connection=http.client.HTTPConnection('127.0.0.1',self.port,timeout=20)
  headers={'X-WS-Debug-Request':'1'}
  if body is not None:headers['Content-Type']='application/json'
  connection.request('POST' if body is not None else 'GET','/api/v1'+path,
                     body=json.dumps(body).encode() if body is not None else None,headers=headers)
  result=connection.getresponse();raw=result.read();status=result.status;connection.close()
  return status,json.loads(raw)

 def info(self,name):
  status,body=self.api('/state');self.assertEqual(status,200,body)
  return next(row for row in body['data']['modules'] if row['name']==name)

 def wait(self,name,predicate,timeout=20):
  end=time.monotonic()+timeout;last=None
  while time.monotonic()<end:
   last=self.info(name)
   if predicate(last):return last
   time.sleep(.01)
  self.fail('state did not converge: '+repr(last)+'\n'+''.join(self.lines))

 def execute(self,source,instance='ws.http_debug',timeout=10000):
  status,body=self.api('/exec',{'instance':instance,'source':source,'options':{'timeout_ms':timeout,'echo_print':False}})
  self.assertEqual(status,200,body);return body['data']

 def call(self,name,command):
  result=self.execute('local m=require("ws.module");return m.call('+json.dumps(name)+',"lua",'+json.dumps(command)+')')
  self.assertTrue(result['ok'],result)
  value=result['values'][0]
  return json.loads(value)

 def route_lifecycle_log(self):
  self.logfile=self.root/'lifecycle.log'
  result=self.execute('local log=require("ws.log");log.set_format("{sys.level}|{sys.name}|{sys.moduleid}|{sys.incarnation}|{fields}");'
   'return log.set_output("ws.module",{type="file",filename='+json.dumps(str(self.logfile))+',interval="none",max_bytes=0})')
  self.assertTrue(result['ok'],result)

 def assert_lifecycle_log(self,message):
  text=self.logfile.read_text()
  self.assertIn('error|ws.module|app|',text)
  self.assertIn('instance_number=0',text)
  self.assertIn('phase=',text);self.assertIn('old_incarnation=',text);self.assertIn('new_incarnation=',text)
  self.assertIn(message,text)

 def spawn(self,number,initial,tag,buffer=False):
  source='local m=require("ws.module");'
  arg=''
  if buffer:
   source+='local b=require("ws.bytebuf");local data=b.from("startup-buffer");'
   arg=',buffer=data'
  source+='local name=m.spawn("room",{id='+str(number)+',args={initial='+str(initial)+',tag='+json.dumps(tag)+',debug=false'+arg+'}});'
  if buffer:source+='data:close();'
  source+='return name'
  result=self.execute(source);self.assertTrue(result['ok'],result)
  name='room#'+str(number);self.wait(name,lambda x:x['state']=='READY');return name

 def restart(self,name):
  before=self.info(name)
  status,body=self.api('/modules/restart',{'name':name})
  self.assertEqual(status,200,body);self.assertTrue(body['data']['accepted'])
  after=self.wait(name,lambda x:x['incarnation']!=before['incarnation'] and x['state']=='READY' and not x['restart_pending'])
  self.assertIsNone(after.get('restart_error'));return before,after

 def test_running_restart_reloads_ws_private_dependency_and_original_arguments(self):
  self.start();pid=self.process.pid
  published=(self.output/'current').resolve()
  self.assertEqual(self.call('app','bump'),1)
  self.assertEqual(self.call('app','describe'),'app-v1|7|app-original|1|none')
  self.version('app','app-v2')
  self.restart('app')
  self.assertEqual(self.call('app','describe'),'app-v2|7|app-original|0|none')
  self.version('app','app-v3');self.restart('app')
  self.assertEqual(self.call('app','describe'),'app-v3|7|app-original|0|none')
  self.assertEqual((self.output/'current').resolve(),published)
  self.assertEqual(self.process.pid,pid);self.assertIsNone(self.process.poll())

 def test_only_selected_multiple_instance_changes_code_and_replays_its_own_args(self):
  self.start()
  first=self.spawn(11,11,'first',buffer=True);second=self.spawn(12,12,'second')
  first_before=self.info(first);second_before=self.info(second)
  self.call(second,'bump');self.version('room','room-v2')
  _,changed=self.restart(first)
  self.assertEqual(changed['number'],11)
  self.assertNotEqual(changed['incarnation'],first_before['incarnation'])
  self.assertEqual(self.call(first,'describe'),'room-v2|11|first|0|startup-buffer')
  self.assertEqual(self.call(second,'describe'),'room-v1|12|second|1|none')
  self.assertEqual(self.info(second)['incarnation'],second_before['incarnation'])

 def test_supervised_restart_also_refreshes_code_and_preserves_original_arguments(self):
  self.start(auto_restart=True);old=self.info('app');self.version('app','supervised-v2')
  result=self.execute('local m=require("ws.module");return m.call("app","lua","fail")')
  self.assertFalse(result['ok'],result)
  self.wait('app',lambda x:x['state']=='READY' and x['incarnation']!=old['incarnation'] and not x['restart_pending'])
  self.assertEqual(self.call('app','describe'),'supervised-v2|7|app-original|0|none')

 def test_new_init_waits_for_the_old_capture_shutdown_callback(self):
  (self.project/'app/main.ws').write_text(self.shutdown_source('restart').replace('shutdown=shutdown','finalize=shutdown'))
  self.start(shutdown_export='finalize');self.spawn(12,12,'shutdown-witness')
  self.version('app','after-shutdown');self.restart('app')
  self.assertEqual(self.call('app','describe'),'after-shutdown|7|app-original|0|none')
  self.assertEqual(self.call('room#12','describe'),'room-v1|12|shutdown-witness|3|none')

 def test_stop_waits_for_shutdown_callback_and_does_not_call_it_twice(self):
  (self.project/'app/main.ws').write_text(self.shutdown_source('stop'))
  self.start();self.spawn(12,12,'shutdown-witness')
  for _ in range(2):
   status,body=self.api('/modules/stop',{'name':'app'});self.assertEqual(status,200,body)
   self.wait('app',lambda x:x['state']=='CLOSED')
  self.assertEqual(self.call('room#12','describe'),'room-v1|12|shutdown-witness|2|none')

 def test_stop_during_restart_shutdown_reuses_callback_without_booting_candidate(self):
  (self.project/'app/main.ws').write_text(self.shutdown_source('restart'))
  self.start();self.spawn(12,12,'shutdown-witness');old=self.info('app')
  self.version('app','after-shutdown')
  status,body=self.api('/modules/restart',{'name':'app'});self.assertEqual(status,200,body)
  self.wait('app',lambda x:x['shutdown_pending'])
  status,body=self.api('/modules/stop',{'name':'app'});self.assertEqual(status,200,body)
  state=self.wait('app',lambda x:x['state']=='CLOSED' and not x['shutdown_pending'])
  self.assertEqual(state['incarnation'],old['incarnation']);self.assertFalse(state['restart_pending'])
  self.assertIsNone(state.get('shutdown_error'))
  self.assertEqual(self.call('room#12','describe'),'room-v1|12|shutdown-witness|2|none')

 def test_shutdown_error_is_logged_and_forced_close_still_starts_the_new_vm(self):
  callback='''local function shutdown(_reason:string)
 if v.label=="app-v1" then error("SHUTDOWN_TEST_FAILURE") end
end
return {init=init,dispatch=dispatch,shutdown=shutdown}'''
  (self.project/'app/main.ws').write_text(MAIN.replace('return {init=init,dispatch=dispatch}',callback))
  self.start();self.route_lifecycle_log();self.version('app','app-v2')
  _,after=self.restart('app')
  self.assertIn('SHUTDOWN_TEST_FAILURE',after['shutdown_error']);self.assertFalse(after['shutdown_pending'])
  self.assertEqual(self.call('app','describe'),'app-v2|7|app-original|0|none')
  self.assert_lifecycle_log('SHUTDOWN_TEST_FAILURE')
  self.version('app','app-v3');_,after=self.restart('app')
  self.assertIsNone(after.get('shutdown_error'))

 def test_shutdown_sleep_timeout_is_logged_before_starting_replacement(self):
  callback='''local function shutdown(_reason:string)
 m.sleep(60000)
end
return {init=init,dispatch=dispatch,shutdown=shutdown}'''
  (self.project/'app/main.ws').write_text(MAIN.replace('return {init=init,dispatch=dispatch}',callback))
  self.start(shutdown_timeout_ms=30);self.route_lifecycle_log();self.version('app','timeout-v2')
  _,after=self.restart('app')
  self.assertIn('SHUTDOWN_TIMEOUT',after['shutdown_error']);self.assertFalse(after['shutdown_pending'])
  self.assertEqual(self.call('app','describe'),'timeout-v2|7|app-original|0|none')
  self.assert_lifecycle_log('SHUTDOWN_TIMEOUT')

 def test_shutdown_lua_busy_loop_has_a_preemptible_deadline(self):
  callback='''local function shutdown(_reason:string)
 while true do end
end
return {init=init,dispatch=dispatch,shutdown=shutdown}'''
  (self.project/'app/main.ws').write_text(MAIN.replace('return {init=init,dispatch=dispatch}',callback))
  self.start(shutdown_timeout_ms=30);self.route_lifecycle_log();self.version('app','busy-v2')
  _,after=self.restart('app')
  self.assertIn('SHUTDOWN_TIMEOUT',after['shutdown_error'])
  self.assertEqual(self.call('app','describe'),'busy-v2|7|app-original|0|none')
  self.assert_lifecycle_log('SHUTDOWN_TIMEOUT')

 def test_duplicate_restart_rejection_is_logged(self):
  self.start();self.route_lifecycle_log();old=self.info('app');self.version('app','queued-v2')
  result=self.execute('local m=require("ws.module");m.restart("app");local ok,err=pcall(m.restart,"app");assert(not ok);return err')
  self.assertTrue(result['ok'],result);self.assertIn('RESTART_PENDING',result['values'][0])
  self.wait('app',lambda x:x['state']=='READY' and x['incarnation']!=old['incarnation'] and not x['restart_pending'])
  self.assert_lifecycle_log('RESTART_PENDING')
  result=self.execute('local m=require("ws.module");local ok,err=pcall(m.restart,"missing-module");assert(not ok);return err')
  self.assertTrue(result['ok'],result);self.assertIn('NO_INSTANCE',result['values'][0])
  text=self.logfile.read_text()
  self.assertIn('error|ws.module|ws.http_debug|',text);self.assertIn('NO_INSTANCE: missing-module',text)

 def test_shutdown_deadline_cannot_be_swallowed_by_repeated_pcall(self):
  callback='''local function shutdown(_reason:string)
 while true do pcall(function() while true do end end) end
end
return {init=init,dispatch=dispatch,shutdown=shutdown}'''
  (self.project/'app/main.ws').write_text(MAIN.replace('return {init=init,dispatch=dispatch}',callback))
  self.start(shutdown_timeout_ms=30);self.version('app','pcall-v2')
  _,after=self.restart('app')
  self.assertIn('SHUTDOWN_TIMEOUT',after['shutdown_error'])
  self.assertEqual(self.call('app','describe'),'pcall-v2|7|app-original|0|none')

 def test_shutdown_deadline_covers_a_previously_created_coroutine(self):
  callback='''local cleanup=coroutine.create(function() while true do end end)
local function shutdown(_reason:string)
 coroutine.resume(cleanup)
end
return {init=init,dispatch=dispatch,shutdown=shutdown}'''
  (self.project/'app/main.ws').write_text(MAIN.replace('return {init=init,dispatch=dispatch}',callback))
  self.start(shutdown_timeout_ms=30);self.version('app','coroutine-v2')
  _,after=self.restart('app')
  self.assertIn('SHUTDOWN_TIMEOUT',after['shutdown_error'])
  self.assertEqual(self.call('app','describe'),'coroutine-v2|7|app-original|0|none')

 def test_compile_failure_keeps_old_vm_and_state_then_can_retry(self):
  self.start();self.route_lifecycle_log();self.call('app','bump');old=self.info('app')
  (self.project/'app/version.ws').write_text('local invalid:integer="TYPE_ERROR"\nreturn {label="bad"}\n')
  status,result=self.api('/modules/restart',{'name':'app'});self.assertEqual(status,200,result)
  rejected=self.wait('app',lambda x:not x['restart_pending'] and bool(x.get('restart_error')))
  self.assertEqual(rejected['state'],'READY');self.assertEqual(rejected['incarnation'],old['incarnation'])
  self.assertEqual(self.call('app','describe'),'app-v1|7|app-original|1|none')
  self.assert_lifecycle_log('TYPE_ERROR')
  self.version('app','app-v3');self.restart('app')
  self.assertEqual(self.call('app','describe'),'app-v3|7|app-original|0|none')

 def test_wrong_module_metadata_is_rejected_before_switching_old_vm(self):
  self.start();old=self.info('app')
  (self.project/'app/package.wd').write_text('return {module="another-module"}\n')
  status,body=self.api('/modules/restart',{'name':'app'});self.assertEqual(status,200,body)
  rejected=self.wait('app',lambda x:not x['restart_pending'] and bool(x.get('restart_error')))
  self.assertEqual(rejected['incarnation'],old['incarnation']);self.assertEqual(rejected['state'],'READY')
  self.assertEqual(self.call('app','describe'),'app-v1|7|app-original|0|none')

 def test_restart_cache_cannot_overwrite_the_deployed_published_output(self):
  self.start(restart_caches={'app':'published'});old=self.info('app')
  published=(self.output/'current').resolve();self.version('app','unsafe-v2')
  status,body=self.api('/modules/restart',{'name':'app'});self.assertEqual(status,200,body)
  rejected=self.wait('app',lambda x:not x['restart_pending'] and bool(x.get('restart_error')))
  self.assertIn('RESTART_CACHE_CONFLICT',rejected['restart_error'])
  self.assertEqual(rejected['incarnation'],old['incarnation']);self.assertEqual(rejected['state'],'READY')
  self.assertEqual((self.output/'current').resolve(),published)
  self.assertEqual(self.call('app','describe'),'app-v1|7|app-original|0|none')

 def test_definitions_cannot_share_one_restart_output(self):
  self.start(restart_caches={'app':'shared-cache','room':'shared-cache'})
  old=self.info('app');self.version('app','unsafe-v2')
  status,body=self.api('/modules/restart',{'name':'app'});self.assertEqual(status,200,body)
  rejected=self.wait('app',lambda x:not x['restart_pending'] and bool(x.get('restart_error')))
  self.assertIn('RESTART_CACHE_CONFLICT',rejected['restart_error'])
  self.assertEqual(rejected['incarnation'],old['incarnation']);self.assertEqual(rejected['state'],'READY')
  self.assertFalse((self.root/'shared-cache/current').exists())

 def test_new_init_failure_is_visible_and_retry_still_uses_original_args(self):
  self.start();self.route_lifecycle_log();old=self.info('app')
  broken=MAIN.replace('original=args.initial;','error("NEW_INIT_FAILURE");original=args.initial;')
  (self.project/'app/main.ws').write_text(broken)
  status,body=self.api('/modules/restart',{'name':'app'});self.assertEqual(status,200,body)
  failed=self.wait('app',lambda x:x['state']=='FAILED' and not x['restart_pending'])
  self.assertNotEqual(failed['incarnation'],old['incarnation'])
  self.assertIn('NEW_INIT_FAILURE',failed.get('failure',''))
  self.assert_lifecycle_log('NEW_INIT_FAILURE')
  text=self.logfile.read_text()
  self.assertIn('old_incarnation='+str(old['incarnation']),text)
  self.assertIn('new_incarnation='+str(failed['incarnation']),text)
  (self.project/'app/main.ws').write_text(MAIN);self.version('app','recovered-v3')
  self.restart('app')
  self.assertEqual(self.call('app','describe'),'recovered-v3|7|app-original|0|none')

 def test_refresh_published_current_without_source_compile_configuration(self):
  self.start(auto_compile=False);self.spawn(12,12,'unchanged')
  old=self.info('room#12');self.version('app','published-v2');self.build()
  self.restart('app')
  self.assertEqual(self.call('app','describe'),'published-v2|7|app-original|0|none')
  self.assertEqual(self.info('room#12')['incarnation'],old['incarnation'])
  self.assertEqual(self.call('room#12','describe'),'room-v1|12|unchanged|0|none')
  self.version('room','new-instance-v2');self.build();self.spawn(13,13,'latest')
  self.assertEqual(self.call('room#13','describe'),'new-instance-v2|13|latest|0|none')

 def test_self_restart_is_deferred_until_old_lua_resume_is_safe(self):
  self.start();old=self.info('app');self.version('app','self-v2')
  result=self.execute('local m=require("ws.module");return m.call("app","lua","self_restart")')
  self.assertFalse(result['ok'],result);self.assertIn('MODULE_RESTARTED',result['error'])
  self.wait('app',lambda x:x['state']=='READY' and x['incarnation']!=old['incarnation'] and not x['restart_pending'])
  self.assertEqual(self.call('app','describe'),'self-v2|7|app-original|0|none')

 def test_restart_cancels_an_active_management_script_in_old_vm(self):
  self.start();self.version('app','cancel-v2')
  with ThreadPoolExecutor(max_workers=1) as pool:
   pending=pool.submit(self.execute,'local m=require("ws.module");m.sleep(60000);return "OLD_SCRIPT"','app',15000)
   self.wait('app',lambda x:x['active']>0)
   self.restart('app')
   result=pending.result(timeout=15)
  self.assertFalse(result['ok'],result);self.assertIn('ADMIN_CANCELLED',result['error'])
  self.assertEqual(self.call('app','describe'),'cancel-v2|7|app-original|0|none')

 def test_stop_cancels_a_preparation_and_does_not_resurrect_instance(self):
  self.start();self.version('app','cancelled-v2')
  result=self.execute('local m=require("ws.module");m.restart("app");m.stop("app");return (m.status("app") as {string:any}).restart_pending')
  self.assertTrue(result['ok'],result);self.assertEqual(result['values'],['false'])
  state=self.wait('app',lambda x:x['state']=='CLOSED' and not x['restart_pending'])
  old=state['incarnation'];time.sleep(.15)
  self.assertEqual(self.info('app')['incarnation'],old);self.assertEqual(self.info('app')['state'],'CLOSED')


if __name__=='__main__':
 parser=argparse.ArgumentParser();parser.add_argument('--binary',type=Path,default=BINARY)
 args,rest=parser.parse_known_args();BINARY=args.binary.resolve()
 unittest.main(argv=[__file__,*rest])
