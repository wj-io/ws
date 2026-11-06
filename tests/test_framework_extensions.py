#!/usr/bin/env python3
"""Offline provider catalog/SDK/package contracts; never load a shared object."""
from build_paths import default_build_dir
import copy
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch
import zipfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import build_framework_extensions as release
import build_ws_language_sdk as sdk
import framework_extensions as catalog
import package_ws_language as vsix
from ws_lualib import discover as libraries
from build_lualib import lua_data


def elf_library():
    value = bytearray(64)
    value[:7] = b"\x7fELF\x02\x01\x01"
    struct.pack_into("<HH", value, 16, 3, 62)
    return bytes(value)


class FrameworkExtensionTests(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory(prefix="ws-framework-package-")
        self.root = Path(self.temporary.name).resolve()
        (self.root / "VERSION").write_bytes((ROOT / "VERSION").read_bytes())
        self.manifest = json.loads((ROOT / "clib/wsio/extension.json").read_text())
        self.manifest_path = self.root / "clib/wsio/extension.json"
        self.manifest_path.parent.mkdir(parents=True)
        self.write_manifest()
        for item in self.manifest["headers"]:
            target = self.root / item["source"]
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_text("/* portable pure-C package fixture */\n")
        for item in self.manifest["api"]:
            target = self.root / item["source"]
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes((ROOT / item["source"]).read_bytes())
        self.build = self.root / "build"
        (self.build / "lib").mkdir(parents=True)
        self.binary = self.build / "lib/libwsio.so"
        # It is intentionally not loadable code. Publication may inspect and
        # hash a shared-object header but must never execute a factory/dlopen.
        self.binary.write_bytes(elf_library())
        self.sdk_root = self.root / "language/sdk"

    def tearDown(self):
        self.temporary.cleanup()

    def write_manifest(self):
        self.manifest_path.write_text(json.dumps(self.manifest))

    def generated(self):
        found = catalog.discover(self.root)
        rendered = sdk.render(libraries(self.root), found)
        sdk.publish(rendered, self.sdk_root)
        return found, rendered

    def test_only_implemented_host_adapters_grant_ws_value_bindings(self):
        found = catalog.discover(self.root)
        self.assertEqual({row["name"] for row in found["exports"]}, {"ws.net", "ws.bytebuf", "ws.wcp"})
        self.assertEqual(found["providers"][0]["capabilities"], [{"id": "wsio.core", "abi_major": 1, "abi_minor": 0}])
        self.assertTrue(all(row["adapter"] == "wsio-v1" for row in found["exports"]))
        for key, value in (("name", "ws.fake"), ("adapter", "future-factory"), ("kind", "c"), ("name", {})):
            self.manifest["exports"][0][key] = value
            self.write_manifest()
            with self.subTest(key=key, value=value), self.assertRaisesRegex(ValueError, "host adapter"):
                catalog.discover(self.root)
            self.manifest = json.loads((ROOT / "clib/wsio/extension.json").read_text())
        self.manifest["id"] = "other"
        self.write_manifest()
        with self.assertRaisesRegex(ValueError, "host adapter"):
            catalog.discover(self.root)

    def test_pure_capability_provider_does_not_create_a_lua_factory(self):
        self.manifest.update(id="metrics", binary="libmetrics", exports=[], sdk_dependencies=[], features=[],
                             capabilities=[{"id": "metrics.core", "abi_major": 2, "abi_minor": 0}])
        self.write_manifest()
        found = catalog.discover(self.root)
        self.assertEqual(found["exports"], [])
        index = json.loads(sdk.render(libraries(self.root), found)["index.json"])
        net = next(row for row in index["modules"] if row["name"] == "ws.net")
        self.assertEqual(net["scope"], "declarations")
        self.assertFalse(net["provider_available"])
        self.assertEqual(net["profiles"], [])

    def test_sdk_provenance_reuses_declarations_and_keeps_api_count(self):
        found, rendered = self.generated()
        index = json.loads(rendered["index.json"])
        without_provider = copy.deepcopy(found)
        without_provider["providers"] = []; without_provider["exports"] = []
        baseline = json.loads(sdk.render(libraries(self.root), without_provider)["index.json"])
        self.assertEqual(index["api_count"], baseline["api_count"])
        self.assertEqual(index["ws_version"], (ROOT / "VERSION").read_text().strip())
        self.assertEqual(index["framework_catalog_digest"], found["digest"])
        self.assertEqual(len({row["path"] for row in index["modules"]}), len(index["modules"]))
        rows = [row for row in index["apis"] if row["module"] in ("ws.net", "ws.bytebuf", "ws.wcp")]
        self.assertTrue(rows)
        self.assertTrue(all(row["origin"] == "framework" and row["provider_id"] == "wsio" and row["provider_version"] == "1.1.0" for row in rows))
        self.assertTrue(all(row["kind"] in ("function", "method") for row in rows))
        for row in rows:
            self.assertLessEqual(row["line"], rendered[row["path"]].count("\n") + 1)

    def test_release_lock_uses_binary_platform_and_current_sdk_bytes(self):
        found, rendered = self.generated()
        release.build(self.build, root=self.root, sdk_root=self.sdk_root)
        target = self.build / "extensions/native/wsio"
        manifest = json.loads((target / "manifest.json").read_text())
        self.assertEqual((manifest["platform"], manifest["architecture"]), ("linux", "x86_64"))
        self.assertEqual(manifest["framework_catalog_digest"], found["digest"])
        self.assertEqual(manifest["sdk_digest"], json.loads(rendered["index.json"])["digest"])
        self.assertEqual(manifest["ws_version"], (ROOT / "VERSION").read_text().strip())
        self.assertEqual((target / "VERSION").read_bytes(), (ROOT / "VERSION").read_bytes())
        self.assertEqual({path.name for path in (target / "sdk/ws").glob("*.wd")}, {"types.wd", "net.wd", "bytebuf.wd", "wcp.wd"})
        for name, identity in manifest["files"].items():
            content = (target / name).read_bytes()
            self.assertEqual(identity, {"sha256": hashlib.sha256(content).hexdigest(), "bytes": len(content)})
        for name in ("ws/types.wd", "ws/net.wd", "ws/bytebuf.wd", "ws/wcp.wd"):
            self.assertEqual((target / "sdk" / name).read_bytes(), (self.sdk_root / name).read_bytes())
        subset = json.loads((target / "sdk/index.json").read_text())
        self.assertTrue(subset["subset"])
        self.assertEqual(subset["ws_version"], manifest["ws_version"])
        self.assertEqual({row["name"] for row in subset["modules"]}, {"ws.types", "ws.net", "ws.bytebuf", "ws.wcp"})
        self.assertTrue(all(row["module"] in ("ws.net", "ws.bytebuf", "ws.wcp") for row in subset["apis"]))
        release.build(self.build, root=self.root, sdk_root=self.sdk_root, check=True)

    def test_stale_sdk_or_modified_release_is_preserved(self):
        found, _ = self.generated()
        release.build(self.build, root=self.root, sdk_root=self.sdk_root)
        target = self.build / "extensions/native/wsio"
        before = (target / "manifest.json").read_bytes()
        (self.sdk_root / "ws/net.wd").write_text("-- stale declaration\n")
        with self.assertRaisesRegex(ValueError, "stale"):
            release.build(self.build, root=self.root, sdk_root=self.sdk_root)
        self.assertEqual((target / "manifest.json").read_bytes(), before)
        sdk.publish(sdk.render(libraries(self.root), found), self.sdk_root)
        (target / "sdk/ws/net.wd").write_text("-- user modification\n")
        with self.assertRaisesRegex(ValueError, "modified"):
            release.build(self.build, root=self.root, sdk_root=self.sdk_root)
        self.assertIn("user modification", (target / "sdk/ws/net.wd").read_text())

    def test_unknown_files_symlinks_and_failed_replacement_do_not_erase_release(self):
        self.generated()
        release.build(self.build, root=self.root, sdk_root=self.sdk_root)
        target = self.build / "extensions/native/wsio"
        (target / "unknown.txt").write_text("keep me")
        with self.assertRaisesRegex(ValueError, "unknown"):
            release.build(self.build, root=self.root, sdk_root=self.sdk_root)
        (target / "unknown.txt").unlink()
        (target / "escape").symlink_to(self.root)
        with self.assertRaisesRegex(ValueError, "symlink"):
            release.build(self.build, root=self.root, sdk_root=self.sdk_root)
        (target / "escape").unlink()
        before = release.existing_files(target)
        self.binary.write_bytes(elf_library() + b"changed")
        original = release.os.replace
        def fail_final(source, destination):
            if Path(source).name.startswith(".ws-framework-stage-") and Path(destination) == target:
                raise OSError("injected publication failure")
            return original(source, destination)
        with patch.object(release.os, "replace", side_effect=fail_final), self.assertRaisesRegex(OSError, "injected"):
            release.build(self.build, root=self.root, sdk_root=self.sdk_root)
        self.assertEqual(release.existing_files(target), before)

    def test_vsix_contains_provider_wd_metadata_and_no_native_payload(self):
        found, _ = self.generated()
        output = vsix.build(self.root / "extension.vsix", sdk_root=self.sdk_root, catalog=libraries(self.root), framework=found)
        with zipfile.ZipFile(output) as archive:
            names = archive.namelist()
            self.assertIn("extension/sdk/ws/net.wd", names)
            self.assertIn("extension/sdk/ws/bytebuf.wd", names)
            self.assertFalse(any(name.endswith((".so", ".dylib", ".a", ".c", ".h", ".def")) for name in names))
            index = json.loads(archive.read("extension/sdk/index.json"))
            self.assertEqual(index["framework_catalog_digest"], found["digest"])
            self.assertEqual(index["framework_providers"][0]["id"], "wsio")

    def test_executable_or_unknown_binary_is_not_packaged_as_provider(self):
        value = bytearray(elf_library())
        struct.pack_into("<H", value, 16, 2)
        with self.assertRaisesRegex(ValueError, "shared object"):
            release.binary_identity(value)
        with self.assertRaisesRegex(ValueError, "not a supported"):
            release.binary_identity(b"not native code")
        macho = bytearray(32)
        macho[:4] = b"\xcf\xfa\xed\xfe"
        struct.pack_into("<III", macho, 4, 0x0100000C, 0, 6)
        self.assertEqual(release.binary_identity(macho)["architecture"], "arm64")

    def test_frontend_uses_trusted_bindings_and_cannot_invent_factories(self):
        interpreter = Path(os.environ.get("WS_INTERNAL_LUA", default_build_dir() / "tools/lua")).resolve()
        if not interpreter.is_file():
            self.skipTest("build the internal Lua tool to verify compiler integration")
        found, rendered = self.generated()
        sdk_sources = {name[:-3].replace("/", "."): text for name, text in rendered.items() if name.endswith(".wd")}
        base = {"root": "/framework-fixture", "files": {"package.wd": 'return {module="app"}',
                 "main.ws": 'local net=require("ws.net")\nreturn net.stats()\n'},
                "entries": ["main.ws"], "mode": "production", "sdk": sdk_sources,
                "framework": catalog.catalog_data(found)}
        absent = copy.deepcopy(base); absent["framework"]["exports"] = []
        legacy = copy.deepcopy(base); del legacy["framework"]
        typed = copy.deepcopy(absent); typed["files"]["main.ws"] = 'local type Net=require("ws.net")\nreturn {}\n'
        invented = copy.deepcopy(base); invented["framework"]["exports"][0]["name"] = "ws.fake"
        denied = copy.deepcopy(base)
        for item in denied["framework"]["exports"]: item["profiles"] = ["test"]
        config = copy.deepcopy(base); config["options"] = {"profile": "config"}
        requests = [base, absent, legacy, typed, invented, denied, config]
        entry = self.root / "frontend-input.lua"
        entry.write_text("return " + lua_data(requests))
        driver = self.root / "frontend-probe.lua"
        driver.write_text("local root=arg[1]; dofile(root..'/src/compiler/core_bootstrap.lua').install(root..'/src/compiler/core'); "
                          "for _,name in ipairs({'generator','directives'}) do package.preload['ws.compiler.'..name]=assert(loadfile(root..'/src/compiler/'..name..'.lua')) end; "
                          "local frontend=dofile(root..'/src/compiler/frontend.lua'); local driver=dofile(root..'/src/compiler/driver.lua'); "
                          "local requests=dofile(arg[2]); local expected={true,false,true,true,false,false,false}; "
                          "local codes={'','DECLARATION_WITHOUT_IMPLEMENTATION','','','INVALID_FRAMEWORK_CATALOG','FRAMEWORK_PROFILE_FORBIDDEN','FRAMEWORK_PROFILE_FORBIDDEN'}; "
                          "for index,input in ipairs(requests) do local result=frontend.compile(input); assert(result.ok==expected[index],driver.report_json(result.diagnostics)); "
                          "if not expected[index] then local found=false; for _,d in ipairs(result.diagnostics) do if d.code==codes[index] then found=true end end; assert(found,driver.report_json(result.diagnostics)) end end; "
                          "local result=frontend.compile_admin({source='local n=require(\"ws.net\");return n.stats()',name='probe.ws',sdk=requests[2].sdk,framework=requests[2].framework}); "
                          "assert(not result.ok,'admin compiler lost its framework catalog'); print('FRAMEWORK_FRONTEND_OK')")
        result = subprocess.run([str(interpreter), str(driver), str(ROOT), str(entry)], capture_output=True, text=True, timeout=20)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn("FRAMEWORK_FRONTEND_OK", result.stdout)


if __name__ == "__main__":
    unittest.main()
