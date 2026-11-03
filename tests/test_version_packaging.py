#!/usr/bin/env python3
"""Verify that shipped VSIX identity follows VERSION across release bumps."""
import json
from pathlib import Path
import shutil
import sys
import tempfile
import unittest
from unittest.mock import patch
import xml.etree.ElementTree as ET
import zipfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import package_vscode_debug as debugger
import package_ws_language as language


class VersionPackagingTests(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory(prefix="ws-version-packaging-")
        self.addCleanup(self.temporary.cleanup)
        self.root = Path(self.temporary.name)
        shutil.copytree(ROOT / "extensions", self.root / "extensions")
        # Keep an intentionally different development manifest version. The
        # standalone packagers must use VERSION without rewriting source files.
        for name in ("ws-language", "ws-lua-debug"):
            source = self.root / "extensions" / name / "package.json"
            manifest = json.loads(source.read_text())
            manifest["version"] = "0.0.1"
            source.write_text(json.dumps(manifest))

    def build(self, module, output=None, *, sdk_version=None):
        name = "ws-language" if module is language else "ws-lua-debug"
        with patch.object(module, "ROOT", self.root), \
                patch.object(module, "EXTENSION", self.root / "extensions" / name), \
                patch.object(module, "default_build_dir", return_value=self.root / "build"):
            if module is language:
                # SDK catalog validation has its own real artifact tests. This
                # regression isolates release stamping from the current SDK.
                version = sdk_version if sdk_version is not None else (self.root / "VERSION").read_text().strip()
                sdk = {"extension/sdk/index.json": json.dumps({"ws_version": version}).encode("utf-8")}
                with patch.object(language, "sdk_members", return_value=sdk):
                    return module.build(output, catalog={}, framework={})
            return module.build(output)

    def assert_version(self, module, artifact, version):
        with zipfile.ZipFile(artifact) as archive:
            manifest = json.loads(archive.read("extension/package.json"))
            xml = ET.fromstring(archive.read("extension.vsixmanifest"))
            identity = xml.find(f"{{{module.VSIX_NS}}}Metadata/{{{module.VSIX_NS}}}Identity")
            self.assertEqual(manifest["version"], version)
            self.assertEqual(identity.attrib["Version"], version)
            self.assertEqual(archive.read("extension/VERSION"), (version + "\n").encode("utf-8"))
            content_types = ET.fromstring(archive.read("[Content_Types].xml"))
            overrides = content_types.findall(f"{{{module.CONTENT_NS}}}Override")
            self.assertTrue(any(item.attrib == {"PartName": "/extension/VERSION", "ContentType": "text/plain"}
                                for item in overrides))

    def test_release_bump_updates_both_vsix_names_and_embedded_identity(self):
        for module, name in ((language, "ws-language"), (debugger, "ws-lua-debug")):
            source = self.root / "extensions" / name / "package.json"
            before = source.read_bytes()
            for version in ("2.3.4-rc.2", "2.3.4"):
                with self.subTest(extension=name, version=version):
                    (self.root / "VERSION").write_text(version + "\n")
                    artifact = self.build(module)
                    self.assertEqual(artifact.name, f"{name}-{version}.vsix")
                    self.assert_version(module, artifact, version)
                    self.assertEqual(source.read_bytes(), before)

    def test_custom_output_keeps_release_identity_and_invalid_version_does_not_write(self):
        for module in (language, debugger):
            with self.subTest(extension=module.__name__):
                (self.root / "VERSION").write_text("3.0.0-dev\n")
                output = self.root / (module.__name__ + ".vsix")
                self.assertEqual(self.build(module, output), output)
                self.assert_version(module, output, "3.0.0-dev")
                before = output.read_bytes()
                (self.root / "VERSION").write_text("not-a-version\n")
                with self.assertRaises(ValueError):
                    self.build(module, output)
                self.assertEqual(output.read_bytes(), before)

    def test_mixed_release_sdk_does_not_overwrite_existing_vsix(self):
        (self.root / "VERSION").write_text("4.0.0-dev\n")
        output = self.root / "ws-language.vsix"
        self.build(language, output)
        before = output.read_bytes()
        with patch.object(language.zipfile, "ZipFile", side_effect=AssertionError("must reject before opening ZIP")):
            with self.assertRaisesRegex(ValueError, "SDK WS version differs from VERSION"):
                self.build(language, output, sdk_version="3.9.9")
        self.assertEqual(output.read_bytes(), before)


if __name__ == "__main__":
    unittest.main()
