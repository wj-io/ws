import React, {useEffect, useRef, useState} from 'react';
import {errorDetails, logBrowserError} from './errors.js';

/** Persistent queue: only an explicit close button or Escape dismisses an item. */
export function ErrorDialog({errors, close}) {
  const item = errors.items[0];
  const panel = useRef(null), closeButton = useRef(null);
  const [copyState, setCopyState] = useState('');
  const currentId = item?.id ?? (errors.overflow ? 'overflow' : null);
  useEffect(() => {
    if (currentId === null) return;
    const previous = document.activeElement;
    setCopyState('');
    closeButton.current?.focus();
    const keepFocus = event => {if (!panel.current?.contains(event.target)) closeButton.current?.focus();};
    document.addEventListener('focusin', keepFocus);
    const overflow = document.body.style.overflow;
    document.body.style.overflow = 'hidden';
    return () => {
      document.removeEventListener('focusin', keepFocus);
      document.body.style.overflow = overflow;
      if (previous?.isConnected) previous.focus();
    };
  }, [currentId]);
  if (currentId === null) return null;
  const diagnostic = item ? {
    operation: item.operation, ...(item.target ? {instance: item.target} : {}), code: item.code,
    ...(item.status ? {http_status: item.status} : {}), message: item.message,
    uncertain: item.uncertain, may_have_side_effects: item.may_have_side_effects, occurrences: item.count
  } : {code: 'ERROR_QUEUE_FULL', message: `另有 ${errors.overflow} 条错误未保存详情。错误队列最多保存 32 项。`};
  async function copy() {
    try {await navigator.clipboard.writeText(JSON.stringify(diagnostic, null, 2)); setCopyState('已复制错误详情');}
    catch {
      logBrowserError(errorDetails({code:'CLIPBOARD_UNAVAILABLE'}, {operation:'复制错误详情',source:'browser'}));
      setCopyState('复制失败，可选中下方错误文字复制。');
    }
  }
  function keyDown(event) {
    if (event.key === 'Escape') {event.preventDefault(); event.stopPropagation(); close();}
    if (event.key !== 'Tab') return;
    const controls = [...panel.current.querySelectorAll('button:not(:disabled)')];
    const first = controls[0], last = controls.at(-1);
    if (event.shiftKey && document.activeElement === first) {event.preventDefault(); last?.focus();}
    else if (!event.shiftKey && document.activeElement === last) {event.preventDefault(); first?.focus();}
  }
  return <div className="error-backdrop"><section className="error-dialog" ref={panel} role="alertdialog" aria-modal="true" aria-labelledby="error-title" aria-describedby="error-description" onKeyDown={keyDown}>
    <div className="panel-header"><div><span className="error-eyebrow">操作诊断</span><h2 id="error-title">{item?.uncertain ? '执行结果未知' : '操作未完成'}</h2></div><button ref={closeButton} className="icon-button" aria-label="关闭错误" onClick={close}>×</button></div>
    <div className="error-content">
      {item && <><p className="error-operation">{item.operation}{item.target && <strong>{item.target}</strong>}</p><div className="error-codes"><code>{item.code}</code>{item.status && <span>HTTP {item.status}</span>}<span>uncertain: {String(item.uncertain)}</span></div></>}
      <pre id="error-description">{diagnostic.message}</pre>
      {item?.uncertain && <p className="error-caution">请求可能仍在目标 VM 中执行，已有副作用不会撤销。请先查询状态，再决定是否重试。</p>}
      {!item?.uncertain && item?.may_have_side_effects && <p className="error-caution">脚本已开始执行；发生错误前可能已有副作用。</p>}
      {item?.count > 1 && <p>相同轮询错误已发生 {item.count} 次。</p>}
      <p className="error-retention">此错误会保留到你关闭；刷新成功、切换页面或完成其他操作都不会清除。</p>
      {errors.overflow > 0 && item && <p className="error-caution">队列已满，另有 {errors.overflow} 条错误未保存详情。</p>}
      <span role="status">{copyState}</span>
    </div>
    <div className="error-footer"><span>{item ? `待处理 ${errors.items.length} 项` : '队列容量提示'}</span><div className="actions"><button className="button" onClick={copy}>复制错误详情</button><button className="button primary" onClick={close}>关闭此错误{errors.items.length > 1 ? '，查看下一项' : ''}</button></div></div>
  </section></div>;
}
