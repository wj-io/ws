import test from 'node:test';
import assert from 'node:assert/strict';
import {bytes, lifecycleControls, moduleHistory, request, sampleState, unwrapLog, visiblePoll} from '../src/model.js';

const blank = () => ({histories: {}, baselines: {}});
const moduleInfo = (change = {}) => ({name: 'game#1', incarnation: 7, stats_enabled: true, stats_generation: 1, cpu_available: true, sampled_at_ns: 1000000000, task_cpu_ns: 100000000, lua_heap_bytes: 4096, ...change});
const snapshot = (info = moduleInfo(), generation = 1, enabled = true) => ({stats: {enabled, generation}, modules: [info]});

test('missing measurements remain unavailable while measured zero remains zero', () => {
  assert.equal(bytes(undefined), '未采集');
  assert.equal(bytes(null), '未采集');
  assert.equal(bytes(NaN), '未采集');
  assert.equal(bytes(0), '0 B');
  assert.equal(bytes(1048576), '1 MiB');
});

test('CPU uses cumulative CPU delta divided by sample clock delta', () => {
  const first = sampleState(blank(), snapshot(), 1);
  assert.equal(moduleHistory(first, moduleInfo())[0].cpu, null);
  const second = sampleState(first, snapshot(moduleInfo({sampled_at_ns: 2000000000, task_cpu_ns: 350000000})), 2);
  assert.equal(moduleHistory(second, moduleInfo()).at(-1).cpu, 25);
  assert.equal(moduleHistory(second, moduleInfo()).at(-1).memory, 4096);
});

test('new VM incarnation resets CPU baseline and history', () => {
  const first = sampleState(blank(), snapshot(), 1);
  const next = moduleInfo({incarnation: 8, sampled_at_ns: 2000000000, task_cpu_ns: 900000000});
  const second = sampleState(first, snapshot(next), 2);
  assert.deepEqual(moduleHistory(second, next).map(item => item.cpu), [null]);
  assert.equal(Object.keys(second.histories).length, 1);
});

test('stats generation resets CPU baseline even if VM identity is unchanged', () => {
  const first = sampleState(blank(), snapshot(), 1);
  const next = moduleInfo({stats_generation: 2, sampled_at_ns: 2000000000});
  const second = sampleState(first, snapshot(next, 2), 2);
  assert.deepEqual(moduleHistory(second, next).map(item => item.cpu), [null]);
});

test('disabled or inconsistent stats cannot reuse old measurements', () => {
  const first = sampleState(blank(), snapshot(), 1);
  const disabled = sampleState(first, snapshot(moduleInfo(), 1, false), 2);
  assert.deepEqual(disabled.histories, {});
  const inconsistent = sampleState(first, snapshot(moduleInfo({stats_generation: 2}), 1), 2);
  assert.deepEqual(inconsistent.histories, {});
});

test('CPU clock absence and nonmonotonic counters do not fabricate zero or negative values', () => {
  const first = sampleState(blank(), snapshot(), 1);
  for (const changes of [{cpu_available: false}, {sampled_at_ns: 1000000000}, {sampled_at_ns: 2000000000, task_cpu_ns: 1}]) {
    const info = moduleInfo(changes);
    assert.equal(moduleHistory(sampleState(first, snapshot(info), 2), info).at(-1).cpu, null);
  }
});

test('history is bounded at 120 and removes modules no longer in the snapshot', () => {
  let current = blank();
  for (let i = 0; i < 150; i++) current = sampleState(current, snapshot(moduleInfo({sampled_at_ns: i * 1000000, task_cpu_ns: i * 10000})), i);
  assert.equal(moduleHistory(current, moduleInfo()).length, 120);
  assert.equal(moduleHistory(current, moduleInfo())[0].at, 30);
  assert.deepEqual(sampleState(current, {stats: {enabled: true, generation: 1}, modules: []}, 151).histories, {});
});

test('log control nested protocol is unwrapped without changing ordinary values', () => {
  assert.deepEqual(unwrapLog({ok: true, result: {emitted: 3}}), {emitted: 3});
  assert.equal(unwrapLog({ok: true, result: false}), false);
  assert.deepEqual(unwrapLog({level: 'info'}), {level: 'info'});
});

