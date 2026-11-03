#!/usr/bin/env python3
"""Real dynamic metadata export, strict generated WS and RPC boundary checks."""
from __future__ import annotations

from build_paths import default_binary
import argparse
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest

ROOT=Path(__file__).resolve().parents[1]
BINARY=default_binary()
PLUGIN=r'''
#include "ws_native.h"
#include <stdio.h>
#include <stdlib.h>
static void mark(const char *variable,const char *text) {
    const char *path=getenv(variable);if(!path)return;
    FILE *file=fopen(path,"a");if(file){fputs(text,file);fclose(file);}
}
__attribute__((constructor)) static void loaded(void){mark("WS_EXPORT_CONSTRUCTOR","load\n");}
static int create(const WsNativeHostV1 *host,const WsNativeInstanceV1 *id,void **value,char *error,size_t cap) {
    (void)host;(void)id;(void)error;(void)cap;*value=NULL;mark("WS_EXPORT_CALLBACK","create\n");return 1;
}
static int init(const WsNativeHostV1 *host,WsNativeCall *call){mark("WS_EXPORT_CALLBACK","init\n");host->set_top(call,0);return 0;}
static void destroy(const WsNativeHostV1 *host,void *value){(void)host;(void)value;mark("WS_EXPORT_CALLBACK","destroy\n");}
static int add(const WsNativeHostV1 *host,WsNativeCall *call){mark("WS_EXPORT_CALLBACK","handler\n");host->push_integer(call,host->get_integer(call,1)+1);return 1;}
static int echo(const WsNativeHostV1 *host,WsNativeCall *call){host->push_value(call,1);return 1;}
static int optional(const WsNativeHostV1 *host,WsNativeCall *call){(void)host;(void)call;return 0;}
static const WsNativeFieldV1 fields[]={
    {"name","string","名称"},{"count","integer","count"},{"next","Data?","recursive"},
    {"items","integer[]","array"},{"dict","{string:number?}","map"},{"buffer","ByteBuf?","zero copy"}
};
static const WsNativeRecordV1 records[]={{"Data","record",fields,sizeof fields/sizeof fields[0]}};
static const WsNativeFieldV1 add_args[]={{"target","integer","name must not shadow proxy route"}};
static const WsNativeFieldV1 add_returns[]={{"value","integer","result"}};
static const WsNativeFieldV1 data[]={{"value","Data","record"}};
static const WsNativeFieldV1 nullable[]={{"value","string?","optional"}};
static const WsNativeFieldV1 any[]={{"value","any","codec value"}};
static const WsNativeMethodV1 methods[]={
    {"add","add",add_args,1,add_returns,1,add},
    {"echo","echo",data,1,data,1,echo},
    {"optional","optional",nullable,1,nullable,1,optional},
    {"identity","any",any,1,any,1,echo}
};
static const WsNativeModuleV1 descriptor={
    .abi_version=WS_NATIVE_ABI_V1,.struct_size=sizeof(WsNativeModuleV1),.name="c.export_tests",.version="1.0.0",
    .description="Native export fixture 中文",.records=records,.record_count=1,.methods=methods,.method_count=4,
    .create=create,.init=init,.destroy=destroy
};
WS_NATIVE_EXPORT const WsNativeModuleV1 *ws_native_module_v1(void){return &descriptor;}
'''


