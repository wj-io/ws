#!/usr/bin/env python3
"""Exercise catalog SDK ownership and offline packaging without loading C code."""
import copy
import json
from pathlib import Path
import sys
import tempfile
import unittest
import zipfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import build_ws_language_sdk as sdk
import package_ws_language as package
from ws_lualib import discover


class LibrarySdkTests(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory(prefix="ws-lualib-sdk-")
        self.root = Path(self.temporary.name)
        self.library = self.root / "lualib/json"
        self.library.mkdir(parents=True)
        self.output = self.root / "sdk"
        self.declaration = (b"-- The strings record Fake and return Fake are comments.\r\n"
                            b"local record Json\r\n"
                            b"   record Options\r\n"
                            b"      hidden: string\r\n"
                            b"   end\r\n"
                            b"   -- Encode a value.\r\n"
                            b"   encode: function(value: string): string\r\n"
                            b"   version: string\r\n"
                            b"end\r\nreturn Json\r\n")
        (self.library / "json.wd").write_bytes(self.declaration)
        (self.library / "native.c").write_text("int luaopen_cjson(void *state) { return 0; }\n")
        (self.library / "wrapper.lua").write_text("return {}\n")
        self.manifest = {"format_version": 1, "id": "json_fixture",
                         "build": {"sources": ["native.c"]}, "exports": [
                             {"name": "cjson", "kind": "c", "entry": "luaopen_cjson", "declaration": "json.wd"},
                             {"name": "codec.json", "kind": "lua", "source": "wrapper.lua", "declaration": "json.wd", "profiles": ["run", "gen"]}]}
        self.write_manifest()

    def tearDown(self):
        self.temporary.cleanup()

    def write_manifest(self):
        (self.library / "library.json").write_text(json.dumps(self.manifest))

    def rendered(self):
        catalog = discover(self.root)
        return catalog, sdk.render(catalog)

    def test_verbatim_declarations_and_precise_catalog_members(self):
        catalog, rendered = self.rendered()
        sdk.publish(rendered, self.output)
        index = json.loads(rendered["index.json"])
        self.assertEqual(index["catalog_digest"], catalog["digest"])
        self.assertEqual((self.output / "cjson.wd").read_bytes(), self.declaration)
        self.assertEqual((self.output / "codec/json.wd").read_bytes(), self.declaration)
        modules = {row["name"]: row for row in index["modules"]}
        self.assertEqual(modules["codec.json"]["profiles"], ["run", "gen"])
        self.assertEqual(modules["cjson"]["origin"], "lualib")
        self.assertEqual(modules["cjson"]["library_id"], "json_fixture")
        self.assertEqual(modules["cjson"]["kind"], "c")
        apis = {row["name"]: row for row in index["apis"] if row.get("origin") == "lualib"}
        self.assertEqual(set(apis), {"cjson.encode", "cjson.version", "codec.json.encode", "codec.json.version"})
        self.assertEqual(apis["cjson.encode"]["line"], 7)
        self.assertEqual(apis["cjson.encode"]["summary"], "Encode a value.")
        self.assertEqual(apis["cjson.version"]["kind"], "value")
        self.assertIsNone(apis["cjson.encode"]["entry"])
        self.assertIsInstance(apis["cjson.encode"]["description"], list)
        sdk.publish(rendered, self.output, check=True)

    def test_deleted_export_cleanup_is_owned_and_checked_before_changes(self):
        _, first = self.rendered()
        sdk.publish(first, self.output)
        self.manifest["exports"].pop()
        self.write_manifest()
        _, second = self.rendered()
        with self.assertRaisesRegex(ValueError, "stale catalog declarations"):
            sdk.publish(second, self.output, check=True)
        self.assertTrue((self.output / "codec/json.wd").exists())
        sdk.publish(second, self.output)
        self.assertFalse((self.output / "codec/json.wd").exists())
        self.assertTrue((self.output / "cjson.wd").exists())
        unknown = self.output / "unknown.wd"
        unknown.write_text("return {}\n")
        with self.assertRaisesRegex(ValueError, "unknown stale SDK"):
            sdk.publish(second, self.output)
        self.assertTrue(unknown.exists())

    def test_modified_obsolete_declaration_is_preserved(self):
        _, first = self.rendered()
        sdk.publish(first, self.output)
        edited = self.output / "codec/json.wd"
        edited.write_text("-- user change\nreturn {}\n")
        before = (self.output / "index.json").read_bytes()
        self.manifest["exports"].pop()
        self.write_manifest()
        _, second = self.rendered()
        with self.assertRaisesRegex(ValueError, "obsolete SDK declaration was modified"):
            sdk.publish(second, self.output)
        self.assertIn("user change", edited.read_text())
        self.assertEqual((self.output / "index.json").read_bytes(), before)

    def test_catalog_cannot_shadow_builtin_names_or_paths(self):
        catalog = discover(self.root)
        for field, value in (("name", "ws.module"), ("sdk_path", "ws/module.wd")):
            invalid = copy.deepcopy(catalog)
            invalid["exports"][0][field] = value
            with self.subTest(field=field), self.assertRaisesRegex(ValueError, "conflicts"):
                sdk.render(invalid)

    def test_captured_declarations_and_removed_library_refresh_catalog(self):
        catalog = discover(self.root)
        (self.library / "json.wd").write_text("-- changed after discovery\nreturn {}\n")
        first = sdk.render(catalog)
        self.assertEqual(first["cjson.wd"].encode(), self.declaration)
        sdk.publish(first, self.output)
        (self.library / "library.json").unlink()
        empty, second = self.rendered()
        self.assertNotEqual(empty["digest"], catalog["digest"])
        sdk.publish(second, self.output)
        self.assertFalse((self.output / "cjson.wd").exists())
        self.assertFalse((self.output / "codec/json.wd").exists())
        self.assertTrue((self.output / "ws/module.wd").exists())

    def test_publication_plan_preflights_every_file_without_writing(self):
        _, first = self.rendered()
        plan = sdk.publish(first, self.output, plan=True)
        self.assertFalse(self.output.exists())
        self.assertEqual(plan[self.output / "cjson.wd"], self.declaration)
        sdk.publish(first, self.output)
        self.manifest["exports"].pop()
        self.write_manifest()
        _, second = self.rendered()
        before = {path: path.read_bytes() for path in self.output.rglob("*") if path.is_file()}
        plan = sdk.publish(second, self.output, plan=True)
        self.assertIsNone(plan[self.output / "codec/json.wd"])
        self.assertEqual(before, {path: path.read_bytes() for path in self.output.rglob("*") if path.is_file()})
        self.assertEqual(plan[self.output / "index.json"], second["index.json"].encode())

    def test_declaration_lookup_does_not_guess_aliases_or_literals(self):
        source = ('local marker = "record Wrong fake: string end return Wrong"\n'
                  '--[=[ record Wrong fake: string end return Wrong ]=]\n'
                  'local record Real\n'
                  '   encode: function(\n      value: {string: string}\n   ): string\n'
                  'end\nreturn Real\n')
        members, line = sdk.declaration_members(source)
        self.assertEqual(line, 3)
        self.assertEqual([(item["member"], item["line"]) for item in members], [("encode", 4)])
        self.assertEqual(sdk.declaration_members("local type Alias = Other\nreturn Alias\n")[0], [])

    def test_vsix_bundles_current_catalog_only_and_rejects_stale_sdk(self):
        catalog, rendered = self.rendered()
        sdk.publish(rendered, self.output)
        artifact = package.build(self.root / "ws-language.vsix", sdk_root=self.output, catalog=catalog)
        with zipfile.ZipFile(artifact) as archive:
            files = set(archive.namelist())
            self.assertIn("extension/sdk/cjson.wd", files)
            self.assertIn("extension/sdk/codec/json.wd", files)
            self.assertEqual(archive.read("extension/sdk/cjson.wd"), self.declaration)
            self.assertFalse(any(name.startswith("extension/sdk/") and not name.endswith((".wd", "index.json")) for name in files))
            self.assertFalse(any(name.endswith((".c", ".a")) for name in files))
        (self.output / "cjson.wd").write_text("return {}\n")
        with self.assertRaisesRegex(ValueError, "SDK is stale"):
            package.sdk_members(self.output, catalog)
        sdk.publish(rendered, self.output)
        (self.output / "unknown.wd").write_text("return {}\n")
        with self.assertRaisesRegex(ValueError, "unknown files"):
            package.sdk_members(self.output, catalog)


if __name__ == "__main__":
    unittest.main()
