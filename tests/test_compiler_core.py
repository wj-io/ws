#!/usr/bin/env python3
"""WS-owned core provenance, mutable-source identities and self-contained bundle."""
from __future__ import annotations

from build_paths import default_build_dir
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
LUA = default_build_dir() / "tools/lua"


class CompilerCoreScenarios(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory(prefix="ws-core-")
        self.addCleanup(self.temporary.cleanup)
        self.root = Path(self.temporary.name).resolve()
        self.core = self.root / "src/compiler/core"
        shutil.copy2(ROOT / "VERSION", self.root / "VERSION")
        shutil.copytree(ROOT / "src/compiler", self.root / "src/compiler")
        shutil.copytree(ROOT / "language/sdk", self.root / "language/sdk")
        (self.root / "src/common").mkdir()
        shutil.copy2(ROOT / "src/common/sha256.inc", self.root / "src/common/sha256.inc")
        (self.root / "tools").mkdir()
        shutil.copy2(ROOT / "tools/build_ws_compiler.py", self.root / "tools/build_ws_compiler.py")
        shutil.copy2(ROOT / "tools/build_paths.py", self.root / "tools/build_paths.py")
        shutil.copy2(ROOT / "tools/ws_version.py", self.root / "tools/ws_version.py")
        shutil.copy2(ROOT / "tools/ws_lualib.py", self.root / "tools/ws_lualib.py")
        shutil.copy2(ROOT / "tools/framework_extensions.py", self.root / "tools/framework_extensions.py")
        shutil.copy2(ROOT / "tools/build_ws_core_stdlib.lua", self.root / "tools/build_ws_core_stdlib.lua")

    def builder(self, *arguments, expected=0):
        result = subprocess.run(["python3", str(self.root / "tools/build_ws_compiler.py"), "--build", str(self.root / "build"), *arguments],
                                cwd=self.root, capture_output=True, text=True, timeout=15)
        self.assertEqual(result.returncode, expected, result.stdout + result.stderr)
        return result

    def origin(self):
        return json.loads((self.core / "ORIGIN.json").read_text())

    def save_origin(self, value):
        (self.core / "ORIGIN.json").write_text(json.dumps(value, indent=2) + "\n")

    def identity(self):
        return json.loads((self.root / "build/compiler-build.json").read_text())

    def update_fixture_sdk_release(self, version):
        """Model a regenerated SDK release without recreating its API generator."""
        sdk = self.root / "language/sdk"
        index_path = sdk / "index.json"
        index = json.loads(index_path.read_text())
        previous = index["ws_version"]
        index["ws_version"] = version
        for declaration in sdk.rglob("*.wd"):
            declaration.write_text(declaration.read_text().replace("-- WS release: " + previous + "\n",
                                                                    "-- WS release: " + version + "\n"))
        for declaration in index["declaration_files"]:
            declaration["sha256"] = hashlib.sha256((sdk / declaration["path"]).read_bytes()).hexdigest()
        index_path.write_text(json.dumps(index, indent=2) + "\n")

    def test_fork_verifies_and_bundle_compiles_with_only_preloaded_modules(self):
        self.assertFalse((self.root / "vendor").exists())
        self.assertIn("WS compiler core verified", self.builder("--verify-only").stdout)
        self.builder()
        bundle = self.root / "build/include/ws_compiler_bundle.lua"
        release_version = (self.root / "VERSION").read_text().strip()
        # A published compiler cannot depend on the checkout or its VERSION.
        (self.root / "VERSION").unlink()
        exercise = self.root / "exercise.lua"
        exercise.write_text('''
package.path = ""
package.cpath = ""
package.searchers = {package.searchers[1]}
local frontend = dofile(arg[1])
assert(frontend.version == arg[2] and frontend.language_version == arg[2])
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
        result = subprocess.run([str(LUA), str(exercise), str(bundle), release_version], cwd=self.root,
                                capture_output=True, text=True, timeout=15)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn("WS_CORE_STANDALONE_OK", result.stdout)
        inputs = self.identity()
        self.assertEqual(inputs["compiler_core"], "ws")
        self.assertEqual(inputs["core_origin"], self.origin()["upstream"])
        self.assertNotIn("core_bootstrap.lua", bundle.read_text())
        self.assertFalse(any(name.startswith("vendor/") for name in inputs["sources"]))

    def test_changing_release_updates_bundle_header_and_identity_without_core_version_change(self):
        self.builder()
        before = self.identity()
        release_version = "2.7.3-rc.1+fixture"
        (self.root / "VERSION").write_text(release_version + "\n")
        stale = self.builder(expected=1)
        self.assertIn("SDK release version differs from VERSION", stale.stderr)
        self.assertEqual(self.identity(), before, "stale declarations cannot replace the existing compiler")
        self.update_fixture_sdk_release(release_version)
        self.builder()
        after = self.identity()
        self.assertNotEqual(before["build_id"], after["build_id"])
        self.assertEqual(after["language_version"], release_version)
        self.assertEqual(after["core_version"], before["core_version"])
        self.assertEqual(after["core_origin"], before["core_origin"])
        self.assertEqual(after["sources"]["VERSION"], hashlib.sha256((self.root / "VERSION").read_bytes()).hexdigest())
        self.assertEqual(after["sources"]["language/sdk/index.json"],
                         hashlib.sha256((self.root / "language/sdk/index.json").read_bytes()).hexdigest())
        self.assertIn('#define WS_LANGUAGE_VERSION "' + release_version + '"',
                      (self.root / "build/include/ws_compiler_bundle.h").read_text())
        exercise = self.root / "release.lua"
        exercise.write_text('local f=dofile(arg[1]); assert(f.version==arg[2] and f.language_version==arg[2])\n')
        result = subprocess.run([str(LUA), str(exercise), str(self.root / "build/include/ws_compiler_bundle.lua"), release_version],
                                cwd=self.root.parent, capture_output=True, text=True, timeout=15)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)

    def test_sdk_release_is_required_but_provenance_verification_needs_no_sdk(self):
        index_path = self.root / "language/sdk/index.json"
        index = json.loads(index_path.read_text())
        index.pop("ws_version")
        index_path.write_text(json.dumps(index) + "\n")
        denied = self.builder(expected=1)
        self.assertIn("SDK release version differs from VERSION", denied.stderr)
        index_path.unlink()
        missing = self.builder(expected=1)
        self.assertIn("SDK index is missing", missing.stderr)
        self.builder("--verify-only")

    def test_direct_frontend_uses_its_source_release_from_another_working_directory(self):
        release_version = "2.7.3-rc.1+fixture"
        (self.root / "VERSION").write_text(release_version + "\n")
        exercise = self.root / "source-release.lua"
        exercise.write_text('''
local repository = assert(arg[1])
dofile(repository .. "/src/compiler/core_bootstrap.lua").install(repository .. "/src/compiler/core")
for _, name in ipairs({"generator", "directives"}) do
   package.preload["ws.compiler." .. name] = assert(loadfile(repository .. "/src/compiler/" .. name .. ".lua"))
end
-- A require loader's module-name argument must not become a version.
local frontend = assert(loadfile(repository .. "/src/compiler/frontend.lua"))("ws.compiler.frontend")
assert(frontend.version == arg[2] and frontend.language_version == arg[2])
''')
        result = subprocess.run([str(LUA), str(exercise), str(self.root), release_version],
                                cwd=self.root.parent, capture_output=True, text=True, timeout=15)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        (self.root / "VERSION").write_text("01.2.3\n")
        denied = subprocess.run([str(LUA), str(exercise), str(self.root), release_version],
                                cwd=self.root.parent, capture_output=True, text=True, timeout=15)
        self.assertNotEqual(denied.returncode, 0)
        self.assertIn("VERSION must contain one semantic version", denied.stderr)

    def test_catalog_and_leading_newline_sdk_literals_roundtrip_without_running_libraries(self):
        package = self.root / "lualib/probe"
        package.mkdir(parents=True)
        declaration = "\n-- 中文: preserve the first blank line\nlocal record Api\n value: function(): integer\nend\nreturn Api\n"
        (package / "api.wd").write_text(declaration)
        (package / "main.lua").write_text('error("library entry must never run during compilation")\n')
        (package / "library.json").write_text(json.dumps({"format_version": 1, "id": "probe", "exports": [{
            "name": "probe.api", "kind": "lua", "source": "main.lua", "declaration": "api.wd", "profiles": ["server"]}]}))
        sdk = self.root / "language/sdk/probe"
        sdk.mkdir()
        (sdk / "api.wd").write_text(declaration)
        self.builder()
        bundle = self.root / "build/include/ws_compiler_bundle.lua"
        script = self.root / "catalog.lua"
        script.write_text('''
package.path, package.cpath = "", ""
package.searchers = {package.searchers[1]}
local frontend = dofile(arg[1])
local sdk = require("ws.compiler_sdk")
local file = assert(io.open(arg[2], "rb"))
assert(sdk["probe.api"] == file:read("a")); file:close()
local libraries = require("ws.compiler_libraries")
assert(libraries.schema_version == 1 and #libraries.exports == 1)
assert(libraries.exports[1].name == "probe.api" and libraries.exports[1].profiles[1] == "server")
local input = {root="/snapshot", files={["package.wd"]="return {public=true}",
 ["main.ws"]='local api=require("probe.api"); return api.value()'}, entries={"main.ws"},
 sdk=sdk,libraries=libraries,options={profile="business"}}
local checked = frontend.compile(input)
assert(checked.ok, checked.diagnostics[1] and checked.diagnostics[1].message)
input.options.profile="run"
local denied=frontend.compile(input)
assert(not denied.ok and denied.diagnostics[1].code=="LUALIB_PROFILE_FORBIDDEN")
print("CATALOG_LITERAL_ROUNDTRIP_OK")
''')
        result = subprocess.run([str(LUA), str(script), str(bundle), str(package / "api.wd")],
                                cwd=self.root, capture_output=True, text=True, timeout=15)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn("CATALOG_LITERAL_ROUNDTRIP_OK", result.stdout)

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
