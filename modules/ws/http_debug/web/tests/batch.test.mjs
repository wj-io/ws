import test from 'node:test';
import assert from 'node:assert/strict';
import {BATCH_OUTPUT_BYTES, runExecBatch} from '../src/model.js';

const ready = (name, incarnation = 1) => ({name, incarnation, state: 'READY'});
const done = change => ({ok: true, output: 'printed', values: ['42'], incarnation: 1, ...change});
const pause = async () => {for (let i = 0; i < 12; i++) await Promise.resolve();};
const textBytes = value => new TextEncoder().encode(value).length;

test('all READY instances include debug, C modules and individual instances with frozen identities', async () => {
  const snapshot = [ready('ws.http_debug', 4), ready('c.counter', 5), ready('worker#1', 6), ready('worker#7', 7), {name: 'closed', incarnation: 8, state: 'CLOSED'}];
  const requests = [];
  const pending = runExecBatch(snapshot, {payload: {source: 'print(1)'}, options: {echo_print: true}, send: async (path, request) => {
    requests.push({path, ...request});
    return done();
  }});
  snapshot[2].incarnation = 100; snapshot.push(ready('added-after-click'));
  const result = await pending;
  assert.equal(result.total, 5);
  assert.deepEqual(requests.map(request => request.body.instance), ['ws.http_debug', 'c.counter', 'worker#1', 'worker#7']);
  assert.deepEqual(requests.map(request => request.body.expected_incarnation), [4, 5, 6, 7]);
  assert.ok(requests.every(request => request.path === '/exec' && request.body.options.echo_print === true));
  assert.equal(result.entries.at(-1).status, 'skipped');
  assert.match(result.entries.at(-1).reason, /CLOSED/);
});

test('batch scheduling never exceeds four concurrent POST requests and failures do not stop later instances', async () => {
  const releases = []; let active = 0, peak = 0, calls = 0;
  const pending = runExecBatch(Array.from({length: 11}, (_, index) => ready(`worker#${index + 1}`)), {send: (_path, {body}) => {
    calls++; active++; peak = Math.max(peak, active);
    return new Promise((resolve, reject) => releases.push(() => {
      active--; if (body.instance === 'worker#2') reject(new Error('one instance failed')); else resolve(done());
    }));
  }});
  assert.equal(calls, 4);
  while (releases.length) {releases.shift()(); await pause();}
  const result = await pending;
  assert.equal(peak, 4); assert.equal(calls, 11);
  assert.equal(result.completed, 11);
  assert.equal(result.entries.filter(entry => entry.status === 'failed').length, 1);
  assert.equal(result.entries.filter(entry => entry.status === 'success').length, 10);
});

test('file execution preserves independent budgets and divides only the output budget among READY instances', async () => {
  const seen = [];
  const options = {timeout_ms: 250, instruction_limit: 12345, memory_limit_bytes: 8388608, max_output_bytes: 524288, echo_print: false};
  const result = await runExecBatch([ready('a'), ready('b'), ready('c'), {name: 'closed', state: 'CLOSED'}], {
    path: '/exec-file', payload: {filename: 'tools/check.ws'}, options,
    send: async (path, request) => {seen.push({path, request}); return done();}
  });
  assert.equal(result.max_output_bytes, Math.floor(BATCH_OUTPUT_BYTES / 3));
  assert.ok(seen.every(({path, request}) => path === '/exec-file' && request.body.filename === 'tools/check.ws'));
  for (const {request} of seen) assert.deepEqual(request.body.options, {...options, max_output_bytes: 349525});
  assert.equal(options.max_output_bytes, 524288);
});

test('batch retains at most one MiB of output, return values and error text, preserving UTF-8 boundaries', async () => {
  const result = await runExecBatch([ready('a'), ready('b'), ready('c')], {send: async () => done({output: '中文'.repeat(100000), values: ['return'.repeat(100000)]})});
  const retained = result.entries.reduce((sum, entry) => sum + textBytes(entry.result.output) + textBytes(entry.result.error) + entry.result.values.reduce((n, value) => n + textBytes(value), 0), 0);
  assert.ok(retained <= BATCH_OUTPUT_BYTES);
  assert.equal(retained, result.retained_text_bytes);
  assert.ok(result.entries.some(entry => entry.result.truncated));
  assert.ok(!JSON.stringify(result.entries).includes('\ufffd'));
});

test('individual HTTP error messages are bounded even with spare batch capacity', async () => {
  const result = await runExecBatch([ready('a')], {send: async () => {throw new Error('大'.repeat(100000));}});
  assert.equal(result.entries[0].status, 'failed');
  assert.ok(textBytes(result.entries[0].reason) <= 2048);
  assert.equal(result.entries[0].truncated, true);
});