class ExportTests(unittest.TestCase):
    def setUp(self):
        self.temporary=tempfile.TemporaryDirectory(prefix='ws-native-export-')
        self.directory=Path(self.temporary.name).resolve()
        self.library=self.compile_plugin('plugin',PLUGIN)
        self.output=self.directory/'contract'
        self.constructor=self.directory/'constructor.txt'
        self.callback=self.directory/'callback.txt'
        self.environment=dict(os.environ,WS_EXPORT_CONSTRUCTOR=str(self.constructor),WS_EXPORT_CALLBACK=str(self.callback))

    def tearDown(self): self.temporary.cleanup()

    def compile_plugin(self,name,source):
        c=self.directory/(name+'.c');c.write_text(source)
        library=self.directory/(name+('.dylib' if sys.platform=='darwin' else '.so'))
        command=[os.environ.get('CC','cc'),'-std=c17','-Wall','-Wextra','-Werror','-I',str(ROOT/'src/native')]
        command+=['-dynamiclib'] if sys.platform=='darwin' else ['-shared','-fPIC']
        subprocess.run(command+[str(c),'-o',str(library)],check=True,capture_output=True,text=True)
        return library

    def command(self,*args,timeout=30):
        return subprocess.run([str(BINARY),*map(str,args)],cwd=ROOT,env=self.environment,capture_output=True,text=True,timeout=timeout)

    def export(self,output=None,library=None): return self.command('native','export',library or self.library,'--out',output or self.output)
    def accepted(self,result): self.assertEqual(result.returncode,0,result.stdout+result.stderr)

    def test_explicit_export_has_no_instance_side_effect_and_is_reproducible(self):
        result=self.export();self.accepted(result)
        self.assertEqual(set(p.name for p in self.output.iterdir()),{'package.wd','interface.wd','client.ws','schema.json'})
        self.assertTrue(self.constructor.is_file());self.assertFalse(self.callback.exists())
        schema=json.loads((self.output/'schema.json').read_text())
        self.assertEqual(schema['name'],'c.export_tests');self.assertEqual(schema['schema_version'],1)
        self.assertRegex(schema['contract_id'],r'^fnv1a64:[0-9a-f]{16}$')
        self.assertEqual(schema['description'],'Native export fixture 中文')
        content={p.name:(p.read_bytes(),p.stat().st_mtime_ns) for p in self.output.iterdir()}
        self.accepted(self.export());self.assertEqual(content,{p.name:(p.read_bytes(),p.stat().st_mtime_ns) for p in self.output.iterdir()})
        another=self.directory/'elsewhere';self.accepted(self.export(another))
        self.assertEqual({p.name:p.read_bytes() for p in another.iterdir()},{name:pair[0] for name,pair in content.items()})
        text=(self.output/'client.ws').read_text();self.assertIn('module.call',text);self.assertIn('__ws_native_contract',text)
        self.assertIn('NATIVE_RETURN_TYPE',text);self.assertNotIn(str(self.library),text)
        self.assertFalse(any(self.directory.glob('.ws-native-export-*')))

    def test_immutable_output_preserves_unrelated_and_rejects_symlinks(self):
        self.output.mkdir();(self.output/'keep.txt').write_text('do not delete')
        result=self.export();self.assertNotEqual(result.returncode,0);self.assertIn('NATIVE_EXPORT_OUTPUT_CONFLICT',result.stderr)
        self.assertEqual((self.output/'keep.txt').read_text(),'do not delete')
        empty=self.directory/'empty';empty.mkdir();self.accepted(self.export(empty))
        link=self.directory/'linked';link.symlink_to(empty,target_is_directory=True)
        self.assertNotEqual(self.export(link).returncode,0);self.assertTrue(link.is_symlink())
        original=(empty/'client.ws').read_bytes();(empty/'client.ws').unlink();(empty/'client.ws').symlink_to(self.output/'keep.txt')
        self.assertNotEqual(self.export(empty).returncode,0);self.assertTrue((empty/'client.ws').is_symlink())
        self.assertEqual((self.output/'keep.txt').read_text(),'do not delete')
        self.assertTrue(original)

    def test_bad_metadata_and_cli_leave_no_export(self):
        bad=self.compile_plugin('bad_abi',PLUGIN.replace('.abi_version=WS_NATIVE_ABI_V1','.abi_version=999'))
        self.assertNotEqual(self.export(library=bad).returncode,0);self.assertFalse(self.output.exists());self.assertFalse(self.callback.exists())
        absent=self.compile_plugin('no_entry','int deliberately_not_an_entry(void){return 1;}')
        self.assertNotEqual(self.export(library=absent).returncode,0);self.assertFalse(self.output.exists())
        for args in [('native',),('native','unknown'),('native','export'),('native','export',str(self.library),'--oops'),('native','export',str(self.library),'--out')]:
            with self.subTest(args=args): self.assertEqual(self.command(*args).returncode,2)
        self.accepted(self.command('native','--help'));self.accepted(self.command('native','export','--help'))

    def project(self):
        self.accepted(self.export())
        project=self.directory/'project';project.mkdir();shutil.copytree(self.output,project/'contracts')
        (project/'app').mkdir();(project/'app/package.wd').write_text('return { module="app" }\n')
        return project

    def check(self,project):
        result=self.command('check','--json','--project',project,'app/main.ws')
        return result,json.loads(result.stdout)

    def test_generated_proxy_strict_types_and_no_implicit_library_loading(self):
        project=self.project();self.constructor.unlink()
        (project/'app/main.ws').write_text('local factory=require("contracts.client")\nlocal client=factory.connect("calc")\nlocal n:integer=client.add(41)\nprint(n)\n')
        result,report=self.check(project);self.accepted(result);self.assertTrue(report['success']);self.assertFalse(self.constructor.exists())
        (project/'app/main.ws').write_text('local factory=require("contracts.client")\nlocal client=factory.connect("calc")\nclient.add("bad")\n')
        result,report=self.check(project);self.assertEqual(result.returncode,1);self.assertTrue(any(d['code']=='TYPE_ERROR' for d in report['diagnostics']))
        (project/'app/main.ws').write_text('local dll=require("contracts.interface")\nprint(dll)\n')
        result,report=self.check(project);self.assertEqual(result.returncode,1);self.assertTrue(any(d['code']=='DECLARATION_WITHOUT_IMPLEMENTATION' for d in report['diagnostics']))
        self.assertFalse(self.constructor.exists())

    def test_record_names_do_not_capture_renderer_type_aliases(self):
        for name in ('Contract','T','__Budget'):
            with self.subTest(record=name):
                library=self.compile_plugin('record_'+name,PLUGIN.replace('Data',name))
                output=self.directory/('export_'+name);self.accepted(self.export(output,library))
                result=self.command('check','--project',output,'client.ws');self.accepted(result)

    def test_real_rpc_proxy_validates_records_buffers_nullable_and_bad_remote_returns(self):
        project=self.project();schema=json.loads((self.output/'schema.json').read_text())
        (project/'bad').mkdir();(project/'bad/package.wd').write_text('return { module="bad" }')
        (project/'bad/main.ws').write_text('local M={}\nfunction M.dispatch(method:string,...:any):any...\nif method=="__ws_native_contract" then return '+json.dumps(schema['contract_id'])+' end\nif method=="add" then return "bad" end\nreturn {}\nend\nreturn M\n')
        (project/'app/main.ws').write_text('''local factory=require("contracts.client")
local bytes=require("ws.bytebuf")
local type C=require("contracts.interface")
local type T=require("ws.types")
local M={}
function M.init()
   local client=factory.connect("calc")
   assert(client.add(41)==42 and client.optional()==nil)
   local original=bytes.from("shared")
   local value:C.Data={name="example",count=2,items={1,2},dict={sample=1.5},buffer=original}
   local received=client.echo(value)
   original:close()
   local buffer=received.buffer
   if buffer is T.WsByteBuf then assert(buffer:to_string()=="shared") else error("missing buffer") end
   assert(received.name=="example" and received.items[2]==2)
   local identity=client.identity({nested={1,true,"x"}})
   assert(identity is table)
   local dishonest=factory.connect("bad")
   local ok,reason=pcall(function():any return dishonest.add(1)end)
   assert(not ok and tostring(reason):find("NATIVE_RETURN_TYPE",1,true))
   ok,reason=pcall(function():any return dishonest.echo({name="x",count=1,items={},dict={}})end)
   assert(not ok and tostring(reason):find("NATIVE_RETURN_TYPE",1,true))
   local malformed={name="x",count="wrong",items={},dict={}} as C.Data
   ok,reason=pcall(function():any return client.echo(malformed)end)
   assert(not ok and tostring(reason):find("NATIVE_ARGUMENT_TYPE",1,true))
   print("NATIVE_EXPORT_RPC_OK")
end
return M
''')
        output=self.directory/'compiled';result=self.command('build','--project',project,'--out',output);self.accepted(result)
        configuration=self.directory/'runtime.ws'
        configuration.write_text('return { source_root='+json.dumps(str(output/'current'))+', modules={app={entry_script="app/main.ws"},bad={entry_script="bad/main.ws"},calc={native_library='+json.dumps(str(self.library))+'}}, start={{name="calc"},{name="bad"},{name="app"}} }\n')
        result=self.command(configuration);self.accepted(result);self.assertIn('NATIVE_EXPORT_RPC_OK',result.stdout)
        self.assertTrue(self.callback.exists())


def main():
    global BINARY
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--binary',type=Path,default=BINARY)
    arguments=parser.parse_args();BINARY=arguments.binary.resolve()
    if not BINARY.is_file():parser.error('ws binary does not exist')
    result=unittest.TextTestRunner(verbosity=2).run(unittest.defaultTestLoader.loadTestsFromTestCase(ExportTests))
    return 0 if result.wasSuccessful() else 1

if __name__=='__main__':raise SystemExit(main())
