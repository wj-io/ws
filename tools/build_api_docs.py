#!/usr/bin/env python3
# -*- coding: utf-8 -*-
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
# Top-level navigation groups. The first entry is the recommended reading order.
# Every data file must appear exactly once; load_documents() enforces this so a
# new system cannot silently disappear from the navigation.
GROUPS = OrderedDict((
    ("start", {
        "title": "入门与扩展指南",
        "hint": "先分清 VM 内类库与具名 module，再按步骤添加扩展。",
        "systems": ("extension_guide", "lualib"),
    }),
    ("runtime", {
        "title": "运行时、装载与管理",
        "hint": "进程入口、启动配置、module 运行框架、管理入口与源码来源。",
        "systems": ("runtime", "runtime_controls", "module", "loader_provenance", "admin", "cache"),
    }),
    ("libs", {
        "title": "基础类库（VM 内 require）",
        "hint": "在调用者自己的 VM 中直接执行；不创建独立实例、MQ 或监督生命周期。",
        "systems": ("conf", "json", "shared", "log", "bytebuf", "net", "http", "wcp", "debug", "mysql", "redis"),
    }),
    ("modules", {
        "title": "系统 module（module.load 具名实例）",
        "hint": "有独立 VM、实例名、MQ 路由与 stop/restart 生命周期的模块。",
        "systems": ("native_modules", "telnet_debug", "http_debug", "http_server"),
    }),
    ("tooling", {
        "title": "开发工具链与诊断",
        "hint": "编译、生成、测试、诊断、调试等命令行与开发期接口。",
        "systems": ("language_compiler", "script", "generation", "testing", "diagnostics", "debugger"),
    }),
    ("native", {
        "title": "原生 C 接口与能力库",
        "hint": "宿主内部 ABI、原生 module SDK 与独立 C 能力库；不是业务 Lua API。",
        "systems": ("native", "native_log_controls", "framework_extensions"),
    }),
    ("experimental", {
        "title": "实验与内部模型",
        "hint": "用于验证语义的实验入口，不承诺稳定业务 API。",
        "systems": ("model",),
    }),
))
ORDER = {name: i for i, name in enumerate(name for group in GROUPS.values() for name in group["systems"])}
GROUP_OF = {name: key for key, group in GROUPS.items() for name in group["systems"]}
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
        require(path.stem in ORDER, f"{path.name}: system is not assigned to a navigation group")
        doc["key"] = path.stem
        doc["group"] = GROUP_OF[path.stem]
        intro = doc.get("intro")
        if intro is not None:
            require(isinstance(intro, dict), f"{path.name}: intro must be an object")
            require(isinstance(intro.get("entry"), str) and bool(intro["entry"].strip()), f"{path.name}: intro.entry required")
            for key in ("when", "requires"):
                require(isinstance(intro.get(key), list) and all(isinstance(x, str) and x.strip() for x in intro[key]), f"{path.name}: intro.{key} must be a string array")
                require(bool(intro[key]), f"{path.name}: intro.{key} is empty")
            related = intro.get("related", [])
            require(isinstance(related, list) and all(isinstance(x, str) for x in related), f"{path.name}: intro.related must be a string array")
            require(all(key in ORDER for key in related), f"{path.name}: intro.related references an unknown system")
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
    debug = (ROOT / "src/diagnostics/debug_tools.inc").read_text()
    expected.update("debug." + n for n in registered_names(debug, "debug_methods"))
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


