#!/usr/bin/env python3
"""Package the local WS language extension, with its generated offline SDK.

Container layout and XML metadata follow microsoft/vscode-vsce src/package.ts:
https://github.com/microsoft/vscode-vsce/blob/main/src/package.ts
"""
from build_paths import default_build_dir
import argparse
import json
from pathlib import Path
import re
import xml.etree.ElementTree as ET
import zipfile
from build_ws_language_sdk import render as render_sdk, safe_sdk_path
from ws_lualib import discover, MODULE
from framework_extensions import discover as discover_framework
from ws_version import read_version

ROOT = Path(__file__).resolve().parent.parent
EXTENSION = ROOT / "extensions/ws-language"
SDK = ROOT / "language/sdk"
VSIX_NS = "http://schemas.microsoft.com/developer/vsx-schema/2011"
CONTENT_NS = "http://schemas.openxmlformats.org/package/2006/content-types"
FILES = (
    "package.json", "extension.js", "controller.js", "compiler.js", "sdk.js", "navigation.js", "symbols.js", "emmy.js", "debugger.js", "README.md",
    "language-configuration.json", "snippets.json", "syntaxes/ws.tmLanguage.json",
    "UPSTREAM.json", "LICENSE.teal",
)


def xml_bytes(root, namespace):
    ET.register_namespace("", namespace)
    return ET.tostring(root, encoding="utf-8", xml_declaration=True)


def sdk_members(sdk_root, catalog, framework=None):
    """Read exactly the advertised current SDK; never bundle native inputs."""
    sdk_root = Path(sdk_root)
    if sdk_root.is_symlink():
        raise ValueError("SDK root must not be a symlink")
    framework = discover_framework(ROOT) if framework is None else framework
    expected = render_sdk(catalog, framework)
    actual_declarations = {path.relative_to(sdk_root).as_posix() for path in sdk_root.rglob("*.wd")}
    if actual_declarations != {name for name in expected if name.endswith(".wd")}:
        raise ValueError("SDK declaration set is stale or contains unknown files; regenerate SDK")
    files = {}
    for name, content in expected.items():
        if name != "index.json" and not safe_sdk_path(name):
            raise ValueError("SDK has an unsafe declaration path")
        source = sdk_root
        for part in name.split("/"):
            source = source / part
            if source.is_symlink():
                raise ValueError("SDK contains a symlink or escaped path")
        if not source.is_file() or not source.resolve().is_relative_to(sdk_root.resolve()):
            raise ValueError("SDK contains a missing or escaped path")
        data = source.read_bytes()
        if data != content.encode("utf-8"):
            raise ValueError("SDK is stale: " + name + "; regenerate SDK")
        files[name] = data
    index = json.loads(files["index.json"])
    if index.get("catalog_digest") != catalog["digest"]:
        raise ValueError("SDK and runtime library catalog differ")
    if index.get("framework_catalog_digest") != framework["digest"]:
        raise ValueError("SDK and framework provider catalog differ")
    names, paths = set(), set()
    for module in index["modules"]:
        name = module.get("name")
        if not isinstance(name, str) or not MODULE.fullmatch(name) or name.casefold() in names:
            raise ValueError("SDK has a duplicate or invalid module name")
        relative = module.get("path")
        if not safe_sdk_path(relative) or relative not in files or relative.casefold() in paths:
            raise ValueError("SDK has a duplicate or invalid module target")
        names.add(name.casefold()); paths.add(relative.casefold())
    module_paths = {module["path"] for module in index["modules"]}
    for api in index["apis"]:
        relative = api.get("path")
        line = api.get("line")
        if relative not in module_paths or type(line) is not int or not 1 <= line <= files[relative].count(b"\n") + 1:
            raise ValueError("SDK API index has an invalid definition target")
    return {"extension/sdk/" + name: data for name, data in files.items()}


