"""Deterministic, side-effect-free discovery of explicitly linked WS libraries.

Only build tools consume these manifests. Merely finding a declaration never
confers implementation authority on a project file.
"""
from pathlib import Path
import hashlib
import json
import re

ROOT = Path(__file__).resolve().parents[1]
PROFILES = {"server": 1, "test": 2, "run": 4, "gen": 8, "config": 16}
DEFAULT_PROFILES = ["server", "test", "run", "gen"]
RESERVED = set("assert collectgarbage coroutine debug dofile error getmetatable io ipairs load loadfile math next os package pairs pcall print rawequal rawget rawlen rawset require select setmetatable string table tonumber tostring type utf8 warn xpcall _G _VERSION _ENV ws tl teal".split())
MODULE = re.compile(r"[A-Za-z_][A-Za-z0-9_]*(?:\.[A-Za-z_][A-Za-z0-9_]*)*\Z")
IDENTIFIER = re.compile(r"[A-Za-z_][A-Za-z0-9_]*\Z")


def _fail(message):
    raise ValueError("lualib: " + message)


def _keys(value, allowed, location):
    if not isinstance(value, dict) or set(value) - set(allowed):
        _fail(location + ": expected object; unknown fields are not allowed")


def _strings(value, location):
    if not isinstance(value, list) or any(not isinstance(x, str) or not x or any(ord(c) < 32 or ord(c) == 127 for c in x) for x in value):
        _fail(location + ": expected an array of nonempty strings")
    return value


def _path(package, name, directory=False):
    if directory and name == ".":
        return package
    if (not isinstance(name, str) or not name or "\\" in name or any(ord(c) < 32 or ord(c) == 127 for c in name)
            or Path(name).is_absolute() or any(p in ("", ".", "..") for p in name.split("/"))):
        _fail("unsafe package path: " + repr(name))
    current = package
    for component in name.split("/"):
        current = current / component
        if current.is_symlink():
            _fail("symlink package path: " + str(current))
    if not current.exists() or (not current.is_dir() if directory else not current.is_file()):
        _fail("missing " + ("directory: " if directory else "file: ") + str(current))
    if not current.resolve().is_relative_to(package.resolve()):
        _fail("path escapes package: " + name)
    return current


def _flags(value, label):
    result = _strings(value, label)
    # File-bearing options belong in the explicit sources/archives/include_dirs
    # fields, so their paths can be checked before starting a compiler.
    for flag in result:
        if flag.startswith(("@", "-I", "-L", "-B", "--sysroot", "-isystem", "-iquote", "-include", "-imacros", "-o", "-MF", "-MT", "-MQ")) or flag in ("-c", "-E", "-S"):
            _fail(label + ": use structured fields instead of path/output option " + flag)
    return result


