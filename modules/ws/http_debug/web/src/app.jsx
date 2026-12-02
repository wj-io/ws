import React, {useCallback, useEffect, useRef, useState} from 'react';
import {createRoot} from 'react-dom/client';
import {ALL_MODULES, bytes, lifecycleControls, moduleHistory, request, runExecBatch, sampleState, unwrapLog, visiblePoll} from './model.js';
import {dismissError, emptyErrors, enqueueError, errorDetails, errorFingerprint, logBrowserError} from './errors.js';
import {ErrorDialog} from './error-dialog.jsx';
import './style.css';
import {ToolsPage} from './tools-page.jsx';
import {ProfilePage} from './profile-page.jsx';

const pages = [
  ['modules', 'grid', 'Module 总览', '实例、资源与生命周期'],
  ['profiling', 'pulse', '性能采集', '限时采样与函数火焰图'],
  ['tools', 'layers', '业务工具', '业务命令与专属调试页面'],
  ['scripts', 'code', 'WS 工作台', '在指定 VM 中执行代码'],
  ['logs', 'lines', '日志管理', '输出、等级与临时屏蔽'],
  ['capabilities', 'layers', '运行能力', '内核与热更新状态']
];
const pretty = value => JSON.stringify(value, null, 2);
const stateText = {CREATED: '待启动', LOADING: '加载中', STARTING: '启动中', READY: '运行中', QUIESCING: '停止中', CLOSED: '已停止', FAILED: '异常'};

function Icon({name, size = 18}) {
  const paths = {
    grid: <><rect x="3" y="3" width="7" height="7" rx="1.5"/><rect x="14" y="3" width="7" height="7" rx="1.5"/><rect x="3" y="14" width="7" height="7" rx="1.5"/><rect x="14" y="14" width="7" height="7" rx="1.5"/></>,
    code: <><path d="m8 6-6 6 6 6m8-12 6 6-6 6m-3-15-2 18"/></>,
    lines: <><path d="M8 6h13M8 12h13M8 18h13M3 6h.01M3 12h.01M3 18h.01"/></>,
    layers: <><path d="m12 3 10 6-10 6L2 9l10-6Zm-9 11 9 5 9-5M3 18l9 5 9-5"/></>,
    refresh: <><path d="M20 7V3m0 4h-4M4 17v4m0-4h4M20 7a9 9 0 0 0-15-2M4 17a9 9 0 0 0 15 2"/></>,
    search: <><circle cx="10.5" cy="10.5" r="6.5"/><path d="m16 16 5 5"/></>,
    play: <path d="m8 4 12 8-12 8V4Z"/>,
    arrow: <path d="m6 9 6 6 6-6"/>,
    download: <><path d="M12 3v12m-5-5 5 5 5-5M4 16v5h16v-5"/></>,
    plus: <path d="M12 4v16M4 12h16"/>,
    close: <path d="m5 5 14 14M5 19 19 5"/>,
    check: <path d="m4 12 5 5L20 6"/>,
    memory: <><rect x="5" y="5" width="14" height="14" rx="3"/><path d="M9 9h6v6H9zM9 2v3m6-3v3M9 19v3m6-3v3M2 9h3m-3 6h3m14-6h3m-3 6h3"/></>,
    pulse: <path d="M2 12h5l3-8 4 16 3-8h5"/>,
    copy: <><rect x="8" y="8" width="12" height="13" rx="2"/><path d="M16 8V3H3v13h5"/></>,
    lock: <><rect x="5" y="10" width="14" height="11" rx="2"/><path d="M8 10V6a4 4 0 0 1 8 0v4"/></>
  };
  return <svg width={size} height={size} viewBox="0 0 24 24" fill="none" stroke="currentColor" strokeWidth="1.6" strokeLinecap="round" strokeLinejoin="round" aria-hidden="true">{paths[name] || paths.grid}</svg>;
}
function Badge({state}) { return <span className={`badge state-${String(state).toLowerCase()}`}><i/>{stateText[state] || state}</span>; }
function Empty({children}) { return <div className="empty"><Icon name="layers" size={28}/><p>{children}</p></div>; }
function Field({label, hint, children, className = ''}) { return <label className={`field ${className}`}><span>{label}</span>{children}{hint && <small>{hint}</small>}</label>; }
function Button({icon, children, className = '', ...props}) { return <button className={`button ${className}`} {...props}>{icon && <Icon name={icon}/>}<span>{children}</span></button>; }
function JsonView({value}) { return <pre className="json-view">{pretty(value) ?? '暂无数据'}</pre>; }

function Chart({samples, field, title, unit, color, measured}) {
  const values = samples.map(item => item[field]);
  const available = values.filter(Number.isFinite);
  const max = Math.max(field === 'cpu' ? 100 : 1, ...available);
  const latest = values.at(-1);
  const points = values.map((value, index) => Number.isFinite(value) ? `${18 + index / Math.max(1, values.length - 1) * 564},${120 - value / max * 92}` : null);
  const segments = []; let segment = [];
  for (const point of points) { if (point) segment.push(point); else if (segment.length) { segments.push(segment); segment = []; } }
  if (segment.length) segments.push(segment);
  const formatted = value => field === 'memory' ? bytes(value) : Number.isFinite(value) ? `${value.toFixed(2)}%` : '未采集';
  return <div className="chart-card">
    <div className="chart-heading"><span>{title}</span><strong>{formatted(latest)}</strong></div>
    <svg viewBox="0 0 600 150" role="img" aria-label={`${title}，当前 ${formatted(latest)}，最近 ${samples.length} 个采样`}>
      {[28, 74, 120].map(y => <line key={y} x1="18" y1={y} x2="582" y2={y} stroke="#e8edf2" strokeDasharray="3 5"/>)}
      {segments.map((points, i) => <polyline key={i} points={points.join(' ')} fill="none" stroke={color} strokeWidth="2.5" strokeLinejoin="round"/>)}
      {points.at(-1) && <circle cx={points.at(-1).split(',')[0]} cy={points.at(-1).split(',')[1]} r="3.5" fill={color}/>}
      <text x="18" y="145" fill="#8995a5" fontSize="10">{available.length ? '最近 120 个采样以内' : measured ? '等待可用采样，CPU 至少需要两个采样点' : '点击「开启采集」显示 CPU / 内存曲线'}</text>
      <text x="582" y="145" fill="#8995a5" fontSize="10" textAnchor="end">{unit}</text>
    </svg>
  </div>;
}

