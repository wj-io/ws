#!/usr/bin/env python3
"""Package the local WS language extension, with its generated offline SDK.

Container layout and XML metadata follow microsoft/vscode-vsce src/package.ts:
https://github.com/microsoft/vscode-vsce/blob/main/src/package.ts
"""
import argparse
import json
from pathlib import Path
import re
import xml.etree.ElementTree as ET
import zipfile

ROOT = Path(__file__).resolve().parent.parent
EXTENSION = ROOT / "extensions/ws-language"
SDK = ROOT / "language/sdk"
VSIX_NS = "http://schemas.microsoft.com/developer/vsx-schema/2011"
CONTENT_NS = "http://schemas.openxmlformats.org/package/2006/content-types"
FILES = (
    "package.json", "extension.js", "controller.js", "compiler.js", "sdk.js", "debugger.js", "README.md",
    "language-configuration.json", "snippets.json", "syntaxes/ws.tmLanguage.json",
    "UPSTREAM.json", "LICENSE.teal",
)


def xml_bytes(root, namespace):
    ET.register_namespace("", namespace)
    return ET.tostring(root, encoding="utf-8", xml_declaration=True)


def build(output=None):
    package = json.loads((EXTENSION / "package.json").read_text())
    for key in ("name", "version", "publisher"):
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
    members = {"extension.vsixmanifest": xml_bytes(root, VSIX_NS), "[Content_Types].xml": xml_bytes(content_types, CONTENT_NS)}
    members.update({"extension/" + name: (EXTENSION / name).read_bytes() for name in FILES})
    for name in ("hub.js", "listener.js"):
        members["extension/debug/" + name] = (ROOT / "extensions/ws-lua-debug" / name).read_bytes()
    # Generated declarations are copied into the artifact, not production paths.
    # Validate the index and all advertised jump-to-definition targets.
    sdk_index = json.loads((SDK / "index.json").read_text())
    sdk_files = sorted(SDK.rglob("*.wd")) + [SDK / "index.json"]
    for source in sdk_files:
        if source.is_symlink() or not source.resolve().is_relative_to(SDK.resolve()):
            raise ValueError("SDK contains a symlink or escaped path")
        members["extension/sdk/" + source.relative_to(SDK).as_posix()] = source.read_bytes()
    modules = sdk_index.get("modules", [])
    if isinstance(modules, dict):
        modules = list(modules.values())
    if not modules:
        raise ValueError("SDK index has no modules")
    for module in modules:
        for entry in [module] + module.get("apis", module.get("entries", [])):
            target = entry.get("path", module.get("path"))
            if not target or not target.endswith('.wd') or "extension/sdk/" + target not in members:
                raise ValueError("SDK index points to a missing declaration")
    for api in sdk_index.get("apis", []):
        if not api.get("path", "").endswith('.wd') or "extension/sdk/" + api.get("path", "") not in members or not isinstance(api.get("line"), int) or api["line"] < 1:
            raise ValueError("SDK API index has an invalid definition target")
    output = output or ROOT / f"build/extensions/{package['name']}-{package['version']}.vsix"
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
        if json.loads(archive.read("extension/package.json"))["main"].removeprefix("./") not in FILES:
            raise ValueError("missing extension entry point")
    print(f"VSIX built and verified: {output.relative_to(ROOT) if output.is_relative_to(ROOT) else output}")
    return output


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path)
    args = parser.parse_args()
    build(args.output)
