#!/usr/bin/env python3
"""Build/check the offline WS API reference using only Python's standard library."""
from __future__ import annotations

import argparse
from collections import OrderedDict
import hashlib
import html
from html.parser import HTMLParser
import json
from pathlib import Path
import re
import sys
from ws_version import read_version

ROOT = Path(__file__).resolve().parent.parent
DOCS = ROOT / "docs/api"
OUTPUT = DOCS / "index.html"
ORDER = {name: i for i, name in enumerate(("runtime", "runtime_controls", "language_compiler", "script", "generation", "module", "native_modules", "admin", "telnet_debug", "http_debug", "http", "http_server", "json", "lualib", "framework_extensions", "net", "bytebuf", "log", "admin_log", "conf", "shared", "testing", "diagnostics", "debugger", "native", "native_log_controls", "model"))}
LABELS = {"implemented": "已实现", "internal": "内部接口", "experimental": "实验模型"}
RESERVED_IDS = {
    "overview", "conventions", "error-index", "main", "no-results", "menu-toggle",
    "search", "theme-toggle", "backdrop", "sidebar", "nav-toggle", "filters",
    "system-filter", "result-count", "clear-filters", "api-content", "reset-search",
    "api-catalog", "toast",
}


def escape(value: object) -> str:
    return html.escape(str(value), quote=True)


def inline(value: str) -> str:
    return re.sub(r"`([^`]+)`", r"<code>\1</code>", escape(value))


def require(condition: bool, message: str) -> None:
    if not condition:
        raise ValueError(message)


def load_documents() -> list[dict]:
    paths = sorted((DOCS / "data").glob("*.json"), key=lambda p: (ORDER.get(p.stem, 100), p.name))
    require(bool(paths), "docs/api/data/ has no API data")
    documents, seen = [], set(RESERVED_IDS)
    for path in paths:
        doc = json.loads(path.read_text(encoding="utf-8"))
        for key in ("system", "module", "description"):
            require(isinstance(doc.get(key), str) and bool(doc[key].strip()), f"{path.name}: missing {key}")
        require(isinstance(doc.get("entries"), list) and bool(doc["entries"]), f"{path.name}: empty entries")
        doc["key"] = path.stem
        for entry in doc["entries"]:
            label = f"{path.name}: {entry.get('id', '?')}"
            for key in ("id", "name", "signature", "category", "summary", "language", "source"):
                require(isinstance(entry.get(key), str) and bool(entry[key].strip()), f"{label}: missing {key}")
            require(bool(re.fullmatch(r"[a-z][a-z0-9-]*", entry["id"])), f"{label}: id must be stable ASCII kebab-case")
            require(entry["id"] not in seen, f"{label}: duplicate/reserved id")
            seen.add(entry["id"])
            require(entry.get("status") in LABELS, f"{label}: invalid status")
            source = (ROOT / entry["source"]).resolve()
            require(ROOT in source.parents and source.is_file(), f"{label}: source missing/outside workspace")
            for key in ("description", "notes"):
                require(isinstance(entry.get(key), list) and all(isinstance(x, str) and x.strip() for x in entry[key]), f"{label}: invalid {key}")
            require(bool(entry["description"]), f"{label}: missing detailed description")
            for key, columns in (("params", ("name", "type", "description")), ("returns", ("name", "type", "description")), ("errors", ("code", "description"))):
                require(isinstance(entry.get(key), list), f"{label}: missing {key}")
                for row in entry[key]:
                    for column in columns:
                        require(isinstance(row.get(column), str) and bool(row[column].strip()), f"{label}: {key}.{column} missing")
                    if key == "params":
                        require(isinstance(row.get("required"), bool), f"{label}: param required must be boolean")
                        require("default" not in row or isinstance(row["default"], str), f"{label}: default must be descriptive string")
            require(isinstance(entry.get("examples"), list) and bool(entry["examples"]), f"{label}: example required")
            for example in entry["examples"]:
                for key in ("title", "language", "code"):
                    require(isinstance(example.get(key), str) and bool(example[key].strip()), f"{label}: example {key} required")
            require(isinstance(entry.get("aliases", []), list) and all(isinstance(x, str) for x in entry.get("aliases", [])), f"{label}: invalid aliases")
        documents.append(doc)
    return documents