test('lifecycle actions allow running restarts while singleton start remains restricted', () => {
  for (const state of ['CLOSED', 'FAILED']) {
    const singleton = lifecycleControls({name: 'app', number: 0, state});
    assert.equal(singleton.start, true);
    assert.equal(singleton.restart, true);
    assert.equal(singleton.stop, false);
    const multiple = lifecycleControls({name: 'app#1', number: 1, state});
    assert.equal(multiple.start, false);
    assert.equal(multiple.restart, true);
  }
  for (const state of ['STARTING', 'READY', 'QUIESCING']) {
    const controls = lifecycleControls({name: 'app', number: 0, state});
    assert.equal(controls.start, false, state);
    assert.equal(controls.restart, true, state);
  }
  for (const state of ['CREATED', 'LOADING']) {
    const controls = lifecycleControls({name: 'app', number: 0, state});
    assert.equal(controls.start, false);
    assert.equal(controls.restart, false);
  }
  assert.equal(lifecycleControls({name: 'app', number: 0, state: 'READY'}).stop, true);
  assert.match(lifecycleControls({name: 'app', number: 0, state: 'READY'}).hint, /原启动参数/);
  assert.equal(lifecycleControls({name: 'app', number: 0, state: 'QUIESCING'}).stop, false);
});

test('pending restart prevents duplicates and permits stop cancellation even during failed backoff', () => {
  for (const state of ['READY', 'STARTING', 'QUIESCING', 'CLOSED', 'FAILED']) {
    const controls = lifecycleControls({name: 'app', number: 0, state, restart_pending: true});
    assert.equal(controls.start, false, state);
    assert.equal(controls.restart, false, state);
    assert.equal(controls.stop, true, state);
    assert.match(controls.hint, /取消尚未提交/);
  }
  const cancelled = lifecycleControls({name: 'app', number: 0, state: 'READY', restart_pending: false, restart_error: 'RESTART_CANCELLED'});
  assert.equal(cancelled.restart, true);
});

test('restart preparation errors leave the old VM CPU baseline intact until incarnation changes', () => {
  const first = sampleState(blank(), snapshot(), 1);
  const info = moduleInfo({sampled_at_ns: 2000000000, task_cpu_ns: 350000000, restart_error: 'compile failed', restart_pending: false});
  const second = sampleState(first, snapshot(info), 2);
  assert.equal(moduleHistory(second, info).at(-1).cpu, 25);
  assert.equal(moduleHistory(second, info).length, 2);
});

test('shutdown callback blocks duplicate start and restart independently of restart_pending', () => {
  for (const state of ['READY', 'STARTING', 'QUIESCING', 'CLOSED', 'FAILED']) {
    const controls = lifecycleControls({name: 'app', number: 0, state, shutdown_pending: true, restart_pending: false});
    assert.equal(controls.start, false, state);
    assert.equal(controls.restart, false, state);
    assert.match(controls.hint, /shutdown/);
    assert.match(controls.hint, /旧实例退出后/);
  }
});

test('retained shutdown warnings do not mark a new READY VM as still shutting down', () => {
  const ready = {name: 'app', number: 0, state: 'READY', shutdown_pending: false,
    shutdown_error: 'SHUTDOWN_TIMEOUT: old callback exceeded its deadline', restart_pending: false};
  const controls = lifecycleControls(ready);
  assert.equal(controls.restart, true);
  assert.equal(controls.stop, true);
  assert.ok(!controls.hint.includes('正在等待'));
  assert.ok(ready.shutdown_error.includes('SHUTDOWN_TIMEOUT'));
});

test('console and exact owned HTTP transport are protected without hiding unrelated HTTP servers', () => {
  const server = {module_name: 'ws.http_server#2'};
  for (const name of ['ws.http_debug', 'ws.http_server#2']) {
    for (const state of ['READY', 'STARTING', 'QUIESCING', 'CLOSED', 'FAILED']) {
      const controls = lifecycleControls({name, state, number: 0, restart_pending: true}, server);
      assert.equal(controls.start, false);
      assert.equal(controls.restart, false);
      assert.equal(controls.stop, false);
    }
  }
  assert.equal(lifecycleControls({name: 'ws.http_server#3', state: 'READY', number: 3}, server).stop, true);
  assert.equal(lifecycleControls({name: 'ws.http_server#3', state: 'CLOSED', number: 3}, server).restart, true);
});

