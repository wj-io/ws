#!/usr/bin/env python3
"""Release version contracts, including rebuilt runtime/compiler identities."""
import argparse
import contextlib
import io
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import prepare_lua
import ws_version

BINARY = None


class VersionTests(unittest.TestCase):
    def test_semver_is_explicit_and_has_no_fallback(self):
        with tempfile.TemporaryDirectory(prefix="ws-version-") as temporary:
            root = Path(temporary)
            with self.assertRaisesRegex(ValueError, "cannot read WS version"):
                ws_version.read_version(root)
            for value in ("0.1.0-dev", "1.2.3", "2.0.0-rc.1+build.9", "0.0.0+001"):
                with self.subTest(valid=value):
                    (root / "VERSION").write_text(value + "\n")
                    self.assertEqual(ws_version.read_version(root), value)
            for value in ("", "01.2.3", "1.02.3", "1.2.3-01", "v1.2.3", "1.2", "1.2.3-", "1.2.3+", "1.2.3-a..b", " 1.2.3", "1.2.3 ", "1.2.3\n\n", "1.2.3\n2.0.0", "1.2.3\x00"):
                with self.subTest(invalid=value):
                    (root / "VERSION").write_text(value)
                    with self.assertRaisesRegex(ValueError, "invalid WS version"):
                        ws_version.read_version(root)

    def test_manifest_sync_and_check_keep_unrelated_fields(self):
        with tempfile.TemporaryDirectory(prefix="ws-version-sync-") as temporary:
            root = Path(temporary)
            (root / "VERSION").write_text("2.3.4-rc.2\n")
            for relative in ws_version.MANIFESTS:
                path = root / relative
                path.parent.mkdir(parents=True)
                path.write_text(json.dumps({"version": "0.0.1", "name": path.parent.name, "contributes": {"commands": ["unchanged"]}}))
            before = {name: (root / name).read_bytes() for name in ws_version.MANIFESTS}
            with self.assertRaisesRegex(ValueError, "stale"):
                ws_version.sync_manifests(root, check=True)
            self.assertEqual(before, {name: (root / name).read_bytes() for name in ws_version.MANIFESTS})
            self.assertEqual(ws_version.sync_manifests(root), list(ws_version.MANIFESTS))
            for name in ws_version.MANIFESTS:
                data = json.loads((root / name).read_text())
                self.assertEqual(data, {"version": "2.3.4-rc.2", "name": (root / name).parent.name, "contributes": {"commands": ["unchanged"]}})
            times = {name: (root / name).stat().st_mtime_ns for name in ws_version.MANIFESTS}
            self.assertEqual(ws_version.sync_manifests(root), [])
            ws_version.sync_manifests(root, check=True)
            self.assertEqual(times, {name: (root / name).stat().st_mtime_ns for name in ws_version.MANIFESTS})

    def test_cli_reads_its_source_root_from_another_working_directory(self):
        with tempfile.TemporaryDirectory(prefix="ws-version-cwd-") as temporary:
            result = subprocess.run([sys.executable, str(ROOT / "tools/ws_version.py")], cwd=temporary,
                                    capture_output=True, text=True, check=True)
        self.assertEqual(result.stdout, ws_version.read_version() + "\n")

    def test_version_change_rebuilds_runtime_metadata_and_header(self):
        # Exercise the real preparation writer with a tiny source fixture. No
        # network, native compiler or mutation of the repository is needed.
        with tempfile.TemporaryDirectory(prefix="ws-version-build-") as temporary:
            root = Path(temporary).resolve()
            (root / "vendor/source").mkdir(parents=True)
            (root / "vendor/source/lua.c").write_text("/* fixture */\n")
            (root / "Makefile").write_text("# fixture\n")
            (root / "tools").mkdir()
            (root / "tools/ws_version.py").write_bytes((ROOT / "tools/ws_version.py").read_bytes())
            lock = {"lua": {"version": "5.5.1", "tree": "vendor/source", "archive_sha256": "a" * 64}}
            info = []
            with patch.object(prepare_lua, "ROOT", root), patch.object(prepare_lua, "verify", return_value=(lock, [], [])), \
                 patch.object(prepare_lua, "ensure_build_platform", return_value={"platform": "macos-arm64", "target_os": "macos", "target_arch": "arm64"}), \
                 patch.object(prepare_lua.subprocess, "check_output", return_value="fixture compiler\n"), \
                 patch.object(sys, "argv", ["prepare_lua.py", "--build", "build/test"]), contextlib.redirect_stdout(io.StringIO()):
                for version in ("1.2.3-dev", "1.2.4"):
                    (root / "VERSION").write_text(version + "\n")
                    prepare_lua.main()
                    manifest = json.loads((root / "build/test/build-info.json").read_text())
                    self.assertEqual(manifest["runtime_version"], version)
                    self.assertIn('#define WS_RUNTIME_VERSION "' + version + '"', (root / "build/test/include/ws_build.h").read_text())
                    info.append(manifest)
            self.assertNotEqual(info[0]["vm_build_id"], info[1]["vm_build_id"])

    def test_built_runtime_compiler_sdk_and_document_versions_agree(self):
        if BINARY is None:
            self.skipTest("pass --binary to validate native outputs")
        expected = ws_version.read_version()
        output = subprocess.run([str(BINARY), "--version"], capture_output=True, text=True, check=True).stdout
        self.assertEqual(output.splitlines()[0], "ws " + expected)
        self.assertNotIn("teal", output.lower())
        report = json.loads(subprocess.run([str(BINARY), "check", "--version", "--json"], capture_output=True, text=True, check=True).stdout)
        self.assertEqual(report["language_version"], expected)
        build = BINARY.resolve().parent.parent
        self.assertEqual(json.loads((build / "build-info.json").read_text())["runtime_version"], expected)
        self.assertEqual(json.loads((build / "compiler-build.json").read_text())["language_version"], expected)
        self.assertEqual(json.loads((ROOT / "language/sdk/index.json").read_text())["ws_version"], expected)
        self.assertIn("<small>" + expected + " · Lua", (ROOT / "docs/api/index.html").read_text())
        self.assertIn("<title>WS 语言参考 · " + expected + "</title>", (ROOT / "docs/language/index.html").read_text())


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--binary", type=Path)
    args, remaining = parser.parse_known_args()
    BINARY = args.binary.resolve() if args.binary else None
    unittest.main(argv=[sys.argv[0], *remaining])