def registered_names(source: str, table: str) -> list[str]:
    match = re.search(r"luaL_Reg\s+" + re.escape(table) + r"\[\]\s*=\s*\{(.*?)\}\s*;", source, re.S)
    require(match is not None, f"cannot locate API registration table {table}; update documentation coverage rules")
    return re.findall(r'\{\s*"([^"\n]+)"\s*,', match.group(1))


def check_coverage(documents: list[dict]) -> set[Path]:
    entries = [e for d in documents for e in d["entries"]]
    names = {n for e in entries for n in [e["name"], *e.get("aliases", [])]}
    runtime = (ROOT / "src/runtime.c").read_text()
    shared = (ROOT / "src/shared/shared.c").read_text()
    logger = (ROOT / "src/log/log.c").read_text() + "\n" + (ROOT / "src/log/log_controls.inc").read_text()
    expected = {"module." + n for n in registered_names(runtime, "methods")}
    expected.update("log." + n for n in registered_names(logger, "methods"))
    network = (ROOT / "src/net/runtime_adapter.inc").read_text()
    expected.update("net." + n for n in registered_names(network, "net_methods"))
    wcp = (ROOT / "src/wcp/runtime_adapter.inc").read_text()
    for table, prefix in (("wcp_methods", "wcp."), ("wcp_listener_methods", "WcpListener:"), ("wcp_session_methods", "WcpSession:")):
        expected.update(prefix + n for n in registered_names(wcp, table))
    admin = (ROOT / "src/admin/runtime_adapter.inc").read_text()
    expected.update("admin." + n for n in registered_names(admin, "admin_methods"))
    socket_exports = set(registered_names(network, "socket_methods"))
    listener = {"accept", "close", "local_address"}
    stream = {"read", "write", "shutdown_write", "close", "local_address", "peer_address"}
    udp = {"recvfrom", "send", "sendto", "close", "local_address", "peer_address"}
    require(socket_exports == listener | stream | udp, "update socket API coverage for new methods")
    for prefix, methods in (("TcpListener:", listener), ("TcpStream:", stream), ("UdpSocket:", udp)):
        expected.update(prefix + n for n in methods)
    buffer_source = (ROOT / "src/buffer/lua_api.inc").read_text()
    # Names of both tables are checked explicitly; native object exports must
    # remain visible even when their wrappers live outside runtime.c.
    expected.update("bytebuf." + n for n in registered_names(buffer_source, "bytebuf_functions"))
    expected.update("ByteBuf:" + n for n in registered_names(buffer_source, "bytebuf_methods") if not n.startswith("__"))
    for table, prefix in (("handles", "SharedHandle:"), ("writers", "WriterHandle:"), ("snapshots", "SharedSnapshot:")):
        expected.update(prefix + n for n in registered_names(shared, table))
    shared_export = shared[shared.index("int ws_shared_push_api("):]
    expected.update("shared." + n for n in re.findall(r'lua_setfield\(L,\s*-2,\s*"([^"\n]+)"\)', shared_export) if not n.startswith("__"))
    headers = set((ROOT / "src").rglob("*.h")) | set((ROOT / "clib").rglob("include/**/*.h"))
    for header in headers:
        body = re.sub(r"/\*.*?\*/", "", header.read_text(), flags=re.S)
        expected.update(re.findall(r"\b(ws_\w+)\s*\(", body))
        expected.update(re.findall(r"\btypedef\s+(?:struct|enum|union)\s+(Ws\w+)\b", body))
        expected.update(re.findall(r"\btypedef\s+[^;{}()]+?\(\s*\*\s*(Ws\w+)\s*\)", body))
    api_def = ROOT / "clib/wsio/include/wsio/api.def"
    expected.update(re.findall(r"WSIO_(?:FUNCTION\([^,]+,|VOID\()\s*(ws_\w+)", api_def.read_text()))
    model_path = ROOT / "lualib/ws/hot_model.lua"
    for owner, separator, method in re.findall(r"^function\s+(M|Realm|Context|Callback)([.:])(\w+)\s*\(", model_path.read_text(), re.M):
        prefix = {"M": "hot", "Realm": "realm", "Context": "ctx", "Callback": "callback"}[owner]
        expected.add(prefix + separator + method)
    conf_path = ROOT / "lualib/ws/conf.lua"
    conf_source = conf_path.read_text()
    conf_exports = re.findall(r"^function\s+(M|File)([.:])(\w+)\s*\(", conf_source, re.M)
    require(bool(conf_exports), "cannot locate ws.conf exports; update documentation coverage rules")
    for owner, separator, method in conf_exports:
        prefix = {"M": "conf", "File": "ConfigFile"}[owner]
        expected.add(prefix + separator + method)
    testing_path = ROOT / "lualib/ws/test.lua"
    if testing_path.is_file():
        testing_exports = re.findall(r"^function\s+(M|Context)([.:])(\w+)\s*\(", testing_path.read_text(), re.M)
        require(bool(testing_exports), "cannot locate ws.test exports; update documentation coverage rules")
        for owner, separator, method in testing_exports:
            prefix = {"M": "test", "Context": "t"}[owner]
            expected.add(prefix + separator + method)
    report_tools_path = ROOT / "src/diagnostics/report_tools.lua"
    if report_tools_path.is_file():
        report_exports = re.findall(r"^function\s+M\.(\w+)\s*\(", report_tools_path.read_text(), re.M)
        require(bool(report_exports), "cannot locate offline report helpers; update documentation coverage rules")
        expected.update("report_tools." + method for method in report_exports)
    missing = sorted(expected - names)
    require(not missing, "exported APIs missing documentation: " + ", ".join(missing))
    cli_paths = [ROOT / "src/main.c", ROOT / "src/testing/runner.c", ROOT / "src/generation/generation.c", ROOT / "src/execution/script.c", ROOT / "src/compiler/compiler.c", ROOT / "src/diagnostics/monitor.c", ROOT / "src/diagnostics/report.c"]
    cli = "\n".join(path.read_text() for path in cli_paths if path.is_file())
    cli_docs = [e for e in entries if e["category"] == "命令行"]
    for option in set(re.findall(r'"(--[a-z-]+|-h)"', cli)):
        require(any(option in e["signature"] or any(option in p["name"] for p in e["params"]) for e in cli_docs), f"CLI option missing documentation: {option}")
    # Detect newly introduced configuration-helper fields, in addition to the
    # explicit rules in AGENTS.md for callback and return-field changes.
    fields = set(re.findall(r'\bfield_(?:string|positive|boolean)\(\s*L,\s*(?:\w+|lua_gettop\(L\)),\s*"([^"\n]+)"', runtime))
    params = {p["name"].split(".")[-1] for e in entries for p in e["params"]}
    require(not (fields - params), "configuration fields missing parameter docs: " + ", ".join(sorted(fields - params)))
    implementation_sources = {path for path in (ROOT / "src").rglob("*") if path.is_file() and path.suffix in {".c", ".h", ".inc", ".js", ".lua"}}
    implementation_sources.update(path for path in (ROOT / "clib").rglob("*") if path.is_file() and (path.suffix in {".c", ".h", ".def"} or path.name == "extension.json"))
    return headers | implementation_sources | {ROOT / "vendor/libyaml/upstream.lock", ROOT / "tools/prepare_yaml.py", model_path, conf_path, testing_path} | {ROOT / e["source"] for e in entries}