def discover(root=ROOT):
    """Return normalized catalog with Path inputs; never compile/load libraries.

    root is a repository-like directory containing lualib/. All exports carry
    declaration, declaration_text, sdk_path and profile_bits. source_inputs are
    every regular package input (including headers) used by build fingerprints.
    """
    root = Path(root).resolve()
    tree = root / "lualib"
    if tree.is_symlink() or (tree.exists() and not tree.is_dir()):
        _fail("lualib root must be a real directory")
    manifests = sorted(tree.rglob("library.json")) if tree.exists() else []
    libraries, exports, inputs, seen_names, seen_ids = [], [], set(), {}, set()
    source_identities = {}
    for manifest in manifests:
        if any(p.is_symlink() for p in [manifest, *manifest.parents] if p.is_relative_to(tree)):
            _fail("symlink manifest: " + str(manifest))
        package = manifest.parent
        try:
            data = json.loads(manifest.read_text(encoding="utf-8"))
        except (ValueError, UnicodeError, OSError) as error:
            _fail(str(manifest) + ": " + str(error))
        _keys(data, ("format_version", "id", "build", "exports"), str(manifest))
        if type(data.get("format_version")) is not int or data["format_version"] != 1:
            _fail(str(manifest) + ": format_version must be 1")
        library_id = data.get("id")
        if not isinstance(library_id, str) or not re.fullmatch(r"[A-Za-z_][A-Za-z0-9_-]{0,79}", library_id) or library_id.casefold() in seen_ids:
            _fail("invalid/duplicate library id: " + repr(library_id))
        seen_ids.add(library_id.casefold())
        build = data.get("build", {})
        _keys(build, ("sources", "archives", "include_dirs", "cflags", "ldflags", "system_libraries"), library_id + ".build")
        normalized = {"id": library_id, "manifest": manifest, "directory": package,
                      "sources": [], "archives": [], "include_dirs": [], "exports": []}
        for field in ("sources", "archives", "include_dirs"):
            normalized[field] = [_path(package, name, field == "include_dirs") for name in _strings(build.get(field, []), field)]
        if any(p.suffix.lower() != ".c" for p in normalized["sources"]):
            _fail(library_id + ": build.sources must be C .c files")
        if any(p.suffix != ".a" for p in normalized["archives"]):
            _fail(library_id + ": build.archives must be static .a archives")
        for field in ("cflags", "ldflags"):
            normalized[field] = _flags(build.get(field, []), library_id + "." + field)
        normalized["system_libraries"] = _strings(build.get("system_libraries", []), "system_libraries")
        if any(not re.fullmatch(r"[A-Za-z0-9_+-]+", name) for name in normalized["system_libraries"]):
            _fail("system_libraries must contain bare linker library names")
        if not isinstance(data.get("exports"), list) or not data["exports"]:
            _fail(library_id + ": exports must be a nonempty array")
        for export in data["exports"]:
            _keys(export, ("name", "kind", "entry", "source", "declaration", "profiles"), library_id + ".exports")
            name, kind = export.get("name"), export.get("kind")
            framework_http = (name == "ws.http" and library_id == "http" and
                              manifest == tree / "http/library.json")
            if not isinstance(name, str) or not MODULE.fullmatch(name) or (name.split(".")[0].casefold() in {x.casefold() for x in RESERVED} and not framework_http) or name.startswith("__"):
                _fail("reserved/invalid export name: " + repr(name))
            if name.casefold() in seen_names:
                _fail("duplicate/case-colliding export: " + name)
            seen_names[name.casefold()] = name
            if kind not in ("c", "lua", "ws"):
                _fail(name + ": kind must be c, lua or ws")
            declaration = _path(package, export.get("declaration"))
            if declaration.suffix != ".wd" or declaration.name == "package.wd":
                _fail(name + ": declaration must be a non-metadata .wd file")
            profiles = _strings(export.get("profiles", DEFAULT_PROFILES), name + ".profiles")
            if not profiles or len(set(profiles)) != len(profiles) or any(p not in PROFILES for p in profiles):
                _fail(name + ": invalid/duplicate profiles")
            profiles = [p for p in PROFILES if p in profiles]
            if framework_http and (kind != "ws" or export.get("source") != "http.ws" or
                                   export.get("declaration") != "http.wd" or profiles != ["server", "test"]):
                _fail("ws.http requires the implemented framework HTTP source and server/test profiles")
            item = {"name": name, "kind": kind, "library_id": library_id, "profiles": profiles,
                    "profile_bits": sum(PROFILES[p] for p in profiles), "declaration": declaration,
                    "declaration_text": declaration.read_text(encoding="utf-8"),
                    "sdk_path": name.replace(".", "/") + ".wd", "source": None, "source_path": None, "entry": None}
            if kind == "c":
                if "source" in export or not isinstance(export.get("entry"), str) or (not IDENTIFIER.fullmatch(export["entry"]) or not export["entry"].startswith("luaopen_")):
                    _fail(name + ": C export requires an entry symbol and no source")
                item["entry"] = export["entry"]
                if not normalized["sources"] and not normalized["archives"]:
                    _fail(name + ": C export requires build.sources or build.archives")
            else:
                if "entry" in export:
                    _fail(name + ": script exports cannot specify entry")
                source = _path(package, export.get("source"))
                if source.suffix != "." + kind or source.name == "package.lua" or source.name.endswith((".test.ws", "_test.ws", ".gen.ws", ".test.lua", "_test.lua", ".gen.lua", ".d.ws")):
                    _fail(name + ": expected an ordinary ." + kind + " implementation, not metadata/test/generator")
                item["source"], item["source_path"] = source, source.relative_to(root).as_posix()
                executable_identity = str(Path(item["source_path"]).with_suffix(".lua")).casefold()
                if executable_identity in source_identities and source_identities[executable_identity] != source:
                    _fail(name + ": script sources have a conflicting generated source identity")
                source_identities[executable_identity] = source
            normalized["exports"].append(item)
            exports.append(item)
        # Include all package files in the identity. This intentionally catches
        # headers, generated includes and deletion without guessing #includes.
        for path in package.rglob("*"):
            if path.is_symlink():
                _fail("symlink inside library package: " + str(path))
            if path.is_file():
                inputs.add(path)
        libraries.append(normalized)
    exports.sort(key=lambda x: x["name"])
    source_inputs = sorted(inputs)
    captured = {path: path.read_bytes() for path in source_inputs}
    for library in libraries:
        for archive in library["archives"]:
            if captured[archive].startswith(b"!<thin>\n"):
                _fail("thin archives reference uncaptured external objects; provide a regular static archive: " + str(archive))
    for export in exports:
        export["declaration_text"] = captured[export["declaration"]].decode("utf-8")
        export["source_bytes"] = captured[export["source"]] if export["source"] else None
    digest = hashlib.sha256()
    for path in source_inputs:
        digest.update(path.relative_to(root).as_posix().encode() + b"\0")
        digest.update(hashlib.sha256(captured[path]).digest())
    return {"schema_version": 1, "digest": digest.hexdigest(), "libraries": libraries,
            "exports": exports, "source_inputs": source_inputs, "root": root, "captured": captured}


def catalog_data(result):
    """JSON-safe implementation authority; declarations remain separate SDK data."""
    return {"schema_version": 1, "digest": result["digest"], "exports": [
        {k: item[k] for k in ("name", "kind", "library_id", "profiles", "profile_bits", "sdk_path", "source_path")}
        for item in result["exports"]]}