def render_intro(doc: dict, titles: dict[str, str]) -> str:
    """Render the optional system-level entry/when/requires/related panel."""
    intro = doc.get("intro")
    if not intro:
        return ""
    when = "".join(f"<li>{inline(x)}</li>" for x in intro["when"])
    requires = "".join(f"<li>{inline(x)}</li>" for x in intro["requires"])
    related = " · ".join(f'<a href="#system-{escape(key)}">{escape(titles[key])}</a>' for key in intro.get("related", []))
    related_block = f'<div class="intro-col"><h3>相关系统</h3><p class="intro-links">{related}</p></div>' if related else ""
    return f'''<aside class="system-intro"><div class="intro-entry"><h3>从哪里进入</h3><pre><code>{escape(intro["entry"])}</code></pre></div><div class="intro-col"><h3>何时使用</h3><ul>{when}</ul></div><div class="intro-col"><h3>前置条件</h3><ul>{requires}</ul></div>{related_block}</aside>'''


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
    content, system_options = [], []
    nav_groups = OrderedDict((group, []) for group in GROUPS)
    link_groups = OrderedDict((group, []) for group in GROUPS)
    titles = {doc["key"]: doc["system"] for doc in documents}
    catalog = {"systems": [], "entries": [], "anchors": {}}
    for index, doc in enumerate(documents):
        key, system_id, group_key = doc["key"], "system-" + doc["key"], doc["group"]
        group = GROUPS[group_key]
        system_options.append(f'<option value="{escape(key)}"{" selected" if index == 0 else ""}>{escape(doc["system"])}</option>')
        link_groups[group_key].append(f'<a href="#{system_id}">{escape(doc["system"])} <span>{len(doc["entries"])} 个功能</span></a>')
        catalog["systems"].append({"key": key, "title": doc["system"], "module": doc["module"], "group": group_key, "group_title": group["title"], "count": len(doc["entries"])})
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
        nav_groups[group_key].append(f'<details class="nav-system" data-system="{key}"><summary data-select-system="{key}"><span>{escape(doc["system"])}</span><span class="nav-count">{len(doc["entries"])}</span></summary><div class="nav-module-label">{escape(doc["module"])}</div>{"".join(groups)}</details>')
        content.append(f'<section class="api-system" id="{system_id}" data-system-section="{key}"><header class="system-heading"><p class="eyebrow">{escape(group["title"])} / {escape(doc["system"])}</p><h2>{escape(doc["module"])}</h2><p>{inline(doc["description"])}</p></header>{render_intro(doc, titles)}{"".join(sections)}</section>')
    nav = "".join(f'<div class="nav-group" data-group="{key}"><div class="nav-group-head"><h4>{escape(group["title"])}</h4><p>{escape(group["hint"])}</p></div>{"".join(items)}</div>' for key, group in GROUPS.items() for items in (nav_groups[key],))
    system_links = "".join(f'<section class="system-group" data-group="{key}"><div class="system-group-head"><h3>{escape(group["title"])}<span>{sum(len(doc["entries"]) for doc in documents if doc["group"] == key)} 个功能</span></h3><p>{escape(group["hint"])}</p></div><nav class="system-links" aria-label="{escape(group["title"])}">{"".join(link_groups[key])}</nav></section>' for key, group in GROUPS.items() if link_groups[key])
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
<aside id="sidebar" class="sidebar" aria-label="API 分层目录"><div class="sidebar-top"><span>按系统浏览</span><button id="nav-toggle" type="button">全部展开</button></div><nav><a class="overview-link" href="#overview">手册概览</a><a class="overview-link" href="#conventions">通用调用约定</a>{nav}<a class="overview-link" href="#error-index">错误码索引 ↗</a></nav><div class="sidebar-bottom">离线可用 · 无外部依赖<br><code>make docs</code> 生成 · <code>make check-docs</code> 校验</div></aside>
<main id="main" class="main"><section id="overview" class="overview" hidden><p class="eyebrow">WS RUNTIME / API REFERENCE</p><h1>WS API 参考手册</h1><p class="lead">先分清一个 API 属于哪一层，再查它的完整签名、每个参数、返回值、失败方式和可运行样例。基础类库在调用者 VM 内 <code>require</code>；系统 module 通过 <code>module.load</code> 成为独立实例；命令行和 C 接口是另外两类边界。</p><div class="metrics"><div><strong>{len(entries)}</strong><span>功能条目</span></div><div><strong>{len(documents)}</strong><span>系统分区</span></div><div><strong>{counts['implemented']}</strong><span>已实现条目</span></div></div>
<section class="layer-model"><h2>三层 API 模型</h2><p class="section-lead">同一个进程里可以同时出现三层能力。它们不是同一种“模块”，调用方式、实例身份、错误边界和扩展流程都不同。</p><div class="layer-grid">
<article class="layer-card"><span class="layer-no">1</span><h3>基础类库</h3><p class="layer-tag">local net = require "ws.net"</p><ul><li>代码在调用者自己的 VM 内执行。</li><li>没有独立实例名、MQ 路由或自动重启。</li><li>每个 VM 惰性初始化并缓存导出；失败直接抛 Lua 错误。</li><li>适合配置、日志、共享数据、ByteBuf、TCP/UDP、HTTP 等基础能力。</li></ul><p class="layer-more">代表系统：<a href="#system-conf">配置</a> · <a href="#system-log">日志</a> · <a href="#system-shared">共享数据</a> · <a href="#system-net">网络</a> · <a href="#system-http">HTTP</a></p></article>
<article class="layer-card"><span class="layer-no">2</span><h3>系统 module</h3><p class="layer-tag">local name = module.load("ws.counter", {{args = ...}})</p><ul><li>独立 VM、实例名、MQ 信箱和监督生命周期。</li><li>用 <code>module.call</code> / <code>module.send</code> 跨实例通信。</li><li>加载等待 READY，可显式 stop/restart；单例与多例由定义固定。</li><li>适合需要隔离、路由、队列、重启或独立管理入口的业务组件。</li></ul><p class="layer-more">代表系统：<a href="#system-native_modules">原生 module 装载</a> · <a href="#system-telnet_debug">Telnet</a> · <a href="#system-http_debug">Web 调试</a> · <a href="#system-http_server">HTTP 适配</a></p></article>
<article class="layer-card"><span class="layer-no">3</span><h3>工具链与原生边界</h3><p class="layer-tag">ws check / ws test / #include "native/ws_native.h"</p><ul><li>命令行工具负责编译、生成、测试、诊断和调试。</li><li>C 内部接口与原生 module SDK 使用版本化 ABI，不是业务 Lua API。</li><li><code>clib/*/extension.json</code> 登记独立纯 C 能力库，需宿主适配器才能暴露 WS 接口。</li></ul><p class="layer-more">代表系统：<a href="#system-language_compiler">语言编译</a> · <a href="#system-testing">测试</a> · <a href="#system-native">原生 C 接口</a> · <a href="#system-framework_extensions">能力库</a></p></article>
</div></section>
<section class="choose-model"><h2>两类扩展：加类库，还是加 module？</h2><p class="section-lead">这是最容易混淆的地方。先问“新代码需不需要独立实例”，再决定放 <code>lualib/</code> 还是 <code>modules/</code>。</p><div class="compare-grid">
<article class="compare-card"><h3>要一个函数库 → 加类库</h3><p>业务只想 <code>local codec = require("mycodec.core")</code> 直接调用，不需要实例名、MQ、队列或重启策略。</p><ol><li>建 <code>lualib/&lt;package&gt;/</code> 和 <code>library.json</code>。</li><li>选 <code>kind="c"</code>、<code>"ws"</code> 或 <code>"lua"</code>，提供真实实现和 <code>.wd</code> 声明。</li><li>运行 <code>make</code>；声明自动进入 SDK 和 VSIX。</li></ol><a class="cta" href="#guide-add-lualib">按步骤添加类库 →</a></article>
<article class="compare-card"><h3>要一个独立实例 → 加具名 module</h3><p>业务需要独立 VM、精确地址（<code>room#17</code>）、MQ 背压、监督重启或管理入口。</p><ol><li>WS：建 <code>modules/ws/&lt;base&gt;/{{package.wd,main.ws}}</code>；C：建 <code>modules/c/&lt;base&gt;/module.c</code>。</li><li>构建到 <code>BUILD/modules/{{ws,c}}/&lt;base&gt;</code>。</li><li>配置 <code>module_paths</code>，运行时 <code>module.load("ws.&lt;base&gt;")</code>。</li></ol><a class="cta" href="#guide-add-ws-module">添加 WS module →</a> <a class="cta" href="#guide-add-c-module">添加 C module →</a></article>
</div><aside class="boundary-note"><strong>第三个选项：纯 C 能力库。</strong>它既不是 VM 内类库，也不是具名 module，而是通过 <code>clib/&lt;lib&gt;/extension.json</code> 和 <code>ws_extension_entry_v1</code> 注册的独立共享库，需要宿主适配器才能暴露 WS 接口。<a href="#guide-add-capability">查看能力库边界 →</a></aside></section>
<section class="task-map"><h2>按目标找入口</h2><div class="table-scroll"><table><thead><tr><th scope="col">我要做什么</th><th scope="col">先看</th></tr></thead><tbody><tr><td>启动进程、写启动配置、理解业务入口</td><td><a href="#system-runtime">运行与装载</a> · <a href="#system-conf">配置</a></td></tr><tr><td>在当前 VM 内使用网络、HTTP、共享数据、日志或二进制缓冲</td><td><a href="#system-net">网络</a> · <a href="#system-http">HTTP</a> · <a href="#system-shared">共享数据</a> · <a href="#system-log">日志</a> · <a href="#system-bytebuf">ByteBuf</a></td></tr><tr><td>跨实例发送请求或管理 module 生命周期</td><td><a href="#system-module">ws.module</a> · <a href="#system-native_modules">原生 module 装载</a></td></tr><tr><td>添加一个可在当前 VM 直接调用的函数库</td><td><a href="#guide-add-lualib">添加类库</a> · <a href="#system-lualib">类库扩展参考</a></td></tr><tr><td>添加一个有独立实例和 MQ 的模块</td><td><a href="#guide-add-ws-module">WS module</a> · <a href="#guide-add-c-module">C module</a></td></tr><tr><td>编译、测试、生成、诊断或调试</td><td><a href="#system-language_compiler">语言编译</a> · <a href="#system-testing">测试</a> · <a href="#system-diagnostics">诊断</a> · <a href="#system-debugger">调试</a></td></tr><tr><td>实现原生扩展或核对 ABI/所有权</td><td><a href="#system-native">C 内部接口</a> · <a href="#system-framework_extensions">框架扩展</a></td></tr></tbody></table></div></section>
<section class="system-groups"><h2>按分类浏览全部系统</h2>{system_links}</section>
<aside class="scope-note"><strong>当前范围：M0 模型 + M1 首轮实现</strong><p>业务入口只有 <code>ws</code>。Lua API 已实现、内部 C 接口与实验模型分别标注。已提供 TCP/UDP NIO、池化 ByteBuf 与可按需加载的 C/WS 扩展；完整受管理 VM 热更新和多 worker 仍未实现；<code>ws.hot_model</code> 仅能在内部测试解释器运行。</p></aside>{render_example(overview_example)}</section>
<section id="conventions" class="conventions" hidden><h2>通用调用约定</h2><p class="section-lead">下面的规则适用于全部条目。具体接口若有更严格的限制，以接口自己的“参数 / 返回值 / 错误 / 约定与注意事项”为准。</p><div class="convention-grid">
<div><h3>状态标签</h3><p><span class="badge implemented">已实现</span> 可在当前构建使用；<span class="badge internal">内部接口</span> 不承诺稳定宿主 ABI；<span class="badge experimental">实验模型</span> 只在内部测试解释器运行，不是业务 API。</p></div>
<div><h3>如何读参数表</h3><p>“必填=是”表示调用时必须显式传入；“默认值”只在该参数省略时生效，不等于业务推荐值。字段按 <code>options.timeout_ms</code> 这种点路径列出时，表示嵌套在 <code>options</code> 表里。对象方法的接收者由 <code>:</code> 自动传入，不出现在参数表中。</p></div>
<div><h3>签名记号</h3><p><code>fn(a, b)</code> 是调用；<code>→</code> 后是返回值；<code>|</code> 表示联合类型；<code>[]</code> 是数组；<code>?</code> 或 <code>|nil</code> 表示可为空；<code>...</code> 是可变参数或剩余返回值。值类型以 <code>.wd</code> 声明和接口表为准，不以示例中的单个值推断。</p></div>
<div><h3>调用形式</h3><p><code>M.fn(...)</code> 是普通函数；<code>obj:method(...)</code> 是对象方法。Lua 兼容片段可直接运行；WS 源码需要显式类型声明并通过 <code>ws check/build</code>。文档中的 Lua 片段不自动等于严格 WS 类型检查通过。</p></div>
<div><h3>返回值与错误</h3><p>先看“返回值”表：有的接口成功返回 <code>true</code>，有的返回对象，有的返回 <code>nil,error</code>。除条目明确写为 <code>nil,error</code> 的情况外，Lua 失败通过抛错表达，可用 <code>pcall</code> 捕获。框架错误码是稳定诊断文本，不代表统一状态码；不要只比较字符串前缀就假定所有失败都可重试。</p></div>
<div><h3>异步与 yield</h3><p>标为“可 yield”的接口只能在框架调度的 managed Task（如 <code>init</code>、<code>dispatch</code>、已调度子任务）中调用；源码加载/prepare、普通 coroutine 和不可 yield 的 C 回调中禁止。yield 表示等待完成，成功后恢复原调用栈，不会重放旧请求。被接纳不等于业务完成；超时也不证明对方没有执行副作用。</p></div>
<div><h3>单位、索引与所有权</h3><p>时间默认以毫秒（<code>_ms</code>）计；容量/长度以字节计；ByteBuf 的读写索引是 0-based，Lua table 是 1-based；C 栈索引是 1-based 或负相对索引。标为“借用”的指针只在回调/调用期间有效；标为“拥有”的句柄需要按条目说明 close/release。句柄和原生对象不能跨 VM 保存。</p></div>
<div><h3>加载期与副作用</h3><p>文件顶层可以 <code>require</code> 并定义函数；module 操作、共享数据读写、网络等待和配置发布放到 <code>init</code>/<code>dispatch</code> 或已调度任务。目录 <code>package.wd</code> 是归属和接口元数据，不是打包过程。启动配置是受信任的启动代码，业务文件仍由受控 loader 加载。</p></div>
</div>
<h3 class="subhead">常用参数名速查</h3><div class="table-scroll"><table><thead><tr><th scope="col">名称</th><th scope="col">含义与边界</th></tr></thead><tbody><tr><td><code>target / instance_name</code></td><td>精确实例地址，例如 <code>config</code>、<code>room#17</code>。多例裸名只用于按定义组分发；不是进程 PID，也不能用来判断重启世代。</td></tr><tr><td><code>name / module_name</code></td><td>逻辑名或精确实例名。具名 module 用 <code>c.&lt;base&gt;</code>/<code>ws.&lt;base&gt;</code>；类库名不能覆盖标准库或 <code>ws.*</code>。</td></tr><tr><td><code>path / filename</code></td><td>配置或脚本路径。相对路径的基准由接口说明指定（通常是运行配置目录）；不是业务源码搜索根。</td></tr><tr><td><code>timeout_ms / delay_ms</code></td><td>毫秒。0 常表示使用默认值或立即到期，负数通常非法；超时只结束等待，不承诺撤销业务副作用。</td></tr><tr><td><code>max_bytes / max_payload</code></td><td>本次操作或消息的上限字节。超限通常返回背压/限额错误，不代表请求已执行。</td></tr><tr><td><code>options / config</code></td><td>选项表。未知字段通常拒绝；表会被复制还是保留引用、是否允许回调，见对应条目。</td></tr><tr><td><code>endian</code></td><td>仅 <code>"be"</code>（大端）或 <code>"le"</code>（小端）；省略时使用接口默认值。</td></tr><tr><td><code>index / offset / length</code></td><td>ByteBuf 字节位置为 0-based，长度单位是字节；越界或非法范围通常抛参数错误。</td></tr><tr><td><code>buffer / ByteBuf</code></td><td>原生有界字节缓冲。跨 VM 传递时通常是只读快照；来源后续修改采用 COW，close 来源不会撤销已接纳快照。</td></tr><tr><td><code>L / context / capacity</code></td><td>C 接口参数：<code>L</code> 是当前 <code>lua_State*</code>，<code>context</code> 是回调借用上下文，<code>capacity</code> 是调用者提供的错误缓冲字节数。只能由 owner 线程访问。</td></tr><tr><td><code>profiles / args</code></td><td>类库允许的加载环境（server/test/run/gen/config）或 module 启动参数表。profile 是装载规则，不是操作系统沙箱。</td></tr></tbody></table></div>
<aside class="scope-note"><strong>扩展边界再强调一次。</strong><p>类库、具名 module、纯 C 能力库是三套不同机制，清单、构建产物、装载入口和 SDK 归属都不同。完整对照见 <a href="#guide-extension-types">类库与具名 module 的区别</a>；动手前先看 <a href="#guide-choose-extension">扩展选型清单</a>。</p></aside></section>
<div id="filters" class="filterbar"><div><label for="system-filter">系统</label><select id="system-filter">{''.join(system_options)}</select></div><div class="status-filters" role="group" aria-label="按实现状态过滤"><button type="button" data-status-filter="all" aria-pressed="true">全部</button>{''.join(f'<button type="button" data-status-filter="{k}" aria-pressed="false">{v}</button>' for k,v in LABELS.items())}</div><span id="result-count" role="status" aria-live="polite">{len(documents[0]['entries'])} 个功能</span><button id="clear-filters" type="button" hidden>清除筛选</button></div>
<div id="api-content">{content[0]}</div><section id="no-results" class="no-results" hidden><h2>当前系统没有匹配的 API</h2><p>尝试函数名、参数、中文用途或错误码，也可以从左侧目录选择其他系统。</p><button id="reset-search" type="button">显示本系统全部接口</button></section>
<section id="error-index" class="error-index" hidden><p class="eyebrow">CROSS REFERENCE</p><h2>错误与失败方式索引</h2><p>点击接口名称查看发生条件和恢复方式。索引同时包含框架错误码、Lua 参数错误和 C 返回值约定，不将它们混为统一状态码。</p><div class="table-scroll" role="region" aria-label="错误码索引" tabindex="0"><table><thead><tr><th scope="col">错误 / 失败方式</th><th scope="col">相关接口</th></tr></thead><tbody>{error_rows}</tbody></table></div></section>
<footer class="page-footer"><a href="#overview">WS API 参考手册</a><span>由当前源码与 docs/api/data 生成 · {len(entries)} 个功能 · 无外部资源</span><a href="../../README.md">项目 README ↗</a></footer></main>{templates}<script type="application/json" id="api-catalog">{catalog_json}</script><div id="toast" class="toast" role="status" aria-live="polite" hidden></div><noscript><div class="noscript">JavaScript 未启用，当前仅显示默认的扩展开发指南。切换系统、打开概览或错误索引、搜索、过滤和复制功能需要 JavaScript；离线使用不需要联网。</div></noscript></body></html>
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