def render_table(title: str, rows: list[dict], kind: str) -> str:
    if not rows:
        return f'<div class="contract-section"><h5>{title}</h5><p class="muted">' + {"params": "无显式参数。", "returns": "无直接返回值。", "errors": "无本接口专属错误；仍受所在系统的运行前提及 Lua/C 调用边界约束。"}[kind] + '</p></div>'
    if kind == "params":
        headings = ("参数 / 字段", "类型", "必填", "默认值", "说明")
        body = "".join(f'<tr><td><code>{escape(p["name"])}</code></td><td class="type">{inline(p["type"])}</td><td>{"是" if p["required"] else "否"}</td><td>{inline(p.get("default", "—"))}</td><td>{inline(p["description"])}</td></tr>' for p in rows)
    elif kind == "returns":
        headings = ("返回值 / 字段", "类型", "说明")
        body = "".join(f'<tr><td><code>{escape(p["name"])}</code></td><td class="type">{inline(p["type"])}</td><td>{inline(p["description"])}</td></tr>' for p in rows)
    else:
        headings = ("错误 / 失败方式", "说明")
        body = "".join(f'<tr><td><code>{escape(p["code"])}</code></td><td>{inline(p["description"])}</td></tr>' for p in rows)
    return f'<div class="contract-section"><h5>{title}</h5><div class="table-scroll" role="region" aria-label="{title}" tabindex="0"><table><thead><tr>' + "".join(f'<th scope="col">{h}</th>' for h in headings) + f'</tr></thead><tbody>{body}</tbody></table></div></div>'


