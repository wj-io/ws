#!/usr/bin/env python3
"""Real-process, opt-out signal activation of trusted debug system modules."""
from build_paths import default_binary
from collections import deque
from contextlib import contextmanager
from pathlib import Path
import argparse
import http.client
import json
import queue
import re
import signal
import socket
import subprocess
import tempfile
import threading
import time
import unittest
from test_telnet_debug import Terminal

BINARY=default_binary()

class SignalDebug(unittest.TestCase):
    @contextmanager
    def server(self, *, text=None, options=(), body=None, ignore_usr1=False):
        with tempfile.TemporaryDirectory(prefix='ws-signal-') as temporary:
            root=Path(temporary);app=root/'modules/app';app.mkdir(parents=True)
            (app/'package.wd').write_text('return {module="app"}')
            code=body or '''local m=require('ws.module')
return {init=function()
 print('APP_READY')
 local stopping=false
 for i=1,10000 do
  local f=io.open('stop-debug','r')
  if f then f:close();os.remove('stop-debug');m.stop('ws.telnet_debug');stopping=true end
  if stopping then local s=m.status('ws.telnet_debug');if s and s.state=='CLOSED' then print('DEBUG_CLOSED');stopping=false end end
  local done=io.open('finish','r');if done then done:close();return end
  m.sleep(10)
 end
end}'''
            (app/'main.lua').write_text(code)
            config=root/'config/runtime.lua';config.parent.mkdir()
            config.write_text('return {source_root="../modules",modules={app={entry_script="app/main.lua"}},start={{name="app"}}}')
            if text is not None:(root/'debug.conf').write_text(text)
            lines=deque(maxlen=500);events=queue.Queue()
            old=signal.signal(signal.SIGUSR1,signal.SIG_IGN) if ignore_usr1 else None
            try:
                process=subprocess.Popen([str(BINARY),*options,str(config)],cwd=root,stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True)
            finally:
                if old is not None:signal.signal(signal.SIGUSR1,old)
            def collect(stream):
                for line in stream:lines.append(line);events.put(line)
            threads=[threading.Thread(target=collect,args=(stream,),daemon=True) for stream in (process.stdout,process.stderr)]
            for thread in threads:thread.start()
            try:
                self.wait(events,lambda line:'APP_READY' in line,process,lines)
                yield root,process,events,lines
            finally:
                if process.poll() is None:process.terminate()
                try:process.wait(timeout=4)
                except subprocess.TimeoutExpired:process.kill();process.wait(timeout=3)
                for thread in threads:thread.join(timeout=2)
                process.stdout.close();process.stderr.close()

    def wait(self,events,predicate,process,lines,timeout=5):
        deadline=time.monotonic()+timeout
        while time.monotonic()<deadline:
            if process.poll() is not None:self.fail('server exited: '+str(process.returncode)+'\n'+''.join(lines))
            try:line=events.get(timeout=.05)
            except queue.Empty:continue
            if predicate(line):return line
        self.fail('timed out\n'+''.join(lines))

    def listening(self,events,kind,process,lines):
        line=self.wait(events,lambda s:'message="'+kind+' listening"' in s,process,lines)
        return int(re.search(r'\bport=(\d+)',line).group(1))

    def test_default_missing_file_loads_telnet_without_a_startup_mod(self):
        with socket.socket() as probe:
            try:probe.bind(('127.0.0.1',32323))
            except OSError:self.skipTest('default Telnet port is already used')
        with self.server() as (root,p,events,lines):
            # CONFIG lives in another directory: this must not be consulted.
            (root/'config/debug.conf').write_text('[debug]\nmodule=NOT_A_MODULE\n')
            p.send_signal(signal.SIGUSR1)
            port=self.listening(events,'telnet_debug',p,lines);self.assertEqual(port,32323)
            client=Terminal(port)
            try:self.assertIn('app',client.command('list'))
            finally:client.close()

    def test_http_selection_uses_config_from_initial_working_directory(self):
        with self.server(text='[debug]\nmodule=http_debug\n[http_debug]\nport=0\n') as (root,p,events,lines):
            (root/'config/debug.conf').write_text('[debug]\nmodule=NOT_A_MODULE\n')
            p.send_signal(signal.SIGUSR1);port=self.listening(events,'http_debug',p,lines)
            connection=http.client.HTTPConnection('127.0.0.1',port,timeout=3)
            try:
                connection.request('GET','/api/v1/state',headers={'Host':f'127.0.0.1:{port}','X-WS-Debug-Request':'1'})
                response=connection.getresponse();payload=response.read();self.assertEqual(response.status,200,payload)
                self.assertFalse(json.loads(payload)['data']['stats']['enabled'])
            finally:connection.close()
            self.assertIsNone(p.poll())

    def test_repeated_signals_reuse_ready_instance_and_can_reopen_after_stop(self):
        text='[debug]\nmodule=ws.telnet_debug\n[telnet_debug]\nport=0\n'
        with self.server(text=text) as (root,p,events,lines):
            p.send_signal(signal.SIGUSR1);port=self.listening(events,'telnet_debug',p,lines)
            for _ in range(30):p.send_signal(signal.SIGUSR1)
            time.sleep(.15)
            client=Terminal(port)
            try:self.assertIn('app',client.command('list'))
            finally:client.close()
            self.assertEqual(sum('message="telnet_debug listening"' in s for s in lines),1)
            (root/'stop-debug').write_text('stop')
            self.wait(events,lambda s:'DEBUG_CLOSED' in s,p,lines)
            p.send_signal(signal.SIGUSR1);newport=self.listening(events,'telnet_debug',p,lines)
            client=Terminal(newport)
            try:self.assertIn('app',client.command('list'))
            finally:client.close()

    def test_usr2_selection(self):
        with self.server(text='[debug]\nmodule=telnet_debug\n[telnet_debug]\nport=0\n',options=('--debug-signal','SIGUSR2')) as (_root,p,events,lines):
            p.send_signal(signal.SIGUSR2);port=self.listening(events,'telnet_debug',p,lines)
            client=Terminal(port);client.close()

    def test_disabled_feature_preserves_inherited_signal_disposition(self):
        with self.server(text='not valid ini = [',options=('--no-signal-debug',),ignore_usr1=True) as (root,p,_events,lines):
            p.send_signal(signal.SIGUSR1);time.sleep(.1)
            self.assertIsNone(p.poll())
            self.assertNotIn('listening',''.join(lines));self.assertNotIn('ws.debug_signal',''.join(lines))
            (root/'finish').write_text('finish');self.assertEqual(p.wait(timeout=3),0)

    def test_invalid_selector_failure_is_safe_and_does_not_stop_business(self):
        short='local m=require("ws.module");return {init=function()print("APP_READY");m.sleep(600) end}'
        with self.server(text='[debug]\nmodule=http_server\nprivate=SIGNAL_CONFIG_SECRET\n',body=short) as (_root,p,events,lines):
            for _ in range(20):p.send_signal(signal.SIGUSR1)
            self.wait(events,lambda s:'event="operation_failed"' in s,p,lines)
            self.assertEqual(p.wait(timeout=3),0)
            time.sleep(.05)
            self.assertNotIn('SIGNAL_CONFIG_SECRET',''.join(lines))
            self.assertNotIn('listening',''.join(lines))
            self.assertLessEqual(sum('event="operation_failed"' in s for s in lines),1)

    def test_debug_init_failure_does_not_make_business_exit_a_failure(self):
        short='local m=require("ws.module");return {init=function()print("APP_READY");m.sleep(600) end}'
        with self.server(text='[debug]\nmodule=http_debug\n[http_debug]\nhost=0.0.0.0\ntoken="short"\nport=0\n',body=short) as (_root,p,events,lines):
            p.send_signal(signal.SIGUSR1)
            self.wait(events,lambda s:'[error]' in s,p,lines)
            self.assertEqual(p.wait(timeout=3),0)
            self.assertNotIn('message="http_debug listening"',''.join(lines))

    def test_rejects_nonregular_and_oversized_configuration_without_hanging(self):
        for kind in ('fifo','large'):
            with self.subTest(kind=kind),self.server() as (root,p,events,lines):
                if kind=='fifo':
                    import os
                    os.mkfifo(root/'debug.conf')
                    code='DEBUG_CONFIG_TYPE'
                else:
                    (root/'debug.conf').write_text('x'*65537);code='DEBUG_CONFIG_LIMIT'
                p.send_signal(signal.SIGUSR1)
                self.wait(events,lambda s:code in s,p,lines)
                self.assertIsNone(p.poll());(root/'finish').write_text('finish')
                self.assertEqual(p.wait(timeout=3),0)

    def test_cli_validation_and_help(self):
        result=subprocess.run([str(BINARY),'--help'],capture_output=True,text=True)
        self.assertIn('--no-signal-debug',result.stdout);self.assertIn('--debug-signal',result.stdout)
        for args in [('--debug-signal',),('--debug-signal','TERM'),('--debug-signal','9')]:
            result=subprocess.run([str(BINARY),*args],capture_output=True,text=True)
            self.assertEqual(result.returncode,2)
            self.assertIn('USR1 or USR2',result.stderr)

if __name__=='__main__':
    parser=argparse.ArgumentParser();parser.add_argument('--binary',type=Path,default=BINARY)
    args,remaining=parser.parse_known_args();BINARY=args.binary.resolve()
    unittest.main(argv=[__file__,*remaining])
