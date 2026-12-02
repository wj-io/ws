import React, {useEffect, useMemo, useRef, useState} from 'react';
import {visiblePoll} from './model.js';
import {flameLayout, flameTree, functionRows, milliseconds} from './profile-model.js';

export function FlameGraph({profile}) {
  const tree = useMemo(() => flameTree(profile), [profile]);
  const [zoom, setZoom] = useState(null), [detail, setDetail] = useState(null);
  useEffect(() => {setZoom(null); setDetail(null);}, [profile]);
  const nodes = flameLayout(zoom || tree);
  if (!tree.count) return <p className="empty">本次未取得 WS/Lua 栈样本；目标可能在等待或执行原生 C 调用，不能据此认为 CPU 为 0。</p>;
  const height = (Math.max(...nodes.map(node => node.depth)) + 1) * 26;
  const describe = node => `${node.name} · ${node.file || '全部调用栈'}:${node.line || 0} · ${node.count} 个样本 · ${(node.count / tree.count * 100).toFixed(1)}%`;
  return <><div className="profile-toolbar"><button className="button" disabled={!zoom} onClick={() => {setZoom(null);setDetail(null);}}>返回全部调用栈</button><span>宽度＝已导出指令样本占比 · 点击函数放大</span></div>
    <div className="flame-scroll"><svg className="flame-graph" viewBox={`0 0 1000 ${height}`} role="img" aria-label="WS / Lua 指令样本火焰图">
      {nodes.map(node => <g key={node.key} role="button" tabIndex="0" aria-label={describe(node)} onFocus={() => setDetail(node)} onMouseEnter={() => setDetail(node)} onClick={() => {setZoom(node);setDetail(node);}} onKeyDown={event => {if (event.key === 'Enter' || event.key === ' ') {event.preventDefault();setZoom(node);setDetail(node);}}}>
        <title>{describe(node)}</title><rect x={node.x} y={height - (node.depth + 1) * 26} width={Math.max(0, node.width - 1)} height="24" rx="2" fill={`hsl(${18 + node.depth * 9 % 40} 85% ${73 - node.depth % 4 * 5}%)`}/>
        {node.width > 45 && <text x={node.x + 5} y={height - node.depth * 26 - 10} fontSize="11" fill="#442a1b" pointerEvents="none">{node.name.slice(0, Math.max(2, Math.floor(node.width / 7) - 1))}</text>}
      </g>)}
    </svg></div><p className="profile-detail">{detail ? describe(detail) : '悬停或用 Tab 选择函数，查看名称、来源、行号和样本数。未知行号为 0。'}</p></>;
}

export function FunctionMetrics({profile}) {
  const [sort, setSort] = useState('cpu');
  useEffect(() => {if (!profile.thread_cpu_available) setSort('calls');}, [profile]);
  const rows = useMemo(() => functionRows(profile, sort), [profile, sort]);
  const cpu = profile.thread_cpu_available;
  const averageCpu = cpu && profile.duration_ns > 0 && Number.isFinite(profile.selected_cpu_ns) ?
    `${(profile.selected_cpu_ns / profile.duration_ns * 100).toFixed(2)}%` : '未采集';
  const cpuTime = value => milliseconds(cpu ? value : null);
  return <section className="profile-functions"><div className="panel-header"><div><h2>CPU / 函数调用统计</h2><p>CPU 使用线程时钟测量，包含采集开销；只归属目标 VM 的运行段，不包含后台原生线程。</p></div>
    <label className="field"><span>排序</span><select aria-label="函数统计排序" disabled={!profile.function_metrics_available} value={sort} onChange={event => setSort(event.target.value)}><option value="cpu" disabled={!cpu}>自身 CPU 时间{!cpu ? '（时钟不可用）' : ''}</option><option value="calls">调用进入次数</option><option value="elapsed">经过时间</option></select></label></div>
    <div className="profile-metrics"><div><span>采集窗口</span><strong>{milliseconds(profile.duration_ns)}</strong></div><div><span>VM CPU 时间</span><strong>{cpuTime(profile.selected_cpu_ns)}</strong></div><div><span>窗口平均 CPU（单核）</span><strong>{averageCpu}</strong></div><div><span>VM 运行段经过时间</span><strong>{milliseconds(profile.selected_running_ns)}</strong></div></div>
    {!profile.function_metrics_available ? <p className="profile-note">本次未采集函数调用与计时；下次可勾选“CPU 时间与调用次数”。函数计数不能从栈样本数推算。</p> : <>
      <p className="profile-note">调用进入仅统计实际观察到的调用事件；完整返回不含跨窗口边界、异常缺口及尾调用替换。CPU/经过时间包含边界内已观察片段；平均/最大单次耗时仅使用完整返回。经过时间包含子调用、挂起及同步阻塞，不能直接当作 IO 时间。含子调用仅指同协程同步调用；跨协程分别归属，含子调用时间不能相加作为总 CPU。</p>
      <div className="table-wrap"><table><thead><tr><th>函数 / 来源</th><th>调用进入</th><th>完整返回</th><th>不完整 / 尾调用</th><th>自身 CPU</th><th>含子调用 CPU</th><th>自身 CPU 份额</th><th>经过时间（含子调用/等待）</th><th>自身运行时间</th><th>平均单次（完整）</th><th>最大单次（完整）</th></tr></thead><tbody>
        {rows.map(frame => <tr key={frame.id}><td><strong>{frame.name}</strong><small className="definition">{frame.file}:{frame.line || 0}</small></td><td>{frame.entered_calls ?? '未采集'}</td><td>{frame.completed}</td><td>{frame.incomplete} / {frame.tail_replaced}</td><td>{cpuTime(frame.observed_self_cpu_ns)}</td><td>{cpuTime(frame.observed_cpu_ns)}</td><td>{cpu && profile.selected_cpu_ns > 0 && Number.isFinite(frame.observed_self_cpu_ns) ? `${(frame.observed_self_cpu_ns / profile.selected_cpu_ns * 100).toFixed(2)}%` : '未采集'}</td><td>{milliseconds(frame.observed_elapsed_ns)}</td><td>{milliseconds(frame.observed_self_ns)}</td><td>{milliseconds(frame.completed > 0 ? frame.elapsed_ns / frame.completed : null)}</td><td>{milliseconds(frame.completed > 0 ? frame.max_ns : null)}</td></tr>)}
      </tbody></table>{!rows.length && <p className="empty">本次没有观察到函数调用；不能据此认为 CPU 为 0。</p>}</div>
    </>}
  </section>;
}