def render_example(example: dict) -> str:
    return f'''<figure class="example"><figcaption><span>{escape(example['title'])}</span><span class="code-language">{escape(example['language'].upper())}</span><button class="copy-code" type="button" aria-label="复制代码：{escape(example['title'])}">复制</button></figcaption><pre><code class="language-{escape(example['language'].lower())}">{escape(example['code'])}</code></pre></figure>'''


def render_entry(entry: dict, system_key: str) -> str:
    identity, status = entry["id"], entry["status"]
    paragraphs = "".join(f'<p>{inline(p)}</p>' for p in entry["description"])
    notes = '<aside class="notes"><h5>约定与注意事项</h5><ul>' + "".join(f'<li>{inline(n)}</li>' for n in entry["notes"]) + '</ul></aside>' if entry["notes"] else ""
    aliases = f'<p class="aliases">别名 / 对象写法：{", ".join(f"<code>{escape(x)}</code>" for x in entry["aliases"])}</p>' if entry.get("aliases") else ""
    return f'''<article class="api-card" id="{identity}" data-api data-system="{system_key}" data-status="{status}" data-language="{escape(entry['language'])}">
<header class="api-heading"><div><span class="badge {status}">{LABELS[status]}</span><span class="api-language">{escape(entry['language'])}</span><h4>{escape(entry['name'])}</h4></div><button class="copy-link" type="button" data-target="{identity}" aria-label="复制 {escape(entry['name'])} 的链接">链接 <span aria-hidden="true">↗</span></button></header>
<p class="api-summary">{inline(entry['summary'])}</p><pre class="signature"><code>{escape(entry['signature'])}</code></pre>{aliases}<div class="description">{paragraphs}</div>
{render_table('参数', entry['params'], 'params')}{render_table('返回值', entry['returns'], 'returns')}{render_table('错误与失败方式', entry['errors'], 'errors')}{notes}
<div class="contract-section"><h5>使用样例</h5>{''.join(render_example(x) for x in entry['examples'])}</div>
<footer class="source">实现来源 <a href="../../{escape(entry['source'])}"><code>{escape(entry['source'])}</code></a></footer></article>'''


