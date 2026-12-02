import test from 'node:test';
import assert from 'node:assert/strict';
import {createRequire} from 'node:module';
import {pathToFileURL} from 'node:url';
import {build} from 'esbuild';
import React, {act} from 'react';
import {JSDOM} from 'jsdom';

const require=createRequire(import.meta.url);
const dom=new JSDOM('<!doctype html><html><body></body></html>',{url:'http://127.0.0.1:8080',pretendToBeVisual:true});
for(const name of ['window','document','navigator','HTMLElement','HTMLInputElement','HTMLTextAreaElement','Event','MouseEvent','KeyboardEvent','Node'])
  Object.defineProperty(globalThis,name,{configurable:true,writable:true,value:dom.window[name]});
globalThis.IS_REACT_ACT_ENVIRONMENT=true;
const {createRoot}=await import('react-dom/client');
const built=await build({entryPoints:[new URL('../src/app.jsx',import.meta.url).pathname],bundle:true,write:false,format:'esm',platform:'node',loader:{'.css':'empty'},plugins:[{name:'shared-react',setup(builder){builder.onResolve({filter:/^(react|react-dom\/client)$/},args=>({path:pathToFileURL(require.resolve(args.path)).href,external:true}));}}]});
const {App}=await import('data:text/javascript;base64,'+Buffer.from(built.outputFiles[0].text).toString('base64'));
const ok=data=>({ok:true,status:200,json:async()=>({ok:true,data})});
const failed=(code,message,status=409,uncertain=false)=>({ok:false,status,json:async()=>({ok:false,error:{code,message,uncertain}})});
const snapshot=()=>({version:'test',stats:{enabled:false,generation:1},server:{host:'127.0.0.1',port:8080,module_name:'ws.http_debug'},modules:[{name:'app',definition:'app',number:0,incarnation:1,state:'READY',active:0,queued:0}]});

async function mount(t,handler=()=>undefined,{auth=false,state=snapshot()}={}){
  document.body.innerHTML='<div id="test-host"></div>';
  const host=document.getElementById('test-host'),root=createRoot(host),requests=[],logs=[],timers=new Map();
  const oldFetch=globalThis.fetch,oldError=console.error,oldInterval=globalThis.setInterval,oldClear=globalThis.clearInterval;
  const clipboard=[];let timerId=0;
  Object.defineProperty(navigator,'clipboard',{configurable:true,value:{writeText:async text=>clipboard.push(text)}});
  console.error=(...args)=>logs.push(args);
  globalThis.setInterval=fn=>{const id=++timerId;timers.set(id,fn);return id;};
  globalThis.clearInterval=id=>timers.delete(id);
  globalThis.fetch=async(url,options)=>{
    const path=url.replace('/api/v1',''),body=options.body===undefined?undefined:JSON.parse(options.body);
    requests.push({path,body,options});
    const custom=await handler(path,body,options,state);
    if(custom!==undefined)return custom;
    if(path==='/meta')return ok({auth_required:auth,version:'test'});
    if(path==='/state')return ok(structuredClone(state));
    if(path==='/stats'){state.stats.enabled=body.enabled;state.stats.generation++;return ok({enabled:body.enabled});}
    if(path.startsWith('/log?'))return ok({});
    return ok({});
  };
  t.after(async()=>{
    await act(async()=>root.unmount());
    globalThis.fetch=oldFetch;console.error=oldError;globalThis.setInterval=oldInterval;globalThis.clearInterval=oldClear;
    document.body.innerHTML='';
  });
  await act(async()=>root.render(React.createElement(App)));
  async function settle(){await act(async()=>{for(let i=0;i<5;i++)await Promise.resolve();});}
  await settle();
  return {host,requests,logs,clipboard,state,
    button:label=>[...host.querySelectorAll('button')].find(button=>button.textContent.trim()===label || button.getAttribute('aria-label')===label),
    nav:label=>[...host.querySelectorAll('nav button')].find(button=>button.textContent.startsWith(label)),
    dialog:()=>host.querySelector('[role=alertdialog]'),
    async click(element){assert.ok(element,'expected control');await act(async()=>element.dispatchEvent(new MouseEvent('click',{bubbles:true})));await settle();},
    async change(element,value){const proto=element.tagName==='TEXTAREA'?HTMLTextAreaElement.prototype:HTMLInputElement.prototype;await act(async()=>{Object.getOwnPropertyDescriptor(proto,'value').set.call(element,value);element.dispatchEvent(new Event('input',{bubbles:true}));});},
    async submit(form){await act(async()=>form.dispatchEvent(new Event('submit',{bubbles:true,cancelable:true})));await settle();},
    async tick(){await act(async()=>{await Promise.all([...timers.values()].map(callback=>callback()));});await settle();},
    async key(element,key,shiftKey=false){await act(async()=>element.dispatchEvent(new KeyboardEvent('keydown',{key,shiftKey,bubbles:true})));await settle();},settle};
}