export function ProfilePage({state, target, setTarget, api, reportError}) {
  const [duration, setDuration] = useState('3'), [session, setSession] = useState(null), [result, setResult] = useState(null), [busy, setBusy] = useState(false);
  const [functionMetrics, setFunctionMetrics] = useState(true);
  const mounted = useRef(false), reading = useRef(false), resultId = useRef(null), mutating = useRef(false), revision = useRef(0);
  const enabled = !!state?.capabilities?.profiling?.supported;
  const metricsSupported = !!state?.capabilities?.profiling?.function_metrics;
  const modules = state?.modules || [], current = modules.find(info => info.name === target);
  const selected = current || modules.find(info => info.state === 'READY');
  const collecting = session?.state === 'collecting';
  const shown = session?.state === 'idle' && result ? result : session;
  const shownResult = result?.id === shown?.id ? result : null;
  async function refresh() {
    if (reading.current || mutating.current) return;
    reading.current = true;
    const version = revision.current;
    try {
      const latest = await api('/profile');
      if (!mounted.current || version !== revision.current) return;
      setSession(latest);
      if (['complete', 'failed'].includes(latest.state) && resultId.current !== latest.id) {
        const finished = await api('/profile', {body: {op: 'result', id: latest.id}});
        if (!mounted.current || version !== revision.current) return;
        resultId.current = latest.id; setResult(finished);
      }
    } catch (problem) {if (mounted.current) reportError(problem, {operation: '读取性能采集', source: 'poll'});}
    finally {reading.current = false;}
  }
  useEffect(() => {
    mounted.current = true;
    if (!enabled) return () => {mounted.current = false;};
    const stop = visiblePoll(refresh, 500);
    return () => {mounted.current = false;stop();};
  }, [api, enabled]);
  async function start(event) {
    event.preventDefault();
    if (mutating.current || !selected) return;
    const milliseconds = Number(duration) * 1000;
    if (!Number.isInteger(milliseconds) || milliseconds < 100 || milliseconds > 1000000) {
      reportError({code: 'PROFILE_DURATION', message: '采集时长须为 0.1 到 1000 秒。'}, {operation: '开始性能采集', target: selected.name});return;
    }
    const snapshot = {instance: selected.name, expected_incarnation: selected.incarnation, duration_ms: milliseconds, function_metrics: metricsSupported && functionMetrics};
    mutating.current = true;++revision.current;setBusy(true);
    try {
      const accepted = await api('/profile', {body: {op: 'start', ...snapshot}});
      if (mounted.current) {setSession(accepted);setResult(null);resultId.current = null;}
    } catch (problem) {reportError(problem, {operation: '开始性能采集', target: snapshot.instance});}
    finally {mutating.current = false;if (mounted.current) {setBusy(false);refresh();}}
  }
  async function stop() {
    if (mutating.current || !session?.id) return;
    const id = session.id;mutating.current = true;++revision.current;setBusy(true);
    try {const stopped = await api('/profile', {body: {op: 'stop', id}});if (mounted.current) setSession(stopped);}
    catch (problem) {reportError(problem, {operation: '停止性能采集', target: session.instance});}
    finally {mutating.current = false;if (mounted.current) {setBusy(false);refresh();}}
  }
  function download(full = true) {
    try {
      const blob = new Blob([JSON.stringify(full ? result.profile : result.profile.speedscope)], {type: 'application/json'}), url = URL.createObjectURL(blob);
      const link = document.createElement('a');link.href = url;link.download = `ws-profile-${result.id}${full ? '' : '.speedscope'}.json`;link.click();setTimeout(() => URL.revokeObjectURL(url), 0);
    } catch {reportError({code: 'DOWNLOAD_UNAVAILABLE', message: '浏览器无法导出采集结果。'}, {operation: '导出火焰图'});}
  }
  return <><div className="page-title"><div><div className="eyebrow">WORKSPACE / PROFILING</div><h1>性能采集 / 火焰图</h1><p>采集默认关闭，仅在设定时长内运行，到时自动停止并释放资源。</p></div></div>
    {!enabled ? <section className="panel empty">当前运行时尚不支持 Web 栈采样，需要升级内核并重启服务。</section> : <>
      <section className="panel"><div className="panel-header"><h2>有时限的实例采集</h2><span>{collecting ? `采集中 · 剩余 ${(session.remaining_ms / 1000).toFixed(1)} 秒` : '未在采集'}</span></div>
        <form className="form-stack" onSubmit={start}><div className="form-grid">
          <label className="field"><span>目标实例</span><select aria-label="采集目标实例" value={selected?.name || ''} disabled={busy || collecting} onChange={event => setTarget(event.target.value)}>{modules.map(info => <option key={info.name} value={info.name} disabled={info.state !== 'READY'}>{info.name} · VM #{info.incarnation} · {info.state}</option>)}</select></label>
          <label className="field"><span>采集时长（秒）</span><input aria-label="采集时长（秒）" type="number" min="0.1" max="1000" step="0.1" required value={duration} disabled={busy || collecting} onChange={event => setDuration(event.target.value)}/><small>0.1–1000 秒，默认 3 秒；不支持无限采集。</small></label></div>
          <label className="profile-metrics-option"><input aria-label="CPU 时间与调用次数" type="checkbox" checked={metricsSupported && functionMetrics} disabled={busy || collecting || !metricsSupported} onChange={event => setFunctionMetrics(event.target.checked)}/>CPU 时间与调用次数（函数计时开销较高，仅在采集期间开启）</label>
          {!metricsSupported && <p>当前运行时仅支持指令采样；升级内核后可采集函数 CPU 与调用次数。</p>}
          <div className="actions"><button className="button primary" disabled={busy || collecting || selected?.state !== 'READY'}>开始采集</button><button type="button" className="button" disabled={busy || !collecting} onClick={stop}>提前停止</button><button type="button" className="button" disabled={busy} onClick={refresh}>刷新采集状态</button></div>
          <p>采集与 CPU / 内存统计独立。全进程最多一个会话；目标换代或停止会结束本次采集。关闭、隐藏页面或断线仍会按时结束，长时间不返回的 C 调用可能延迟停止。</p>
        </form>
      </section>
      {shown && shown.state !== 'idle' && <section className="panel"><div className="panel-header"><div><h2>会话 #{shown.id} · {shown.instance}</h2><p>绑定 VM #{shown.incarnation} · {shown.stop_reason || '等待采集结束'} · 结果保留 60 秒</p></div><div className="actions"><button className="button" disabled={!shownResult?.profile} onClick={() => download()}>导出完整采集 JSON</button><button className="button" disabled={!shownResult?.profile?.speedscope} onClick={() => download(false)}>导出 speedscope JSON</button></div></div>
        {shownResult?.profile ? <><p className="profile-note">{shownResult.profile.status === 'PARTIAL' ? 'PARTIAL：包含边界未完成调用、丢样或截断，请结合完整返回和不完整计数分析。' : '采集结果'} 已观察 {shownResult.profile.observed_samples} 个指令栈样本，图中展示有界导出的 {shownResult.profile.speedscope?.profiles?.[0]?.samples?.length || 0} 个样本。宽度不是 CPU 百分比，原生 C 内部耗时不在图中细分。</p><FlameGraph profile={shownResult.profile}/><FunctionMetrics profile={shownResult.profile}/></> : <p className="empty">{collecting ? '采集中，结束后显示火焰图。' : '本次没有可用的栈样本结果。'}</p>}
      </section>}
    </>}
  </>;
}
