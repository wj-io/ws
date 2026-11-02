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
    return "-- " + str(value).replace("\r", " ").replace("\n", " ")


def render():
    manifest, entries = build_lua_stubs.load_inputs()
    # Reuse the existing export, field and signature checks without changing or
    # executing LuaLS declarations. New exports must update both SDKs together.
    build_lua_stubs.render(manifest, entries)
    known = set(manifest["classes"]) | set(manifest["aliases"]) | set(ENUMS)
    digest = hashlib.sha256(json.dumps({"types": manifest, "entries": entries,
                                       "enums": ENUMS, "fields": sorted((list(k), v) for k, v in FIELD_OVERRIDES.items())},
                                      ensure_ascii=False, sort_keys=True).encode()).hexdigest()
    banner = ["-- Generated by tools/build_ws_language_sdk.py. DO NOT EDIT.",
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
        types_lines += ["   " + comment(description), "   record " + name]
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
                types_lines.append(f"      {field}: {translate_type(value, known)}")
        for api, spec in manifest["functions"].items():
            if ":" not in api or manifest["owners"][api.split(":")[0]] != name:
                continue
            entry = entries[spec["entry"]]
            member = api.split(":")[1]
            types_lines += ["      " + comment(entry["summary"]), "      " + comment("API: " + api)]
            line = len(types_lines) + 1
            signature = function_type(api, spec, entry, manifest, known)
            types_lines.append(f"      {member}: {signature}")
            api_index.append(index_entry(api, spec, entry, "ws/types.wd", line, signature))
        if name in {"WsSharedSnapshot", "WsConfigFile", "WsByteBuf", "WsTcpListener", "WsTcpStream", "WsUdpSocket"}:
            types_lines.append(f"      metamethod __close: function({name})")
        types_lines += ["   end", ""]
    types_lines += ["end", "", "return Types", ""]
    output = {"ws/types.wd": "\n".join(types_lines)}
    modules = [{"name": "ws.types", "path": "ws/types.wd", "scope": "declarations"}]
    for module, type_name in manifest["modules"].items():
        path = f"ws/{module}.wd"
        lines = banner + ['local type T = require("ws.types")', "", "local record " + type_name]
        for api, spec in manifest["functions"].items():
            if spec["module"] != module or ":" in api:
                continue
            entry = entries[spec["entry"]]
            member = api.split(".")[1]
            lines += ["   " + comment(entry["summary"]), "   " + comment("API: " + api)]
            line = len(lines) + 1
            signature = function_type(api, spec, entry, manifest, known, "T.")
            lines.append(f"   {member}: {signature}")
            api_index.append(index_entry(api, spec, entry, path, line, signature))
        lines += ["end", "", "return " + type_name, ""]
        output[path] = "\n".join(lines)
        modules.append({"name": "ws." + module, "path": path,
                        "scope": "test-only" if module == "test" else "business"})
    index = {"format_version": 1, "digest": digest, "api_count": len(api_index),
             "modules": modules, "apis": sorted(api_index, key=lambda row: row["name"]),
             "limits": ["WS core retains inherited permissive nil assignment; declarations do not prove required fields are present.",
                        "module.call/call_timeout return dynamic any...; no RPC schema/proxy inference.",
                        "Codec/table declarations are shallow; serialization and shared permissions remain runtime checks.",
                        "WsSharedView is opaque userdata; arbitrary indexing and iteration have no typed declaration.",
                        "ws.test requires test mode and a *.test.ws caller; _collect/_run are internal execution APIs.",
                        ".wd does not implement/register/load native bindings. CLI/business SDK has no general external-library loading/configuration; internal ws_loader_set_native still needs a host resolver."]}
    require(len(api_index) == len(manifest["functions"]), "SDK does not cover every export")
    output["index.json"] = json.dumps(index, ensure_ascii=False, indent=2) + "\n"
    return output


def index_entry(api, spec, entry, path, line, signature):
    return {"name": api, "module": "ws." + spec["module"], "path": path, "line": line,
            "signature": entry["signature"], "declaration": signature, "summary": entry["summary"],
            "description": entry["description"], "entry": entry["id"],
            "scope": "internal-test" if api in {"test._collect", "test._run"} else
                     "test-only" if spec["module"] == "test" else "business"}


def write_if_changed(path, content):
    """Publish a complete file without touching unchanged build inputs."""
    if path.is_file() and path.read_text(encoding="utf-8") == content:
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


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="check generation and complete runtime export coverage")
    args = parser.parse_args()
    try:
        output = render()
        require(not list(OUTPUT.rglob("*.d.ws")), "obsolete .d.ws SDK declaration; use the canonical .wd suffix")
        generated = {p.relative_to(OUTPUT).as_posix() for p in OUTPUT.rglob("*.wd")}
        require(not generated - set(output), "stale SDK declarations: " + ", ".join(sorted(generated - set(output))))
        for name, content in output.items():
            path = OUTPUT / name
            if args.check:
                require(path.is_file() and path.read_text() == content, f"{path.relative_to(ROOT)} is stale; run make language-sdk")
            else:
                write_if_changed(path, content)
        declarations = sum(name.endswith(".wd") for name in output)
        print(f"WS language SDK {'checked' if args.check else 'generated'}: {declarations} declarations, {json.loads(output['index.json'])['api_count']} APIs")
    except (ValueError, KeyError, OSError, json.JSONDecodeError) as error:
        print(f"WS language SDK error: {error}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
