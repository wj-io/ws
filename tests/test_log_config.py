#!/usr/bin/env python3
"""Global [log] startup ordering, explicit cached reload and atomic baseline."""
from build_paths import default_binary
import argparse
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
BINARY = default_binary()

class LogConfig(unittest.TestCase):
    def fixture(self, data, code, extension='yaml', *, preload=True):
        tmp = tempfile.TemporaryDirectory(prefix='ws-log-section-')
        self.addCleanup(tmp.cleanup)
        root = Path(tmp.name)
        (root/'package.wd').write_text("return {module='app'}")
        (root/'app.lua').write_text(code)
        config = root/f'settings.{extension}'
        config.write_text(data)
        (root/'runtime.lua').write_text("return {source_root='.'," +
            (f"conf_files={{'settings.{extension}'}}," if preload else '') +
            "admin_modules={'app'},modules={app={entry_script='app.lua'}},start={{name='app'}}}")
        return root, config

    def run_fixture(self, data, code, extension='yaml', *, preload=True, extra=()):
        root, _ = self.fixture(data, code, extension, preload=preload)
        return subprocess.run([str(BINARY), *extra, str(root/'runtime.lua')], cwd=root,
                              capture_output=True,text=True,timeout=5)

    def test_yaml_and_ini_sections_are_loaded_before_entry_execution(self):
        code = """local log=require('ws.log'); local conf=require('ws.conf')
return {init=function()
assert(log.get_config().level=='debug' and not log.get_config().enabled)
local values={}; assert(conf.load_section('log',values)); assert(values.level=='debug')
print('ENTRY_CONFIG_OK'); end}"""
        for data, ext in [('CONF:\n  unrelated: 42\nlog:\n  level: debug\n  enabled: false\n','yaml'),
                          ('[other]\nvalue=42\n[log]\nlevel=debug\nenabled=false\n','ini')]:
            with self.subTest(format=ext):
                p = self.run_fixture(data,code,ext)
                self.assertEqual(p.returncode,0,p.stderr)
                self.assertIn('ENTRY_CONFIG_OK',p.stdout)

    def test_startup_file_output_creates_directories_and_splits_by_size(self):
        root,_=self.fixture('log:\n  format: "{fields}"\n  output:\n    type: file\n    filename: logs/new/service.log\n    max_bytes: 32\n    interval: day\n    max_files: 3\n    max_age_days: 14\n',"""local log=require('ws.log')
return {init=function() for i=1,12 do assert(log.info(nil,'value','abcdefghijklmnop')) end end}""")
        result=subprocess.run([str(BINARY),str(root/'runtime.lua')],cwd=root,capture_output=True,text=True,timeout=5)
        self.assertEqual(result.returncode,0,result.stderr)
        files=sorted((root/'logs/new').glob('service.log*'))
        self.assertEqual(len(files),4)
        for path in files:
            self.assertLessEqual(path.stat().st_size,32)
            self.assertTrue(path.read_text().endswith('\n'))

    def test_startup_console_is_independent_and_reset_restores_baseline(self):
        root,_=self.fixture('log:\n  format: "{fields}"\n  output: {type: file, filename: logs/dual.log}\n  console: {enabled: true, stream: stderr}\n',"""local l=require('ws.log')
return {init=function()
 assert(l.get_config().console.enabled);assert(l.info(nil,'message','STARTUP_DUAL'))
 l.configure({console={enabled=false}});assert(l.info(nil,'message','FILE_ONLY'))
 l.reset();assert(l.get_config().console.enabled);assert(l.info(nil,'message','RESET_DUAL'))
end}""")
        result=subprocess.run([str(BINARY),str(root/'runtime.lua')],cwd=root,capture_output=True,text=True,timeout=5)
        self.assertEqual(result.returncode,0,result.stderr)
        data=(root/'logs/dual.log').read_text()
        for message in ('STARTUP_DUAL','RESET_DUAL'):
            self.assertEqual(data.count(message),1);self.assertEqual(result.stderr.count(message),1)
        self.assertIn('FILE_ONLY',data);self.assertNotIn('FILE_ONLY',result.stderr)

    def test_absent_section_uses_defaults_and_other_sections_do_not_leak(self):
        p=self.run_fixture('other:\n  level: invalid\n',"""local log=require('ws.log');local a=require('ws.admin')
return {init=function()
 assert(log.get_config().level=='info');local s=a.log({op='config_status'}).result
 assert(not s.configured and s.section=='log' and s.global_snapshot_version==0)
 assert(s.path==nil and s.watch_ms==nil)
end}""")
        self.assertEqual(p.returncode,0,p.stderr)

    def test_invalid_initial_section_fails_before_business(self):
        for data in ('log:\n  level: invalid\n','log:\n  unknown: true\n',
                     'log:\n  output: {type: file, filename: /dev/null/log.txt}\n'):
            with self.subTest(data=data):
                p=self.run_fixture(data,"error('BUSINESS_EXECUTED')")
                self.assertEqual(p.returncode,1,p.stderr)
                self.assertNotIn('BUSINESS_EXECUTED',p.stderr)
                self.assertIn('configuration_failed',p.stderr)

    def test_cli_conf_has_section_priority_after_root_conf_files(self):
        root,_=self.fixture('log:\n  level: error\n  enabled: false\n',"""local l=require('ws.log')
return {init=function() assert(l.get_config().level=='debug');assert(l.get_config().enabled) end}""")
        (root/'cli.ini').write_text('[log]\nlevel=debug\n')
        p=subprocess.run([str(BINARY),'--conf','cli.ini',str(root/'runtime.lua')],cwd=root,capture_output=True,text=True,timeout=5)
        self.assertEqual(p.returncode,0,p.stderr)

    def test_removed_runtime_logging_and_cli_options_are_rejected(self):
        root,_=self.fixture('log:\n  level: info\n',"error('BUSINESS_EXECUTED')")
        path=root/'runtime.lua';original=path.read_text()
        path.write_text(original.replace("source_root='.'", "source_root='.',logging={config_file='settings.yaml'}"))
        p=subprocess.run([str(BINARY),str(path)],capture_output=True,text=True,timeout=5)
        self.assertEqual(p.returncode,1,p.stderr);self.assertIn('logging was removed',p.stderr)
        self.assertNotIn('BUSINESS_EXECUTED',p.stderr)
        path.write_text(original)
        for args in [('--log-config',str(root/'settings.yaml')),('--log-watch-ms','1000')]:
            p=subprocess.run([str(BINARY),*args,str(path)],capture_output=True,text=True,timeout=5)
            self.assertEqual(p.returncode,2,p.stderr)

    def test_preload_failure_happens_before_logger_section_validation(self):
        root,_=self.fixture('log:\n  level: invalid\n',"error('BUSINESS_EXECUTED')")
        p=root/'runtime.lua';p.write_text(p.read_text().replace("{'settings.yaml'}","{'settings.yaml','missing.yaml'}"))
        result=subprocess.run([str(BINARY),str(p)],capture_output=True,text=True,timeout=5)
        self.assertEqual(result.returncode,1,result.stderr)
        self.assertNotIn('configuration_failed',result.stderr)
        self.assertNotIn('BUSINESS_EXECUTED',result.stderr)

    def test_explicit_reload_uses_accepted_cache_and_preserves_overlay(self):
        p=self.run_fixture('log:\n  level: info\n',r'''local log=require('ws.log');local conf=require('ws.conf');local admin=require('ws.admin')
return {init=function()
 local file=assert(conf.open('settings.yaml'))
 local before=log.get_config().config_version
 local function write(text) local f=assert(io.open('settings.yaml','w'));assert(f:write(text));assert(f:close()) end
 write('log:\n  level: debug\n  limits: {max_depth: 2}\n')
 assert(file:reload(true))
 assert(log.get_config().config_version==before and log.get_config().level=='info')
 log.set_level('warn')
 local reloaded=admin.log({op='reload'}).result
 assert(reloaded.configured and reloaded.global_snapshot_version>0)
 assert(log.get_config().level=='warn' and log.get_config().limits.max_depth==2)
 log.reset();assert(log.get_config().level=='debug')
 local valid=log.get_config().config_version
 write('log:\n  level: invalid\n');assert(file:reload(true))
 for i=1,3 do assert(not pcall(admin.log,{op='reload'})) end
 assert(log.get_config().config_version==valid and log.get_config().level=='debug')
 local failed=admin.log({op='config_status'}).result
 assert(failed.failures==3 and failed.global_snapshot_version==reloaded.global_snapshot_version)
 write('log:\n  level: error\n');assert(file:reload(true));assert(os.remove('settings.yaml'))
 assert(admin.log({op='reload'}).ok);assert(log.get_config().level=='error')
 assert(file:close())
end}''')
        self.assertEqual(p.returncode,0,p.stderr)
        self.assertEqual(p.stderr.count('configuration_failed'),1,p.stderr)

    def test_removing_section_restores_defaults_on_explicit_reload(self):
        p=self.run_fixture('log:\n  level: debug\n',r'''local l=require('ws.log');local c=require('ws.conf');local a=require('ws.admin')
return {init=function()
 local file=assert(c.open('settings.yaml'))
 local f=assert(io.open('settings.yaml','w'));f:write('other:\n  value: 1\n');f:close()
 assert(file:reload(true));assert(l.get_config().level=='debug')
 local state=a.log({op='reload'}).result
 assert(not state.configured and state.global_snapshot_version==0)
 assert(l.get_config().level=='info');file:close()
end}''')
        self.assertEqual(p.returncode,0,p.stderr)

if __name__=='__main__':
    parser=argparse.ArgumentParser();parser.add_argument('--binary',type=Path,default=BINARY)
    args,extra=parser.parse_known_args();BINARY=args.binary.resolve()
    unittest.main(argv=[__file__,*extra])
