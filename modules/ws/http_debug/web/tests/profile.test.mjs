import test from 'node:test';
import assert from 'node:assert/strict';
import {flameTree, flameLayout} from '../src/profile-model.js';

test('flame widths aggregate exported stacks, preserving recursion and source identity', () => {
  const profile = {speedscope: {shared: {frames: [{name: 'main', file: 'main.ws', line: 1}, {name: 'work', file: 'a.ws', line: 3}, {name: 'work', file: 'b.ws', line: 7}]}, profiles: [{samples: [[0, 1], [0, 1, 1], [0, 2]]}]}};
  const root = flameTree(profile), nodes = flameLayout(root);
  assert.equal(root.count, 3);
  assert.equal(nodes.length, 5);
  assert.equal(nodes.find(node => node.file === 'b.ws').width, 1000 / 3);
  assert.ok(nodes.some(node => node.depth === 3 && node.file === 'a.ws'));
  assert.equal(flameLayout(root.children.get(0).children.get(1))[0].width, 1000);
});

test('empty and malformed samples stay bounded and are never reported as CPU time', () => {
  assert.equal(flameTree({}).count, 0);assert.deepEqual(flameLayout(flameTree({})), []);
  const root = flameTree({speedscope: {shared: {frames: []}, profiles: [{samples: Array.from({length: 500}, () => Array(500).fill(999))}]}});
  assert.equal(root.count, 128);
  assert.equal(flameLayout(root).length, 129);
});

test('function rows sort actual counters independently of samples and keep missing clocks unavailable', async () => {
  const {functionRows, milliseconds} = await import('../src/profile-model.js');
  const profile={function_metrics_available:true,thread_cpu_available:true,frames:[
    {name:'frequent',calls:501,entered_calls:500,samples:1,observed_self_cpu_ns:10,observed_elapsed_ns:40},
    {name:'expensive',calls:3,entered_calls:2,samples:100,observed_self_cpu_ns:90,observed_elapsed_ns:20},
    {name:'waiting',calls:2,entered_calls:1,samples:0,observed_self_cpu_ns:0,observed_elapsed_ns:900}
  ]};
  assert.equal(functionRows(profile,'cpu')[0].name,'expensive');
  assert.equal(functionRows(profile,'calls')[0].name,'frequent');
  assert.equal(functionRows(profile,'elapsed')[0].name,'waiting');
  assert.deepEqual(functionRows({...profile,function_metrics_available:false}),[]);
  assert.equal(milliseconds(undefined),'未采集');assert.equal(milliseconds(0),'0 ms');
});
