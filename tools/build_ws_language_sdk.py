#!/usr/bin/env python3
"""Generate WS compiler declarations from the runtime API data.

The editor map is an input grammar, not source code: every supported construct
is translated explicitly, and unknown constructs fail generation. These files
are compiler inputs only and must never be emitted or loaded by a business VM.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import sys
import tempfile

import build_lua_stubs
from ws_lualib import discover, catalog_data
from framework_extensions import discover as discover_framework, catalog_data as framework_data, HOST_BINDINGS
from ws_version import read_version

ROOT = Path(__file__).resolve().parent.parent
OUTPUT = ROOT / "language/sdk"
IDENTIFIER = re.compile(r"^[A-Za-z_][A-Za-z_0-9]*$")

# Literal string unions use the WS core's enum syntax inherited from its fork,
# rather than TypeScript/EmmyLua string-literal type syntax.
# These values are reviewed against the corresponding native/Lua validators.
ENUMS = {
    "WsLogLevel": ["debug", "info", "warn", "error"],
    "WsProtocol": ["lua"],
    "WsLogOutputType": ["console", "file"],
    "WsLogStream": ["stderr", "stdout"],
    "WsLogInterval": ["none", "hour", "day"],
    "WsConfigFormat": ["ini", "yaml"],
    "WsTestBenchKind": ["micro", "rpc"],
    "WsTestRunKind": ["case", "bench"],
    "WsInstanceMode": ["singleton", "multiple"],
    "WsRoutingMode": ["push", "pull"],
    "WsRoutingStrategy": ["round_robin", "least_traffic", "least_load"],
    "WsByteOrder": ["be", "le"],
}
FIELD_OVERRIDES = {
    ("WsConsumeOptions", "protocol"): "WsProtocol|nil",
    ("WsLogOutput", "type"): "WsLogOutputType|nil",
    ("WsLogOutput", "stream"): "WsLogStream|nil",
    ("WsLogOutput", "interval"): "WsLogInterval|nil",
    ("WsConfigOptions", "format"): "WsConfigFormat|nil",
    ("WsConfigOptions", "validate"): "fun(candidate:table):boolean|nil,string...",
    ("WsTestBenchOptions", "kind"): "WsTestBenchKind|nil",
    ("WsModuleDefinition", "instance_mode"): "WsInstanceMode|nil",
    ("WsRoutingPolicy", "mode"): "WsRoutingMode|nil",
    ("WsRoutingPolicy", "strategy"): "WsRoutingStrategy|nil",
    ("WsModuleLoadOptions", "args"): "table<string,any>|nil",
}
USERDATA = {"WsSharedHandle", "WsSharedWriter", "WsSharedSnapshot", "WsSharedView",
            "WsByteBuf", "WsTcpListener", "WsTcpStream", "WsUdpSocket"}


def require(condition, message):
    if not condition:
        raise ValueError(message)


def split_top(text, separator):
    result, start, depth = [], 0, 0
    for index, char in enumerate(text):
        if char in "(<[{":
            depth += 1
        elif char in ")>]}":
            depth -= 1
        elif char == separator and depth == 0:
            result.append(text[start:index].strip())
            start = index + 1
    require(depth == 0, f"unbalanced editor type: {text}")
    result.append(text[start:].strip())
    return result


def translate_type(value, known, prefix=""):
    value = value.strip()
    if value.endswith("...") and not value.startswith("fun("):
        return translate_type(value[:-3], known, prefix) + "..."
    if value.startswith("fun("):
        depth, stop = 0, None
        for index, char in enumerate(value[3:], 3):
            if char == "(":
                depth += 1
            elif char == ")":
                depth -= 1
                if depth == 0:
                    stop = index
                    break
        require(stop is not None, f"invalid callback type: {value}")
        arguments = []
        for item in split_top(value[4:stop], ",") if value[4:stop] else []:
            parts = split_top(item, ":")
            require(len(parts) == 2, f"callback argument must be named: {item}")
            name, typ = parts
            require(IDENTIFIER.fullmatch(name) or name == "...", f"invalid callback argument: {name}")
            arguments.append(f"{name}: {translate_type(typ, known, prefix)}")
        suffix = value[stop + 1:]
        require(not suffix or suffix.startswith(":"), f"unsupported callback suffix: {suffix}")
        returns = ", ".join(translate_type(item, known, prefix) for item in split_top(suffix[1:], ",")) if suffix else ""
        return "(function(" + ", ".join(arguments) + ")" + (": " + returns if returns else "") + ")"
    parts = split_top(value, "|")
    if len(parts) > 1:
        return " | ".join(translate_type(part, known, prefix) for part in parts)
    if value.endswith("[]"):
        return "{" + translate_type(value[:-2], known, prefix) + "}"
    if value.startswith("table<") and value.endswith(">"):
        parts = split_top(value[6:-1], ",")
        require(len(parts) == 2, f"unsupported table type: {value}")
        return "{" + translate_type(parts[0], known, prefix) + ": " + translate_type(parts[1], known, prefix) + "}"
    require(value in known or value in {"nil", "any", "boolean", "number", "integer", "string", "table"},
            f"unsupported/unmapped SDK type: {value}")
    return prefix + value if value in known else value


def parameter_optional(name, entry):
    # Documentation is authoritative for omitted arguments; nil is also valid
    # in required slots such as log.set_name_level(nil, nil).
    for row in entry["params"]:
        aliases = [part.strip() for part in row["name"].split(",")]
        if name in aliases or (name == "enabled" and "enabled_or_nil" in aliases):
            return not row["required"]
    raise ValueError(f"parameter {name} not mapped to documented rows in {entry['id']}")


def function_type(api, spec, entry, manifest, known, prefix=""):
    params = []
    if ":" in api:
        owner = manifest["owners"][api.split(":")[0]]
        params.append("self: " + prefix + owner)
    for name, value in spec["params"]:
        if spec["module"] == "module" and name == "protocol":
            value = "WsProtocol"
        if api == "test._run" and name == "kind":
            value = "WsTestRunKind"
        if api == "t:eventually" and name == "predicate":
            value = "fun():boolean|nil,any..."
        if api in {"module.spawn_child", "t:raises"} and name == "fn":
            value = "fun(...:any):any..." if api == "module.spawn_child" else "fun():any..."
        if name == "...":
            params.append("...: " + translate_type(value, known, prefix))
        else:
            optional = parameter_optional(name, entry)
            params.append(name + ("?" if optional else "") + ": " + translate_type(value, known, prefix))
    returns = []
    for value, name in spec["returns"]:
        returns.append(translate_type(value, known, prefix) + ("..." if name == "..." else ""))
    return "function(" + ", ".join(params) + ")" + (": " + ", ".join(returns) if returns else "")


def comment(value):
    return "---" + str(value).replace("\r", " ").replace("\n", " ")


def documentation(api, spec, entry):
    """Keep editor documentation in EmmyLua form beside native WS types."""
    lines = [comment(entry["summary"])]
    lines += [comment(value) for value in entry["description"]]
    lines += [comment("前提/限制：" + value) for value in entry["notes"]]
    lines += [comment("失败：" + value["code"] + "：" + value["description"]) for value in entry["errors"]]
    lines.append(comment("API: " + api))
    rows = {row["name"].split(",")[0]: row for row in entry["params"]}
    for name, value in spec["params"]:
        row = rows.get(name, {})
        detail = row.get("description", "")
        if "default" in row:
            detail += " 默认：" + row["default"] + "。"
        lines.append(f"---@param {name} {value} " + build_lua_stubs.doc_line(detail))
    returns = {row["name"]: row for row in entry["returns"]}
    lines += [f"---@return {value} {name} " + build_lua_stubs.doc_line(returns.get(name, {}).get("description", "")) for value, name in spec["returns"]]
    return [line.rstrip() for line in lines]


def _masked_declaration(source):
    """Hide Lua literals/comments without moving offsets; not a WS parser."""
    result = list(source)
    offset = 0
    while offset < len(source):
        start = offset
        is_comment = source.startswith("--", offset)
        content = offset + 2 if is_comment else offset
        long = re.match(r"\[(=*)\[", source[content:])
        if long:
            stop = source.find("]" + long[1] + "]", content + len(long[0]))
            offset = len(source) if stop < 0 else stop + len(long[1]) + 2
        elif is_comment:
            stop = source.find("\n", offset)
            offset = len(source) if stop < 0 else stop
        elif source[offset] in "\"'":
            quote = source[offset]
            offset += 1
            while offset < len(source) and source[offset] != quote:
                offset += 2 if source[offset] == "\\" else 1
            offset = min(len(source), offset + 1)
        else:
            offset += 1
            continue
        for index in range(start, offset):
            if result[index] not in "\r\n":
                result[index] = " "
    return "".join(result)


def declaration_members(source):
    """Conservative top-level members of a directly returned record/interface.

    This supplies navigation excerpts only. The compiler separately validates
    full declarations/macros; aliases, inferred exports and arbitrary WS syntax
    are deliberately not guessed here.
    """
    mask = _masked_declaration(source)
    returned = list(re.finditer(r"\breturn\s+([A-Za-z_]\w*)\b", mask))
    if not returned:
        return [], 1
    root_name = returned[-1][1]
    stack, records = [], []
    token = re.compile(r"\b(record|interface|enum)\s+([A-Za-z_]\w*)\b|\bend\b")
    for match in token.finditer(mask):
        if match[1]:
            item = {"kind": match[1], "name": match[2], "start": match.start(),
                    "body": match.end(), "parent": stack[-1] if stack else None}
            stack.append(item)
        elif stack:
            item = stack.pop()
            item["end"], item["stop"] = match.start(), match.end()
            records.append(item)
    roots = [item for item in records if item["name"] == root_name and item["parent"] is None
             and item["kind"] != "enum"]
    if len(roots) != 1:
        return [], source.count("\n", 0, returned[-1].start()) + 1
    root = roots[0]
    children = sorted((item for item in records if item["parent"] is root), key=lambda item: item["start"])
    child_starts = {item["start"]: item for item in children}
    candidates, depth, position = [], [], root["body"]
    while position < root["end"]:
        child = child_starts.get(position)
        if child:
            position = child["stop"]
            continue
        char = mask[position]
        if char in "({[<":
            depth.append(char)
        elif char in ")}]>" and depth:
            depth.pop()
        if not depth and (char.isalpha() or char == "_") and not re.match(r"[\w.]", mask[position - 1:position]):
            match = re.match(r"([A-Za-z_]\w*)\s*:\s*", mask[position:])
            preceding = mask[root["body"]:position].rstrip()
            if match and not preceding.endswith("metamethod"):
                candidates.append((position, position + len(match[0]), match[1]))
                position += len(match[0])
                continue
        position += 1
    result = []
    for index, (start, body, name) in enumerate(candidates):
        end = candidates[index + 1][0] if index + 1 < len(candidates) else root["end"]
        end = min([end] + [child["start"] for child in children if child["start"] > body])
        raw = source[body:end].strip().rstrip(";").strip()
        # Strip trailing comment paragraphs without changing the member's
        # original line location. This remains a declaration excerpt.
        raw = "\n".join(line for line in raw.splitlines() if not line.lstrip().startswith("--")).strip()
        line = source.count("\n", 0, start) + 1
        summary = []
        line_start = source.rfind("\n", 0, start) + 1
        for previous in reversed(source[:line_start].splitlines()):
            if not previous.lstrip().startswith("--"):
                break
            stripped = previous.lstrip()
            prose = stripped[3 if stripped.startswith("---") else 2:].strip()
            if not prose.startswith("@"):
                summary.insert(0, prose)
        result.append({"member": name, "line": line, "declaration": raw,
                       "kind": "function" if re.match(r"\(?\s*function\b", raw) else "value",
                       "summary": " ".join(summary)})
    return result, source.count("\n", 0, root["start"]) + 1


def render(catalog=None, framework=None):
    manifest, entries = build_lua_stubs.load_inputs()
    # Reuse the existing export, field and signature checks without changing or
    # executing LuaLS declarations. New exports must update both SDKs together.
    build_lua_stubs.render(manifest, entries)
    known = set(manifest["classes"]) | set(manifest["aliases"]) | set(ENUMS)
    catalog = discover(ROOT) if catalog is None else catalog
    framework = discover_framework(ROOT) if framework is None else framework
    version = read_version(ROOT)
    framework_exports = {row["name"]: row for row in framework["exports"]}
    for name, row in framework_exports.items():
        require(name in HOST_BINDINGS and HOST_BINDINGS[name] == (row["provider_id"], row["adapter"]),
                "framework catalog has no implemented host adapter for " + name)
        require(name.startswith("ws.") and name[3:] in manifest["modules"], "framework export has no generated declaration: " + name)
    digest = hashlib.sha256(json.dumps({"ws_version": version, "types": manifest, "entries": entries,
                                       "catalog": catalog_data(catalog),
                                       "framework": framework_data(framework),
                                       "enums": ENUMS, "fields": sorted((list(k), v) for k, v in FIELD_OVERRIDES.items())},
                                      ensure_ascii=False, sort_keys=True).encode()).hexdigest()
    banner = ["-- Generated by tools/build_ws_language_sdk.py. DO NOT EDIT.",
              "-- WS release: " + version,
              "-- API/type digest: " + digest,
              "-- .wd (WS declaration): types only; no native binding or executable implementation.",
              "-- Compiler declaration only; never emit or load this file in a business VM.",
              "-- WS core retains permissive nil assignment; this is not a runtime data validator.",
              "-- WS primitive defaults apply to uninitialized .ws variables, never these declarations.", ""]
    types_lines = banner + ["local record Types"]
    for name, values in ENUMS.items():
        types_lines += ["   enum " + name] + ["      " + json.dumps(value) for value in values] + ["   end", ""]
    for name, value in manifest["aliases"].items():
        if name in ENUMS:
            continue
        if name == "WsMessageHandler":
            value = "fun(...:any):any..."
        if name == "WsTestCallback":
            value = "fun(t:WsTestContext):any..."
        rendered = translate_type(value, known)
        types_lines += [f"   type {name} = {rendered}", ""]
    api_index = []
    for name, record in manifest["classes"].items():
        description = entries.get(record.get("entry"), {}).get("summary", record.get("description", name))
        types_lines += ["   " + comment(description), "   ---@class " + name, "   record " + name]
        if name in USERDATA:
            types_lines.append("      is userdata")
        if name == "WsSharedView":
            types_lines += ["      -- Opaque immutable native view: use handle:get/snapshot:get for typed path reads.",
                            "      -- The inherited WS core __index typing also admits writes; no writable index signature is exposed."]
        elif name == "WsTestContext":
            types_lines.append("      -- Only the documented context methods are exposed.")
        else:
            for field, value in record.get("fields", {}).items():
                require(IDENTIFIER.fullmatch(field), f"unsupported record field {name}.{field}")
                value = FIELD_OVERRIDES.get((name, field), value)
                row = next((row for row in entries.get(record.get("entry"), {}).get(record.get("rows", "params"), []) if row["name"] == record.get("prefix", "") + field), {})
                if row.get("description"):
                    types_lines.append("      " + comment(row["description"]))
                types_lines.append(f"      {field}: {translate_type(value, known)}")
        for api, spec in manifest["functions"].items():
            if ":" not in api or manifest["owners"][api.split(":")[0]] != name:
                continue
            entry = entries[spec["entry"]]
            member = api.split(":")[1]
            types_lines += ["      " + value for value in documentation(api, spec, entry)]
            line = len(types_lines) + 1
            signature = function_type(api, spec, entry, manifest, known)
            types_lines.append(f"      {member}: {signature}")
            api_index.append(index_entry(api, spec, entry, "ws/types.wd", line, signature))
        if name in {"WsSharedSnapshot", "WsConfigFile", "WsByteBuf", "WsTcpListener", "WsTcpStream", "WsUdpSocket"}:
            types_lines.append(f"      metamethod __close: function({name})")
        types_lines += ["   end", ""]
    types_lines += ["end", "", "return Types", ""]
    output = {"ws/types.wd": "\n".join(types_lines)}
    modules = [{"name": "ws.types", "path": "ws/types.wd", "scope": "declarations",
                "origin": "builtin", "kind": "declaration", "profiles": ["server", "test", "run", "gen", "config"]}]
    for module, type_name in manifest["modules"].items():
        path = f"ws/{module}.wd"
        lines = banner + ['local type T = require("ws.types")', "", "local record " + type_name]
        for api, spec in manifest["functions"].items():
            if spec["module"] != module or ":" in api:
                continue
            entry = entries[spec["entry"]]
            member = api.split(".")[1]
            lines += ["   " + value for value in documentation(api, spec, entry)]
            line = len(lines) + 1
            signature = function_type(api, spec, entry, manifest, known, "T.")
            lines.append(f"   {member}: {signature}")
            api_index.append(index_entry(api, spec, entry, path, line, signature))
        lines += ["end", "", "return " + type_name, ""]
        output[path] = "\n".join(lines)
        modules.append({"name": "ws." + module, "path": path,
                        "scope": "test-only" if module == "test" else "business", "origin": "builtin",
                        "kind": "native", "profiles": ["test"] if module == "test" else ["server", "test"]})
    # These declarations retain the exact API-generated content and line
    # positions. Provider metadata changes ownership, never duplicates them.
    for row in [*modules, *api_index]:
        name = row.get("module", row.get("name"))
        if name not in HOST_BINDINGS:
            continue
        export = framework_exports.get(name)
        metadata = {"origin": "framework", "provider": HOST_BINDINGS[name][0],
                    "provider_id": HOST_BINDINGS[name][0], "adapter": HOST_BINDINGS[name][1],
                    "implementation_kind": "host-adapter", "provider_available": export is not None,
                    "profiles": export["profiles"] if export else []}
        if export:
            metadata.update({key: export[key] for key in ("provider_version", "descriptor_abi", "host_abi", "capabilities", "features")})
        row.update(metadata)
        if "module" not in row:
            row["kind"] = "host-adapter"
            if not export:
                row["scope"] = "declarations"
    occupied_names = {item["name"].casefold() for item in modules}
    occupied_paths = {path.casefold() for path in output}
    catalog_files = []
    for export in catalog["exports"]:
        name, path = export["name"], export["sdk_path"]
        require(name.casefold() not in occupied_names, "lualib module conflicts with built-in SDK: " + name)
        require(path.casefold() not in occupied_paths, "lualib declaration path conflicts with SDK: " + path)
        # Read bytes directly: discover validates the path; declaration line
        # positions and original CRLF/UTF-8 contents must not be rewritten.
        captured = catalog.get("captured", {}).get(export["declaration"])
        source = (captured if captured is not None else export["declaration"].read_bytes()).decode("utf-8")
        occupied_names.add(name.casefold()); occupied_paths.add(path.casefold())
        output[path] = source
        members, module_line = declaration_members(source)
        metadata = {"origin": "lualib", "library": export["library_id"], "library_id": export["library_id"],
                    "implementation_kind": export["kind"],
                    "kind": export["kind"], "profiles": export["profiles"]}
        modules.append({"name": name, "path": path, "scope": "business", "line": module_line, **metadata,
                        "summary": "Statically linked library " + export["library_id"]})
        catalog_files.append({"path": path, "sha256": hashlib.sha256(source.encode("utf-8")).hexdigest(),
                              "library_id": export["library_id"]})
        for member in members:
            api_index.append({**metadata, **member, "name": name + "." + member["member"], "module": name,
                              "path": path, "signature": name + "." + member["member"] + ": " + member["declaration"],
                              "summary": member["summary"] or "Declaration excerpt from " + export["library_id"],
                              "description": ["Conservative declaration lookup; full semantics are checked by the WS compiler."],
                              "entry": None, "scope": "business"})
    index = {"format_version": 1, "ws_version": version, "digest": digest, "api_count": len(api_index),
             "catalog_digest": catalog["digest"], "catalog_files": catalog_files,
             "framework_catalog_digest": framework["digest"],
             "framework_providers": [{key: provider[key] for key in ("id", "version", "descriptor_abi", "host_abi", "capabilities", "features")}
                                     for provider in framework["providers"]],
             "framework_exports": framework["exports"],
             "declaration_files": [{"path": path, "sha256": hashlib.sha256(content.encode("utf-8")).hexdigest()}
                                   for path, content in sorted(output.items()) if path.endswith(".wd")],
             "modules": modules, "apis": sorted(api_index, key=lambda row: row["name"]),
             "limits": ["WS core retains inherited permissive nil assignment; declarations do not prove required fields are present.",
                        "module.call/call_timeout return dynamic any...; explicit ws native export clients provide native contract typing without inferring arbitrary RPC schemas.",
                        "Codec/table declarations are shallow; serialization and shared permissions remain runtime checks.",
                        "WsSharedView is opaque userdata; arbitrary indexing and iteration have no typed declaration.",
                        "ws.test requires test mode and a *.test.ws caller; _collect/_run are internal execution APIs.",
                        ".wd does not implement/register/load native bindings. Framework declarations identify existing host adapters and a trusted provider; a new capability/WD alone cannot create a value import. Arbitrary native require, FFI, and dynamic C unloading are not provided."]}
    require(sum(item.get("origin") != "lualib" for item in api_index) == len(manifest["functions"]), "SDK does not cover every export")
    output["index.json"] = json.dumps(index, ensure_ascii=False, indent=2) + "\n"
    return output


def index_entry(api, spec, entry, path, line, signature):
    return {"name": api, "module": "ws." + spec["module"], "path": path, "line": line,
            "signature": entry["signature"], "declaration": signature, "summary": entry["summary"],
            "description": entry["description"], "entry": entry["id"],
            "member": api.split(":" if ":" in api else ".")[-1],
            "owner": api.split(":")[0] if ":" in api else None, "kind": "method" if ":" in api else "function",
            "origin": "builtin", "scope": "internal-test" if api in {"test._collect", "test._run"} else
                     "test-only" if spec["module"] == "test" else "business"}


def write_if_changed(path, content):
    """Publish a complete file without touching unchanged build inputs."""
    if path.is_file() and path.read_bytes() == content.encode("utf-8"):
        return
    path.parent.mkdir(parents=True, exist_ok=True)
    descriptor, name = tempfile.mkstemp(prefix="." + path.name + ".", suffix=".tmp", dir=path.parent)
    temporary = Path(name)
    try:
        with os.fdopen(descriptor, "w", encoding="utf-8", newline="\n") as output:
            os.fchmod(output.fileno(), 0o644)
            output.write(content)
        # Same-directory replacement is atomic for readers, including another
        # parallel make recipe embedding this declaration or SDK index.
        os.replace(temporary, path)
    finally:
        temporary.unlink(missing_ok=True)


def safe_sdk_path(name):
    return (isinstance(name, str) and name.endswith(".wd")
            and re.fullmatch(r"[A-Za-z0-9_./-]+", name) is not None
            and all(part not in ("", ".", "..") for part in name.split("/")))


def _output_file(directory, name):
    require(name == "index.json" or safe_sdk_path(name), "unsafe SDK output path: " + str(name))
    require(not directory.is_symlink(), "SDK output directory is a symlink")
    path = directory
    for part in name.split("/"):
        path = path / part
        require(not path.is_symlink(), "SDK output contains a symlink: " + str(path))
    return path


def publish(output, directory=OUTPUT, check=False, *, plan=False):
    """Publish known files; only obsolete catalog-owned declarations may vanish."""
    require(not (check and plan), "SDK check and publication plan are mutually exclusive")
    directory = Path(directory)
    require(not list(directory.rglob("*.d.ws")), "obsolete .d.ws SDK declaration; use the canonical .wd suffix")
    index_path = _output_file(directory, "index.json")
    previous = json.loads(index_path.read_text(encoding="utf-8")) if index_path.is_file() else {}
    prior_files = previous.get("catalog_files", [])
    require(isinstance(prior_files, list), "previous SDK catalog ownership is invalid")
    owned = {}
    for item in prior_files:
        require(isinstance(item, dict) and safe_sdk_path(item.get("path")) and
                re.fullmatch(r"[a-f0-9]{64}", str(item.get("sha256"))) is not None,
                "previous SDK catalog ownership is invalid")
        require(item["path"].casefold() not in {path.casefold() for path in owned}, "duplicate previous SDK ownership")
        owned[item["path"]] = item["sha256"]
    generated = {path.relative_to(directory).as_posix() for path in directory.rglob("*.wd")}
    obsolete = generated - set(output)
    require(not (obsolete - set(owned)), "unknown stale SDK declarations: " + ", ".join(sorted(obsolete - set(owned))))
    require(not (check and obsolete), "stale catalog declarations: " + ", ".join(sorted(obsolete)) + "; run make language-sdk")
    # Check every deletion before writing anything; preserve manually changed
    # files rather than trusting an old catalog to erase their new contents.
    for name in sorted(obsolete):
        path = _output_file(directory, name)
        require(hashlib.sha256(path.read_bytes()).hexdigest() == owned[name], "obsolete SDK declaration was modified: " + name)
    changes = {}
    for name, content in output.items():
        path = _output_file(directory, name)
        require(not path.exists() or path.is_file(), "SDK output is not a regular file: " + str(path))
        for parent in path.parents:
            if parent == directory.parent:
                break
            require(not parent.exists() or parent.is_dir(), "SDK output parent is not a directory: " + str(parent))
        changes[path] = content.encode("utf-8")
    changes.update({_output_file(directory, name): None for name in sorted(obsolete)})
    if plan:
        return changes
    for name, content in output.items():
        path = _output_file(directory, name)
        if check:
            require(path.is_file() and path.read_bytes() == content.encode("utf-8"), f"{path} is stale; run make language-sdk")
        elif name != "index.json":
            write_if_changed(path, content)
    if not check:
        # Publish the advertised set after its declarations, then reclaim old
        # catalog files. Build/packaging dependencies wait for this function.
        write_if_changed(index_path, output["index.json"])
        for name in sorted(obsolete):
            _output_file(directory, name).unlink()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="check generation and complete runtime export coverage")
    args = parser.parse_args()
    try:
        output = render()
        publish(output, OUTPUT, args.check)
        declarations = sum(name.endswith(".wd") for name in output)
        print(f"WS language SDK {'checked' if args.check else 'generated'}: {declarations} declarations, {json.loads(output['index.json'])['api_count']} APIs")
    except (ValueError, KeyError, OSError, json.JSONDecodeError) as error:
        print(f"WS language SDK error: {error}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
