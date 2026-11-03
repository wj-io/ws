#!/usr/bin/env python3
"""File logging baseline, watched atomic reload and runtime override behavior."""
from build_paths import default_binary
import argparse
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
BINARY = default_binary()

class LogConfig(unittest.TestCase):
    def fixture(self, data, code, extension='yaml', logging=True):
        tmp = tempfile.TemporaryDirectory(prefix='ws-log-config-')
        self.addCleanup(tmp.cleanup)
        root = Path(tmp.name)
        (root/'package.wd').write_text("return {module='app'}")
        (root/'app.lua').write_text(code)
        config = root/f'logging.{extension}'
        config.write_text(data)
        (root/'runtime.lua').write_text("return {source_root='.'," +
            (f"logging={{config_file='logging.{extension}',watch_ms=50}}," if logging else '') +
            "modules={app={entry_script='app.lua'}},start={{name='app'}}}")
        return root, config

    def close_process(self,p):
        if p.poll() is None:
            p.kill();p.wait()
        for stream in (p.stdout,p.stderr):
            if stream: stream.close()

    def run_fixture(self, data, code, extension='yaml'):
        root, _ = self.fixture(data, code, extension)
        return subprocess.run([str(BINARY), str(root/'runtime.lua')], capture_output=True,text=True,timeout=5)

    def test_yaml_and_ini_are_typed_data(self):
        code = "local log=require('ws.log'); return {init=function() assert(log.get_config().level=='debug'); assert(not log.get_config().enabled) end}"
        for data, ext in [('level: debug\nenabled: false\n','yaml'),('[CONF]\nlevel=debug\nenabled=false\n','ini')]:
            with self.subTest(format=ext):
                p = self.run_fixture(data,code,ext)
                self.assertEqual(p.returncode,0,p.stderr)

    def test_invalid_initial_data_fails_before_business_code(self):
        p = self.run_fixture('level: invalid\n', "error('BUSINESS_EXECUTED')")
        self.assertEqual(p.returncode,1,p.stderr)
        self.assertNotIn('BUSINESS_EXECUTED',p.stderr)
        p = self.run_fixture('output:\n  type: file\n  filename: /no/such/ws-dir/log.txt\n',"error('BUSINESS_EXECUTED')")
        self.assertEqual(p.returncode,1,p.stderr)
        self.assertNotIn('BUSINESS_EXECUTED',p.stderr)

    def test_startup_file_path_rejects_embedded_nul(self):
        root,_=self.fixture('level: info\n',"error('BUSINESS_EXECUTED')")
        path=root/'runtime.lua'
        path.write_text(path.read_text().replace("'logging.yaml'", "'logging.yaml'..string.char(0)..'trailing'"))
        p=subprocess.run([str(BINARY),str(path)],capture_output=True,text=True,timeout=5)
        self.assertEqual(p.returncode,1,p.stderr)
        self.assertIn('contains NUL',p.stderr)
        self.assertNotIn('BUSINESS_EXECUTED',p.stderr)

    def test_cli_config_overrides_startup_field(self):
        root, config = self.fixture('level: error\n',"local log=require('ws.log'); return {init=function() assert(log.get_config().level=='debug') end}")
        extra = root/'cli.ini'; extra.write_text('[CONF]\nlevel=debug\n')
        p = subprocess.run([str(BINARY),'--log-config',str(extra),'--log-watch-ms','0',str(root/'runtime.lua')],capture_output=True,text=True,timeout=5)
        self.assertEqual(p.returncode,0,p.stderr)

    def test_watch_replaces_baseline_and_preserves_runtime_override(self):
        code = """local log=require('ws.log'); local m=require('ws.module')
return {init=function()
  log.set_format('{fields}'); log.info('', 'READY',true)
  log.set_level('warn')
  local before=log.get_config().config_version
  for i=1,40 do
    m.sleep(10)
    if log.get_config().config_version>before then
      assert(log.get_config().level=='warn')
      assert(log.get_config().limits.max_depth==2)
      log.reset()
      assert(log.get_config().level=='debug')
      log.info('', 'RELOADED',true)
      return
    end
  end
  error('watch did not reload')
end}
"""
        root, config = self.fixture('level: info\noutput: {type: console, stream: stdout}\n',code)
        p = subprocess.Popen([str(BINARY),str(root/'runtime.lua')],stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True)
        self.addCleanup(self.close_process,p)
        self.assertIn('READY=true',p.stdout.readline())
        candidate=root/'candidate.yaml'; candidate.write_text('level: debug\noutput: {type: console, stream: stdout}\nlimits:\n  max_depth: 2\n'); candidate.replace(config)
        out,err=p.communicate(timeout=5)
        self.assertEqual(p.returncode,0,err)
        self.assertIn('RELOADED=true',out)

    def test_failed_watch_keeps_previous_version_and_recovers(self):
        code="""local log=require('ws.log'); local m=require('ws.module')
return {init=function()
  local before=log.get_config().config_version
  log.info('', 'READY',true)
  m.sleep(150)
  assert(log.get_config().config_version==before)
  assert(log.get_config().level=='info')
  log.info('', 'RETAINED',true)
  for i=1,40 do
    m.sleep(10)
    if log.get_config().config_version>before then assert(log.get_config().level=='debug'); return end
  end
  error('recovery did not reload')
end}
"""
        root, config=self.fixture('level: info\noutput: {type: console, stream: stdout}\n',code)
        p=subprocess.Popen([str(BINARY),str(root/'runtime.lua')],stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True)
        self.addCleanup(self.close_process,p)
        self.assertIn('READY=true',p.stdout.readline())
        config.write_text('level: invalid\n')
        self.assertIn('RETAINED=true',p.stdout.readline())
        config.write_text('level: debug\n')
        out,err=p.communicate(timeout=5)
        self.assertEqual(p.returncode,0,err)
        self.assertIn('[ws.log.reload]',err)

    def test_watch_does_not_keep_finished_runtime_alive(self):
        p=self.run_fixture('level: info\n',"return {}")
        self.assertEqual(p.returncode,0,p.stderr)

if __name__=='__main__':
    parser=argparse.ArgumentParser();parser.add_argument('--binary',type=Path,default=BINARY)
    args,extra=parser.parse_known_args();BINARY=args.binary.resolve()
    unittest.main(argv=[__file__,*extra])
