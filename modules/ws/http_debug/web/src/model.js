/** Format an available byte metric without turning absent samples into zero. */
export function bytes(value) {
  if (!Number.isFinite(value)) return '未采集';
  const units = ['B', 'KiB', 'MiB', 'GiB'];
  let unit = 0;
  while (Math.abs(value) >= 1024 && unit < units.length - 1) { value /= 1024; unit++; }
  return `${value.toLocaleString('zh-CN', {maximumFractionDigits: unit ? 1 : 0})} ${units[unit]}`;
}

/** Build bounded histories. Incarnation and stats generation are part of sample identity. */
export function sampleState(previous, state, at = Date.now()) {
  const generation = state.stats?.generation;
  if (!state.stats?.enabled) return {generation, histories: {}, baselines: {}};
  const histories = {}, baselines = {};
  const sameGeneration = previous?.generation === generation;
  for (const info of state.modules || []) {
    if (!info.stats_enabled || info.stats_generation !== generation) continue;
    const identity = `${info.name}:${info.incarnation}`;
    const before = sameGeneration ? previous.baselines[identity] : null;
    let cpu = null;
    if (info.cpu_available && before?.cpu_available &&
        Number.isFinite(info.task_cpu_ns) && Number.isFinite(info.sampled_at_ns)) {
      const elapsed = info.sampled_at_ns - before.sampled_at_ns;
      const used = info.task_cpu_ns - before.task_cpu_ns;
      if (elapsed > 0 && used >= 0) cpu = used / elapsed * 100;
    }
    const sample = {at, cpu, memory: Number.isFinite(info.lua_heap_bytes) ? info.lua_heap_bytes : null};
    histories[identity] = [...(sameGeneration ? previous.histories[identity] || [] : []), sample].slice(-120);
    baselines[identity] = info;
  }
  return {generation, histories, baselines};
}

/** Return module metric samples for its exact current VM. */
export function moduleHistory(history, info) {
  return info ? history?.histories[`${info.name}:${info.incarnation}`] || [] : [];
}

/** Match asynchronous restart preconditions and protect this console instance. */
export function lifecycleControls(info, server = {}) {
  const protectedInstance = info?.name === 'ws.http_debug' || info?.name === server.debug_module_name || info?.name === server.module_name;
  const stopped = info?.state === 'CLOSED' || info?.state === 'FAILED';
  const pending = !!info?.restart_pending;
  const shuttingDown = !!info?.shutdown_pending;
  return {
    start: !!info && !protectedInstance && !pending && !shuttingDown && info.number === 0 && stopped,
    restart: !!info && !protectedInstance && !pending && !shuttingDown && ['READY', 'STARTING', 'QUIESCING', 'CLOSED', 'FAILED'].includes(info.state),
    stop: !!info && !protectedInstance && (pending || ['LOADING', 'STARTING', 'READY'].includes(info.state)),
    hint: protectedInstance ? '当前控制台不能从自己的页面停止或重启。' : shuttingDown ?
      '正在等待 shutdown 关闭回调；失败或超时后将强制关闭旧 VM。重启时，新 init 只在旧实例退出后执行。' : pending ?
      '重启准备或切换中；准备期间旧 READY 实例继续服务。停止可取消尚未提交的准备，并停止实例。' :
      '重启保留实例编号及原启动参数，按可信配置加载新代码并重新初始化；旧 VM 的状态不会保留。'
  };
}

export function unwrapLog(response) {
  return response?.ok === true && Object.hasOwn(response, 'result') ? response.result : response;
}

export const ALL_MODULES = '*';
export const BATCH_OUTPUT_BYTES = 1048576;