test('authenticated POST sends same-origin JSON exactly once with explicit request header', async () => {
  let called = 0;
  const result = await request('/stats', {token: 'secret', body: {enabled: false}, fetchImpl: async (url, options) => {
    called++;
    assert.equal(url, '/api/v1/stats');
    assert.equal(options.method, 'POST');
    assert.equal(options.credentials, 'same-origin');
    assert.equal(options.redirect, 'error');
    assert.equal(options.headers['X-WS-Debug-Request'], '1');
    assert.equal(options.headers['Content-Type'], 'application/json');
    assert.equal(options.headers.Authorization, 'Bearer secret');
    assert.equal(options.body, '{"enabled":false}');
    return {ok: true, json: async () => ({ok: true, data: {enabled: false}})};
  }});
  assert.deepEqual(result, {enabled: false});
  assert.equal(called, 1);
});

test('public metadata request does not put credentials in query strings or invent a bearer', async () => {
  await request('/meta', {fetchImpl: async (url, options) => {
    assert.equal(url, '/api/v1/meta');
    assert.equal(options.method, 'GET');
    assert.equal(options.headers.Authorization, undefined);
    assert.equal(options.body, undefined);
    return {ok: true, json: async () => ({ok: true, data: {auth_required: false}})};
  }});
});

test('HTTP error preserves status and never retries a mutation', async () => {
  let calls = 0;
  await assert.rejects(request('/modules/restart', {body: {name: 'game#1'}, fetchImpl: async () => {
    calls++;
    return {ok: false, status: 409, json: async () => ({ok: false, error: {code: 'BUSY', message: '实例忙'}})};
  }}), error => error.status === 409 && error.code === 'BUSY' && error.message === '实例忙');
  assert.equal(calls, 1);
});

test('transport failure marks mutation outcome uncertain and does not retry', async () => {
  let calls = 0;
  await assert.rejects(request('/exec', {body: {source: 'print(1)'}, fetchImpl: async () => {calls++; throw new TypeError('Failed to fetch');}}), error => error.uncertain && /可能仍在执行/.test(error.message));
  assert.equal(calls, 1);
});

test('mutation timeout aborts waiting and makes uncertain side effects explicit', async () => {
  let calls = 0;
  await assert.rejects(request('/exec', {body: {}, timeout: 1, fetchImpl: (_url, options) => new Promise((_resolve, reject) => {
    calls++;
    options.signal.addEventListener('abort', () => {const error = new Error('aborted'); error.name = 'AbortError'; reject(error);});
  })}), error => error.uncertain && /刷新状态/.test(error.message));
  assert.equal(calls, 1);
});

test('malformed mutation response does not imply operation was rolled back', async () => {
  await assert.rejects(request('/log', {body: {}, fetchImpl: async () => ({ok: true, status: 200, json: async () => {throw new Error('invalid');}})}), error => error.uncertain && /可能已执行/.test(error.message));
});

test('server-side uncertain errors are visible to the operator', async () => {
  await assert.rejects(request('/exec', {body: {}, fetchImpl: async () => ({ok: false, status: 504, json: async () => ({ok: false, error: {code: 'TIMEOUT', message: '等待超时', uncertain: true}})})}), error => error.uncertain && error.status === 504 && /可能仍在执行/.test(error.message));
});

function pollEnvironment() {
  const listeners = new Map();
  let interval, cleared = false;
  const doc = {visibilityState: 'visible', addEventListener: (event, fn) => listeners.set(event, fn), removeEventListener: event => listeners.delete(event)};
  const timers = {setInterval: fn => {interval = fn; return 23;}, clearInterval: id => {assert.equal(id, 23); cleared = true;}};
  return {doc, timers, tick: () => interval(), visibility: value => {doc.visibilityState = value; listeners.get('visibilitychange')?.();}, cleared: () => cleared, listeners};
}

test('background pages stop polling and resume immediately when visible', async () => {
  const env = pollEnvironment(); let calls = 0;
  const stop = visiblePoll(async () => {calls++;}, 1000, env.doc, env.timers);
  await Promise.resolve();
  assert.equal(calls, 1);
  env.visibility('hidden'); await env.tick();
  assert.equal(calls, 1);
  env.visibility('visible'); await Promise.resolve();
  assert.equal(calls, 2);
  stop(); await env.tick();
  assert.equal(calls, 2);
  assert.equal(env.cleared(), true);
  assert.equal(env.listeners.size, 0);
});

test('polling cannot overlap an in-flight request', async () => {
  const env = pollEnvironment(); let calls = 0, finish;
  const stop = visiblePoll(() => {calls++; return new Promise(resolve => {finish = resolve;});}, 1000, env.doc, env.timers);
  await env.tick(); await env.tick();
  assert.equal(calls, 1);
  finish(); await Promise.resolve(); await Promise.resolve();
  env.tick();
  assert.equal(calls, 2);
  finish(); stop();
});