test('explicit collection buttons explain unavailable metrics and only mutate stats when clicked',async t=>{
  const ui=await mount(t);
  assert.match(ui.host.textContent,/CPU \/ 内存显示「未采集」/);
  assert.equal(ui.requests.filter(request=>request.path==='/stats').length,0);
  assert.ok(ui.button('开启采集'));
  await ui.click(ui.button('开启采集'));
  assert.deepEqual(ui.requests.find(request=>request.path==='/stats').body,{enabled:true});
  assert.ok(ui.button('停止采集'));
  await ui.click(ui.button('停止采集'));
  assert.equal(ui.state.stats.enabled,false);
});

test('operation error survives polling recovery, success and page changes; focus, copy and explicit close work',async t=>{
  let statsCalls=0;
  const ui=await mount(t,path=>path==='/stats' && ++statsCalls===1?failed('INSTANCE_BUSY','<b>请保留此错误</b>'):undefined);
  const toggle=ui.button('开启采集');toggle.focus();
  await ui.click(toggle);
  assert.match(ui.dialog().textContent,/INSTANCE_BUSY/);assert.match(ui.dialog().textContent,/<b>请保留此错误<\/b>/);
  assert.equal(ui.dialog().querySelector('b'),null);
  assert.equal(document.activeElement.getAttribute('aria-label'),'关闭错误');
  await ui.tick();
  assert.match(ui.host.querySelector('.connection').textContent,/连接正常/);
  assert.ok(ui.dialog());
  await ui.click(ui.host.querySelector('.error-backdrop'));
  assert.ok(ui.dialog(),'backdrop must not dismiss');
  await ui.click(ui.button('开启采集'));
  assert.equal(ui.state.stats.enabled,true);assert.ok(ui.dialog(),'a successful action must not clear errors');
  await ui.click(ui.nav('日志管理'));
  assert.ok(ui.dialog(),'page change must not clear errors');
  await ui.click(ui.button('复制错误详情'));
  assert.equal(JSON.parse(ui.clipboard[0]).code,'INSTANCE_BUSY');
  const controls=[...ui.dialog().querySelectorAll('button')];
  controls.at(-1).focus();await ui.key(controls.at(-1),'Tab');assert.equal(document.activeElement,controls[0]);
  await ui.key(controls[0],'Tab',true);assert.equal(document.activeElement,controls.at(-1));
  await ui.key(controls.at(-1),'Escape');assert.equal(ui.dialog(),null);
});

test('copy failure logs safe metadata and retains the original closable error',async t=>{
  const ui=await mount(t,path=>path==='/stats'?failed('INSTANCE_BUSY','original failure'):undefined);
  await ui.click(ui.button('开启采集'));
  navigator.clipboard.writeText=async()=>{throw new Error('PRIVATE_CLIPBOARD_SECRET');};
  await ui.click(ui.button('复制错误详情'));
  assert.match(ui.dialog().textContent,/复制失败/);
  assert.match(ui.dialog().textContent,/INSTANCE_BUSY/);
  assert.ok(ui.logs.some(entry=>entry[1]?.code==='CLIPBOARD_UNAVAILABLE'));
  assert.ok(!JSON.stringify(ui.logs).includes('PRIVATE_CLIPBOARD_SECRET'));
  await ui.click(ui.button('关闭错误'));assert.equal(ui.dialog(),null);
});

