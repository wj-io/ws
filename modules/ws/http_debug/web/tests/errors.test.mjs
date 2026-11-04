import test from 'node:test';
import assert from 'node:assert/strict';
import {dismissError, emptyErrors, enqueueError, ERROR_QUEUE_LIMIT, errorDetails, logBrowserError} from '../src/errors.js';

test('independent operations remain queued until each explicit dismissal',()=>{
  const first=errorDetails({code:'BUSY',message:'first'},{operation:'重启 Module'});
  const second=errorDetails({code:'FAILURE',message:'second'},{operation:'加载 Module'});
  const state=enqueueError(enqueueError(emptyErrors(),first),second);
  assert.deepEqual(state.items.map(item=>item.message),['first','second']);
  assert.deepEqual(dismissError(state).items.map(item=>item.message),['second']);
});

test('identical polls accumulate once and a dismissed ongoing poll stays dismissed',()=>{
  const error=errorDetails({code:'OFFLINE',message:'same'},{operation:'刷新运行状态',source:'poll'});
  let state=enqueueError(emptyErrors(),error);
  state=enqueueError(state,error,true);
  assert.equal(state.items.length,1);assert.equal(state.items[0].count,2);
  state=dismissError(state);assert.equal(enqueueError(state,error,true).items.length,0);
  assert.equal(enqueueError(state,error,false).items.length,1);
});

test('the bounded queue retains earlier details and explicitly accounts for overflow',()=>{
  let state=emptyErrors();
  for(let index=0;index<ERROR_QUEUE_LIMIT+3;index++) state=enqueueError(state,errorDetails({message:'error '+index}));
  assert.equal(state.items.length,ERROR_QUEUE_LIMIT);assert.equal(state.overflow,3);
  assert.equal(state.items[0].message,'error 0');
  for(let index=0;index<ERROR_QUEUE_LIMIT;index++) state=dismissError(state);
  assert.equal(state.overflow,3);assert.equal(dismissError(state).overflow,0);
});

test('browser diagnostics exclude error messages, credentials, source and request bodies',()=>{
  const captured=[];
  const detail=errorDetails({code:'INVALID_JSON',message:'secret-token script-source',token:'secret-token',body:{source:'script-source'},uncertain:true},{operation:'应用日志 JSON 配置',source:'validation'});
  logBrowserError(detail,{error:(...values)=>captured.push(values)});
  const serialized=JSON.stringify(captured);
  assert.ok(serialized.includes('INVALID_JSON'));
  assert.ok(!serialized.includes('secret-token'));assert.ok(!serialized.includes('script-source'));
  assert.ok(!serialized.includes('message'));
});

test('a failing browser console cannot discard the original diagnostic',()=>{
  const detail=errorDetails({code:'FAILED',message:'original'});
  assert.doesNotThrow(()=>logBrowserError(detail,{error(){throw new Error('broken console');}}));
  assert.equal(enqueueError(emptyErrors(),detail).items[0].message,'original');
});