def build(output=None, *, sdk_root=None, catalog=None, framework=None):
    package = json.loads((EXTENSION / "package.json").read_text())
    # VERSION owns the product release. The source manifest's generated field
    # may be stale when this standalone packager is invoked after a version bump.
    package["version"] = read_version(ROOT)
    for key in ("name", "publisher"):
        if not re.fullmatch(r"[A-Za-z0-9_.-]+", package[key]):
            raise ValueError(f"invalid package {key}")
    if package.get("dependencies") or package.get("devDependencies"):
        raise ValueError("offline packager requires a dependency-free extension")
    root = ET.Element("PackageManifest", Version="2.0.0", xmlns=VSIX_NS)
    metadata = ET.SubElement(root, "Metadata")
    ET.SubElement(metadata, "Identity", Language="en-US", Id=package["name"], Version=package["version"], Publisher=package["publisher"])
    ET.SubElement(metadata, "DisplayName").text = package["displayName"]
    ET.SubElement(metadata, "Description").text = package["description"]
    ET.SubElement(metadata, "Categories").text = ",".join(package["categories"])
    ET.SubElement(metadata, "Tags").text = "lua,ws,language,compiler,debugger"
    ET.SubElement(metadata, "GalleryFlags").text = ""
    properties = ET.SubElement(metadata, "Properties")
    for key, value in {
        "Microsoft.VisualStudio.Code.Engine": package["engines"]["vscode"],
        "Microsoft.VisualStudio.Code.ExtensionKind": ",".join(package["extensionKind"]),
        "Microsoft.VisualStudio.Code.ExtensionDependencies": "",
        "Microsoft.VisualStudio.Code.ExtensionPack": "",
        "Microsoft.VisualStudio.Code.ExecutesCode": "true",
    }.items():
        ET.SubElement(properties, "Property", Id=key, Value=value)
    installation = ET.SubElement(root, "Installation")
    ET.SubElement(installation, "InstallationTarget", Id="Microsoft.VisualStudio.Code")
    ET.SubElement(root, "Dependencies")
    assets = ET.SubElement(root, "Assets")
    ET.SubElement(assets, "Asset", Type="Microsoft.VisualStudio.Code.Manifest", Path="extension/package.json", Addressable="true")
    ET.SubElement(assets, "Asset", Type="Microsoft.VisualStudio.Services.Content.Details", Path="extension/README.md", Addressable="true")
    content_types = ET.Element("Types", xmlns=CONTENT_NS)
    for suffix, content in {"json": "application/json", "js": "application/javascript", "md": "text/markdown", "ws": "text/plain", "wd": "text/plain", "teal": "text/plain", "vsixmanifest": "text/xml"}.items():
        ET.SubElement(content_types, "Default", Extension=suffix, ContentType=content)
    ET.SubElement(content_types, "Override", PartName="/extension/VERSION", ContentType="text/plain")
    members = {"extension.vsixmanifest": xml_bytes(root, VSIX_NS), "[Content_Types].xml": xml_bytes(content_types, CONTENT_NS)}
    members.update({"extension/" + name: (EXTENSION / name).read_bytes() for name in FILES})
    members["extension/package.json"] = (json.dumps(package, ensure_ascii=False, indent=2) + "\n").encode("utf-8")
    members["extension/VERSION"] = (package["version"] + "\n").encode("utf-8")
    for name in ("hub.js", "listener.js"):
        members["extension/debug/" + name] = (ROOT / "extensions/ws-lua-debug" / name).read_bytes()
    # Generated declarations are copied into the artifact, not production paths.
    # Validate the index and all advertised jump-to-definition targets.
    sdk_files = sdk_members(sdk_root or SDK, discover(ROOT) if catalog is None else catalog, framework)
    sdk_index = json.loads(sdk_files.get("extension/sdk/index.json", b"{}"))
    if not isinstance(sdk_index, dict) or sdk_index.get("ws_version") != package["version"]:
        raise ValueError("SDK WS version differs from VERSION; regenerate SDK")
    members.update(sdk_files)
    output = output or default_build_dir() / f"extensions/{package['name']}-{package['version']}.vsix"
    output.parent.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(output, "w", compression=zipfile.ZIP_DEFLATED) as archive:
        for name, content in sorted(members.items()):
            item = zipfile.ZipInfo(name, date_time=(2026, 1, 1, 0, 0, 0))
            item.compress_type = zipfile.ZIP_DEFLATED
            item.external_attr = 0o100644 << 16
            archive.writestr(item, content)
    # Reopen the actual artifact: check CRC, exact allowlist, namespace and all
    # manifest asset paths, rather than merely checking our in-memory objects.
    with zipfile.ZipFile(output) as archive:
        if archive.testzip() or set(archive.namelist()) != set(members):
            raise ValueError("invalid VSIX members/CRC")
        manifest = ET.fromstring(archive.read("extension.vsixmanifest"))
        if manifest.tag != f"{{{VSIX_NS}}}PackageManifest":
            raise ValueError("invalid VSIX schema namespace")
        identity = manifest.find(f"{{{VSIX_NS}}}Metadata/{{{VSIX_NS}}}Identity")
        if identity.attrib["Id"] != package["name"] or identity.attrib["Version"] != package["version"]:
            raise ValueError("VSIX identity differs from package.json")
        for asset in manifest.findall(f"{{{VSIX_NS}}}Assets/{{{VSIX_NS}}}Asset"):
            if asset.attrib["Path"] not in archive.namelist():
                raise ValueError("missing VSIX asset")
        ET.fromstring(archive.read("[Content_Types].xml"))
        bundled = json.loads(archive.read("extension/package.json"))
        if bundled["version"] != package["version"]:
            raise ValueError("VSIX package version differs from VERSION")
        if archive.read("extension/VERSION") != (package["version"] + "\n").encode("utf-8"):
            raise ValueError("VSIX VERSION snapshot differs from package version")
        if bundled["main"].removeprefix("./") not in FILES:
            raise ValueError("missing extension entry point")
    print(f"VSIX built and verified: {output.relative_to(ROOT) if output.is_relative_to(ROOT) else output}")
    return output


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path)
    args = parser.parse_args()
    build(args.output)