/** Execute an immutable instance snapshot once each, without retargeting recreated VMs. */
export async function runExecBatch(snapshot, {path = '/exec', payload = {}, options = {}, send, signal, onProgress = () => {}}) {
  const externalSignal = signal, controller = new AbortController();
  const cancel = () => controller.abort();
  externalSignal?.addEventListener('abort', cancel, {once: true});
  if (externalSignal?.aborted) controller.abort();
  signal = controller.signal;
  const entries = snapshot.map(info => ({name: info.name, incarnation: info.incarnation,
    state: info.state, status: info.state === 'READY' ? 'queued' : 'skipped',
    ...(info.state === 'READY' ? {} : {reason: `快照状态为 ${info.state}，未执行`})}));
  const readyCount = entries.filter(entry => entry.status === 'queued').length;
  const perInstanceBytes = Math.min(options.max_output_bytes || 65536, Math.max(1024, Math.floor(BATCH_OUTPUT_BYTES / Math.max(1, readyCount))));
  const encoder = new TextEncoder(); const decoder = new TextDecoder();
  let remaining = BATCH_OUTPUT_BYTES, cursor = 0, stopReason = '';
  function bounded(value, limit = remaining) {
    const encoded = encoder.encode(String(value ?? ''));
    const allowance = Math.min(remaining, limit);
    let size = Math.min(encoded.length, allowance);
    // Truncate only at a UTF-8 character boundary, without adding unbudgeted text.
    if (size < encoded.length) while (size > 0 && (encoded[size] & 0xc0) === 0x80) size--;
    remaining -= size;
    return {text: decoder.decode(encoded.subarray(0, size)), truncated: size < encoded.length};
  }
  function publish() {
    const result = {entries: entries.map(entry => ({...entry})), total: entries.length,
      ready: readyCount, completed: entries.filter(entry => !['queued', 'running'].includes(entry.status)).length,
      running: entries.filter(entry => entry.status === 'running').length,
      cancelled: signal.aborted, stop_reason: stopReason, max_output_bytes: perInstanceBytes, retained_text_bytes: BATCH_OUTPUT_BYTES - remaining};
    onProgress(result);
    return result;
  }
  function stop() {
    for (const entry of entries) {
      if (entry.status === 'queued') { entry.status = 'skipped'; entry.reason = '已停止调度，未开始执行'; }
      else if (entry.status === 'running') { entry.status = 'unknown'; entry.uncertain = true; entry.reason = '已停止等待，执行结果未知；已有副作用不会撤销'; }
    }
    publish();
  }
  signal?.addEventListener('abort', stop, {once: true});
  if (signal?.aborted) stop(); else publish();
  async function worker() {
    while (!signal?.aborted && cursor < entries.length) {
      const entry = entries[cursor++];
      if (entry.status !== 'queued') continue;
      entry.status = 'running'; publish();
      try {
        const value = await send(path, {body: {...payload, instance: entry.name,
          expected_incarnation: entry.incarnation, options: {...options, max_output_bytes: perInstanceBytes}},
          timeout: Math.max(15000, (options.timeout_ms || 1000) + 5000), signal});
        if (entry.status !== 'running') continue;
        const output = bounded(value.output);
        const error = bounded(value.error, 2048);
        const returned = Array.isArray(value.values) ? value.values : [];
        let truncated = output.truncated || error.truncated || !!value.truncated || returned.length > 64;
        const values = [];
        for (const item of returned.slice(0, 64)) {
          const retained = bounded(item); truncated ||= retained.truncated;
          if (retained.text) values.push(retained.text);
          if (remaining === 0) break;
        }
        entry.status = value.ok ? 'success' : 'failed';
        entry.uncertain = false; entry.may_have_side_effects = true;
        entry.result = {ok: !!value.ok, output: output.text, values, error: error.text,
          incarnation: value.incarnation, truncated};
      } catch (problem) {
        if (entry.status !== 'running') continue;
        entry.code = problem.code;
        entry.http_status = problem.status;
        entry.status = problem.uncertain || problem.name === 'AbortError' || (!problem.status && problem instanceof TypeError) ? 'unknown' :
          ['ADMIN_INSTANCE_CHANGED', 'NO_INSTANCE', 'MODULE_NOT_READY'].includes(problem.code) ? 'skipped' : 'failed';
        entry.uncertain = entry.status === 'unknown';
        const error = bounded(problem.message || '执行请求失败', 2048);
        entry.reason = error.text; entry.truncated = error.truncated;
        if (problem.status === 401 || problem.status === 403 ||
            (!problem.status && (problem.uncertain || problem.name === 'AbortError' || problem instanceof TypeError))) {
          stopReason = problem.status === 401 || problem.status === 403 ? '认证或访问权限失效，已停止后续调度。' : '与后台的连接中断，已停止后续调度。';
          controller.abort();
        }
      }
      publish();
    }
  }
  try { await Promise.all(Array.from({length: Math.min(4, readyCount)}, () => worker())); }
  finally { signal.removeEventListener('abort', stop); externalSignal?.removeEventListener('abort', cancel); }
  return publish();
}

