#!/usr/bin/env python3
"""WS-owned core provenance, mutable-source identities and self-contained bundle."""
from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
LUA = ROOT / "build/tools/lua"


class CompilerCoreScenarios(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory(prefix="ws-core-")
        self.addCleanup(self.temporary.cleanup)
        self.root = Path(self.temporary.name).resolve()
        self.core = self.root / "src/compiler/core"
        shutil.copytree(ROOT / "src/compiler", self.root / "src/compiler")
        shutil.copytree(ROOT / "language/sdk", self.root / "language/sdk")
        (self.root / "src/common").mkdir()
        shutil.copy2(ROOT / "src/common/sha256.inc", self.root / "src/common/sha256.inc")
        (self.root / "tools").mkdir()
        shutil.copy2(ROOT / "tools/build_ws_compiler.py", self.root / "tools/build_ws_compiler.py")
        shutil.copy2(ROOT / "tools/build_ws_core_stdlib.lua", self.root / "tools/build_ws_core_stdlib.lua")

    def builder(self, *arguments, expected=0):
        result = subprocess.run(["python3", str(self.root / "tools/build_ws_compiler.py"), *arguments],
                                cwd=self.root, capture_output=True, text=True, timeout=15)
        self.assertEqual(result.returncode, expected, result.stdout + result.stderr)
        return result

    def origin(self):
        return json.loads((self.core / "ORIGIN.json").read_text())

    def save_origin(self, value):
        (self.core / "ORIGIN.json").write_text(json.dumps(value, indent=2) + "\n")

    def identity(self):
        return json.loads((self.root / "build/compiler-build.json").read_text())

    def test_fork_verifies_and_bundle_compiles_with_only_preloaded_modules(self):
        self.assertFalse((self.root / "vendor").exists())
        self.assertIn("WS compiler core verified", self.builder("--verify-only").stdout)
        self.builder()
        bundle = self.root / "build/include/ws_compiler_bundle.lua"
        exercise = self.root / "exercise.lua"
        exercise.write_text('''
package.path = ""
package.cpath = ""
package.searchers = {package.searchers[1]}
local frontend = dofile(arg[1])
assert(frontend.compiler_core == "ws")
assert(frontend.core_version == "1.0.0")
assert(require("ws.compiler.core").version() == frontend.core_version)
for name in pairs(package.preload) do assert(not name:match("^teal[%.]?") and name ~= "teal", name) end
assert(not pcall(require, "teal"))
assert(type(require("ws.compiler.core.default.prelude")) == "string")
assert(type(require("ws.compiler.core.default.stdlib")) == "string")
local result = frontend.compile{
 root="/snapshot",files={["package.wd"]="return {public=true}",
 ["main.ws"]="local value: integer = 42; print(value)"},entries={"main.ws"},
 sdk=require("ws.compiler_sdk"),mode="production"}
assert(result.ok, result.diagnostics[1] and result.diagnostics[1].message)
assert(result.profile == "ws-0.1")
assert(load(result.outputs["main.lua"]))
print("WS_CORE_STANDALONE_OK")
''')
        result = subprocess.run([str(LUA), str(exercise), str(bundle)], cwd=self.root,
                                capture_output=True, text=True, timeout=15)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn("WS_CORE_STANDALONE_OK", result.stdout)
        inputs = self.identity()
        self.assertEqual(inputs["compiler_core"], "ws")
        self.assertEqual(inputs["core_origin"], self.origin()["upstream"])
        self.assertNotIn("core_bootstrap.lua", bundle.read_text())
        self.assertFalse(any(name.startswith("vendor/") for name in inputs["sources"]))

    def test_mutable_core_source_changes_build_identity_without_rewriting_provenance(self):
        self.builder()
        before = self.identity()
        original_origin = (self.core / "ORIGIN.json").read_bytes()
        source = self.core / "lexer.lua"
        source.write_text(source.read_text() + "\n-- WS-maintained source revision\n")
        self.builder("--verify-only")
        self.builder()
        after = self.identity()
        self.assertNotEqual(before["build_id"], after["build_id"])
        self.assertEqual(original_origin, (self.core / "ORIGIN.json").read_bytes())
        self.assertEqual(after["sources"]["src/compiler/core/lexer.lua"], hashlib.sha256(source.read_bytes()).hexdigest())
        declaration = self.core / "default/stdlib.wd"
        declaration.write_text(declaration.read_text() + "\n-- WS standard declaration revision\n")
        self.assertIn("cache is stale", self.builder("--verify-only", expected=1).stderr)
        regenerated = subprocess.run([str(LUA), "tools/build_ws_core_stdlib.lua"], cwd=self.root,
                                     capture_output=True, text=True, timeout=15)
        self.assertEqual(regenerated.returncode, 0, regenerated.stdout + regenerated.stderr)
        self.builder()
        self.assertNotEqual(after["build_id"], self.identity()["build_id"])
        self.assertEqual(after["sources"]["tools/build_ws_core_stdlib.lua"],
                         hashlib.sha256((self.root / "tools/build_ws_core_stdlib.lua").read_bytes()).hexdigest())

    def test_missing_unlisted_and_symlink_sources_are_rejected(self):
        source = self.core / "lexer.lua"
        content = source.read_bytes()
        source.unlink()
        self.assertIn("inventory", self.builder("--verify-only", expected=1).stderr)
        source.write_bytes(content)
        added = self.core / "unlisted.lua"
        added.write_text("return {}\n")
        self.assertIn("inventory", self.builder("--verify-only", expected=1).stderr)
        added.unlink()
        source.unlink()
        source.symlink_to(self.core / "parser.lua")
        self.assertIn("symlinks", self.builder("--verify-only", expected=1).stderr)

    def test_authored_core_modules_need_an_explicit_inventory_entry(self):
        self.builder()
        previous = self.identity()["build_id"]
        (self.core / "ws_extension.lua").write_text("return {owned_by='ws'}\n")
        origin = self.origin()
        origin["files"]["ws_extension.lua"] = {"origin": "ws"}
        self.save_origin(origin)
        self.builder("--verify-only")
        self.builder()
        self.assertNotEqual(previous, self.identity()["build_id"])
        self.assertIn('package.preload["ws.compiler.core.ws_extension"]',
                      (self.root / "build/include/ws_compiler_bundle.lua").read_text())

    def test_namespace_regressions_cannot_reintroduce_external_fallbacks(self):
        source = self.core / "lexer.lua"
        source.write_text(source.read_text() + '\nrequire("teal.lexer")\n')
        self.assertIn("obsolete external compiler namespace", self.builder("--verify-only", expected=1).stderr)

    def test_schema_historical_hash_and_required_license_are_validated(self):
        original = self.origin()
        for field, value in (("schema_version", 2), ("compiler_core", "teal"), ("core_version", "development")):
            with self.subTest(field=field):
                origin = self.origin()
                origin[field] = value
                self.save_origin(origin)
                self.builder("--verify-only", expected=1)
                self.save_origin(original)
        origin = self.origin()
        origin["files"]["lexer.lua"]["upstream_sha256"] = "unknown"
        self.save_origin(origin)
        self.assertIn("historical source path/hash", self.builder("--verify-only", expected=1).stderr)
        self.save_origin(original)
        (self.core / "LICENSE").write_text("license removed\n")
        self.assertIn("MIT permission", self.builder("--verify-only", expected=1).stderr)

    def test_missing_ws_core_never_uses_an_external_tree(self):
        shutil.rmtree(self.core)
        external = self.root / "vendor/teal"
        external.mkdir(parents=True)
        (external / "upstream.lock").write_text("{}")
        self.assertIn("no external fallback", self.builder("--verify-only", expected=1).stderr)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--lua", type=Path, default=LUA)
    arguments, remaining = parser.parse_known_args()
    LUA = arguments.lua.resolve()
    unittest.main(argv=[__file__, *remaining])
