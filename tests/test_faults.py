#!/usr/bin/env python3
"""Recoverable errors stay at runtime boundaries; corruption terminates."""
from build_paths import default_binary, default_build_dir
import argparse
from pathlib import Path
import os
import signal
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
BINARY = default_binary()
DRIVER = default_build_dir() / "tests/test_runtime_faults"

class Faults(unittest.TestCase):
    def fixture(self, body):
        directory = tempfile.TemporaryDirectory(prefix='ws-faults-')
        self.addCleanup(directory.cleanup)
        root = Path(directory.name)
        (root / 'package.wd').write_text("return {module='app'}")
        (root / 'app.lua').write_text(body)
        (root / 'runtime.lua').write_text("return {source_root='.',modules={app={entry_script='app.lua'}},start={{name='app'}}}")
        return root

    def run_ws(self, body):
        root = self.fixture(body)
        return subprocess.run([str(BINARY), str(root/'runtime.lua')], capture_output=True, text=True, timeout=10)

    def test_error_trace_has_source_and_runtime_boundary(self):
        result = self.run_ws("return {init=function() local function broken() error('recoverable') end; broken() end}")
        self.assertEqual(result.returncode, 1, result.stderr)
        self.assertIn('recoverable', result.stderr)
        self.assertIn('app.lua:1', result.stderr)
        self.assertNotIn('WS_LUA_PANIC', result.stderr)

    def test_close_errors_are_reported_without_process_signal(self):
        result = self.run_ws("return {init=function() local x <close> = setmetatable({}, {__close=function() error('close-failed') end}) end}")
        self.assertEqual(result.returncode, 1, result.stderr)
        self.assertIn('close-failed', result.stderr)

    def test_caught_nonstring_and_nan_errors_are_not_new_close_errors(self):
        result=self.run_ws("""local m=require('ws.module')
return {init=function()
  for i=1,5 do local ok=pcall(m.call,'app','lua',i); assert(not ok) end
end, dispatch=function(i)
  if i==1 then error(0/0) elseif i==2 then error(string.rep('long',2048))
  elseif i==3 then error({}) elseif i==4 then error(nil) else error(9223372036854775807) end
end}
""")
        self.assertEqual(result.returncode,0,result.stderr)
        self.assertNotIn('coroutine.close',result.stderr)

    def test_gc_errors_are_reported_but_ordinary_warning_is_not_failure(self):
        result = self.run_ws("return {init=function() local x=setmetatable({}, {__gc=function() error('gc-failed') end}); x=nil; collectgarbage('collect') end}")
        self.assertEqual(result.returncode, 1, result.stderr)
        self.assertIn('finalizer', result.stderr)
        self.assertIn('gc-failed', result.stderr)
        result = self.run_ws("return {init=function() warn('error in handled business warning') end}")
        self.assertEqual(result.returncode, 0, result.stderr)

    def test_native_fatal_signal_records_and_preserves_signal_exit(self):
        result = subprocess.run([str(DRIVER), 'signal'], capture_output=True, timeout=5)
        if b'AddressSanitizer' in result.stderr:
            # Preserve ASan's SIGSEGV handler and its exit convention. ASan
            # may abort after reporting; ws can then diagnose that distinct
            # SIGABRT through a handler that was originally still default.
            self.assertNotEqual(result.returncode, 0, result.stderr)
            self.assertNotIn(b'WS_FATAL signal=SIGSEGV', result.stderr)
            if b'WS_FATAL' in result.stderr:
                self.assertIn(b'WS_FATAL signal=SIGABRT', result.stderr)
                self.assertEqual(result.returncode, -signal.SIGABRT, result.stderr)
        else:
            self.assertEqual(result.returncode, -signal.SIGSEGV, result.stderr)
            self.assertIn(b'WS_FATAL signal=SIGSEGV', result.stderr)
        if b'WS_FATAL' in result.stderr:
            self.assertIn(b'external_restart_required', result.stderr)

    def test_all_runtime_lua_growth_allocation_boundaries(self):
        root = self.fixture("local m=require('ws.module'); local log=require('ws.log'); return {init=function() log.info('', 'ready',true); m.spawn_child(function() m.sleep(0) end) end}")
        # Hundreds of expected OOM diagnostics are discarded; assertion failures
        # and signal exits retain their process status, success prints coverage.
        result = subprocess.run([str(DRIVER), str(root/'runtime.lua')], stdout=subprocess.PIPE,
                                stderr=subprocess.DEVNULL, text=True, timeout=60)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIn('allocation failures', result.stdout)

    def test_network_result_adoption_and_buffer_growth_allocation_boundaries(self):
        root = self.fixture('''local m=require "ws.module"
local n=require "ws.net";local b=require "ws.bytebuf"
return {init=function()
 local listener=assert(n.tcp_listen("127.0.0.1",0))
 local port=listener:local_address().port
 m.spawn_child(function()
  local server=assert(listener:accept(10));listener:close()
  local data=assert(server:read(64,10));assert(server:write(data,10)==4)
  data:close();server:close()
 end)
 local client=assert(n.tcp_connect("127.0.0.1",port,10))
 local data=b.from("ping");local snapshot=data:slice()
 data:set_int(0,65,1,"be",false);assert(snapshot:to_string()=="ping")
 assert(client:write(snapshot,10)==4);snapshot:close();data:close()
 local response=assert(client:read(64,10));response:close();client:close()
end}
''')
        result = subprocess.run([str(DRIVER), str(root/'runtime.lua')], stdout=subprocess.PIPE,
                                stderr=subprocess.DEVNULL, text=True, timeout=90)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIn('allocation failures', result.stdout)

    def test_native_module_loading_rpc_and_continuation_allocation_boundaries(self):
        root = self.fixture('''local m=require "ws.module";local b=require "ws.bytebuf"
return {init=function() m.spawn_child(function()
 local target=m.load("c.counter",{args={initial=2}})
 assert(m.call(target,"lua","add",3)==5)
 assert(m.call(target,"lua","wait",0)==5)
 assert(m.call(target,"lua","forward","app",4)==4)
 local input=b.from("native");local output=m.call(target,"lua","echo",input)
 input:close();assert(output:to_string()=="native");output:close()
end) end,dispatch=function(operation,value) assert(operation=="add");return value end}
''')
        result = subprocess.run([str(DRIVER), str(root/'runtime.lua')], stdout=subprocess.PIPE,
                                stderr=subprocess.DEVNULL, text=True, timeout=120)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIn('allocation failures', result.stdout)

if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--binary', type=Path, default=BINARY)
    parser.add_argument('--driver', type=Path, default=DRIVER)
    args, extra = parser.parse_known_args()
    BINARY, DRIVER = args.binary.resolve(), args.driver.resolve()
    unittest.main(argv=[__file__, *extra])