test('stopping scheduling skips unstarted instances and marks in-flight executions unknown without retries', async () => {
  const controller = new AbortController(); let calls = 0, progress;
  const pending = runExecBatch(Array.from({length: 9}, (_, i) => ready(`worker#${i + 1}`)), {
    signal: controller.signal, onProgress: value => {progress = value;},
    send: (_path, {signal}) => new Promise((_resolve, reject) => {
      calls++; signal.addEventListener('abort', () => {const error = new Error('abort'); error.name = 'AbortError'; reject(error);}, {once: true});
    })
  });
  assert.equal(calls, 4);
  controller.abort();
  assert.equal(progress.cancelled, true);
  assert.equal(progress.entries.filter(entry => entry.status === 'unknown').length, 4);
  assert.equal(progress.entries.filter(entry => entry.status === 'skipped').length, 5);
  const result = await pending;
  assert.equal(calls, 4); assert.equal(result.completed, 9);
  assert.ok(result.entries.filter(entry => entry.status === 'unknown').every(entry => /副作用不会撤销/.test(entry.reason)));
});

test('a pre-cancelled batch and non-READY snapshots never send any request', async () => {
  let calls = 0; const controller = new AbortController(); controller.abort();
  const result = await runExecBatch([ready('a')], {signal: controller.signal, send: async () => {calls++;}});
  assert.equal(calls, 0); assert.equal(result.entries[0].status, 'skipped');
  const notReady = await runExecBatch([{name: 'a', state: 'FAILED'}, {name: 'b', state: 'QUIESCING'}], {send: async () => {calls++;}});
  assert.equal(calls, 0); assert.equal(notReady.completed, 2); assert.equal(notReady.ready, 0);
});

test('generation changes and non-ready backend rejections are skipped; script failures remain failed', async () => {
  const result = await runExecBatch([ready('changed'), ready('gone'), ready('stopping'), ready('script'), ready('works')], {send: async (_path, {body}) => {
    if (body.instance === 'script') return done({ok: false, error: 'script failed after a state change'});
    const code = {changed: 'ADMIN_INSTANCE_CHANGED', gone: 'NO_INSTANCE', stopping: 'MODULE_NOT_READY'}[body.instance];
    if (code) {const error = new Error(code); error.code = code; throw error;}
    return done();
  }});
  assert.deepEqual(result.entries.map(entry => entry.status), ['skipped', 'skipped', 'skipped', 'failed', 'success']);
});

test('transport errors remain uncertain and are never automatically retried', async () => {
  let calls = 0;
  const result = await runExecBatch([ready('a'), ready('b')], {send: async () => {
    calls++; const error = new Error('connection lost; side effects may continue'); error.uncertain = true; throw error;
  }});
  assert.equal(calls, 2);
  assert.ok(result.entries.every(entry => entry.status === 'unknown'));
});

test('global authentication or connection failure stops the queue while in-flight work remains uncertain', async () => {
  for (const status of [401, 403, null]) {
    let calls = 0;
    const result = await runExecBatch(Array.from({length: 12}, (_, i) => ready(`worker#${i + 1}`)), {
      send: async (_path, {signal}) => {
        calls++;
        if (calls === 1) {const error = new Error('global failure'); error.status = status; error.uncertain = !status; throw error;}
        return new Promise((_resolve, reject) => signal.addEventListener('abort', () => {
          const error = new Error('aborted waiting'); error.name = 'AbortError'; reject(error);
        }, {once: true}));
      }
    });
    assert.equal(calls, 4);
    assert.equal(result.cancelled, true);
    assert.equal(result.entries.filter(entry => entry.status === 'skipped').length, 8);
    assert.equal(result.entries.filter(entry => entry.status === 'unknown').length, status ? 3 : 4);
    assert.ok(result.entries.filter(entry => entry.status === 'unknown').every(entry => entry.uncertain));
  }
});

test('failed script responses keep their side-effect boundary explicit and do not cancel the batch', async () => {
  const result = await runExecBatch([ready('bad'), ready('good')], {
    send: async (_path, {body}) => done({ok: body.instance !== 'bad', error: body.instance === 'bad' ? 'failed after write' : ''})
  });
  assert.equal(result.cancelled, false);
  assert.equal(result.entries[0].status, 'failed');
  assert.equal(result.entries[0].may_have_side_effects, true);
  assert.equal(result.entries[1].status, 'success');
});