test('poll errors are deduplicated and dismissed ongoing failures do not reopen each tick',async t=>{
  let offline=false;
  const ui=await mount(t,path=>{if(path==='/state' && offline)throw new TypeError('network secret');});
  offline=true;await ui.tick();await ui.tick();
  assert.match(ui.dialog().textContent,/相同轮询错误已发生 2 次/);
  assert.match(ui.host.querySelector('.connection').textContent,/连接中断/);
  assert.equal(ui.logs.length,1);
  await ui.click(ui.button('关闭错误'));await ui.tick();assert.equal(ui.dialog(),null);
  offline=false;await ui.tick();offline=true;await ui.tick();assert.ok(ui.dialog(),'a new outage after recovery is a new error');
});

test('multiple log read failures remain queued and local JSON validation uses the same persistent dialog',async t=>{
  let rejectReads=true;
  const ui=await mount(t,path=>path.startsWith('/log?') && rejectReads?failed('LOG_READ_FAILED','读取失败'):undefined);
  await ui.click(ui.nav('日志管理'));
  assert.match(ui.dialog().textContent,/待处理 4 项/);
  for(let count=4;count>0;count--){assert.match(ui.dialog().textContent,new RegExp('待处理 '+count+' 项'));await ui.click(ui.button('关闭错误'));}
  rejectReads=false;
  await ui.change(ui.host.querySelector('[aria-label="日志 JSON 配置"]'),'{"token":"sensitive-json",broken');
  await ui.click(ui.button('应用 JSON 补丁'));
  assert.match(ui.dialog().textContent,/INVALID_JSON/);
  await ui.tick();assert.ok(ui.dialog());
  assert.ok(!JSON.stringify(ui.logs).includes('sensitive-json'));
});

test('metadata and login failures use the persistent dialog without logging a bearer',async t=>{
  let allow=false;
  const ui=await mount(t,(path,body,options)=>path==='/state' && !allow?failed('AUTH_REQUIRED','访问令牌无效',401):undefined,{auth:true});
  const input=ui.host.querySelector('input[type=password]');
  await ui.change(input,'sensitive-bearer');await ui.submit(input.closest('form'));
  assert.match(ui.dialog().textContent,/AUTH_REQUIRED/);
  assert.ok(!JSON.stringify(ui.logs).includes('sensitive-bearer'));
  allow=true;await ui.submit(input.closest('form'));assert.ok(ui.dialog(),'login success must not clear the earlier error');
});

test('initial metadata network failure is visible in a closable error dialog',async t=>{
  const ui=await mount(t,path=>{if(path==='/meta')throw new TypeError('private metadata message');});
  assert.match(ui.dialog().textContent,/NETWORK_UNAVAILABLE/);assert.match(ui.dialog().textContent,/连接调试后台/);
  assert.ok(!JSON.stringify(ui.logs).includes('private metadata message'));
  await ui.click(ui.button('关闭错误'));assert.equal(ui.dialog(),null);
});

test('load dialog JSON validation stays visible above the form without submitting invalid data',async t=>{
  const ui=await mount(t);
  await ui.click(ui.button('加载 Module'));
  const load=ui.host.querySelector('[role=dialog]');
  await ui.change(load.querySelector('input'),'ws.counter');
  await ui.change(load.querySelector('textarea'),'[]');
  await ui.submit(load.querySelector('form'));
  assert.match(ui.dialog().textContent,/INVALID_JSON/);
  assert.match(ui.dialog().textContent,/初始化参数需要是 JSON 对象/);
  assert.equal(ui.requests.filter(item=>item.path==='/modules/load').length,0);
  await ui.tick();assert.ok(ui.dialog());
  await ui.click(ui.button('关闭错误'));
  assert.ok(ui.host.querySelector('[role=dialog]'),'closing the error preserves the unfinished load form');
});