def build_html(documents: list[dict], sources: set[Path]) -> str:
    version = read_version(ROOT)
    sources = sources | {ROOT / "VERSION", ROOT / "tools/ws_version.py"}
    entries = [e for d in documents for e in d["entries"]]
    source_digest = hashlib.sha256("\n".join(str(p.relative_to(ROOT)) + ":" + hashlib.sha256(p.read_bytes()).hexdigest() for p in sorted(sources)).encode()).hexdigest()
    nav, content, system_options, system_links = [], [], [], []
    catalog = {"systems": [], "entries": [], "anchors": {}}
    for index, doc in enumerate(documents):
        key, system_id = doc["key"], "system-" + doc["key"]
        system_options.append(f'<option value="{escape(key)}"{" selected" if index == 0 else ""}>{escape(doc["system"])}</option>')
        system_links.append(f'<a href="#{system_id}">{escape(doc["system"])} <span>{len(doc["entries"])} 个功能</span></a>')
        catalog["systems"].append({"key": key, "title": doc["system"], "module": doc["module"], "count": len(doc["entries"])})
        catalog["anchors"][system_id] = key
        categories: dict[str, list] = OrderedDict()
        for entry in doc["entries"]:
            categories.setdefault(entry["category"], []).append(entry)
            catalog["entries"].append({"id": entry["id"], "name": entry["name"], "system": key, "status": entry["status"], "text": json.dumps(entry, ensure_ascii=False)})
            catalog["anchors"][entry["id"]] = key
        groups, sections = [], []
        for i, (category, items) in enumerate(categories.items()):
            catalog["anchors"][f"{system_id}-category-{i}"] = key
            links = "".join(f'<li><a href="#{e["id"]}" data-nav-api="{e["id"]}"><span>{escape(e["name"])}</span>{"<i aria-label=实验>实验</i>" if e["status"] == "experimental" else ""}</a></li>' for e in items)
            groups.append(f'<div class="nav-category"><h4>{escape(category)}</h4><ul>{links}</ul></div>')
            sections.append(f'<section class="api-category" data-category><h3 id="{system_id}-category-{i}">{escape(category)}</h3>{"".join(render_entry(e, key) for e in items)}</section>')
        nav.append(f'<details class="nav-system" data-system="{key}"><summary data-select-system="{key}"><span>{escape(doc["system"])}</span><span class="nav-count">{len(doc["entries"])}</span></summary><div class="nav-module-label">{escape(doc["module"])}</div>{"".join(groups)}</details>')
        content.append(f'<section class="api-system" id="{system_id}" data-system-section="{key}"><header class="system-heading"><p class="eyebrow">{escape(doc["system"])}</p><h2>{escape(doc["module"])}</h2><p>{inline(doc["description"])}</p></header>{"".join(sections)}</section>')
    # Template fragments are inert; only the selected system is mounted in the
    # live document. Keep source entries available offline without a fetch.
    templates = "".join(f'<template data-system-template="{escape(doc["key"])}">{system}</template>' for doc, system in zip(documents, content))
    catalog_json = json.dumps(catalog, ensure_ascii=False, separators=(",", ":")).replace("<", "\\u003c")
    error_map: dict[str, list] = {}
    for entry in entries:
        for error in entry["errors"]:
            error_map.setdefault(error["code"], []).append(entry)
    error_rows = "".join('<tr><td><code>' + escape(code) + '</code></td><td>' + " · ".join(f'<a href="#{e["id"]}">{escape(e["name"])}</a>' for e in linked) + '</td></tr>' for code, linked in sorted(error_map.items()))
    counts = {status: sum(e["status"] == status for e in entries) for status in LABELS}
    overview_example = {"title": "最小业务入口（入口目录需有 package.wd）", "language": "lua", "code": 'local module = require "ws.module"\nreturn {\n    init = function(args)\n        print("started", module.self())\n    end,\n    dispatch = function(command, value)\n        if command == "echo" then return value end\n        error("unknown command")\n    end,\n}'}
    return f'''<!doctype html>
<!-- Generated by tools/build_api_docs.py. Edit data/*.json, then run make docs. -->
<html lang="zh-CN"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><meta name="color-scheme" content="light dark"><meta name="description" content="WS API 中文参考手册：按系统、模块与功能查询 Lua API、配置、C 接口和实验模型。"><meta name="api-source-fingerprint" content="{source_digest}"><title>WS API 参考手册</title><link rel="stylesheet" href="assets/style.css"><script src="assets/app.js" defer></script></head>
<body><a class="skip-link" href="#main">跳到 API 内容</a>
<header class="topbar"><button id="menu-toggle" class="icon-button mobile-only" type="button" aria-label="打开目录" aria-controls="sidebar" aria-expanded="false">☰</button><a class="brand" href="#overview"><span class="brand-mark">WS</span><span>API 参考手册<small>{escape(version)} · Lua 5.5.1</small></span></a><div class="search-wrap"><label class="sr-only" for="search">搜索当前系统的 API、参数、错误码</label><span aria-hidden="true">⌕</span><input id="search" type="search" autocomplete="off" spellcheck="false" placeholder="搜索当前系统的 API、参数、错误码…"><kbd aria-hidden="true">/</kbd></div><button id="theme-toggle" class="icon-button" type="button" aria-label="切换深浅主题" title="切换深浅主题">◐</button></header>
<button id="backdrop" class="backdrop" type="button" aria-label="关闭目录" hidden></button>
<aside id="sidebar" class="sidebar" aria-label="API 分层目录"><div class="sidebar-top"><span>按系统浏览</span><button id="nav-toggle" type="button">全部展开</button></div><nav><a class="overview-link" href="#overview">手册概览</a><a class="overview-link" href="#conventions">通用调用约定</a>{''.join(nav)}<a class="overview-link" href="#error-index">错误码索引 ↗</a></nav><div class="sidebar-bottom">离线可用 · 无外部依赖<br><code>make docs</code> 生成 · <code>make check-docs</code> 校验</div></aside>
<main id="main" class="main"><section id="overview" class="overview" hidden><p class="eyebrow">WS RUNTIME / API REFERENCE</p><h1>WS API 参考手册</h1><p class="lead">从启动配置到模块通信、共享数据与原生扩展。选择一个系统浏览，再搜索该系统的函数、参数和错误码。</p><div class="metrics"><div><strong>{len(entries)}</strong><span>功能条目</span></div><div><strong>{len(documents)}</strong><span>系统分区</span></div><div><strong>{counts['implemented']}</strong><span>已实现条目</span></div></div><nav class="system-links" aria-label="选择 API 系统">{''.join(system_links)}</nav><aside class="scope-note"><strong>当前范围：M0 模型 + M1 首轮实现</strong><p>业务入口只有 <code>ws</code>。Lua API 已实现、内部 C 接口与实验模型分别标注。已提供 TCP/UDP NIO、池化 ByteBuf 与可按需加载的 C/WS 扩展；完整受管理 VM 热更新和多 worker 仍未实现；<code>ws.hot_model</code> 仅能在内部测试解释器运行。</p></aside>{render_example(overview_example)}</section>
<section id="conventions" class="conventions" hidden><h2>通用调用约定</h2><div class="convention-grid"><div><h3>模块与任务</h3><p>一个具名实例一个 VM。单例使用 <code>config</code>；多例精确地址使用 <code>room#17</code>，裸名仅用于业务组分发。<code>module.call/sleep</code> 只能在可挂起的框架任务中调用。</p></div><div><h3>参数与错误</h3><p><code>:</code> 表示 Lua 对象方法。参数表的“必填”表示必须显式提供；对象方法接收者由 <code>:</code> 自动传入。除明确返回 <code>nil,error</code> 的接口外，Lua 失败通过抛错表达，可用 <code>pcall</code> 捕获。</p></div><div><h3>加载与副作用</h3><p>文件顶层可以 <code>require</code> 并定义函数；module 操作和共享数据读写放到 <code>init/dispatch</code> 等普通任务中。目录 <code>package.wd</code> 是归属元数据，不是打包过程。</p></div><div><h3>版本与所有权</h3><p>共享句柄每次读最新值，快照固定同版。共享数据更新与代码热更新是独立事务。C 接口的栈、线程和内存持有约束在各条目中单独说明。</p></div></div></section>
<div id="filters" class="filterbar"><div><label for="system-filter">系统</label><select id="system-filter">{''.join(system_options)}</select></div><div class="status-filters" role="group" aria-label="按实现状态过滤"><button type="button" data-status-filter="all" aria-pressed="true">全部</button>{''.join(f'<button type="button" data-status-filter="{k}" aria-pressed="false">{v}</button>' for k,v in LABELS.items())}</div><span id="result-count" role="status" aria-live="polite">{len(documents[0]['entries'])} 个功能</span><button id="clear-filters" type="button" hidden>清除筛选</button></div>
<div id="api-content">{content[0]}</div><section id="no-results" class="no-results" hidden><h2>当前系统没有匹配的 API</h2><p>尝试函数名、参数、中文用途或错误码，也可以从左侧目录选择其他系统。</p><button id="reset-search" type="button">显示本系统全部接口</button></section>
<section id="error-index" class="error-index" hidden><p class="eyebrow">CROSS REFERENCE</p><h2>错误与失败方式索引</h2><p>点击接口名称查看发生条件和恢复方式。索引同时包含框架错误码、Lua 参数错误和 C 返回值约定，不将它们混为统一状态码。</p><div class="table-scroll" role="region" aria-label="错误码索引" tabindex="0"><table><thead><tr><th scope="col">错误 / 失败方式</th><th scope="col">相关接口</th></tr></thead><tbody>{error_rows}</tbody></table></div></section>
<footer class="page-footer"><a href="#overview">WS API 参考手册</a><span>由当前源码与 docs/api/data 生成 · {len(entries)} 个功能 · 无外部资源</span><a href="../../README.md">项目 README ↗</a></footer></main>{templates}<script type="application/json" id="api-catalog">{catalog_json}</script><div id="toast" class="toast" role="status" aria-live="polite" hidden></div><noscript><div class="noscript">JavaScript 未启用，当前仅显示默认的运行与装载系统。切换系统、打开概览或错误索引、搜索、过滤和复制功能需要 JavaScript；离线使用不需要联网。</div></noscript></body></html>
'''


