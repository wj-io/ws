#!/usr/bin/env python3
"""Source-only runtime preparation, immutable code pins and bounded pruning."""
from build_paths import default_binary
from pathlib import Path
import argparse,json,os,queue,subprocess,tempfile,threading,time,unittest
BINARY=default_binary()
class SourceCache(unittest.TestCase):
    def setUp(self):
        temp=tempfile.TemporaryDirectory(prefix='ws-source-cache-');self.addCleanup(temp.cleanup)
        self.root=Path(temp.name);self.modules=self.root/'modules';self.modules.mkdir();self.cache=self.root/'cache'
    def source(self,name,body,ext='ws'):
        folder=self.modules/name;folder.mkdir(exist_ok=True)
        (folder/'package.wd').write_text('return {module='+json.dumps(name)+'}')
        (folder/('main.'+ext)).write_text(body);return folder/('main.'+ext)
    def configuration(self,definitions=None,starts=None,extra=''):
        definitions=definitions or 'app={entry_script="app/main.ws"}'
        starts=starts or '{name="app"}'
        path=self.root/'runtime.ws';path.write_text('return {source_root="modules",modules={'+definitions+'},start={'+starts+'}'+extra+'}')
        return path
    def run_ws(self,config=None):
        return subprocess.run([str(BINARY),'--cache-dir',str(self.cache),str(config or self.root/'runtime.ws')],text=True,capture_output=True,timeout=30,cwd=self.root)
    def okay(self,result,marker):
        self.assertEqual(result.returncode,0,result.stdout+result.stderr);self.assertIn(marker,result.stdout)
    def entries(self):return sorted(p for p in (self.cache/'entries').iterdir() if p.is_dir())
    def test_source_only_readonly_directory_hit_and_dependency_change(self):
        self.source('app','local h=require("helper");return {init=function() print("VALUE="..tostring(h.value)) end}')
        helper=self.modules/'app/helper.ws';helper.write_text('return {value=1}')
        self.configuration()
        self.modules.chmod(0o555)
        try:self.okay(self.run_ws(),'VALUE=1')
        finally:self.modules.chmod(0o755)
        self.assertFalse((self.modules/'.ws-build').exists());entries=self.entries();self.assertEqual(len(entries),1)
        code=next((entries[0]/'compiled/.ws-generations').glob('*/app/main.lua'));identity=code.stat().st_ino
        self.okay(self.run_ws(),'VALUE=1');self.assertEqual(code.stat().st_ino,identity);self.assertEqual(self.entries(),entries)
        helper.write_text('return {value=2}')
        self.okay(self.run_ws(),'VALUE=2');self.assertEqual(len(self.entries()),2)
    def test_corrupt_cache_never_executes_and_is_rebuilt(self):
        self.source('app','return {init=function() print("GOOD_SOURCE") end}');self.configuration()
        self.okay(self.run_ws(),'GOOD_SOURCE')
        code=next((self.entries()[0]/'compiled/.ws-generations').glob('*/app/main.lua'));code.write_text('print("INJECTED_CACHE")\nreturn {}')
        result=self.run_ws();self.okay(result,'GOOD_SOURCE');self.assertNotIn('INJECTED_CACHE',result.stdout)
    def test_fifo_completion_is_repaired_without_blocking(self):
        self.source('app','return {init=function() print("FIFO_REPAIRED") end}');self.configuration()
        self.okay(self.run_ws(),'FIFO_REPAIRED')
        complete=self.entries()[0]/'complete';complete.unlink();os.mkfifo(complete,0o600)
        self.okay(self.run_ws(),'FIFO_REPAIRED');self.assertTrue(complete.is_file())
    def test_invalid_new_source_never_falls_back_to_old_cache(self):
        source=self.source('app','return {init=function() print("OLD_SOURCE") end}');self.configuration();self.okay(self.run_ws(),'OLD_SOURCE')
        source.write_text('local x: integer = "invalid"\nreturn {}')
        result=self.run_ws();self.assertNotEqual(result.returncode,0,result.stdout+result.stderr)
        self.assertNotIn('OLD_SOURCE',result.stdout);self.assertIn('main.ws',result.stderr);self.assertIn('TYPE_ERROR',result.stderr)
    def test_dynamic_source_load_and_restart_observe_new_source(self):
        worker=self.modules/'worker';worker.mkdir();(worker/'package.wd').write_text('return {module="ws.worker"}')
        (worker/'main.ws').write_text('return {dispatch=function(): integer return 1 end}')
        self.source('app',r'''local m=require("ws.module")
return {init=function()
 local name=m.load("ws.worker",{instance_mode="multiple"})
 assert(m.call(name,"lua","get")==1)
 local f=assert(io.open("modules/worker/main.ws","w"))
 f:write('return {dispatch=function(): integer return 2 end}');f:close()
 local old=m.status(name).incarnation
 m.restart(name)
 while true do local s=m.status(name);if not s.restart_pending then assert(s.state=="READY",s.restart_error);break end;m.sleep(1) end
 assert(m.status(name).incarnation~=old)
 assert(m.call(name,"lua","get")==2)
 print("DYNAMIC_SOURCE_OK")
end}''',ext='lua')
        self.configuration('app={entry_script="app/main.lua"}',extra=',module_paths={ws="modules"}')
        self.okay(self.run_ws(),'DYNAMIC_SOURCE_OK');self.assertFalse((worker/'current').exists())
    def controller(self):
        self.source('controller',r'''local a=require("ws.admin")
return {init=function()
 local r=a.cache_prune({clear=true,max_scan=65536,max_delete=65536,budget_ms=1000})
 assert(r.ok,r.error)
 print("RESULT="..r.deleted..","..r.skipped_in_use..","..r.freed_bytes)
end}''',ext='lua')
        path=self.root/'prune.ws';path.write_text('return {source_root="modules",admin_modules={"controller"},modules={controller={entry_script="controller/main.lua"}},start={{name="controller"}}}')
        return path
    def test_cross_process_live_pins_and_explicit_prune(self):
        self.source('app','local m=require("ws.module");return {init=function() print("PIN_READY");m.sleep(1500) end}');config=self.configuration()
        process=subprocess.Popen([str(BINARY),'--cache-dir',str(self.cache),str(config)],cwd=self.root,text=True,stdout=subprocess.PIPE,stderr=subprocess.PIPE)
        self.addCleanup(lambda: process.poll() is None and process.kill())
        self.assertEqual(process.stdout.readline().strip(),'PIN_READY')
        controller=self.controller();result=self.run_ws(controller);self.okay(result,'RESULT=0,1,0')
        process.communicate(timeout=10);self.assertEqual(process.returncode,0)
        result=self.run_ws(controller);self.okay(result,'RESULT=1,0,');self.assertEqual(self.entries(),[])
    def test_startup_prune_and_unknown_paths_are_preserved(self):
        self.source('app','return {init=function() print("CACHE_CREATED") end}');self.configuration();self.okay(self.run_ws(),'CACHE_CREATED')
        unknown=self.cache/'entries'/('a'*64);unknown.mkdir(exist_ok=True);(unknown/'user-data').write_text('KEEP')
        result=self.run_ws(self.controller());self.okay(result,'RESULT=1,0,');self.assertTrue((unknown/'user-data').is_file())
        self.assertTrue((self.cache/'locks').is_dir())
    def test_startup_prunes_expired_generation_without_source_writes(self):
        self.source('app','return {init=function() print("STARTUP_PRUNE_OK") end}');self.configuration()
        self.okay(self.run_ws(),'STARTUP_PRUNE_OK')
        complete=self.entries()[0]/'complete';os.utime(complete,(1,1))
        self.okay(self.run_ws(),'STARTUP_PRUNE_OK')
        self.assertGreater(complete.stat().st_mtime,1000)
        self.assertFalse((self.modules/'.ws-build').exists())
    def test_failed_restart_keeps_old_ready_vm_and_original_source(self):
        worker=self.modules/'worker';worker.mkdir();(worker/'package.wd').write_text('return {module="ws.worker"}')
        (worker/'main.ws').write_text('return {dispatch=function(): integer return 7 end}')
        self.source('app',r'''local m=require("ws.module")
return {init=function()
 local name=m.load("ws.worker")
 local old=m.status(name).incarnation
 local f=assert(io.open("modules/worker/main.ws","w"));f:write('local value: integer="bad";return {}');f:close()
 m.restart(name)
 while m.status(name).restart_pending do m.sleep(1) end
 assert(m.status(name).state=="READY")
 assert(m.status(name).incarnation==old)
 assert(m.call(name,"lua","get")==7)
 assert(m.status(name).restart_error:find("TYPE_ERROR",1,true))
 print("OLD_VM_PRESERVED")
end}''',ext='lua')
        self.configuration('app={entry_script="app/main.lua"}',extra=',module_paths={ws="modules"}')
        self.okay(self.run_ws(),'OLD_VM_PRESERVED')
    def test_cancelled_initial_preparation_does_not_start_or_revive(self):
        self.source('worker','return {init=function() print("SHOULD_NOT_START") end}')
        self.source('app',r'''local m=require("ws.module")
return {init=function()
 local name=m.start("worker","cancel-me")
 m.stop(name)
 m.sleep(50)
 assert(m.status(name).state=="CLOSED")
 print("CANCELLED_PREPARE_OK")
end}''',ext='lua')
        self.configuration('worker={instance_mode="multiple",entry_script="worker/main.ws"},app={entry_script="app/main.lua"}')
        result=self.run_ws();self.okay(result,'CANCELLED_PREPARE_OK');self.assertNotIn('SHOULD_NOT_START',result.stdout)
    def test_closed_vm_releases_pin_before_runtime_exits(self):
        self.source('worker','return {dispatch=function(): integer return 3 end}')
        self.source('app',r'''local m=require("ws.module");local a=require("ws.admin")
return {init=function()
 local name=m.start("worker")
 while m.status(name).state~="READY" do m.sleep(1) end
 local live=a.cache_prune({clear=true,budget_ms=1000})
 assert(live.ok and live.skipped_in_use==1)
 m.stop(name)
 while m.status(name).state~="CLOSED" do m.sleep(1) end
 local closed=a.cache_prune({clear=true,budget_ms=1000})
 assert(closed.ok and closed.deleted==1 and closed.skipped_in_use==0)
 print("CLOSED_PIN_RELEASED")
end}''',ext='lua')
        self.configuration('worker={entry_script="worker/main.ws"},app={entry_script="app/main.lua"}',extra=',admin_modules={"app"}')
        self.okay(self.run_ws(),'CLOSED_PIN_RELEASED')
    def test_quota_applies_across_batches_and_corrupt_ledger_recovers(self):
        source=self.source('app','return {init=function() print("VERSION_ONE") end}');self.configuration();self.okay(self.run_ws(),'VERSION_ONE')
        (self.cache/'quota').write_text('broken ledger')
        source.write_text('return {init=function() print("VERSION_TWO") end}')
        self.okay(self.run_ws(),'VERSION_TWO')
        sizes=[int((p/'complete').read_text().splitlines()[3]) for p in self.entries()]
        self.assertEqual(len(sizes),2)
        self.assertGreater(int((self.cache/'quota').read_text().splitlines()[1]),max(sizes))
        self.source('controller','local a=require("ws.admin");return {init=function() local r=a.cache_prune({max_scan=1,max_delete=1,max_age_days=0,max_bytes='+str(max(sizes)+1)+',budget_ms=1000});assert(r.ok,r.error);assert(r.deleted==1);print("QUOTA_BATCH_OK") end}',ext='lua')
        path=self.root/'quota.ws';path.write_text('return {source_root="modules",admin_modules={"controller"},modules={controller={entry_script="controller/main.lua"}},start={{name="controller"}}}')
        self.okay(self.run_ws(path),'QUOTA_BATCH_OK');self.assertEqual(len(self.entries()),1)
    def test_parallel_processes_publish_one_shared_generation(self):
        self.source('app','local m=require("ws.module");return {init=function() print("PARALLEL_READY");m.sleep(100) end}');config=self.configuration()
        processes=[subprocess.Popen([str(BINARY),'--cache-dir',str(self.cache),str(config)],cwd=self.root,text=True,stdout=subprocess.PIPE,stderr=subprocess.PIPE) for _ in range(2)]
        for p in processes:
            output,error=p.communicate(timeout=30);self.assertEqual(p.returncode,0,output+error);self.assertIn('PARALLEL_READY',output)
        self.assertEqual(len(self.entries()),1)
        size=int((self.entries()[0]/'complete').read_text().splitlines()[3])
        self.assertEqual(int((self.cache/'quota').read_text().splitlines()[1]),size)
    def test_failed_source_preparation_does_not_block_scheduler(self):
        self.source('worker','local x: integer="bad"\nreturn {}')
        self.source('app',r'''local m=require("ws.module")
return {init=function()
 local name=m.start("worker","pending-worker")
 local ticks=0
 while m.status(name).state=="LOADING" do ticks=ticks+1;m.sleep(0) end
 assert(ticks>0);assert(m.status(name).state=="FAILED")
 print("SCHEDULER_CONTINUES")
end}''',ext='lua')
        self.configuration('worker={instance_mode="multiple",entry_script="worker/main.ws"},app={entry_script="app/main.lua"}')
        self.okay(self.run_ws(),'SCHEDULER_CONTINUES')
if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--binary',type=Path,default=BINARY);args,rest=p.parse_known_args();BINARY=args.binary.resolve();unittest.main(argv=[__file__,*rest])