function ModulePage({state, history, call, busy, setPage, setTarget, reportError}) {
  const [query, setQuery] = useState('');
  const [selected, setSelected] = useState('');
  const [showLoad, setShowLoad] = useState(false);
  const modules = state?.modules || [];
  const filtered = modules.filter(info => `${info.name} ${info.definition} ${info.state}`.toLowerCase().includes(query.toLowerCase()));
  const current = modules.find(info => info.name === selected) || filtered[0];
  const samples = moduleHistory(history, current);
  const lifecycle = lifecycleControls(current, state?.server);
  const running = modules.filter(info => info.state === 'READY').length;
  const measured = state?.stats?.enabled;
  const toggleStats = () => call('/stats', {enabled: !measured}, measured ? '采集已停止' : '采集已开启');
  const heapValues = modules.filter(info => info.stats_enabled && Number.isFinite(info.lua_heap_bytes));
  const heap = measured && heapValues.length ? heapValues.reduce((total, info) => total + info.lua_heap_bytes, 0) : null;
  return <>
    <div className="page-title"><div><div className="eyebrow">WORKSPACE / RUNTIME</div><h1>Module 总览</h1><p>掌握进程中的每个实例，保持服务从容运行。</p></div><Button icon="plus" className="primary" onClick={() => setShowLoad(true)} disabled={!!busy}>加载 Module</Button></div>
    <div className="summary-grid">
      <div className="summary-card"><span className="summary-icon blue"><Icon name="grid"/></span><span>全部实例</span><strong>{modules.length}<small>个 module</small></strong></div>
      <div className="summary-card"><span className="summary-icon green"><Icon name="pulse"/></span><span>运行中</span><strong>{running}<small>{modules.length - running} 个其他状态</small></strong></div>
      <div className="summary-card"><span className="summary-icon purple"><Icon name="memory"/></span><span>Lua 堆内存</span><strong className={!measured ? 'metric-muted' : ''}>{bytes(heap)}<small>所有实例合计</small></strong></div>
      <div className="summary-card stats-card"><div><span>CPU / 内存采集</span><strong>{measured ? '正在采集' : '尚未开启'}</strong></div><Button className={measured ? 'danger-quiet' : 'primary'} icon={measured ? 'close' : 'pulse'} disabled={!!busy || !state} onClick={toggleStats}>{measured ? '停止采集' : '开启采集'}</Button><small>控制当前进程所有 module · 默认关闭</small></div>
    </div>
    <div className={`collection-guide ${measured ? 'enabled' : ''}`}><Icon name="pulse"/><div><strong>{measured ? 'CPU / 内存正在采集' : 'CPU / 内存显示「未采集」？请先开启采集'}</strong><p>{measured ? '新开启或重建 VM 后会重新建立基线；CPU 至少需要两个有效采样。页面隐藏时暂停刷新。' : '采集默认关闭。开启后可查看各实例内存与 CPU 曲线，排查结束后可停止以减少开销。'}</p></div><Button disabled={!!busy || !state} onClick={toggleStats} className={measured ? '' : 'primary'}>{measured ? '停止采集' : '开启采集'}</Button></div>
    <section className="panel">
      <div className="panel-header"><div><h2>实例列表 <span className="count">{filtered.length}</span></h2><p>通过名称精确管理单例与多例实例</p></div><div className="search"><Icon name="search"/><input aria-label="搜索 Module" placeholder="搜索名称、定义或状态…" value={query} onChange={e => setQuery(e.target.value)}/></div></div>
      <div className="table-wrap"><table><thead><tr><th>Module / 实例</th><th>状态</th><th>任务 / MQ</th><th>Lua 内存</th><th>CPU</th><th className="align-right">操作</th></tr></thead><tbody>
        {filtered.map(info => { const cpu = moduleHistory(history, info).at(-1)?.cpu; return <tr key={info.name} className={current?.name === info.name ? 'selected' : ''} onClick={() => setSelected(info.name)}><td><button className="module-name" onClick={() => setSelected(info.name)}>{info.name}</button><small className="definition">{info.definition} · VM #{info.incarnation}</small></td><td><Badge state={info.state}/>{info.shutdown_pending ? <small>关闭回调执行中</small> : info.restart_pending && <small>重启处理中</small>}</td><td><span className="tabular">{info.active} / {info.queued}</span><small className="definition">活跃 / 排队</small></td><td className="tabular">{bytes(info.stats_enabled ? info.lua_heap_bytes : null)}</td><td className="tabular">{Number.isFinite(cpu) ? `${cpu.toFixed(2)}%` : '未采集'}</td><td className="align-right"><Button className="tiny" disabled={!!busy || info.state !== 'READY'} onClick={event => {event.stopPropagation();setTarget(info.name);setPage('profiling');}}>火焰图</Button><Button className="tiny" disabled={!!busy} onClick={event => {event.stopPropagation(); setTarget(info.name); setPage('scripts');}}>执行代码</Button></td></tr>; })}
      </tbody></table>{!filtered.length && <Empty>{query ? '没有匹配的实例' : '尚无加载的 Module'}</Empty>}</div>
    </section>
    {current && <section className="panel detail-panel"><div className="panel-header"><div><div className="eyebrow">INSTANCE DETAILS</div><h2>{current.name} <Badge state={current.state}/></h2><p>VM #{current.incarnation} · 定义 {current.definition}</p></div><div className="actions"><Button disabled={!!busy || !lifecycle.start} icon="play" onClick={() => call('/modules/start', {name: current.name}, '启动请求已提交')}>启动</Button><Button disabled={!!busy || !lifecycle.restart} icon="refresh" onClick={() => call('/modules/restart', {name: current.name}, '重启请求已提交')}>重启</Button><Button className="danger-quiet" disabled={!!busy || !lifecycle.stop} onClick={() => call('/modules/stop', {name: current.name}, '停止请求已提交')}>停止</Button></div></div>
      {lifecycle.hint && <p className="lifecycle-hint">{lifecycle.hint}</p>}
      {current.shutdown_error && <div className="inline-warning"><strong>最近关闭回调诊断</strong><pre>{current.shutdown_error}</pre><small>此诊断会保留到新 VM 就绪后；请结合当前状态判断实例是否正常运行。</small></div>}
      {current.restart_error && <div className="inline-error"><strong>重启诊断</strong><pre>{current.restart_error}</pre></div>}
      {current.failure && <div className="inline-error"><strong>最近异常</strong><pre>{current.failure}</pre></div>}
      <div className="chart-grid"><Chart samples={samples} measured={measured} field="memory" title="Lua 堆内存" unit="bytes" color="#7359e8"/><Chart samples={samples} measured={measured} field="cpu" title="任务 CPU" unit="单核占比 %" color="#367af5"/></div>
      <div className="detail-metrics">{[['MQ 数据', bytes(current.mq_charged_bytes)], ['等待会话', current.sessions], ['ByteBuf', bytes(current.stats_enabled ? current.buffer_charged_bytes : null)], ['网络连接', current.stats_enabled ? current.net_sockets : '未采集'], ['网络待处理', current.stats_enabled ? current.net_pending : '未采集'], ['待写数据', bytes(current.stats_enabled ? current.net_write_bytes : null)]].map(([name, value]) => <div key={name}><span>{name}</span><strong>{value ?? '未采集'}</strong></div>)}</div>
      <p className="panel-footnote">CPU 为采样间任务执行时间 / 实际经过时间；切换统计或重建 VM 后重新建立基线。未包含原生库所有外部分配。</p>
    </section>}
    {showLoad && <LoadDialog busy={busy} call={call} reportError={reportError} close={() => setShowLoad(false)}/>}
  </>;
}

function LoadDialog({busy, call, close, reportError}) {
  const [name, setName] = useState(''), [mode, setMode] = useState('singleton'), [id, setId] = useState(''), [args, setArgs] = useState('{}'), [restart, setRestart] = useState(false);
  async function submit(event) {
    event.preventDefault();
    try {
      const parsed = JSON.parse(args);
      if (parsed === null || Array.isArray(parsed) || typeof parsed !== 'object') throw Object.assign(new Error('初始化参数需要是 JSON 对象'),{code:'INVALID_JSON'});
      const payload = {name, instance_mode: mode, args: parsed, auto_restart: restart};
      if (mode === 'multiple' && id !== '') payload.id = Number(id);
      if (await call('/modules/load', payload, 'Module 已加载')) close();
    } catch (problem) { reportError(problem,{operation:'加载 Module · 校验初始化 JSON',source:'validation'}); }
  }
  return <div className="modal-backdrop" onClick={event => {if (event.target === event.currentTarget) close();}}><section className="modal" role="dialog" aria-modal="true" aria-labelledby="load-title"><div className="panel-header"><h2 id="load-title">加载 Module</h2><button className="icon-button" aria-label="关闭" onClick={close}><Icon name="close"/></button></div><form onSubmit={submit} className="form-stack"><Field label="定义名称"><input autoFocus required placeholder="例如 app.worker 或 ws.telnet_debug" value={name} onChange={e => setName(e.target.value)}/></Field><div className="form-grid"><Field label="实例模式"><select value={mode} onChange={e => setMode(e.target.value)}><option value="singleton">单例</option><option value="multiple">多例</option></select></Field><Field label="实例编号" hint="留空由运行时分配"><input type="number" min="1" step="1" disabled={mode !== 'multiple'} value={id} onChange={e => setId(e.target.value)}/></Field></div><Field label="初始化参数 · JSON"><textarea className="code-input" rows="5" value={args} onChange={e => setArgs(e.target.value)}/></Field><label className="checkbox"><input type="checkbox" checked={restart} onChange={e => setRestart(e.target.checked)}/>异常后自动重启</label><div className="actions end"><Button type="button" onClick={close}>取消</Button><Button className="primary" type="submit" disabled={!!busy || !name}>加载并初始化</Button></div></form></section></div>;
}

function ScriptPage({state, target, setTarget, batchCall, busy, reportError}) {
  const [source, setSource] = useState('local module = require("ws.module")\nprint("当前实例", module.self())\nreturn module.self()');
  const [result, setResult] = useState(null), [executions, setExecutions] = useState([]), [file, setFile] = useState(''), [copied, setCopied] = useState(false);
  const [options, setOptions] = useState({timeout_ms: 1000, instruction_limit: 1000000, max_output_bytes: 65536, memory_limit_bytes: 8388608, echo_print: true});
  const execution = useRef(null), mounted = useRef(true);
  useEffect(() => {mounted.current = true; return () => {mounted.current = false; execution.current?.abort();};}, []);
  const budgets = [['timeout_ms', '超时 / ms', 1, 60000], ['instruction_limit', '指令数上限', 1000, 100000000], ['max_output_bytes', '输出上限 / bytes', 1024, 524288], ['memory_limit_bytes', '内存增量 / bytes', 65536, 67108864]];
  const budgetsValid = budgets.every(([key, , min, max]) => Number.isSafeInteger(options[key]) && options[key] >= min && options[key] <= max);
  const sourceBytes = new TextEncoder().encode(source).length;
  const modules = state?.modules || [];
  const effective = target || modules.find(info => info.state === 'READY')?.name || '';
  async function execute(fromFile = false) {
    if (busy || execution.current || !budgetsValid || !effective || (!fromFile && (sourceBytes > 65536 || !source.trim()))) return;
    const snapshot = effective === ALL_MODULES ? modules : [modules.find(info => info.name === effective) || {name: effective, state: 'MISSING'}];
    const controller = new AbortController(); execution.current = controller;
    const response = await batchCall(snapshot, fromFile ? '/exec-file' : '/exec', {
      payload: fromFile ? {filename: file} : {source}, options: {...options}, signal: controller.signal,
      onProgress: value => {if (mounted.current) setResult(value);}
    });
    execution.current = null;
    if (mounted.current && response !== undefined) { setResult(response); setExecutions(previous => [{target: effective, source, fromFile, file, at: new Date().toLocaleTimeString('zh-CN'), result: response}, ...previous].slice(0, 10)); }
  }
  async function copy() { try { await navigator.clipboard.writeText(pretty(result)); setCopied(true); setTimeout(() => setCopied(false), 1500); } catch { setCopied(false); reportError({code:'CLIPBOARD_UNAVAILABLE',message:'无法复制执行结果，可直接选中结果文字复制。'},{operation:'复制执行结果',source:'browser'}); } }
  return <><div className="page-title"><div><div className="eyebrow">WORKSPACE / EXECUTION</div><h1>WS 工作台</h1><p>直接编写代码，在指定实例或全部 READY Module 的 VM 中执行。</p></div><span className="subtle-chip"><Icon name="code"/>WS 源码</span></div>
    <section className="panel editor-panel"><div className="panel-header"><div className="target-picker"><span className="status-dot"/><Field label="目标实例"><select aria-label="执行目标实例" value={effective} disabled={!!busy} onChange={e => setTarget(e.target.value)}><option value={ALL_MODULES}>全部 module（当前 READY 实例）</option>{modules.map(info => <option key={info.name} value={info.name}>{info.name} · {stateText[info.state] || info.state}</option>)}</select></Field></div><div className="actions">{busy === 'exec-batch' && <Button className="danger-quiet" onClick={() => execution.current?.abort()}>停止调度</Button>}<Button className="primary" icon="play" disabled={!!busy || !effective || !source.trim() || sourceBytes > 65536 || !budgetsValid} onClick={() => execute()}>{busy === 'exec-batch' ? '执行中…' : effective === ALL_MODULES ? '全部执行' : '执行代码'}</Button></div></div>
      <div className="editor-wrap"><div className="line-numbers" aria-hidden="true">{source.split('\n').map((_, i) => <div key={i}>{i + 1}</div>)}</div><textarea spellCheck="false" aria-label="WS 源码" className="source-editor" value={source} onChange={e => setSource(e.target.value)} onKeyDown={event => {if ((event.metaKey || event.ctrlKey) && event.key === 'Enter' && !busy) {event.preventDefault(); execute();}}}/></div>
      <div className="editor-status"><span className={sourceBytes > 65536 ? 'error-text' : ''}>WS · UTF-8 · {sourceBytes} / 65536 bytes</span><span>⌘ / Ctrl + Enter 执行</span></div>
      <div className="execution-settings"><label className="checkbox"><input type="checkbox" checked={options.echo_print} disabled={!!busy} onChange={event => setOptions({...options, echo_print: event.target.checked})}/>同时将 print 输出到进程终端</label>{effective === ALL_MODULES && <span>按点击时的实例快照执行，包含后台、C module 与每个多例；非 READY 实例跳过。最多 4 个并发。</span>}</div>
      <details className="budget-details"><summary>执行预算与文件模式 <Icon name="arrow" size={15}/></summary><div className="form-grid four">{budgets.map(([key, label, min, max]) => <Field key={key} label={label}><input type="number" min={min} max={max} value={options[key]} onChange={event => setOptions({...options, [key]: Number(event.target.value)})}/></Field>)}</div>{!budgetsValid && <p className="error-text">预算须为范围内的整数，请修正后执行。</p>}<div className="file-exec"><Field label="可选：管理脚本相对路径" hint="需运行时配置 admin_script_root"><input value={file} onChange={e => setFile(e.target.value)} placeholder="tools/diagnose.ws"/></Field><Button disabled={!!busy || !file || !effective || !budgetsValid} onClick={() => execute(true)}>执行文件</Button></div></details>
      <p className="panel-footnote">代码直接影响目标 VM；错误和取消不会撤销已有修改。只能访问该 VM 可见的全局状态与受控库，不能直接读取已有函数的 local / upvalue。</p>
    </section>
    <section className="panel"><div className="panel-header"><h2>执行结果 {result && <span className="count">{result.completed} / {result.total}</span>}</h2><Button icon={copied ? 'check' : 'copy'} disabled={!result} onClick={copy}>{copied ? '已复制' : '复制结果'}</Button></div>{result ? <BatchResults value={result}/> : <Empty>执行后将在这里逐实例显示输出、返回值和错误。</Empty>}</section>
    {!!executions.length && <section className="panel"><div className="panel-header"><h2>本次会话记录 <span className="count">{executions.length}</span></h2><span className="muted">仅保存在当前页面</span></div><div className="execution-history">{executions.map((item, i) => <button key={i} disabled={!!busy} onClick={() => {setTarget(item.target); setSource(item.source); setFile(item.file); setResult(item.result);}}><span className={`history-dot ${item.result.entries.every(entry => ['success', 'skipped'].includes(entry.status)) ? 'success' : 'failure'}`}/><strong>{item.target === ALL_MODULES ? '全部 module' : item.target}</strong><code>{item.fromFile ? item.file : item.source.split('\n')[0]}</code><time>{item.at}</time></button>)}</div></section>}
  </>;
}

function BatchResults({value}) {
  const labels = {queued: '等待调度', running: '执行中', success: '成功', failed: '失败', skipped: '跳过', unknown: '结果未知'};
  const counts = value.entries.reduce((result, entry) => {result[entry.status] = (result[entry.status] || 0) + 1; return result;}, {});
  return <div className="batch-results"><div className="batch-progress"><progress value={value.completed} max={Math.max(1, value.total)} aria-label="执行进度"/><span>{Object.entries(counts).map(([status, count]) => `${labels[status]} ${count}`).join(' · ')}</span><small>每实例输出预算 {bytes(value.max_output_bytes)} · 整批保留文本 {bytes(value.retained_text_bytes)} / 1 MiB</small></div>
    {value.cancelled && <div className="batch-warning">{value.stop_reason || '已停止调度和等待。'}未开始的实例不会执行；在途请求可能仍在目标 VM 中运行，已有副作用不会撤销。</div>}
    {value.entries.map((entry, index) => <details className="batch-entry" key={`${entry.name}:${entry.incarnation}:${index}`} open={value.total === 1 || entry.status === 'failed' || entry.status === 'unknown'}><summary><strong>{entry.name}</strong><span>VM #{entry.incarnation ?? '—'}</span><span className={`badge ${entry.status === 'success' ? 'state-ready' : ['failed', 'unknown'].includes(entry.status) ? 'state-failed' : 'state-stopped'}`}>{labels[entry.status]}</span></summary>{entry.result ? <><pre className="terminal-output">{entry.result.output || '（无打印输出）'}{entry.result.values?.length ? `\n\n返回值\n${entry.result.values.map((item, i) => `[${i + 1}] ${item}`).join('\n')}` : ''}{entry.result.error ? `\n\n${entry.result.error}` : ''}</pre>{entry.result.truncated && <div className="result-footer warning-text">输出达到实例或整批保留限制，已截断。</div>}</> : <p className="batch-reason">{entry.reason || labels[entry.status]}{entry.truncated && '（错误信息已截断）'}</p>}</details>)}
  </div>;
}

function LogPage({api, call, busy, reportError, pollSuccess}) {
  const [log, setLog] = useState({}), [name, setName] = useState(''), [level, setLevel] = useState('info');
  const [config, setConfig] = useState(''), [filename, setFilename] = useState('');
  const [consoleOutput, setConsoleOutput] = useState({enabled: false, stream: 'stderr'});
  const [output, setOutput] = useState({type: 'console', stream: 'stderr', filename: 'logs/ws.log', max_bytes: 10485760, interval: 'day', max_files: 14, max_age_days: 14});
  const [mute, setMute] = useState({duration_ms: 60000, name: '', module: '', file: '', level: ''});
  const [reloadKey, setReloadKey] = useState(0);
  const refresh = useCallback(async () => {
    const results = await Promise.allSettled(['status', 'get_config', 'list_mutes', 'config_status'].map(op => api(`/log?op=${op}`)));
    const next = {};
    results.forEach((result, i) => { const operation='读取日志配置 · '+['状态','有效配置','屏蔽规则','配置段状态'][i]; if (result.status === 'fulfilled') {next[['status', 'config', 'mutes', 'files'][i]] = unwrapLog(result.value); pollSuccess(operation);} else reportError(result.reason,{operation,source:'poll'}); });
    setLog(next);
    if (next.config?.console) setConsoleOutput(next.config.console);
    return next;
  }, [api, reportError, pollSuccess]);
  useEffect(() => { refresh(); }, [refresh, reloadKey]);
  async function control(payload, label = '日志配置已更新') { const result = await call('/log', payload, label); if (result !== undefined) setReloadKey(value => value + 1); }
  async function applyConfig() { try { const parsed=JSON.parse(config); if (!parsed || Array.isArray(parsed) || typeof parsed !== 'object') throw Object.assign(new Error('日志配置需要是 JSON 对象'),{code:'INVALID_JSON'}); await control({op: 'configure', config: parsed}); } catch (problem) { reportError(problem,{operation:'应用日志 JSON 配置',source:'validation'}); } }
  function useCurrent() { const current = {...log.config}; delete current.config_version; delete current.runtime_overrides; setConfig(pretty(current)); }
  const mutes = Array.isArray(log.mutes) ? log.mutes : [];
  return <><div className="page-title"><div><div className="eyebrow">WORKSPACE / LOGGING</div><h1>日志管理</h1><p>统一管理进程日志；按名称调整输出，减少现场排查的干扰。</p></div><Button icon="refresh" onClick={refresh} disabled={!!busy}>刷新配置</Button></div>
    <div className="log-stats">{[['已输出', log.status?.emitted], ['已过滤', log.status?.filtered], ['限流抑制', log.status?.suppressed], ['I/O 错误', log.status?.io_errors]].map(([label, value]) => <div key={label}><span>{label}</span><strong>{value ?? '—'}</strong></div>)}</div>
    <div className="two-columns"><section className="panel"><div className="panel-header"><h2>等级与开关</h2><span className="subtle-chip">当前总等级 {log.config?.level || '—'}</span></div><div className="form-stack"><Field label="日志名称" hint="留空控制全局等级与总开关；default 是默认日志名称"><input value={name} onChange={e => setName(e.target.value)} placeholder="全部日志"/></Field><Field label="输出等级"><select value={level} onChange={e => setLevel(e.target.value)}>{['debug', 'info', 'warn', 'error'].map(item => <option key={item}>{item}</option>)}</select></Field><div className="actions wrap"><Button className="primary" disabled={!!busy} onClick={() => control({op: name ? 'set_name_level' : 'set_level', ...(name ? {name} : {}), level})}>应用等级</Button><Button disabled={!!busy} onClick={() => control({op: name ? 'set_name_enabled' : 'set_enabled', ...(name ? {name} : {}), enabled: true})}>开启日志</Button><Button disabled={!!busy} onClick={() => control({op: name ? 'set_name_enabled' : 'set_enabled', ...(name ? {name} : {}), enabled: false})}>关闭日志</Button>{name && <Button disabled={!!busy} onClick={() => control({op: 'set_name_level', name, level: null})}>恢复继承等级</Button>}</div></div></section>
    <section className="panel"><div className="panel-header"><h2>输出目标</h2></div><div className="form-stack"><Field label="输出类型"><select value={output.type} onChange={e => setOutput({...output, type: e.target.value})}><option value="console">终端</option><option value="file">文件</option></select></Field>{output.type === 'console' ? <Field label="终端流"><select value={output.stream} onChange={e => setOutput({...output, stream: e.target.value})}><option>stderr</option><option>stdout</option></select></Field> : <><Field label="文件路径" hint="按进程 cwd 解析，缺失父目录自动创建"><input value={output.filename} onChange={e => setOutput({...output, filename: e.target.value})}/></Field><div className="form-grid"><Field label="滚动大小 / bytes"><input type="number" min="0" value={output.max_bytes} onChange={e => setOutput({...output, max_bytes: Number(e.target.value)})}/></Field><Field label="保留历史文件"><input type="number" min="0" value={output.max_files} onChange={e => setOutput({...output, max_files: Number(e.target.value)})}/></Field></div><Field label="保留天数" hint="0 不按年龄清理；只清理当前文件的归档"><input type="number" min="0" max="36500" value={output.max_age_days} onChange={e => setOutput({...output, max_age_days: Number(e.target.value)})}/></Field><Field label="时间滚动"><select value={output.interval} onChange={e => setOutput({...output, interval: e.target.value})}><option value="none">关闭</option><option value="hour">每小时</option><option value="day">每天</option></select></Field></>}
      <Button className="primary" disabled={!!busy} onClick={() => { const value = output.type === 'console' ? {type: 'console', stream: output.stream} : {type: 'file', filename: output.filename, max_bytes: output.max_bytes, max_files: output.max_files, max_age_days: output.max_age_days, interval: output.interval}; control({op: 'configure', config: name ? {names: {[name]: {output: value}}} : {output: value}}); }}>应用到{name || '默认输出'}</Button></div></section></div>
    <section className="panel"><div className="panel-header"><div><h2>临时屏蔽</h2><p>匹配已填写的所有条件，到期后自动恢复</p></div><span className="count">{mutes.length} 条规则</span></div><div className="form-stack"><div className="form-grid four"><Field label="持续时间 / ms"><input type="number" min="1" max="86400000" value={mute.duration_ms} onChange={e => setMute({...mute, duration_ms: Number(e.target.value)})}/></Field>{[['name', '日志名称'], ['module', 'Module 实例'], ['file', '代码文件']].map(([key, label]) => <Field key={key} label={label}><input placeholder="不限" value={mute[key]} onChange={e => setMute({...mute, [key]: e.target.value})}/></Field>)}</div><div className="actions"><Field label="等级"><select value={mute.level} onChange={e => setMute({...mute, level: e.target.value})}><option value="">全部</option>{['debug', 'info', 'warn', 'error'].map(item => <option key={item}>{item}</option>)}</select></Field><Button disabled={!!busy} onClick={() => control({op: 'mute', duration_ms: mute.duration_ms, rule: Object.fromEntries(Object.entries(mute).filter(([key, value]) => key !== 'duration_ms' && value))}, '临时屏蔽已添加')}>添加屏蔽</Button></div>{mutes.length > 0 && <div className="mute-list">{mutes.map(item => <div key={item.id}><code>#{item.id}</code><span>{Object.entries(item.rule || {}).map(([key, value]) => `${key}=${value}`).join(' · ') || '全部日志'}</span><small>剩余 {Math.ceil(item.remaining_ms / 1000)}s</small><Button className="tiny" disabled={!!busy} onClick={() => control({op: 'unmute', id: item.id}, '屏蔽已解除')}>解除</Button></div>)}</div>}</div></section>
    <section className="panel"><div className="panel-header"><h2>附加 console 输出</h2><span className="subtle-chip">独立于文件主路由</span></div><div className="form-stack"><Field label="同时输出到终端" hint="全进程生效；共享等级、开关和限流，同一终端流不重复写入"><input type="checkbox" checked={consoleOutput.enabled} onChange={e => setConsoleOutput({...consoleOutput, enabled: e.target.checked})}/></Field><Field label="附加终端流"><select value={consoleOutput.stream} onChange={e => setConsoleOutput({...consoleOutput, stream: e.target.value})}><option>stderr</option><option>stdout</option></select></Field><Button disabled={!!busy} onClick={() => control({op: 'configure', config: {console: consoleOutput}}, '附加终端配置已更新')}>应用 console 配置</Button></div></section>
    <section className="panel"><div className="panel-header"><div><h2>完整配置</h2><p>JSON 补丁支持格式、对象展开上限、按名规则及位置限流</p></div><Button onClick={useCurrent}>填入当前配置</Button></div><div className="form-stack"><textarea className="code-input" aria-label="日志 JSON 配置" rows="9" value={config} placeholder={'{\n  "limits": {"max_depth": 3},\n  "rate_limit": {"enabled": true, "rate": 100, "burst": 200}\n}'} onChange={e => setConfig(e.target.value)}/><div className="actions wrap"><Button className="primary" disabled={!!busy || !config} onClick={applyConfig}>应用 JSON 补丁</Button><Button disabled={!!busy} onClick={() => control({op: 'reset'}, '运行时日志覆盖已重置')}>重置运行时覆盖</Button><Button disabled={!!busy} onClick={() => control({op: 'reload'}, '日志配置已重新加载')}>重载基线</Button><Button disabled={!!busy} onClick={() => control({op: 'flush'}, '日志输出已刷新')}>刷新输出</Button></div><div className="file-exec"><Field label="加载配置文件" hint="进程可读的 YAML / YML / INI，最大 64 KiB"><input value={filename} onChange={e => setFilename(e.target.value)} placeholder="conf/logging.yaml"/></Field><Button disabled={!!busy || !filename} onClick={async () => {const result = await call('/log/configure-file', {filename}, '日志配置文件已应用'); if (result !== undefined) setReloadKey(value => value + 1);}}>加载文件</Button></div></div><details className="data-details"><summary>当前有效配置</summary><JsonView value={log.config}/></details><details className="data-details"><summary>配置段状态</summary><JsonView value={log.files}/></details><details className="data-details"><summary>完整日志状态</summary><JsonView value={log.status}/></details></section>
  </>;
}

function Capabilities({state, meta}) {
  const capabilities = state?.capabilities || meta?.capabilities || {};
  const hot = capabilities.hot_update || {supported: false, reason: '当前版本尚未提供保留状态与活跃协程的代码热更新引擎。'};
  const profiling = capabilities.profiling || {supported: false, reason: '当前管理接口尚未开放在线性能采集。'};
  return <><div className="page-title"><div><div className="eyebrow">WORKSPACE / CAPABILITIES</div><h1>运行能力</h1><p>准确了解当前运行时能做什么。</p></div><span className="subtle-chip">WS {state?.version || meta?.version || '—'}</span></div>
    <div className="two-columns"><section className="panel capability"><span className="capability-icon"><Icon name="layers" size={27}/></span><h2>代码热更新</h2><span className={`badge ${hot.supported ? 'state-ready' : 'state-stopped'}`}>{hot.supported ? '引擎可用' : '等待引擎接入'}</span><p>{hot.reason || '运行时公布的能力状态。'}</p><div className="capability-note">此处预留真实热更新引擎入口。Module 重启会重新初始化 VM，不能保留运行中状态与旧协程。</div></section>
    <section className="panel capability"><span className="capability-icon blue"><Icon name="pulse" size={27}/></span><h2>性能诊断</h2><span className={`badge ${profiling.supported ? 'state-ready' : 'state-stopped'}`}>{profiling.supported ? '接口可用' : '基础资源统计'}</span><p>{profiling.reason || '当前提供进程内 Module 资源统计；火焰图与慢函数采集按运行时能力开放。'}</p><div className="capability-note">资源统计默认关闭，可在 Module 总览按需开启。性能采集页面可设置时长查看指令样本火焰图；采集结束自动卸载采样 hook。</div></section></div>
    <section className="panel"><div className="panel-header"><h2>运行时信息</h2><span className="muted">来自当前进程</span></div><JsonView value={{version: state?.version || meta?.version, server: state?.server, capabilities}}/></section>
  </>;
}

const operationLabel = path => ({'/stats':'切换 CPU / 内存采集','/modules/load':'加载 Module','/modules/start':'启动 Module',
  '/modules/stop':'停止 Module','/modules/restart':'重启 Module','/log':'管理日志','/log/configure-file':'加载日志配置文件',
  '/exec':'执行 WS 代码','/exec-file':'执行 WS 文件'}[path] || '调试请求');

export function App() {
  const [page, setPage] = useState('modules'), [target, setTarget] = useState(''), [state, setState] = useState(null), [meta, setMeta] = useState(null);
  const [token, setToken] = useState(''), [tokenDraft, setTokenDraft] = useState(''), [authenticated, setAuthenticated] = useState(false);
  const [history, setHistory] = useState({histories: {}, baselines: {}}), [errors, setErrors] = useState(emptyErrors), [busy, setBusy] = useState(''), [notice, setNotice] = useState('');
  const [interval, setIntervalMs] = useState(1000), [updatedAt, setUpdatedAt] = useState(null), [connected, setConnected] = useState(false);
  const [connectionError, setConnectionError] = useState('');
  const busyRef = useRef(false), pollSeen = useRef(new Map());
  const reportError = useCallback((problem, context) => {
    const detail=errorDetails(problem,context), fingerprint=errorFingerprint(detail);
    const repeatedPoll=detail.source==='poll' && pollSeen.current.has(fingerprint);
    if (detail.source==='poll') {
      pollSeen.current.set(fingerprint,detail.operation);
      if (pollSeen.current.size>64) pollSeen.current.delete(pollSeen.current.keys().next().value);
    }
    if (!repeatedPoll) logBrowserError(detail);
    setErrors(previous=>enqueueError(previous,detail,repeatedPoll));
  },[]);
  const pollSuccess = useCallback(operation=>{for (const [key,value] of pollSeen.current) if(value===operation) pollSeen.current.delete(key);},[]);
  const api = useCallback((path, options = {}) => request(path, {token, ...options}), [token]);
  const accept = useCallback(next => {setState(next); setHistory(previous => sampleState(previous, next)); setUpdatedAt(new Date()); setConnected(true); setConnectionError('');}, []);
  const refresh = useCallback(async () => {try {accept(await api('/state')); pollSuccess('刷新运行状态');} catch (problem) {setConnected(false); setConnectionError(problem.message); reportError(problem,{operation:'刷新运行状态',source:'poll'}); if (problem.status === 401) setAuthenticated(false);}}, [api, accept, reportError, pollSuccess]);
  useEffect(() => {let cancelled = false; request('/meta').then(data => {if (!cancelled) {setMeta(data); setAuthenticated(!data.auth_required);}}).catch(problem => {if (!cancelled) {setConnectionError(problem.message); reportError(problem,{operation:'连接调试后台',source:'connection'});}}); return () => {cancelled = true;};}, [reportError]);
  useEffect(() => authenticated ? visiblePoll(refresh, interval) : undefined, [authenticated, refresh, interval]);
  useEffect(() => {if (!notice) return; const timer = setTimeout(() => setNotice(''), 3500); return () => clearTimeout(timer);}, [notice]);
  async function call(path, body, message) {
    if (busyRef.current) return undefined;
    busyRef.current = true; setBusy(path);
    try {const result = await api(path, {body, timeout: path === '/exec' || path === '/exec-file' ? Math.max(15000, (body.options?.timeout_ms || 5000) + 5000) : 15000}); if (message) setNotice(message); await refresh(); return result;}
    catch (problem) {reportError(problem,{operation:operationLabel(path)}); if (problem.status === 401) setAuthenticated(false); return undefined;}
    finally {busyRef.current = false; setBusy('');}
  }
  async function batchCall(snapshot, path, options) {
    if (busyRef.current) return undefined;
    busyRef.current = true; setBusy('exec-batch');
    try {
      const result=await runExecBatch(snapshot, {...options, path, send: api});
      for (const entry of result.entries) if (entry.status==='failed' || entry.status==='unknown' || entry.code) {
        reportError({code:entry.code || (entry.status==='unknown'?'EXECUTION_UNKNOWN':'SCRIPT_FAILED'),
          status:entry.http_status,message:entry.result?.error || entry.reason || '脚本执行失败',
          uncertain:entry.uncertain,may_have_side_effects:entry.may_have_side_effects},
          {operation:operationLabel(path),target:entry.name,source:'execution'});
      }
      return result;
    }
    catch (problem) {reportError(problem,{operation:operationLabel(path)}); return undefined;}
    finally {busyRef.current = false; setBusy(''); await refresh();}
  }
  async function login(event) {event.preventDefault(); try {const next = await request('/state', {token: tokenDraft}); setToken(tokenDraft); setTokenDraft(''); accept(next); setAuthenticated(true);} catch (problem) {reportError(problem,{operation:'连接调试后台 · 验证访问令牌'});}}
  function download() {try {const blob = new Blob([pretty({...state, captured_at: new Date().toISOString()})], {type: 'application/json'}); const url = URL.createObjectURL(blob); const anchor = document.createElement('a'); anchor.href = url; anchor.download = `ws-diagnostics-${new Date().toISOString().replaceAll(':', '-')}.json`; anchor.click(); setTimeout(() => URL.revokeObjectURL(url), 0);} catch {reportError({code:'DOWNLOAD_UNAVAILABLE',message:'浏览器无法导出诊断文件。'},{operation:'导出诊断',source:'browser'});}}
  const hasErrors=errors.items.length>0 || errors.overflow>0;
  return <div className="app-shell"><aside className="sidebar" inert={hasErrors} aria-hidden={hasErrors || undefined}><a className="brand" href="#" onClick={event => {event.preventDefault(); setPage('modules');}}><span className="brand-mark">w<span>s</span><i/></span><span>WS Console<small>运行控制台</small></span></a><div className="nav-label">工作空间</div><nav aria-label="主导航">{pages.map(([id, icon, title, subtitle]) => <button key={id} className={page === id ? 'active' : ''} onClick={() => setPage(id)}><Icon name={icon}/><span>{title}<small>{subtitle}</small></span>{page === id && <i/>}</button>)}</nav><div className="sidebar-bottom"><span className="local-indicator"><i/>当前进程</span><strong>{state?.server ? `${state.server.host}:${state.server.port}` : window.location.host}</strong><small>WS {state?.version || meta?.version || '—'}</small><a href="/licenses.txt" target="_blank" rel="noreferrer">开源许可 <span>↗</span></a></div></aside>
    <div className="main-shell" inert={hasErrors} aria-hidden={hasErrors || undefined}><header className="topbar"><div className="breadcrumb">控制台 <span>/</span> <strong>{pages.find(item => item[0] === page)?.[2]}</strong></div><div className="topbar-actions"><span className={`connection ${connected ? 'live' : ''}`}><i/>{connected ? '连接正常' : connectionError ? '连接中断' : '等待连接'}</span><span className="topbar-divider"/><select aria-label="自动刷新间隔" value={interval} onChange={e => setIntervalMs(Number(e.target.value))}><option value={1000}>每秒刷新</option><option value={3000}>每 3 秒</option><option value={10000}>每 10 秒</option></select><button className="icon-button" aria-label="立即刷新" onClick={refresh} disabled={!authenticated}><Icon name="refresh"/></button>{meta?.auth_required && authenticated && <button className="text-button" onClick={() => {setToken(''); setState(null); setHistory({histories: {}, baselines: {}}); setAuthenticated(false); setConnected(false);}}>断开</button>}</div></header>
      <main>
        {!authenticated ? <section className="login-card panel"><span className="capability-icon"><Icon name="lock" size={28}/></span><h1>{meta?.auth_required ? '连接调试控制台' : '正在连接运行时'}</h1><p>{meta?.auth_required ? '输入启动时设置的访问令牌。令牌仅保留在此页面内存中。' : '等待 HTTP 调试服务响应…'}</p>{meta?.auth_required && <form onSubmit={login}><Field label="访问令牌"><input type="password" autoComplete="off" required value={tokenDraft} onChange={e => setTokenDraft(e.target.value)} placeholder="输入 Token"/></Field><Button className="primary" type="submit" icon="play">连接</Button></form>}</section> : <>{page === 'modules' && <ModulePage state={state} history={history} call={call} busy={busy} setPage={setPage} setTarget={setTarget} reportError={reportError}/>} {page === 'profiling' && <ProfilePage state={state} target={target} setTarget={setTarget} api={api} reportError={reportError}/>} {page === 'tools' && <ToolsPage api={api} reportError={reportError}/>} {page === 'scripts' && <ScriptPage state={state} target={target} setTarget={setTarget} batchCall={batchCall} busy={busy} reportError={reportError}/>} {page === 'logs' && <LogPage api={api} call={call} busy={busy} reportError={reportError} pollSuccess={pollSuccess}/>} {page === 'capabilities' && <Capabilities state={state} meta={meta}/>}</>}
      </main><footer><span>WS · 自己掌控的服务运行时</span><div><span>{updatedAt ? `更新于 ${updatedAt.toLocaleTimeString('zh-CN')}` : '尚无快照'}</span><button disabled={!state} onClick={download}><Icon name="download" size={14}/>导出诊断</button></div></footer>
    </div>{notice && <div className="toast" role="status"><Icon name="check"/>{notice}</div>}<ErrorDialog errors={errors} close={()=>setErrors(dismissError)}/>
  </div>;
}

const root=typeof document!=='undefined' && document.getElementById('root');
if (root) createRoot(root).render(<App/>);
