import React, {useEffect, useRef, useState} from 'react';

export function toolArguments(parameters, values) {
  const args = {};
  for (const parameter of parameters || []) {
    const raw = values[parameter.name];
    if (raw === undefined || raw === '') {
      if (parameter.required) throw new Error(`请填写 ${parameter.name}`);
      continue;
    }
    let value = raw;
    if (parameter.type === 'boolean') {
      if (raw !== 'true' && raw !== 'false') throw new Error(`${parameter.name} 必须为 true/false`);
      value = raw === 'true';
    } else if (parameter.type === 'integer' || parameter.type === 'number') {
      value = Number(raw);
      if (!Number.isFinite(value) || (parameter.type === 'integer' && !Number.isSafeInteger(value))) throw new Error(`${parameter.name} 数值无效`);
    }
    args[parameter.name] = value;
  }
  return args;
}

export function ToolResult({value, type}) {
  const render = item => typeof item === 'object' ? JSON.stringify(item) : String(item ?? '');
  if (type === 'metrics' && value && typeof value === 'object' && !Array.isArray(value)) return <dl className="tool-metrics">{Object.entries(value).map(([key, item]) => <div key={key}><dt>{key}</dt><dd>{render(item)}</dd></div>)}</dl>;
  if (type === 'table' && Array.isArray(value) && value.every(item => item && typeof item === 'object' && !Array.isArray(item))) {
    const columns = [...new Set(value.flatMap(Object.keys))].slice(0, 32);
    return <div className="table-wrap"><table><thead><tr>{columns.map(key => <th key={key}>{key}</th>)}</tr></thead><tbody>{value.map((row, index) => <tr key={index}>{columns.map(key => <td key={key}>{render(row[key])}</td>)}</tr>)}</tbody></table></div>;
  }
  return <pre className="json-view">{JSON.stringify(value ?? null, null, 2)}</pre>;
}

function ToolCommand({provider, tool, command, type, api, reportError}) {
  const [values, setValues] = useState({}), [confirmed, setConfirmed] = useState(false), [busy, setBusy] = useState(false), [result, setResult] = useState(undefined);
  const mounted = useRef(true), running = useRef(false);
  useEffect(() => {mounted.current = true; return () => {mounted.current = false;};}, []);
  async function run(event) {
    event.preventDefault();
    if (running.current) return;
    running.current = true; setBusy(true);
    try {
      const args = toolArguments(command.params, values);
      if (command.mutating && !confirmed) throw new Error('请先确认此操作');
      const response = await api('/tools/call', {body: {instance: provider.instance, expected_incarnation: provider.incarnation, tool: tool.name, command: command.name, args, confirmed}});
      if (mounted.current) setResult(response.data ?? null);
    } catch (problem) {
      reportError(problem, {operation: `业务工具 ${tool.name}/${command.name}`, target: provider.instance});
    } finally {running.current = false; if (mounted.current) setBusy(false);}
  }
  return <section className="panel tool-command"><div className="panel-header"><div><h3>{command.name}</h3><p>{command.summary}</p></div><span>{command.mutating ? '有副作用' : '查询'}</span></div><form onSubmit={run}>
    {(command.params || []).map(parameter => <label className="field" key={parameter.name}><span>{parameter.name}{parameter.required ? ' *' : ''}</span>{parameter.type === 'boolean' ? <select aria-label={parameter.name} value={values[parameter.name] || ''} required={parameter.required} onChange={event => setValues({...values, [parameter.name]: event.target.value})}><option value="">未设置</option><option value="true">true</option><option value="false">false</option></select> : <input aria-label={parameter.name} required={parameter.required} maxLength={16384} value={values[parameter.name] || ''} onChange={event => setValues({...values, [parameter.name]: event.target.value})}/>}<small>{parameter.description} · {parameter.type}</small></label>)}
    {command.mutating && <label className="tool-confirm"><input type="checkbox" checked={confirmed} onChange={event => setConfirmed(event.target.checked)}/>{command.confirm || '确认执行，此操作可能修改业务状态'}</label>}
    <button className="button primary" disabled={busy || (command.mutating && !confirmed)}>{busy ? '执行中…' : '执行'}</button>
  </form>{result !== undefined && <ToolResult value={result} type={type}/>}</section>;
}

export function ToolsPage({api, reportError}) {
  const [providers, setProviders] = useState([]), [loading, setLoading] = useState(false);
  const mounted = useRef(true), generation = useRef(0);
  async function refresh() {
    const request = ++generation.current; setLoading(true);
    try {const result = await api('/tools'); if (mounted.current && request === generation.current) setProviders(result.providers || []);}
    catch (problem) {reportError(problem, {operation: '读取业务工具目录'});}
    finally {if (mounted.current && request === generation.current) setLoading(false);}
  }
  useEffect(() => {mounted.current = true; refresh(); return () => {mounted.current = false; ++generation.current;};}, [api]);
  return <><div className="page-title"><div><h1>业务工具</h1><p>由业务模块通过 ws.debug 注册；与 Telnet 共用同一份功能实现。</p></div><button className="button" disabled={loading} onClick={refresh}>刷新目录</button></div>
    <p>操作绑定下列实例世代。超时或离开页面可能仍有副作用，请先查询状态，再决定是否重试。</p>
    {!providers.length && <div className="panel empty">{loading ? '正在读取…' : '当前没有已注册的业务工具'}</div>}
    {providers.flatMap(provider => (provider.tools || []).map(tool => <div key={`${provider.instance}/${provider.incarnation}/${tool.name}`}><div className="page-title"><div><h2>{tool.page?.title || tool.title}</h2><p>{provider.instance} · VM #{provider.incarnation} · {tool.name}</p></div></div>{(tool.commands || []).map(command => <ToolCommand key={command.name} provider={provider} tool={tool} command={command} api={api} reportError={reportError} type={tool.page?.sections?.find(section => section.command === command.name)?.type || 'json'}/>)}</div>))}
  </>;
}
