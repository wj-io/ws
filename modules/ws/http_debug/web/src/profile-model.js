/** Build a bounded tree from exported WS instruction samples, never CPU time. */
export function flameTree(profile) {
  const source = profile?.speedscope;
  const frames = Array.isArray(source?.shared?.frames) ? source.shared.frames.slice(0, 512) : [];
  const samples = Array.isArray(source?.profiles?.[0]?.samples) ? source.profiles[0].samples.slice(0, 128) : [];
  const root = {key: 'root', name: '全部样本', count: 0, children: new Map()};
  for (const stack of samples) {
    if (!Array.isArray(stack) || !stack.length) continue;
    let node = root; node.count++;
    for (const id of stack.slice(0, 128)) {
      const frame = Number.isInteger(id) && id >= 0 ? frames[id] : null;
      const key = frame ? id : 'unknown';
      if (!node.children.has(key)) node.children.set(key, {key: `${node.key}/${key}`, name: frame?.name || '[unknown]', file: frame?.file || '[unknown]', line: frame?.line || 0, count: 0, children: new Map()});
      node = node.children.get(key); node.count++;
    }
  }
  return root;
}

/** Lay out aggregated stacks; recursion and identical names keep frame identity. */
export function flameLayout(root) {
  const rectangles = [];
  function walk(node, x, width, depth) {
    rectangles.push({...node, x, width, depth});
    let offset = x;
    for (const child of [...node.children.values()].sort((a, b) => b.count - a.count || a.key.localeCompare(b.key))) {
      const size = width * child.count / node.count;
      walk(child, offset, size, depth + 1); offset += size;
    }
  }
  if (root.count) walk(root, 0, 1000, 0);
  return rectangles;
}

/** Function counters are hook observations, never inferred from sample weights. */
export function functionRows(profile, sort = 'cpu') {
  if (!profile?.function_metrics_available || !Array.isArray(profile.frames)) return [];
  const rows = profile.frames.slice(0, 512).map((frame, id) => ({...frame, id})).filter(frame => frame.calls > 0);
  const value = row => sort === 'calls' ? row.entered_calls : sort === 'elapsed' ? row.observed_elapsed_ns :
    profile.thread_cpu_available ? row.observed_self_cpu_ns : row.entered_calls;
  return rows.sort((a, b) => (value(b) || 0) - (value(a) || 0) || a.id - b.id);
}

/** Missing clocks/metrics remain unavailable; durations are in nanoseconds. */
export function milliseconds(value) {
  return Number.isFinite(value) && value >= 0 ? `${(value / 1e6).toLocaleString('zh-CN', {maximumFractionDigits: 3})} ms` : '未采集';
}