test('script failure and uncertain transport results are retained individually with side effect guidance',async t=>{
  const state=snapshot();state.modules.push({...state.modules[0],name:'ws.http_debug',definition:'ws.http_debug',incarnation:2});
  let failSecond;
  const ui=await mount(t,(path,body)=>{
    if(path==='/exec' && body.instance==='app')return ok({ok:false,output:'',values:[],error:'SCRIPT_EXPECTED_FAILURE',incarnation:1});
    if(path==='/exec')return new Promise((_resolve,reject)=>{failSecond=()=>reject(new TypeError('script-source-secret'));});
  },{state});
  await ui.click(ui.nav('WS 工作台'));
  const select=ui.host.querySelector('[aria-label="执行目标实例"]');
  await act(async()=>{select.value='*';select.dispatchEvent(new Event('change',{bubbles:true}));});
  await ui.click(ui.button('全部执行'));
  await act(async()=>failSecond());await ui.settle();
  assert.ok(ui.dialog());
  const messages=[];
  while(ui.dialog()){messages.push(ui.dialog().textContent);await ui.click(ui.button('关闭错误'));}
  assert.equal(messages.length,2);
  assert.ok(messages.some(message=>message.includes('SCRIPT_FAILED') && message.includes('发生错误前可能已有副作用')));
  assert.ok(messages.some(message=>message.includes('结果未知') && message.includes('已有副作用不会撤销')));
  assert.ok(!JSON.stringify(ui.logs).includes('script-source-secret'));
});

