/** Bounded, explicitly dismissed errors. A state refresh never owns this queue. */
export const ERROR_QUEUE_LIMIT = 32;
const bounded = (value, limit) => String(value ?? '').slice(0, limit);
export const emptyErrors = () => ({items: [], overflow: 0, nextId: 1});

export function errorDetails(problem, {operation = '请求', source = 'operation', target = ''} = {}) {
  const rawCode = problem?.code || (problem instanceof SyntaxError ? 'INVALID_JSON' : 'BROWSER_ERROR');
  return {
    operation: bounded(operation, 100), target: bounded(target, 127), source,
    code: /^[A-Z][A-Z0-9_]{0,63}$/.test(rawCode) ? rawCode : 'UNKNOWN_ERROR',
    message: bounded(problem?.message || '请求未完成，请检查当前状态。', 4096),
    status: Number.isInteger(problem?.status) ? problem.status : undefined,
    uncertain: !!problem?.uncertain, may_have_side_effects: !!problem?.may_have_side_effects
  };
}

export function errorFingerprint(error) {
  return JSON.stringify([error.operation, error.target, error.code, error.message, error.uncertain]);
}

export function enqueueError(state, error, repeatedPoll = false) {
  const fingerprint = errorFingerprint(error);
  if (error.source === 'poll') {
    const existing = state.items.findIndex(item => item.fingerprint === fingerprint);
    if (existing >= 0) return {...state, items: state.items.map((item, index) => index === existing ?
      {...item, count: Math.min(Number.MAX_SAFE_INTEGER, item.count + 1)} : item)};
    // Dismissing an ongoing polling error suppresses it until a successful read.
    if (repeatedPoll) return state;
  }
  if (state.items.length >= ERROR_QUEUE_LIMIT) return {...state, overflow: Math.min(Number.MAX_SAFE_INTEGER, state.overflow + 1)};
  return {...state, nextId: state.nextId + 1,
    items: [...state.items, {...error, fingerprint, count: 1, id: state.nextId}]};
}

export function dismissError(state) {
  return state.items.length ? {...state, items: state.items.slice(1)} : {...state, overflow: 0};
}

/** Keep browser diagnostics useful without logging credentials, scripts, bodies or messages. */
export function logBrowserError(error, logger = console) {
  try {
    logger.error('WS Web Debug request failed', {
      operation: error.operation.split(' · ')[0], code: error.code,
      status: error.status, uncertain: error.uncertain, source: error.source
    });
  } catch {
    // A browser console failure must not prevent retaining the original error.
  }
}
