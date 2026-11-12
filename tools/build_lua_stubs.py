#!/usr/bin/env python3
"""Generate editor-only EmmyLua/LuaLS declarations from the API reference.

Human prose stays in docs/api/data. lua_api_types.json supplies the small,
explicit type grammar that cannot safely be inferred from prose type labels.
No declaration is loaded or executed by the WS runtime.
"""
from __future__ import annotations

from build_paths import default_build_dir
import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess
import sys

ROOT = Path(__file__).resolve().parent.parent
OUTPUT = ROOT / "stubs"
MANIFEST = ROOT / "tools/lua_api_types.json"
IDENTIFIER = re.compile(r"^[A-Za-z_][A-Za-z_0-9]*$")


def require(condition, message):
    if not condition:
        raise ValueError(message)


def load_inputs():
    manifest = json.loads(MANIFEST.read_text())
    documents = [json.loads(p.read_text()) for p in sorted((ROOT / "docs/api/data").glob("*.json"))]
    entries = {entry["id"]: entry for doc in documents for entry in doc["entries"]}
    return manifest, entries


def doc_line(value):
    return str(value).replace("\r", " ").replace("\n", " ")


def type_check(value, known):
    require(isinstance(value, str) and bool(value), "empty editor type")
    require(re.fullmatch(r"[A-Za-z_0-9 .,:<>{}\[\]()|?\-'\"]+", value) is not None,
            f"invalid editor type (prose belongs in docs): {value!r}")
    # Catch misspelled named types while accepting callback parameter labels,
    # quoted string literals, generic table keys, and ordinary builtins.
    stripped = re.sub(r"'[^']*'|\"[^\"]*\"", "", value)
    for token in re.finditer(r"\b[A-Za-z_][A-Za-z_0-9]*\b", stripped):
        tail = stripped[token.end():].lstrip()
        require(token.group() in known or tail.startswith(":"), f"unknown editor type {token.group()}: {value}")


def exported_names():
    def registry(path, table, prefix):
        source = (ROOT / path).read_text()
        if path in {"src/log/log.c", "src/buffer/bytebuf.c"}:
            source += "\n" + "\n".join(p.read_text() for p in sorted((ROOT / path).parent.glob("*.inc")))
        match = re.search(r"luaL_Reg\s+" + table + r"\s*\[\]\s*=\s*\{(.*?)\}\s*;", source, re.S)
        require(match is not None, f"cannot find {path}:{table}; update stub coverage")
        return {prefix + name for name in re.findall(r'\{\s*"([^"\n]+)"\s*,', match.group(1))}
    names = registry("src/runtime.c", "methods", "module.")
    names |= registry("src/log/log.c", "methods", "log.")
    names |= registry("src/buffer/bytebuf.c", "bytebuf_functions", "bytebuf.")
    names |= registry("src/buffer/bytebuf.c", "bytebuf_methods", "ByteBuf:")
    names |= registry("src/net/runtime_adapter.inc", "net_methods", "net.")
    for table, prefix in (("wcp_methods", "wcp."), ("wcp_listener_methods", "WcpListener:"), ("wcp_session_methods", "WcpSession:")):
        names |= registry("src/wcp/runtime_adapter.inc", table, prefix)
    names |= registry("src/admin/runtime_adapter.inc", "admin_methods", "admin.")
    names |= registry("src/diagnostics/debug_tools.inc", "debug_methods", "debug.")
    socket_exports = registry("src/net/runtime_adapter.inc", "socket_methods", "")
    socket_types = {
        "TcpListener": {"accept", "close", "local_address"},
        "TcpStream": {"read", "write", "shutdown_write", "close", "local_address", "peer_address"},
        "UdpSocket": {"recvfrom", "send", "sendto", "close", "local_address", "peer_address"},
    }
    require(socket_exports == set().union(*socket_types.values()),
            "network method/type mapping changed; review Lua SDK socket capabilities")
    for owner, members in socket_types.items():
        names |= {owner + ":" + member for member in members}
    for table, prefix in (("handles", "SharedHandle:"), ("writers", "WriterHandle:"), ("snapshots", "SharedSnapshot:")):
        names |= registry("src/shared/shared.c", table, prefix)
    source = (ROOT / "src/shared/shared.c").read_text().split("int ws_shared_push_api(", 1)[1]
    names |= {"shared." + name for name in re.findall(r'lua_setfield\(L,\s*-2,\s*"([^"\n]+)"\)', source) if not name.startswith("__")}
    for file, owners in (("conf", {"M": "conf", "File": "ConfigFile"}), ("test", {"M": "test", "Context": "t"})):
        source = (ROOT / f"lualib/ws/{file}.lua").read_text()
        names |= {owners[owner] + separator + name for owner, separator, name in
                  re.findall(r"^function\s+(" + "|".join(owners) + r")([.:])(\w+)\s*\(", source, re.M)}
    return names