/** Fetch exactly once: mutations may continue after a transport timeout. */
export async function request(path, {token = '', body, timeout = 15000, fetchImpl = fetch, signal} = {}) {
  const controller = new AbortController();
  const abort = () => controller.abort();
  signal?.addEventListener('abort', abort, {once: true});
  if (signal?.aborted) controller.abort();
  const timer = setTimeout(abort, timeout);
  const mutation = body !== undefined;
  try {
    const headers = {'X-WS-Debug-Request': '1'};
    if (token) headers.Authorization = `Bearer ${token}`;
    if (mutation) headers['Content-Type'] = 'application/json';
    const response = await fetchImpl(`/api/v1${path}`, {
      method: mutation ? 'POST' : 'GET', headers,
      ...(mutation ? {body: JSON.stringify(body)} : {}),
      credentials: 'same-origin', cache: 'no-store', redirect: 'error', signal: controller.signal
    });
    let data;
    try {
      data = await response.json();
      if (!data || typeof data !== 'object' || Array.isArray(data) || typeof data.ok !== 'boolean') throw new Error('invalid envelope');
    } catch {
      const error = new Error(`服务器未返回有效 JSON（HTTP ${response.status}）${mutation ? '；操作可能已执行，请刷新状态后再决定是否重试。' : ''}`);
      error.code = 'INVALID_RESPONSE'; error.status = response.status;
      error.uncertain = mutation;
      throw error;
    }
    if (!response.ok || data.ok !== true) {
      const message = data.error?.message || `HTTP ${response.status}`;
      const error = new Error(message + (data.error?.uncertain ? '；操作可能仍在执行，请刷新状态后再决定是否重试。' : ''));
      error.code = data.error?.code; error.status = response.status; error.uncertain = !!data.error?.uncertain;
      throw error;
    }
    return data.data;
  } catch (error) {
    if (error.name === 'AbortError' || (!error.status && error instanceof TypeError)) {
      const failure = new Error(mutation ? '连接中断或等待超时，操作可能仍在执行。请刷新状态后再决定是否重试。' : '无法读取调试后台响应，请检查当前地址和服务状态。');
      failure.code = error.name === 'AbortError' ? 'REQUEST_WAIT_ENDED' : 'NETWORK_UNAVAILABLE';
      failure.uncertain = mutation;
      throw failure;
    }
    throw error;
  } finally { clearTimeout(timer); signal?.removeEventListener('abort', abort); }
}

/** Start visible-only polling without overlapping requests or automatic mutation retries. */
export function visiblePoll(callback, interval, documentRef = document, timers = globalThis) {
  let stopped = false, running = false;
  async function poll() {
    if (stopped || running || documentRef.visibilityState === 'hidden') return;
    running = true;
    try { await callback(); } finally { running = false; }
  }
  const onVisible = () => { if (documentRef.visibilityState !== 'hidden') void poll(); };
  const id = timers.setInterval(poll, interval);
  documentRef.addEventListener('visibilitychange', onVisible);
  void poll();
  return () => { stopped = true; timers.clearInterval(id); documentRef.removeEventListener('visibilitychange', onVisible); };
}