class ReferenceParser(HTMLParser):
    """Separate the live DOM from inert template document fragments."""

    def __init__(self) -> None:
        super().__init__(convert_charrefs=True)
        self.scope = "active"
        self.ids: dict[str, set[str]] = {"active": set()}
        self.anchors: list[str] = []

    def handle_starttag(self, tag: str, attrs: list[tuple[str, str | None]]) -> None:
        attributes = dict(attrs)
        identity = attributes.get("id")
        if identity is not None:
            require(identity not in self.ids[self.scope], f"generated HTML contains duplicate ID in {self.scope}: {identity}")
            self.ids[self.scope].add(identity)
        href = attributes.get("href")
        if href and href.startswith("#"):
            self.anchors.append(href[1:])
        if tag == "template":
            require(self.scope == "active", "generated HTML contains nested templates")
            key = attributes.get("data-system-template")
            require(bool(key) and key != "active" and key not in self.ids, "generated HTML contains missing/duplicate system template key")
            self.scope = key
            self.ids[key] = set()

    def handle_endtag(self, tag: str) -> None:
        if tag == "template":
            require(self.scope != "active", "generated HTML contains unmatched template end")
            self.scope = "active"


def validate_html(page: str) -> None:
    parser = ReferenceParser()
    parser.feed(page)
    parser.close()
    require(parser.scope == "active", "generated HTML contains unclosed system template")
    # Each template is a separate document fragment. The default system is
    # deliberately present both in its template and in the initial live DOM.
    template_ids: set[str] = set()
    for scope, scoped_ids in parser.ids.items():
        if scope != "active":
            require(not (template_ids & scoped_ids), "generated HTML contains duplicate IDs across system templates")
            template_ids.update(scoped_ids)
    ids = set().union(*parser.ids.values())
    for anchor in parser.anchors:
        require(anchor in ids, f"broken generated anchor: #{anchor}")
    for asset in ("assets/style.css", "assets/app.js"):
        require((DOCS / asset).is_file(), f"asset missing: {asset}")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="validate coverage and fail if the generated HTML is stale")
    args = parser.parse_args()
    try:
        documents = load_documents()
        sources = check_coverage(documents)
        page = build_html(documents, sources)
        validate_html(page)
        if args.check:
            require(OUTPUT.exists() and OUTPUT.read_text(encoding="utf-8") == page, "docs/api/index.html is out of date; update API data and run make docs")
        else:
            OUTPUT.write_text(page, encoding="utf-8")
        total = sum(len(d["entries"]) for d in documents)
        print(f"API docs {'checked' if args.check else 'generated'}: {total} entries, {len(documents)} systems; exported API coverage passed")
        return 0
    except (OSError, ValueError, KeyError, TypeError) as error:
        print(f"API documentation error: {error}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