def render(manifest, entries):
    functions = manifest["functions"]
    known = {"nil", "any", "boolean", "string", "number", "integer", "function", "table", "thread", "userdata", "fun", "true", "false"}
    known |= set(manifest["aliases"]) | set(manifest["classes"])
    require(set(functions) == exported_names(), "stub/export mismatch: missing=" + str(sorted(exported_names() - set(functions))) +
            "; stale=" + str(sorted(set(functions) - exported_names())))
    source = json.dumps({"types": manifest, "entries": {key: entries[key] for key in sorted({spec["entry"] for spec in functions.values()} |
                        {spec["entry"] for spec in manifest["classes"].values() if "entry" in spec} |
                        {key for spec in manifest["classes"].values() for key in spec.get("extra_entries", [])})}}, ensure_ascii=False, sort_keys=True)
    digest = hashlib.sha256(source.encode()).hexdigest()
    banner = ["---@meta", "-- Generated by tools/build_lua_stubs.py. DO NOT EDIT.", f"-- API/type digest: {digest}",
              "-- Editor declarations only; never add stubs/ to a WS source_root or runtime search path.", ""]
    lines = list(banner)
    for name, value in manifest["aliases"].items():
        type_check(value, known)
        lines += [f"---@alias {name} {value}"]
    lines.append("")
    for name, spec in manifest["classes"].items():
        require(IDENTIFIER.fullmatch(name), f"invalid class {name}")
        entry = entries.get(spec.get("entry"), {})
        lines += ["---" + doc_line(entry.get("summary", spec.get("description", name))), f"---@class {name}"]
        rows = {row["name"]: row for row in entry.get(spec.get("rows", "params"), [])}
        for key in spec.get("extra_entries", []):
            rows.update({row["name"]: row for row in entries[key][spec.get("rows", "params")]})
        if entry:
            prefix = spec.get("prefix", "")
            expected_fields = {key[len(prefix):] for key in rows if key.startswith(prefix) and
                               IDENTIFIER.fullmatch(key[len(prefix):])}
            expected_fields -= set(spec.get("exclude_fields", []))
            require(expected_fields == set(spec.get("fields", {})), f"{name}: documented fields/type mapping differ; update lua_api_types.json")
        for field, value in spec.get("fields", {}).items():
            type_check(value, known)
            row = rows.get(spec.get("prefix", "") + field, {})
            detail = row.get("description", "")
            if "default" in row:
                detail += " 默认：" + row["default"] + "。"
            lines += [(f"---@field {field} {value} " + doc_line(detail)).rstrip()]
        lines += [f"local {name} = {{}}", ""]
    output = {"types.lua": "\n".join(lines)}
    grouped = {name: [] for name in manifest["modules"]}
    for api, spec in functions.items():
        require(spec["entry"] in entries, f"missing documentation for {api}")
        entry = entries[spec["entry"]]
        require(spec.get("documented_signature") == entry["signature"], f"{api}: documentation signature changed; review lua_api_types.json types/signature")
        require(api == entry["name"] or api in entry.get("aliases", []) or api in entry["name"].split(" / "),
                f"{api} does not match documentation {entry['name']}")
        params = spec["params"]
        require(all(IDENTIFIER.fullmatch(name) or name == "..." for name, _ in params), f"invalid parameter in {api}")
        require(not any(name == "..." for name, _ in params[:-1]), f"non-final varargs in {api}")
        for _, value in params:
            type_check(value, known)
        for value, _ in spec["returns"]:
            type_check(value, known)
        comments = ["---" + doc_line(entry["summary"])]
        comments += ["---" + doc_line(p) for p in entry["description"]]
        comments += ["---前提/限制：" + doc_line(p) for p in entry["notes"]]
        comments += ["---失败：" + doc_line(p["code"] + "：" + p["description"]) for p in entry["errors"]]
        comments += [f"---离线完整说明：docs/api/index.html#{entry['id']}", f"---API: {api}"]
        rows = {row["name"].split(",")[0]: row for row in entry["params"]}
        for name, value in params:
            row = rows.get(name, {})
            detail = row.get("description", "")
            if "default" in row:
                detail += " 默认：" + row["default"] + "。"
            comments += [f"---@param {name} {value} " + doc_line(detail)]
        comments += [f"---@return {value} {name}" for value, name in spec["returns"]]
        owner, separator, member = re.fullmatch(r"(\w+)([.:])(\w+)", api).groups()
        target = "M" if separator == "." else manifest["owners"][owner]
        comments += [f"function {target}{separator}{member}({', '.join(name for name, _ in params)}) end", ""]
        grouped[spec["module"]] += comments
    for module, module_lines in grouped.items():
        content = list(banner)
        # A named @meta resolves require('ws.module') without changing runtime.path.
        content[0] = f"---@meta ws.{module}"
        content += ["---@class " + manifest["modules"][module], "local M = {}", ""]
        for owner in sorted({manifest["owners"][api.split(":")[0]] for api, spec in functions.items() if spec["module"] == module and ":" in api}):
            content += [f"---@type {owner}", f"local {owner} = {{}}", ""]
        content += module_lines + ["return M", ""]
        output[f"ws/{module}.lua"] = "\n".join(content)
    return output


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="fail if generated files or export coverage are stale")
    parser.add_argument("--lua", type=Path, help="Lua executable used to syntax-check without executing the stubs")
    args = parser.parse_args()
    try:
        output = render(*load_inputs())
        generated = {p.relative_to(OUTPUT).as_posix() for p in OUTPUT.rglob("*.lua")}
        require(not generated - set(output), "unexpected stale stub files: " + ", ".join(sorted(generated - set(output))))
        for name, content in output.items():
            path = OUTPUT / name
            if args.check:
                require(path.is_file() and path.read_text() == content, f"{path.relative_to(ROOT)} is stale; run make stubs")
            else:
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_text(content)
        lua = args.lua or default_build_dir() / "tools/lua"
        require(lua.is_file(), f"Lua syntax checker missing: {lua}; build the internal Lua tool or use --lua")
        # Supply paths as Lua decimal-escaped string literals. There is no
        # script argument: Lua must only compile each declaration, never run it.
        # This also works with Lua versions treating '-- -' as a literal file.
        paths = ["\"" + "".join("\\%03d" % byte for byte in str(OUTPUT / name).encode()) + "\"" for name in output]
        script = "for _,p in ipairs({" + ",".join(paths) + "}) do local f,e=loadfile(p); if not f then error(e) end end"
        result = subprocess.run([str(lua.resolve()), "-e", script], cwd=ROOT,
                                input="", text=True, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        require(result.returncode == 0, "generated Lua syntax check failed: " + result.stderr)
        print(f"Lua editor declarations {'checked' if args.check else 'generated'}: {len(output)} files, {len(load_inputs()[0]['functions'])} APIs")
    except (ValueError, KeyError, OSError, json.JSONDecodeError) as error:
        print(f"Lua stub error: {error}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