test('business tools use a generation snapshot, explicit execution and persistent error dialog',async t=>{
  const provider={instance:'app',incarnation:17,tools:[{name:'cache',title:'缓存工具',commands:[{name:'stats',summary:'缓存统计',params:[],mutating:false},{name:'evict',summary:'清缓存',mutating:true,params:[{name:'key',type:'string',required:true}]}],page:{sections:[{type:'metrics',command:'stats'}]}}]};
  const ui=await mount(t,(path,body)=>{
    if(path==='/tools')return ok({providers:[provider]});
    if(path==='/tools/call'){
      if(body.command==='stats')return ok({data:{entries:12}});
      return failed('ADMIN_INSTANCE_CHANGED','实例已换代',409,false);
    }
  });
  await ui.click(ui.nav('业务工具'));
  assert.match(ui.host.textContent,/VM #17/);
  assert.equal(ui.requests.filter(r=>r.path==='/tools/call').length,0);
  const forms=[...ui.host.querySelectorAll('.tool-command form')];
  await ui.submit(forms[0]);
  assert.match(ui.host.querySelector('.tool-metrics').textContent,/entries12/);
  const request=ui.requests.find(r=>r.path==='/tools/call');
  assert.deepEqual(request.body,{instance:'app',expected_incarnation:17,tool:'cache',command:'stats',args:{},confirmed:false});
  assert.ok(forms[1].querySelector('button').disabled);
  await ui.change(forms[1].querySelector('input:not([type=checkbox])'),'hello');
  await ui.click(forms[1].querySelector('[type=checkbox]'));
  await ui.submit(forms[1]);
  assert.match(ui.dialog().textContent,/ADMIN_INSTANCE_CHANGED/);
  assert.equal(ui.requests.filter(r=>r.path==='/tools/call').length,2);
  await ui.tick();
  assert.ok(ui.dialog(),'poll success must not clear tool failure');
});

test('profiling requires an explicit duration-bound start, binds incarnation and stops by session ID',async t=>{
  const state=snapshot();state.capabilities={profiling:{supported:true,function_metrics:true}};
  let session={state:'idle'};
  const profile={status:'COMPLETE',function_metrics_available:true,thread_cpu_available:false,duration_ns:1000000000,selected_cpu_ns:0,selected_running_ns:5000000,frames:[{name:'work',file:'project/main.ws',line:12,entered_calls:17,calls:18,completed:16,incomplete:2,tail_replaced:0,observed_cpu_ns:0,observed_self_cpu_ns:0,observed_elapsed_ns:4000000,observed_self_ns:2000000,elapsed_ns:3000000,max_ns:1000000}],observed_samples:2,speedscope:{shared:{frames:[{name:'<script>hot</script>',file:'project/main.ws',line:12}]},profiles:[{samples:[[0],[0]],weights:[1,1]}]}};
  const ui=await mount(t,(path,body)=>{
    if(path!=='/profile')return;
    if(!body)return ok(session);
    if(body.op==='start'){session={id:8,state:'collecting',instance:'app',incarnation:1,duration_ms:1000000,remaining_ms:1000000};return ok(session);}
    if(body.op==='stop'){session={...session,state:'complete',remaining_ms:0,stop_reason:'STOPPED'};return ok(session);}
    if(body.op==='result')return ok({...session,profile});
  },{state});
  assert.equal(ui.requests.filter(request=>request.path==='/profile').length,0,'idle overview must not poll profiling');
  await ui.click(ui.nav('性能采集'));
  assert.equal(ui.requests.filter(request=>request.body?.op==='start').length,0);
  await ui.change(ui.host.querySelector('[aria-label="采集时长（秒）"]'),'1000');
  await ui.submit(ui.host.querySelector('form'));
  assert.deepEqual(ui.requests.find(request=>request.body?.op==='start').body,{op:'start',instance:'app',expected_incarnation:1,duration_ms:1000000,function_metrics:true});
  assert.ok(ui.button('开始采集').disabled);assert.match(ui.host.textContent,/剩余 1000.0 秒/);
  await ui.click(ui.button('提前停止'));
  assert.deepEqual(ui.requests.find(request=>request.body?.op==='stop').body,{op:'stop',id:8});
  assert.ok(ui.host.querySelector('.flame-graph'));
  assert.match(ui.host.textContent,/CPU \/ 函数调用统计/);
  assert.match(ui.host.querySelector('.profile-functions').textContent,/17/);
  assert.match(ui.host.querySelector('.profile-metrics').textContent,/未采集/);
  assert.doesNotMatch(ui.host.querySelector('.profile-metrics').textContent,/0\.00%/);
  assert.equal(ui.host.querySelector('script'),null);
  assert.match(ui.host.textContent,/宽度不是 CPU 百分比/);
  assert.ok(ui.host.querySelector('g[aria-label*="project/main.ws:12"]'));
  await ui.click(ui.host.querySelectorAll('.flame-graph g')[1]);
  assert.equal(ui.button('返回全部调用栈').disabled,false);
  await ui.click(ui.nav('Module 总览'));
  const requests=ui.requests.length;await ui.tick();
  assert.equal(ui.requests.slice(requests).filter(request=>request.path==='/profile').length,0);
});

test('older runtime cannot submit a profile and does not poll its missing API',async t=>{
  const ui=await mount(t);await ui.click(ui.nav('性能采集'));await ui.tick();
  assert.match(ui.host.textContent,/需要升级内核并重启服务/);
  assert.equal(ui.requests.filter(request=>request.path==='/profile').length,0);
});

test('function metrics are optional and only the clicked collection carries the option',async t=>{
  const state=snapshot();state.capabilities={profiling:{supported:true,function_metrics:true}};
  const ui=await mount(t,(path,body)=>path==='/profile'?ok(body?{state:'collecting',id:9,instance:'app',incarnation:1,remaining_ms:3000}:{state:'idle'}):undefined,{state});
  await ui.click(ui.nav('性能采集'));
  assert.equal(ui.requests.filter(request=>request.body?.op==='start').length,0);
  const checkbox=ui.host.querySelector('[aria-label="CPU 时间与调用次数"]');assert.ok(checkbox.checked);
  await ui.click(checkbox);await ui.submit(ui.host.querySelector('form'));
  assert.equal(ui.requests.find(request=>request.body?.op==='start').body.function_metrics,false);
});
