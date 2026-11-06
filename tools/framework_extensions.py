"""Trusted framework provider metadata. Discovery never loads native code.

This namespace is separate from lualib: a pure C capability and a declaration
alone cannot grant a Lua require factory. Stage one has one implemented host
adapter, wsio-v1, for ws.net, ws.bytebuf and ws.wcp.
"""
import hashlib
import json
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
PROFILES = {"server": 1, "test": 2, "run": 4, "gen": 8, "config": 16}
HOST_BINDINGS = {"ws.wcp": ("wsio", "wsio-v1"), "ws.net": ("wsio", "wsio-v1"), "ws.bytebuf": ("wsio", "wsio-v1")}
MODULE = re.compile(r"[A-Za-z_][A-Za-z0-9_]*(?:\.[A-Za-z_][A-Za-z0-9_]*)*\Z")


def fail(message):
    raise ValueError("framework extension: " + message)


def safe_path(name):
    return (isinstance(name, str) and bool(name) and not name.startswith("/") and "\\" not in name
            and re.fullmatch(r"[A-Za-z0-9_./-]+", name) is not None
            and all(part not in ("", ".", "..") for part in name.split("/")))


def keys(value, allowed, location):
    if not isinstance(value, dict) or set(value) - set(allowed):
        fail(location + ": expected an object with known fields")


def strings(value, location):
    if not isinstance(value, list) or any(not isinstance(item, str) or not item for item in value):
        fail(location + ": expected an array of nonempty strings")
    if len(set(value)) != len(value):
        fail(location + ": duplicate values")
    return value


def data_files(value, location):
    if not isinstance(value, list):
        fail(location + ": expected file mappings")
    result, targets = [], set()
    for item in value:
        keys(item, ("source", "path"), location)
        source, target = item.get("source"), item.get("path")
        if not safe_path(source) or not safe_path(target) or target.casefold() in targets:
            fail(location + ": unsafe or conflicting file path")
        targets.add(target.casefold())
        result.append({"source": source, "path": target})
    return result


