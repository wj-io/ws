#!/usr/bin/env python3
"""Verify the WS-owned compiler core and embed its isolated compiler bundle."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import tempfile
import os
from ws_lualib import discover, catalog_data
from framework_extensions import discover as discover_framework, catalog_data as framework_data

from build_paths import default_build_dir
from ws_version import read_version

ROOT = Path(__file__).resolve().parents[1]

def invalid(message):
    raise SystemExit("WS compiler core: " + message)


def relative_name(name):
    return (isinstance(name, str) and bool(name) and not name.startswith("/")
            and "\\" not in name and all(part not in ("", ".", "..") for part in name.split("/")))


def verify_stdlib(core, captured=None):
    def content(name):
        return captured[core / name] if captured is not None else (core / name).read_bytes()
    lines = content("precompiled/default_env.lua").split(b"\n", 2)
    expected = b"-- WS-STDLIB-SOURCES " + b" ".join(
        hashlib.sha256(content("default/" + name + ".wd")).hexdigest().encode()
        for name in ("prelude", "stdlib"))
    if len(lines) < 2 or lines[1] != expected:
        invalid("standard-library cache is stale; run the local tools/build_ws_core_stdlib.lua generator")


def verify(core=None):
    """Validate provenance/inventory, never compare mutable WS source to its base."""
    core = core or ROOT / "src/compiler/core"
    if not core.is_dir() or core.is_symlink():
        invalid("src/compiler/core must be a real directory; there is no external fallback")
    try:
        origin = json.loads((core / "ORIGIN.json").read_text())
    except (OSError, ValueError) as error:
        invalid("cannot read ORIGIN.json: " + str(error))
    if (not isinstance(origin, dict) or type(origin.get("schema_version")) is not int
            or origin["schema_version"] != 1 or origin.get("compiler_core") != "ws"
            or not isinstance(origin.get("core_version"), str)
            or not re.fullmatch(r"\d+\.\d+\.\d+(?:[-+][A-Za-z0-9.-]+)?", origin["core_version"])):
        invalid("ORIGIN.json requires schema_version 1, compiler_core ws and a semantic core_version")
    upstream = origin.get("upstream")
    if (not isinstance(upstream, dict)
            or not isinstance(upstream.get("repository"), str)
            or not re.fullmatch(r"https://[A-Za-z0-9._/-]+", upstream["repository"])
            or not isinstance(upstream.get("commit"), str)
            or not re.fullmatch(r"[0-9a-f]{40}", upstream["commit"])
            or not isinstance(upstream.get("version"), str)
            or not re.fullmatch(r"[A-Za-z0-9.+-]{1,128}", upstream["version"])):
        invalid("ORIGIN.json upstream repository/commit/version is invalid")
    inventory = origin.get("files")
    if not isinstance(inventory, dict) or not inventory:
        invalid("ORIGIN.json requires a nonempty files inventory")
    for name, entry in inventory.items():
        if (not relative_name(name) or not isinstance(entry, dict)
                or not (name.endswith((".lua", ".wd")) or name == "LICENSE")):
            invalid("invalid source inventory entry: " + str(name))
        if entry.get("origin") == "ws":
            if "upstream_path" in entry or "upstream_sha256" in entry:
                invalid("WS-authored entries cannot claim an upstream source hash: " + name)
        elif (not relative_name(entry.get("upstream_path"))
                or not isinstance(entry.get("upstream_sha256"), str)
                or not re.fullmatch(r"[0-9a-f]{64}", entry["upstream_sha256"])):
            invalid("invalid historical source path/hash: " + name)
    actual = set()
    for path in core.rglob("*"):
        if path.is_symlink():
            invalid("symlinks are not compiler sources: " + str(path.relative_to(core)))
        if path.is_file():
            actual.add(path.relative_to(core).as_posix())
    if actual - {"ORIGIN.json", "README.md"} != set(inventory):
        invalid("source file inventory differs from ORIGIN.json")
    if not {"init.lua", "LICENSE", "default/prelude.wd", "default/stdlib.wd", "precompiled/default_env.lua"} <= set(inventory):
        invalid("inventory must include core entry, MIT license and standard declarations")
    maintenance = origin.get("maintenance_tools")
    if not isinstance(maintenance, dict) or "tools/build_ws_core_stdlib.lua" not in maintenance:
        invalid("ORIGIN.json must inventory the local standard-library maintenance tool")
    for name, entry in maintenance.items():
        if (not relative_name(name) or not name.startswith("tools/") or not name.endswith(".lua")
                or not isinstance(entry, dict) or not relative_name(entry.get("upstream_path"))
                or not isinstance(entry.get("upstream_sha256"), str)
                or not re.fullmatch(r"[0-9a-f]{64}", entry["upstream_sha256"])):
            invalid("invalid maintenance-tool provenance: " + str(name))
        if not (ROOT / name).is_file() or (ROOT / name).is_symlink():
            invalid("maintenance tool must be a regular file: " + name)
    license_text = (core / "LICENSE").read_text()
    if not all(part in license_text for part in ("Copyright 2019 Hisham Muhammad",
            "Permission is hereby granted, free of charge", 'THE SOFTWARE IS PROVIDED "AS IS"')):
        invalid("LICENSE must retain the upstream copyright and MIT permission notice")
    modules = {module_name(name) for name in inventory if name.endswith(".lua")}
    if len(modules) != sum(name.endswith(".lua") for name in inventory):
        invalid("core module names collide after init.lua normalization")
    for name in inventory:
        if not name.endswith(".lua"):
            continue
        source = (core / name).read_text()
        if re.search(r'\brequire\s*\(?\s*["\x27]teal(?:\.|["\x27])', source):
            invalid("obsolete external compiler namespace in " + name)
        for dependency in re.findall(r'\brequire\s*\(?\s*["\x27](ws\.compiler\.core(?:\.[A-Za-z0-9_]+)*)["\x27]', source):
            if dependency not in modules and dependency not in {"ws.compiler.core.default.prelude", "ws.compiler.core.default.stdlib"}:
                invalid("core dependency is absent from its inventory: " + dependency)
    verify_stdlib(core)
    return origin, core


def module_name(relative):
    module = "ws.compiler.core." + relative[:-4].replace("/", ".")
    return module[:-5] if module.endswith(".init") else module

def literal(text):
    for width in range(20):
        delimiter = "=" * width
        if "]" + delimiter + "]" not in text:
            return "[" + delimiter + "[\n" + text + "]" + delimiter + "]"
    raise ValueError("cannot quote trusted compiler source")

def atomic(path, data):
    path.parent.mkdir(parents=True, exist_ok=True)
    if path.is_file() and path.read_bytes() == data:
        return
    with tempfile.NamedTemporaryFile(dir=path.parent, prefix=".ws-compiler-", delete=False) as output:
        output.write(data)
        temporary = output.name
    try:
        os.replace(temporary, path)
    finally:
        if os.path.exists(temporary):
            os.unlink(temporary)

def lua_data(value):
    if value is None:
        return "nil"
    if isinstance(value, bool):
        return "true" if value else "false"
    if isinstance(value, (int, float)):
        return str(value)
    if isinstance(value, str):
        return literal(value)
    if isinstance(value, list):
        return "{" + ",".join(lua_data(x) for x in value) + "}"
    return "{" + ",".join("[ " + lua_data(k) + " ]=" + lua_data(v) for k, v in sorted(value.items())) + "}"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build", default=default_build_dir())
    parser.add_argument("--verify-only", action="store_true")
    args = parser.parse_args()
    release_version = read_version(ROOT)
    origin, core = verify()
    if args.verify_only:
        print("WS compiler core verified: " + origin["core_version"] + "; historical base " + origin["upstream"]["commit"])
        return
    build = (ROOT / args.build).resolve()
    if ROOT not in build.parents or build.parts[len(ROOT.parts)] != "build":
        raise SystemExit("build directory must be build/ or its subtree")
    libraries = discover(ROOT)
    framework = discover_framework(ROOT)
    frontend = ROOT / "src/compiler/frontend.lua"
    sdk_root = ROOT / "language/sdk"
    sdk_index = sdk_root / "index.json"
    if not sdk_index.is_file():
        invalid("SDK index is missing; run make language-sdk before building the compiler")
    if list(sdk_root.rglob("*.d.ws")):
        raise SystemExit("obsolete .d.ws SDK declaration; use .wd")
    declarations = sorted(sdk_root.rglob("*.wd"))
    if not declarations:
        raise SystemExit("ws language SDK has not been generated")
    inputs = {"compiler_core":"ws", "core_version":origin["core_version"], "core_origin":origin["upstream"],
              "language_version":release_version, "target":"5.5", "profile":"ws-0.1",
              "default_initialization":"primitive-zero-v1"}
    driver = ROOT / "src/compiler/driver.lua"
    helpers = sorted(p for p in (ROOT / "src/compiler").glob("*.lua") if p not in {frontend, driver} and p.name != "core_bootstrap.lua")
    own = [frontend, driver, ROOT / "src/compiler/compiler.c", ROOT / "src/compiler/compiler.h", ROOT / "src/common/sha256.inc", Path(__file__).resolve(),
           ROOT / "src/compiler/core_bootstrap.lua", ROOT / "VERSION", ROOT / "tools/ws_version.py", ROOT / "tools/build_paths.py", ROOT / "tools/ws_lualib.py", ROOT / "tools/framework_extensions.py", sdk_index,
           *libraries["source_inputs"], *framework["source_inputs"], *helpers, *(ROOT / name for name in origin["maintenance_tools"])]
    core_files = sorted(p for p in core.rglob("*") if p.is_file())
    # Hash and embed the exact same capture, even when a developer edits core
    # during a build. The build identity must never describe different bytes.
    captured = {p: p.read_bytes() for p in own + declarations + core_files}
    if captured[ROOT / "VERSION"].decode("ascii").replace("\r\n", "\n").replace("\r", "\n").removesuffix("\n") != release_version:
        invalid("VERSION changed during compiler capture; retry the build")
    try:
        sdk_metadata = json.loads(captured[sdk_index])
    except (ValueError, UnicodeError):
        invalid("SDK index is invalid; run make language-sdk before building the compiler")
    if not isinstance(sdk_metadata, dict) or sdk_metadata.get("ws_version") != release_version:
        invalid("SDK release version differs from VERSION; run make language-sdk before building the compiler")
    if any(captured[path] != content for path, content in libraries["captured"].items()):
        invalid("lualib inputs changed during compiler capture; retry the build")
    if any(captured[path] != content for path, content in framework["captured"].items()):
        invalid("framework metadata changed during compiler capture; retry the build")
    if json.loads(captured[core / "ORIGIN.json"]) != origin:
        invalid("ORIGIN.json changed during compiler capture")
    verify_stdlib(core, captured)
    def source_text(path):
        return captured[path].decode("utf-8")
    for source in [frontend, *helpers, *(p for p in core_files if p.suffix == ".lua")]:
        if re.search(r'\brequire\s*\(?\s*["\x27]teal(?:\.|["\x27])', source_text(source)):
            invalid("obsolete external compiler import in " + str(source.relative_to(ROOT)))
    inputs["sources"] = {str(p.relative_to(ROOT)):hashlib.sha256(content).hexdigest() for p, content in captured.items()}
    build_id = hashlib.sha256(json.dumps(inputs, sort_keys=True).encode()).hexdigest()
    lines = ["-- Generated isolated WS-owned compiler bundle; source provenance is in core/ORIGIN.json."]
    for name in sorted(origin["files"]):
        source = core / name
        if not name.endswith(".lua"):
            continue
        module = module_name(name)
        code = source_text(source)
        lines.extend((f"package.preload[{json.dumps(module)}] = function()",
            f"local f,e=load({literal(code)}, {json.dumps('@builtin/ws/compiler/core/' + name)}, 't')",
            "if not f then error(e,0) end; return f() end"))
    for name in ("prelude", "stdlib"):
        lines.append(f"package.preload['ws.compiler.core.default.{name}']=function() return {literal(source_text(core / 'default' / (name + '.wd')))} end")
    lines.append("package.preload['ws.compiler_sdk'] = function() return {")
    for declaration in declarations:
        module = declaration.relative_to(sdk_root).with_suffix("").as_posix().replace("/", ".")
        lines.append(f"[{json.dumps(module)}]={literal(source_text(declaration))},")
    lines.append("} end")
    lines.append("package.preload['ws.compiler_libraries']=function() return " + lua_data(catalog_data(libraries)) + " end")
    lines.append("package.preload['ws.compiler_framework']=function() return " + lua_data(framework_data(framework)) + " end")
    for helper in helpers:
        module = 'ws.compiler.' + helper.stem
        lines.append(f"package.preload[{json.dumps(module)}]=function()\n{source_text(helper)}\nend")
    lines.append("local frontend=(function(...)\n" + source_text(frontend) + "\nend)({release_version=" + json.dumps(release_version) + "})")
    lines.append("frontend.build_id=" + json.dumps(build_id))
    lines.append("frontend.language_version=" + json.dumps(release_version))
    lines.append("frontend.compiler_core='ws'")
    lines.append("frontend.core_version=" + json.dumps(origin["core_version"]))
    lines.append("frontend.core_origin={" + ",".join(key + "=" + json.dumps(origin["upstream"][key]) for key in ("repository", "commit", "version")) + "}")
    lines.append("frontend.teal_base=" + json.dumps(origin["upstream"]["version"]))
    lines.append("frontend.upstream_commit=" + json.dumps(origin["upstream"]["commit"]))
    lines.append("frontend.driver=(function()\n" + source_text(driver) + "\nend)()")
    lines.append("package.preload['ws.compiler.driver']=function() return frontend.driver end")
    lines.append("return frontend\n")
    code = "\n".join(lines).encode()
    atomic(build / "include/ws_compiler_bundle.lua", code)
    encoded = code + b"\0"
    header = ["/* Generated by tools/build_ws_compiler.py. */", "#ifndef WS_COMPILER_BUNDLE_H", "#define WS_COMPILER_BUNDLE_H",
        f'#define WS_LANGUAGE_VERSION "{release_version}"', f'#define WS_LANGUAGE_COMPILER_BUILD_ID "{build_id}"',
        '#define WS_LANGUAGE_DEFAULT_INITIALIZATION "primitive-zero-v1"',
        '#define WS_LANGUAGE_COMPILER_CORE "ws"',
        f'#define WS_LANGUAGE_COMPILER_CORE_VERSION "{origin["core_version"]}"',
        '#define WS_LANGUAGE_COMPILER_CORE_ORIGIN_JSON ' + json.dumps(json.dumps(origin["upstream"], sort_keys=True, separators=(",", ":"))),
        f'#define WS_TEAL_BASE "{origin["upstream"]["version"]}"',f'#define WS_TEAL_COMMIT "{origin["upstream"]["commit"]}"',
        "static const unsigned char ws_compiler_bundle[] = {"]
    header += ["    " + ",".join(f"0x{byte:02x}" for byte in encoded[i:i+24]) + "," for i in range(0,len(encoded),24)]
    header += ["};", "static const unsigned char ws_compiler_directives[] = {"]
    directive_bytes = captured[ROOT / "src/compiler/directives.lua"] + b"\0"
    header += ["    " + ",".join(f"0x{byte:02x}" for byte in directive_bytes[i:i+24]) + "," for i in range(0,len(directive_bytes),24)]
    header += ["};", "#endif", ""]
    atomic(build / "include/ws_compiler_bundle.h", "\n".join(header).encode())
    atomic(build / "compiler-build.json", (json.dumps(dict(inputs, build_id=build_id), indent=2,sort_keys=True)+"\n").encode())
    print(f"ws language compiler embedded: {len(code)} bytes, {len(declarations)} SDK modules, {build_id[:16]}")

if __name__ == "__main__":
    main()