def discover(root=ROOT):
    root = Path(root).resolve()
    tree = root / "clib"
    if tree.is_symlink() or tree.exists() and not tree.is_dir():
        fail("clib must be a real directory")
    providers, exports, captured, identifiers, names = [], [], {}, set(), set()
    for manifest in sorted(tree.rglob("extension.json")) if tree.exists() else []:
        if any(path.is_symlink() for path in [manifest, *manifest.parents] if path.is_relative_to(tree)):
            fail("symlink manifest: " + str(manifest))
        content = manifest.read_bytes()
        captured[manifest] = content
        try:
            item = json.loads(content)
        except (ValueError, UnicodeError) as error:
            fail(str(manifest) + ": " + str(error))
        keys(item, ("format_version", "id", "version", "descriptor_abi", "host_abi", "binary", "capabilities", "features", "exports", "sdk_dependencies", "headers", "api"), str(manifest))
        identifier, version = item.get("id"), item.get("version")
        if type(item.get("format_version")) is not int or item["format_version"] != 1:
            fail("format_version must be 1")
        if not isinstance(identifier, str) or not re.fullmatch(r"[a-z][a-z0-9_-]{0,79}", identifier) or identifier.casefold() in identifiers:
            fail("invalid or duplicate provider id")
        if not isinstance(version, str) or not re.fullmatch(r"\d+\.\d+\.\d+(?:[-+][A-Za-z0-9.-]+)?", version):
            fail("provider requires a semantic version")
        identifiers.add(identifier.casefold())
        if item.get("descriptor_abi") != 1 or type(item.get("descriptor_abi")) is not int or item.get("host_abi") != 1 or type(item.get("host_abi")) is not int:
            fail("only descriptor/host ABI 1 is implemented")
        binary = item.get("binary")
        if not isinstance(binary, str) or not re.fullmatch(r"lib[a-zA-Z_][a-zA-Z0-9_-]*", binary):
            fail("binary must be a bare lib-prefixed filename stem")
        capabilities = item.get("capabilities")
        if not isinstance(capabilities, list) or not capabilities:
            fail("provider requires capabilities")
        cap_ids = set()
        for capability in capabilities:
            keys(capability, ("id", "abi_major", "abi_minor"), "capability")
            cap = capability.get("id")
            if not isinstance(cap, str) or not MODULE.fullmatch(cap) or cap in cap_ids:
                fail("invalid or duplicate capability id")
            if any(type(capability.get(field)) is not int or not 0 <= capability[field] <= 65535 for field in ("abi_major", "abi_minor")):
                fail("invalid capability ABI")
            cap_ids.add(cap)
        features = strings(item.get("features", []), "features")
        if any(not re.fullmatch(r"[a-z][a-z0-9_-]*", feature) for feature in features):
            fail("invalid feature")
        dependencies = strings(item.get("sdk_dependencies", []), "sdk_dependencies")
        if any(not MODULE.fullmatch(name) for name in dependencies):
            fail("invalid declaration dependency")
        headers = data_files(item.get("headers", []), "headers")
        api = data_files(item.get("api", []), "api")
        if any(not row["source"].endswith((".h", ".def")) or not row["path"].endswith((".h", ".def")) for row in headers):
            fail("headers must be .h/.def files")
        if any(not row["source"].startswith("docs/api/data/") or not row["source"].endswith(".json") or not row["path"].endswith(".json") for row in api):
            fail("API data must be docs/api/data JSON")
        declared_exports = item.get("exports")
        if not isinstance(declared_exports, list):
            fail("exports must be an array")
        provider_exports = []
        for export in declared_exports:
            keys(export, ("name", "kind", "adapter", "sdk_path", "profiles"), "export")
            name, adapter = export.get("name"), export.get("adapter")
            if not isinstance(name, str) or name not in HOST_BINDINGS or HOST_BINDINGS[name] != (identifier, adapter) or export.get("kind") != "host-adapter":
                fail("no implemented host adapter for this provider/export")
            if name.casefold() in names:
                fail("duplicate framework export")
            profiles = strings(export.get("profiles", []), name + ".profiles")
            if not profiles or any(profile not in ("server", "test") for profile in profiles):
                fail("wsio-v1 is implemented only in server/test profiles")
            sdk_path = name.replace(".", "/") + ".wd"
            if export.get("sdk_path") != sdk_path:
                fail("framework declaration path must match its module name")
            names.add(name.casefold())
            row = {"name": name, "kind": "host-adapter", "adapter": adapter, "sdk_path": sdk_path,
                   "profiles": [profile for profile in PROFILES if profile in profiles],
                   "provider_id": identifier, "provider_version": version, "descriptor_abi": 1, "host_abi": 1,
                   "capabilities": capabilities, "features": features}
            row["profile_bits"] = sum(PROFILES[profile] for profile in row["profiles"])
            exports.append(row); provider_exports.append(row)
        if provider_exports and (capabilities != [{"id": "wsio.core", "abi_major": 1, "abi_minor": 0}] or {row["name"] for row in provider_exports} != set(HOST_BINDINGS)):
            fail("wsio-v1 requires its exact wsio.core ABI 1.0 and all three host bindings")
        providers.append({"id": identifier, "version": version, "descriptor_abi": 1, "host_abi": 1,
                          "binary": binary, "capabilities": capabilities, "features": features,
                          "exports": provider_exports, "sdk_dependencies": dependencies,
                          "headers": headers, "api": api, "manifest": manifest.relative_to(root).as_posix()})
    normalized = {"schema_version": 1, "providers": providers, "exports": sorted(exports, key=lambda row: row["name"])}
    digest = hashlib.sha256(json.dumps(normalized, sort_keys=True, separators=(",", ":")).encode()).hexdigest()
    return {**normalized, "digest": digest, "root": root, "source_inputs": sorted(captured), "captured": captured}


def catalog_data(result):
    """JSON-safe metadata, not binary verification or implementation authority."""
    return {key: result[key] for key in ("schema_version", "digest", "providers", "exports")}
