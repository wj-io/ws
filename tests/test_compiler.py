#!/usr/bin/env python3
"""Black-box acceptance tests for the single-binary ws language compiler."""

from __future__ import annotations

from build_paths import default_binary
import argparse
import errno
import hashlib
import json
import os
from pathlib import Path
import subprocess
import struct
import tempfile
import threading
import time
import unittest


ROOT = Path(__file__).resolve().parents[1]
BINARY = default_binary()
PUBLIC = 'return { public = true }\n'


def read_source_map(path: Path) -> dict:
    """Decode the documented binary sidecar independently of the compiler."""
    data = path.read_bytes()
    magic, generated_hash, header, body = data.split(b"\n", 3)
    if magic != b"WSMP1":
        raise AssertionError("unexpected source map version")
    root_size, path_size, source_size, line_count, binding_count = map(int, header.split())
    cursor = 0
    root = body[cursor:cursor + root_size].decode("utf-8"); cursor += root_size
    source_path = body[cursor:cursor + path_size].decode("utf-8"); cursor += path_size
    source = body[cursor:cursor + source_size]; cursor += source_size
    lines = list(struct.unpack_from(f"<{line_count}I", body, cursor)); cursor += 4 * line_count
    bindings = []
    for _ in range(binding_count):
        length, first, last, kind = struct.unpack_from("<IIIB", body, cursor); cursor += 13
        name = body[cursor:cursor + length].decode("utf-8"); cursor += length
        bindings.append({"name": name, "first": first, "last": last, "kind": kind})
    if cursor != len(body):
        raise AssertionError("source map has trailing bytes")
    return {"root": root, "path": source_path, "source": source, "lines": lines,
            "bindings": bindings, "generated_sha256": generated_hash.decode("ascii")}


class CompilerScenarios(unittest.TestCase):
    maxDiff = None

    def setUp(self) -> None:
        self.temporary = tempfile.TemporaryDirectory(prefix="ws-compiler-")
        self.directory = Path(self.temporary.name).resolve()
        self.project = self.directory / "project"
        self.project.mkdir()
        self.output = self.directory / "artifacts"

    def tearDown(self) -> None:
        self.temporary.cleanup()

    def write(self, files: dict[str, str | bytes], *, project: Path | None = None) -> None:
        for relative, content in files.items():
            target = (project or self.project) / relative
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes(content.encode("utf-8") if isinstance(content, str) else content)

    def compile(self, *entries: str, build: bool = False, options: tuple[str, ...] = (),
                project: Path | None = None, output: Path | None = None,
                cwd: Path | None = None) -> tuple[subprocess.CompletedProcess[str], dict]:
        command = [str(BINARY), "build" if build else "check", "--json", "--project", str(project or self.project)]
        if build:
            command += ["--out", str(output or self.output)]
        command += list(options) + list(entries)
        process = subprocess.run(command, cwd=cwd or ROOT, capture_output=True, text=True,
                                 timeout=20, check=False)
        try:
            report = json.loads(process.stdout)
        except (ValueError, TypeError) as error:
            self.fail(f"compiler did not produce one JSON report: {error}\n{process.stdout}\n{process.stderr}")
        self.assertIsInstance(report, dict)
        self.assertEqual(report.get("schema_version"), 1)
        self.assertEqual(report.get("compiler_core"), "ws")
        origin = json.loads((ROOT / "src/compiler/core/ORIGIN.json").read_text())
        self.assertEqual(report.get("core_version"), origin["core_version"])
        self.assertEqual(report.get("core_origin"), origin["upstream"])
        self.assertIsInstance(report.get("diagnostics"), list)
        return process, report

    def accepted(self, process: subprocess.CompletedProcess[str], report: dict) -> None:
        self.assertEqual(process.returncode, 0, process.stdout + process.stderr)
        self.assertIs(report["success"], True)
        self.assertEqual(process.stderr, "")

    def rejected(self, process: subprocess.CompletedProcess[str], report: dict, code: str,
                 *, exit_code: int | None = None) -> None:
        self.assertNotEqual(process.returncode, 0, process.stdout + process.stderr)
        if exit_code is not None:
            self.assertEqual(process.returncode, exit_code, process.stdout + process.stderr)
        self.assertIs(report["success"], False)
        self.assertIn(code, "\n".join(item.get("code", "") + ":" + item.get("message", "")
                                      for item in report["diagnostics"]), process.stdout)
        self.assertEqual(process.stderr, "")

    def basic(self, code: str = 'print("COMPILED_OK")\n') -> None:
        self.write({"package.wd": PUBLIC, "main.ws": code})

    def manifest(self, output: Path | None = None) -> dict:
        return json.loads(((output or self.output) / "current/.ws-build.json").read_text(encoding="utf-8"))

    def test_example_compiles_and_runs_real_multivm_rpc_and_language_features(self) -> None:
        example = ROOT / "examples/ws_language"
        check, checked = self.compile(project=example / "modules")
        self.accepted(check, checked)
        build, built = self.compile(project=example / "modules", build=True)
        self.accepted(build, built)
        self.assertEqual(checked["build_id"], built["build_id"])
        configuration = (example / "runtime.ws").read_text(encoding="utf-8")
        configuration = configuration.replace("../../build/examples/ws_language/current", str(self.output / "current"))
        runtime = self.directory / "runtime.ws"
        runtime.write_text(configuration, encoding="utf-8")
        run = subprocess.run([str(BINARY), str(runtime)], cwd=ROOT, capture_output=True,
                             text=True, timeout=12, check=False)
        self.assertEqual(run.returncode, 0, run.stdout + run.stderr)
        self.assertIn("WS_LANGUAGE_RPC_OK\tworker#1\tworker#17\tworker#17\t42", run.stdout)
        source = (self.output / "current/util.lua").read_text(encoding="utf-8")
        self.assertIn("<close>", source)
        self.assertNotIn("first<T>", source)
        self.assertIn("__close", source)

    def test_source_map_preserves_captured_ws_and_tracks_erasure_and_loop_bindings(self) -> None:
        source = '''local type Count = integer
local function sample(
 value: Count
): integer
 local total:
   Count
 for i = 1, 2 do
   i = i + 1
   total = value + i
 end
 return total
end
return sample(40)
'''
        self.basic(source)
        process, report = self.compile(build=True)
        self.accepted(process, report)
        manifest = self.manifest()
        mapping = next(item for item in manifest["mappings"] if item["source"] == "main.ws")
        self.assertEqual(report["source_map_kind"], "ws-source-map-v1")
        self.assertEqual(mapping["map_file"], "main.lua.wsmap")
        self.assertNotIn("source_text", mapping)
        self.assertNotIn("generated_to_source", mapping)
        decoded = read_source_map(self.output / "current" / mapping["map_file"])
        generated = (self.output / "current/main.lua").read_bytes()
        self.assertEqual(decoded["root"], str(self.project))
        self.assertEqual(decoded["path"], "main.ws")
        self.assertEqual(decoded["source"], source.encode())
        self.assertEqual(decoded["generated_sha256"], hashlib.sha256(generated).hexdigest())
        self.assertEqual(mapping["generated_sha256"], decoded["generated_sha256"])
        self.assertEqual(len(decoded["lines"]), generated.count(b"\n") + 1)
        self.assertEqual(decoded["lines"], [0, 2, 3, 0, 5, 0, 7, 8, 9, 10, 11, 12, 13])
        controls = [item for item in decoded["bindings"] if item["name"] == "i"]
        self.assertEqual({item["kind"] for item in controls}, {0, 1})
        self.assertTrue(all(item["first"] == 7 and item["last"] == 10 for item in controls))
        self.assertIn("main.lua.wsmap", {item["path"] for item in manifest["outputs"]})
        # The sidecar remains an immutable captured version after disk editing.
        self.write({"main.ws": 'print("edited after build")'})
        self.assertEqual(read_source_map(self.output / "current/main.lua.wsmap")["source"], source.encode())

    def test_trusted_ws_configuration_keeps_stdlib_and_runtime_import_guards(self) -> None:
        self.write({"package.wd": 'return {module="app"}', "main.ws": '''
local function init()
   print("WS_CONFIG_AND_BUSINESS_OK")
end
return {init=init}
'''})
        process, report = self.compile(build=True)
        self.accepted(process, report)
        marker = self.directory / "executed.txt"
        configuration = self.directory / "runtime.ws"
        configuration.write_text('''local zero: integer
assert(zero == 0 and type(io.open) == "function" and type(debug.getinfo) == "function")
local ok, message = pcall(function() return require("ws.test") end)
assert(not ok and tostring(message):find("TEST_MODE_REQUIRED", 1, true))
package.loaded["helper.test"] = {fake=true}
local test_ok, test_error = pcall(function() return require("helper.test") end)
assert(not test_ok and tostring(test_error):find("TEST_SOURCE_FORBIDDEN", 1, true))
package.preload["helper.gen"] = function() error("FORBIDDEN_PRELOAD_EXECUTED") end
local gen_ok, gen_error = pcall(function() return require("helper.gen") end)
assert(not gen_ok and tostring(gen_error):find("GEN_SOURCE_FORBIDDEN", 1, true))
local file = assert(io.open(%s, "a"))
file:write("executed\\n")
file:close()
return {source_root=%s, modules={app={entry_script="main.lua"}}, start={{name="app"}}}
''' % (json.dumps(str(marker)), json.dumps(str(self.output / "current"))), encoding="utf-8")
        run = subprocess.run([str(BINARY), str(configuration)], cwd=ROOT,
                             capture_output=True, text=True, timeout=12, check=False)
        self.assertEqual(run.returncode, 0, run.stdout + run.stderr)
        self.assertIn("WS_CONFIG_AND_BUSINESS_OK", run.stdout)
        self.assertEqual(marker.read_text(), "executed\n", "compiler must not execute configuration while checking it")

    def test_manifest_hashes_and_reproducible_generations(self) -> None:
        self.basic('local n: integer = 42\nprint(n)\n')
        self.write({"shape.wd": "local record Shape value: integer end\nreturn Shape\n"})
        process, report = self.compile(build=True)
        self.accepted(process, report)
        current = self.output / "current"
        first_target, first_manifest = os.readlink(current), (current / ".ws-build.json").read_bytes()
        manifest = json.loads(first_manifest)
        self.assertEqual(manifest["build_id"], report["build_id"])
        self.assertEqual(manifest["source_root"], str(self.project))
        self.assertEqual(manifest["target_lua"], "5.5")
        self.assertEqual(manifest["default_initialization"], "primitive-zero-v1")
        self.assertEqual(report["default_initialization"], manifest["default_initialization"])
        self.assertEqual(report["profile"], "ws-0.1")
        for name in ("compiler_core", "core_version", "core_origin", "teal_base", "teal_commit"):
            self.assertEqual(report[name], manifest[name])
        self.assertEqual(report["teal_base"], report["core_origin"]["version"])
        self.assertEqual(report["teal_commit"], report["core_origin"]["commit"])
        version = subprocess.run([str(BINARY), "check", "--version", "--json"], cwd=ROOT,
                                 capture_output=True, text=True, timeout=5, check=False)
        self.assertEqual(version.returncode, 0, version.stderr)
        self.assertEqual(json.loads(version.stdout)["default_initialization"], manifest["default_initialization"])
        for name in ("compiler_core", "core_version", "core_origin", "teal_base", "teal_commit"):
            self.assertEqual(json.loads(version.stdout)[name], manifest[name])
        text_version = subprocess.run([str(BINARY), "--version"], cwd=ROOT,
                                      capture_output=True, text=True, timeout=5, check=False)
        self.assertEqual(text_version.returncode, 0, text_version.stderr)
        self.assertIn("LanguageCompilerCore=ws\n", text_version.stdout)
        self.assertIn("LanguageCompilerCoreVersion=" + manifest["core_version"] + "\n", text_version.stdout)
        self.assertFalse(manifest["managed_vm"])
        self.assertEqual(manifest["hot_reload"], "experimental-model-only")
        for item in manifest["inputs"]:
            source = (self.project / item["path"]).read_bytes()
            self.assertEqual(item["sha256"], hashlib.sha256(source).hexdigest())
            self.assertEqual(item["bytes"], len(source))
        for item in manifest["outputs"]:
            data = (current / item["path"]).read_bytes()
            self.assertEqual(item["sha256"], hashlib.sha256(data).hexdigest())
            self.assertEqual(item["bytes"], len(data))
        identity = {"compiler": manifest["compiler_build_id"], "mode": manifest["mode"],
                    "entries": manifest["entries"], "sources": manifest["inputs"], "outputs": manifest["outputs"]}
        identity_bytes = json.dumps(identity, sort_keys=True, ensure_ascii=False, separators=(",", ":")).encode()
        self.assertEqual(manifest["build_id"], hashlib.sha256(identity_bytes).hexdigest())
        again, repeated = self.compile(build=True)
        self.accepted(again, repeated)
        self.assertEqual(repeated["build_id"], report["build_id"])
        self.assertEqual(os.readlink(current), first_target)
        self.assertEqual((current / ".ws-build.json").read_bytes(), first_manifest)
        self.assertEqual(len(list((self.output / ".ws-generations").iterdir())), 1)
        self.assertFalse((current / "shape.lua").exists())

    def test_ws_defaults_execute_without_changing_explicit_nil_or_lua_return_adjustment(self) -> None:
        self.write({"package.wd": 'return {module="app"}\n', "main.ws": '''
local type Count = integer
local type Amount = number
local type Label = string
local type Enabled = boolean
local record State
   count: integer
end
local enum Phase
   "ready"
   "stopped"
end
global global_amount: Amount
global global_count, global_label, global_enabled: Count, Label, Enabled
global global_state: State
global global_explicit_nil: integer = nil

local function values(): integer, nil, boolean
   return 9, nil, false
end

return {init=function()
   local amount: number
   local count: integer
   local label: string
   local enabled: boolean
   local alias_amount: Amount
   local alias_count: Count
   local alias_label: Label
   local alias_enabled: Enabled
   local many_count, many_label, many_enabled: integer, string, boolean
   assert(amount == 0 and math.type(amount) == "float")
   assert(count == 0 and math.type(count) == "integer")
   assert(label == "" and enabled == false)
   assert(alias_amount == 0 and math.type(alias_amount) == "float")
   assert(alias_count == 0 and alias_label == "" and alias_enabled == false)
   assert(many_count == 0 and many_label == "" and many_enabled == false)
   assert(global_amount == 0 and math.type(global_amount) == "float")
   assert(global_count == 0 and global_label == "" and global_enabled == false)

   local state: State
   local sequence: {integer}
   local mapping: {string: integer}
   local tuple: {integer, string}
   local callback: function(): integer
   local phase: Phase
   local choice: integer | string
   local dynamic: any
   assert(state == nil and sequence == nil and mapping == nil and tuple == nil)
   assert(callback == nil and phase == nil and choice == nil and dynamic == nil)
   assert(global_state == nil)
   local literal: State = {}
   assert(literal.count == nil)

   local explicit_nil: integer = nil
   local explicit_alias_nil: Count = nil
   local head, missing: integer, integer = 7
   local first, middle, last, absent: integer, integer, boolean, string = values()
   assert(explicit_nil == nil and explicit_alias_nil == nil and global_explicit_nil == nil)
   assert(head == 7 and missing == nil)
   assert(first == 9 and middle == nil and last == false and absent == nil)
   print("WS_DEFAULTS_OK", amount, count, #label, tostring(enabled), tostring(state),
      tostring(explicit_nil), tostring(missing), tostring(middle), tostring(absent))
end}
'''})
        check, checked = self.compile("main.ws")
        self.accepted(check, checked)
        build, built = self.compile("main.ws", build=True)
        self.accepted(build, built)
        self.assertEqual(checked["build_id"], built["build_id"])
        runtime = self.directory / "defaults-runtime.lua"
        runtime.write_text('return {source_root=' + json.dumps(str(self.output / "current")) +
                           ',modules={app={entry_script="main.lua"}},start={{name="app"}}}\n',
                           encoding="utf-8")
        run = subprocess.run([str(BINARY), str(runtime)], cwd=ROOT, capture_output=True,
                             text=True, timeout=12, check=False)
        self.assertEqual(run.returncode, 0, run.stdout + run.stderr)
        self.assertIn("WS_DEFAULTS_OK\t0.0\t0\t0\tfalse\tnil\tnil\tnil\tnil\tnil", run.stdout)

    def test_current_atomic_switch_and_failed_build_preserves_old_generation(self) -> None:
        self.basic('print("OLD")\n')
        process, report = self.compile(build=True)
        self.accepted(process, report)
        current = self.output / "current"
        before = os.readlink(current)
        old_directory = current.resolve()
        stop, observations, errors = threading.Event(), [], []

        def observe() -> None:
            while not stop.is_set():
                try:
                    observations.append(os.readlink(current))
                except OSError as error:
                    errors.append(str(error))
                time.sleep(0.0005)

        observer = threading.Thread(target=observe)
        observer.start()
        try:
            self.write({"main.ws": 'print("NEW")\n'})
            process, changed = self.compile(build=True)
            self.accepted(process, changed)
        finally:
            stop.set()
            observer.join(timeout=3)
        after = os.readlink(current)
        self.assertNotEqual(before, after)
        self.assertTrue(observations)
        self.assertEqual(errors, [])
        self.assertLessEqual(set(observations), {before, after})
        self.assertIn('"OLD"', (old_directory / "main.lua").read_text())
        current_manifest = (current / ".ws-build.json").read_bytes()
        inventory = sorted(path.name for path in (self.output / ".ws-generations").iterdir())
        self.write({"main.ws": 'local value: integer = "bad"\nprint(value)\n'})
        process, failed = self.compile(build=True)
        self.rejected(process, failed, "TYPE_ERROR", exit_code=1)
        self.assertEqual(os.readlink(current), after)
        self.assertEqual((current / ".ws-build.json").read_bytes(), current_manifest)
        self.assertEqual(sorted(path.name for path in (self.output / ".ws-generations").iterdir()), inventory)

    def test_whole_dependency_error_never_publishes_or_executes_sources(self) -> None:
        self.basic('local dependency = require("dependency")\nprint("MUST_NOT_EXECUTE", dependency)\n')
        self.write({"dependency.ws": 'local value: integer = "bad"\nreturn value\n'})
        process, report = self.compile("main.ws", build=True)
        self.rejected(process, report, "TYPE_ERROR", exit_code=1)
        self.assertFalse(self.output.exists())
        self.assertNotIn("MUST_NOT_EXECUTE", process.stdout + process.stderr)
        self.assertTrue(any(item["file"].endswith("dependency.ws") for item in report["diagnostics"]))

    def test_framework_and_sdk_rejections(self) -> None:
        cases = {
            "dynamic import": ('local name = "other"\nlocal x = require(name)\nprint(x)', "DYNAMIC_IMPORT_FORBIDDEN"),
            "require alias": ('local importer = require\nprint(importer("other"))', "DYNAMIC_IMPORT_FORBIDDEN"),
            "compile time infinite loop": ('local macro spin!() while true do end end\nspin!()', "MACRO_FORBIDDEN"),
            "hidden io": ('io.open("/tmp/should-not-open", "w")', "TYPE_ERROR"),
            "hidden dump": ('print(string.dump(function() end))', "TYPE_ERROR"),
            "test API": ('local test = require("ws.test")\nprint(test)', "TEST_MODE_REQUIRED"),
            "SDK parameter": ('local module = require("ws.module")\nmodule.sleep("bad")', "TYPE_ERROR"),
            "SDK enum": ('local log = require("ws.log")\nlog.set_level("trace")', "TYPE_ERROR"),
            "SDK protocol": ('local module = require("ws.module")\nmodule.call("worker", "invalid")', "TYPE_ERROR"),
            "SDK type-only value": ('local types = require("ws.types")\nprint(types)', "DECLARATION_WITHOUT_IMPLEMENTATION"),
            "SDK promoted type alias": ('local type Types = require("ws.types")\nprint(Types)', "TYPE_ONLY_IMPORT_USED_AS_VALUE"),
        }
        for name, (source, code) in cases.items():
            with self.subTest(name=name):
                self.basic(source)
                process, report = self.compile(build=True)
                self.rejected(process, report, code, exit_code=1)
                self.assertFalse(self.output.exists())

    def test_private_import_type_import_and_public_reverse_import(self) -> None:
        self.write({"client/package.wd": 'return { module="client" }',
                    "server/package.wd": 'return { module="server" }',
                    "public/package.wd": PUBLIC,
                    "server/helper.ws": 'local record Value n: integer end\nreturn Value'})
        for entry, source in (
            ("client/main.ws", 'local server = require("server.helper")\nprint(server)'),
            ("client/main.ws", 'local type Server = require("server.helper")\nlocal x: Server = {n=1}\nprint(x.n)'),
            ("public/main.ws", 'local server = require("server.helper")\nprint(server)'),
        ):
            with self.subTest(entry=entry, source=source):
                self.write({entry: source})
                process, report = self.compile(entry)
                self.rejected(process, report, "IMPORT_NOT_ALLOWED", exit_code=1)

    def test_production_test_rejection_and_test_profile_preserves_names(self) -> None:
        self.basic()
        self.write({"unit.test.ws": 'local test = require("ws.test")\nprint(test)'})
        process, report = self.compile("unit.test.ws", build=True)
        self.rejected(process, report, "TEST_SOURCE_FORBIDDEN", exit_code=1)
        process, report = self.compile("unit.test.ws", build=True, options=("--test",))
        self.accepted(process, report)
        self.assertTrue((self.output / "current/unit.test.lua").exists())
        self.assertFalse((self.output / "current/unit.lua").exists())
        self.assertEqual(self.manifest()["mode"], "test")
        self.assertIn("ws.test", [item["name"] for item in self.manifest()["dependencies"]])
        process, report = self.compile()
        self.accepted(process, report)
        self.assertNotIn("unit.test.lua", [item["path"] for item in report["files"]])

    def test_declarations_can_be_checked_but_are_not_runtime_implementations(self) -> None:
        self.write({"package.wd": PUBLIC, "shape.wd": 'local record Shape n: integer end\nreturn Shape'})
        process, report = self.compile("shape.wd")
        self.accepted(process, report)
        self.assertFalse(any(item["path"] == "shape.lua" for item in report["files"]))
        process, report = self.compile("shape.wd", build=True)
        self.rejected(process, report, "INVALID_ENTRY", exit_code=1)
        self.write({"main.ws": 'local shape = require("shape")\nprint(shape)'})
        process, report = self.compile("main.ws")
        self.rejected(process, report, "DECLARATION_WITHOUT_IMPLEMENTATION", exit_code=1)

    def test_package_metadata_check_migration_and_non_executable_roles(self) -> None:
        self.basic()
        process, report = self.compile("package.wd")
        self.accepted(process, report)
        self.assertEqual([item["path"] for item in report["files"]], ["package.wd"])
        process, report = self.compile("package.wd", build=True)
        self.rejected(process, report, "INVALID_ENTRY", exit_code=1)
        self.write({"package.lua": PUBLIC})
        process, report = self.compile()
        self.rejected(process, report, "PACKAGE_METADATA_RENAMED", exit_code=1)
        self.assertFalse(self.output.exists())
        self.write({"main.lua": 'return {init=function() error("MUST_NOT_RUN") end}'})
        runtime = self.directory / "legacy-runtime.lua"
        runtime.write_text('return {source_root=' + json.dumps(str(self.project)) +
                           ',modules={app={entry_script="main.lua"}},start={{name="app"}}}')
        executed = subprocess.run([str(BINARY), str(runtime)], capture_output=True, text=True, timeout=8)
        self.assertNotEqual(executed.returncode, 0)
        self.assertIn("PACKAGE_METADATA_RENAMED", executed.stderr)
        self.assertNotIn("MUST_NOT_RUN", executed.stderr)

    def test_test_import_privileges_follow_original_caller_and_terminal_role(self) -> None:
        self.write({"package.wd": 'return {module="app"}',
                    "main.ws": 'local test=require("other.test")\nprint(test)',
                    "first.test.ws": 'local test=require("other.test")\nprint(test)',
                    "other.test.ws": 'return 42'})
        process, report = self.compile("main.ws", options=("--test",))
        self.rejected(process, report, "TEST_SOURCE_FORBIDDEN", exit_code=1)
        process, report = self.compile("first.test.ws", options=("--test",))
        self.accepted(process, report)
        self.write({"main.ws": 'local test=require("ws.test")\nprint(test)'})
        process, report = self.compile("main.ws", options=("--test",))
        self.rejected(process, report, "TEST_MODE_REQUIRED", exit_code=1)
        self.write({"ordinary.ws": 'local test=require("other.test")\nreturn test',
                    "first.test.ws": 'return require("ordinary")'})
        process, report = self.compile("first.test.ws", options=("--test",))
        self.rejected(process, report, "TEST_SOURCE_FORBIDDEN", exit_code=1)
        self.assertTrue(any(item["file"].endswith("ordinary.ws") for item in report["diagnostics"]))
        self.write({"first.test.ws": 'return require("other.test")', "other/test.ws": 'return 100'})
        process, report = self.compile("first.test.ws", options=("--test",))
        self.rejected(process, report, "AMBIGUOUS_SOURCE_PATH", exit_code=1)

    def test_gen_compilation_is_strict_explicit_and_never_a_server_entry(self) -> None:
        generated = self.directory / "generated.ws"
        self.write({"package.wd": 'return {module="app"}', "main.ws": 'return {}',
                    "create.gen.ws": 'local file=assert(io.open(' + json.dumps(str(generated)) + ',"w"))\nfile:write("return {}\\n")\nfile:close()',
                    "legacy_test.ws": 'print("LEGACY_TEST_MUST_NOT_RUN")'})
        process, report = self.compile()
        self.accepted(process, report)
        self.assertNotIn("create.gen.lua", {item["path"] for item in report["files"]})
        self.assertNotIn("legacy_test.lua", {item["path"] for item in report["files"]})
        process, report = self.compile("legacy_test.ws")
        self.rejected(process, report, "TEST_SOURCE_FORBIDDEN", exit_code=1)
        process, report = self.compile(build=True, options=("--gen",))
        self.accepted(process, report)
        self.assertEqual(report["profile"], "ws-gen-0.1")
        self.assertIn("create.gen.lua", {item["path"] for item in report["files"]})
        self.assertNotIn("main.lua", {item["path"] for item in report["files"]})
        self.assertFalse(generated.exists(), "building generators cannot execute them")
        runtime = self.directory / "server.lua"
        runtime.write_text('return {source_root=' + json.dumps(str(self.output / "current")) +
                           ',modules={app={entry_script="create.gen.ws"}},start={{name="app"}}}')
        executed = subprocess.run([str(BINARY), str(runtime)], capture_output=True, text=True, timeout=8)
        self.assertNotEqual(executed.returncode, 0)
        self.assertIn("GEN_SOURCE_FORBIDDEN", executed.stderr)
        self.assertFalse(generated.exists())
        process, report = self.compile(options=("--gen", "--test"))
        self.rejected(process, report, "COMPILER_ARGUMENT", exit_code=2)

    def test_legacy_declaration_extension_requires_migration_without_publishing(self) -> None:
        self.basic('print("BASELINE")\n')
        process, report = self.compile(build=True)
        self.accepted(process, report)
        current = self.output / "current"
        before = os.readlink(current)
        manifest = (current / ".ws-build.json").read_bytes()
        self.write({"legacy.d.ws": 'print("MUST_NOT_BECOME_IMPLEMENTATION")'})
        for entries, build in (((), False), (("legacy.d.ws",), False), ((), True), (("legacy.d.ws",), True)):
            with self.subTest(entries=entries, build=build):
                process, report = self.compile(*entries, build=build)
                self.rejected(process, report, "DECLARATION_EXTENSION_RENAMED", exit_code=1)
                self.assertIn(".wd", report["diagnostics"][0]["message"])
                self.assertEqual(os.readlink(current), before)
                self.assertEqual((current / ".ws-build.json").read_bytes(), manifest)
                self.assertFalse((current / "legacy.lua").exists())
                self.assertFalse((current / "legacy.d.lua").exists())
        (self.project / "legacy.d.ws").unlink()
        self.write({"legacy.wd": 'local record Legacy value: integer end\nreturn Legacy'})
        process, report = self.compile("legacy.wd")
        self.accepted(process, report)
        self.assertFalse(any(item["path"] in {"legacy.lua", "legacy.d.lua"} for item in report["files"]))

    def test_wd_test_declarations_obey_production_boundary_and_never_emit_lua(self) -> None:
        self.basic('local type Shape = require("shape.test")\nlocal value: Shape = {n=1}\nprint(value.n)\n')
        self.write({"shape.test.wd": 'local record Shape n: integer end\nreturn Shape',
                    "main.test.ws": (self.project / "main.ws").read_text()})
        for entries in (("shape.test.wd",), ("main.test.ws",)):
            with self.subTest(entries=entries):
                process, report = self.compile(*entries)
                self.rejected(process, report, "TEST_SOURCE_FORBIDDEN", exit_code=1)
                process, report = self.compile(*entries, options=("--test",))
                self.accepted(process, report)
                self.assertFalse(any(item["path"] == "shape.test.lua" for item in report["files"]))
        process, report = self.compile("main.ws", build=True, options=("--test",))
        self.rejected(process, report, "TEST_SOURCE_FORBIDDEN", exit_code=1)
        process, report = self.compile("main.test.ws", build=True, options=("--test",))
        self.accepted(process, report)
        self.assertFalse((self.output / "current/shape.test.lua").exists())
        self.assertFalse((self.output / "current/shape.test.wd").exists())
        dependency = next(item for item in self.manifest()["dependencies"] if item["name"] == "shape.test")
        self.assertEqual(dependency["to"], "shape.test.wd")
        self.assertTrue(dependency["type_only"])

    def test_generated_files_and_foreign_output_are_never_silently_overwritten(self) -> None:
        self.basic()
        process, report = self.compile(build=True)
        self.accepted(process, report)
        current = self.output / "current"
        before = os.readlink(current)
        (current / "main.lua").write_text("USER_MODIFIED\n")
        process, report = self.compile(build=True)
        self.rejected(process, report, "COMPILER_OUTPUT_CHANGED", exit_code=2)
        self.assertEqual((current / "main.lua").read_text(), "USER_MODIFIED\n")
        self.assertEqual(os.readlink(current), before)
        foreign = self.directory / "foreign"
        foreign.mkdir()
        (foreign / "owned-by-user.txt").write_text("keep")
        process, report = self.compile(build=True, output=foreign)
        self.rejected(process, report, "COMPILER_OUTPUT_NOT_OWNED", exit_code=2)
        self.assertEqual((foreign / "owned-by-user.txt").read_text(), "keep")
        self.assertFalse((foreign / ".ws-build-root").exists())

    def test_generation_inventory_and_current_link_tampering_are_rejected(self) -> None:
        self.basic()
        process, report = self.compile(build=True)
        self.accepted(process, report)
        current = self.output / "current"
        generation = current.resolve()
        (generation / "extra.txt").write_text("extra")
        process, report = self.compile(build=True)
        self.rejected(process, report, "COMPILER_OUTPUT_CHANGED", exit_code=2)
        (generation / "extra.txt").unlink()
        foreign = self.directory / "foreign"
        foreign.mkdir()
        current.unlink()
        current.symlink_to(foreign)
        process, report = self.compile(build=True)
        self.rejected(process, report, "COMPILER_OUTPUT_CHANGED", exit_code=2)
        self.assertEqual(os.readlink(current), str(foreign))

    def test_hash_shaped_foreign_generation_and_invalid_current_manifests_are_rejected(self) -> None:
        self.basic('print("OLD")\n')
        process, report = self.compile(build=True)
        self.accepted(process, report)
        current = self.output / "current"
        previous_target = os.readlink(current)
        generation = current.resolve()
        manifest_path = generation / ".ws-build.json"
        original_manifest = manifest_path.read_bytes()
        original_data = json.loads(original_manifest)
        self.write({"main.ws": 'print("NEW")\n'})

        foreign_id = "a" * 64
        foreign = self.output / ".ws-generations" / foreign_id
        foreign.mkdir()
        (foreign / "user.txt").write_text("keep")
        current.unlink()
        current.symlink_to(".ws-generations/" + foreign_id)
        process, report = self.compile(build=True)
        self.rejected(process, report, "COMPILER_OUTPUT_CHANGED", exit_code=2)
        self.assertEqual(os.readlink(current), ".ws-generations/" + foreign_id)
        self.assertEqual((foreign / "user.txt").read_text(), "keep")
        current.unlink()
        current.symlink_to(previous_target)

        invalid_manifests = [
            b"{invalid JSON}",
            original_manifest + b" trailing-data",
            json.dumps({**original_data, "schema_version": 2}).encode(),
            json.dumps({**original_data, "language": "foreign"}).encode(),
            json.dumps({**original_data, "build_id": "b" * 64}).encode(),
            json.dumps({**original_data, "compiler_build_id": "unknown"}).encode(),
            json.dumps({**original_data, "source_root": str(self.directory / "other-project")}).encode(),
            original_manifest[:-1] + b',"build_id":"' + original_data["build_id"].encode() + b'"}',
        ]
        for invalid in invalid_manifests:
            with self.subTest(manifest=invalid[:100]):
                manifest_path.write_bytes(invalid)
                process, report = self.compile(build=True)
                self.rejected(process, report, "COMPILER_OUTPUT_CHANGED", exit_code=2)
                self.assertEqual(os.readlink(current), previous_target)
                self.assertEqual(manifest_path.read_bytes(), invalid)
        # Existing ws generations have no new marker requirement; the original
        # schema-1 manifest remains sufficient across compiler builds.
        manifest_path.write_bytes(original_manifest)
        process, report = self.compile(build=True)
        self.accepted(process, report)
        self.assertNotEqual(os.readlink(current), previous_target)

    def test_output_root_and_source_symlinks_are_rejected(self) -> None:
        self.basic()
        foreign = self.directory / "foreign"
        foreign.mkdir()
        linked_output = self.directory / "linked-output"
        linked_output.symlink_to(foreign, target_is_directory=True)
        process, report = self.compile(build=True, output=linked_output)
        self.rejected(process, report, "COMPILER_OUTPUT_PATH", exit_code=2)
        self.assertEqual(list(foreign.iterdir()), [])
        outside = self.directory / "outside.ws"
        outside.write_text('print("OUTSIDE")')
        (self.project / "alias.ws").symlink_to(outside)
        process, report = self.compile()
        self.rejected(process, report, "COMPILER_SOURCE_SYMLINK", exit_code=2)
        (self.project / "alias.ws").unlink()
        (self.project / "linked-dir").symlink_to(self.directory, target_is_directory=True)
        process, report = self.compile("linked-dir/outside.ws")
        self.rejected(process, report, "INVALID_ENTRY", exit_code=1)

    def test_entry_escape_and_output_ancestors_are_rejected(self) -> None:
        self.basic()
        outside = self.directory / "outside.ws"
        outside.write_text('print("OUTSIDE")')
        for entry in ("../outside.ws", str(outside), "nested/../main.ws"):
            with self.subTest(entry=entry):
                process, report = self.compile(entry)
                self.rejected(process, report, "COMPILER_ENTRY_", exit_code=2)
        for output in (self.project, self.directory):
            with self.subTest(output=output):
                process, report = self.compile(build=True, output=output)
                self.rejected(process, report, "COMPILER_OUTPUT_PATH", exit_code=2)
        process, report = self.compile(str(self.project / "main.ws"))
        self.accepted(process, report)

    def test_output_inside_project_is_excluded_from_future_snapshots(self) -> None:
        self.basic()
        nested = self.project / "release"
        process, first = self.compile(build=True, output=nested)
        self.accepted(process, first)
        process, second = self.compile(build=True, output=nested)
        self.accepted(process, second)
        self.assertEqual(first["build_id"], second["build_id"])
        self.assertEqual([item["path"] for item in self.manifest(nested)["inputs"]], ["main.ws", "package.wd"])

    def test_node_modules_does_not_enter_source_capture_or_build_identity(self) -> None:
        self.basic()
        process, original = self.compile(build=True)
        self.accepted(process, original)
        original_manifest = self.manifest()
        self.write({
            "node_modules/dependency/package.wd": "not WS package metadata",
            "node_modules/dependency/source.ws": 'local invalid: integer = "bad"\n',
            "web/node_modules/dependency/types.wd": "not a WS declaration",
            "web/node_modules/dependency/package.lua": 'error("DEPENDENCY_MUST_NOT_LOAD")\n',
        })
        process, installed = self.compile(build=True)
        self.accepted(process, installed)
        self.assertEqual(installed["build_id"], original["build_id"])
        self.assertEqual(self.manifest(), original_manifest)
        self.assertEqual([item["path"] for item in self.manifest()["inputs"]], ["main.ws", "package.wd"])

        self.write({"web/node_modules/dependency/types.wd": "changed dependency contents"})
        process, changed = self.compile()
        self.accepted(process, changed)
        self.assertEqual(changed["build_id"], original["build_id"])

    def test_empty_and_invalid_cli_inputs_have_valid_json(self) -> None:
        process, report = self.compile()
        self.rejected(process, report, "NO_ENTRY", exit_code=1)
        self.basic()
        for options, expected in ((("--timeout-ms", "0"), "COMPILER_ARGUMENT"),
                                  (("--max-memory-mb", "1"), "COMPILER_ARGUMENT"),
                                  (("--out", "unused"), "COMPILER_ARGUMENT"),
                                  (("--unknown",), "COMPILER_ARGUMENT")):
            with self.subTest(options=options):
                process, report = self.compile(options=options)
                self.rejected(process, report, expected, exit_code=2)

    def test_utf8_diagnostics_preserve_file_and_byte_columns(self) -> None:
        code = 'local text = "中文"; local value: integer = "错误"\nprint(text, value)\n'
        self.write({"package.wd": PUBLIC, "中文.ws": code})
        process, report = self.compile("中文.ws")
        self.rejected(process, report, "TYPE_ERROR", exit_code=1)
        self.assertEqual(report["column_encoding"], "utf8")
        diagnostic = next(item for item in report["diagnostics"] if item["code"] == "TYPE_ERROR")
        self.assertEqual(diagnostic["file"], str(self.project / "中文.ws"))
        self.assertEqual(diagnostic["line"], 1)
        self.assertEqual(diagnostic["column"], len(code[:code.index('"错误"')].encode("utf-8")) + 1)

    def test_native_failure_json_replaces_invalid_utf8_bytes(self) -> None:
        binary = os.fsencode(BINARY)
        for arguments, valid_text in (
            ([b"check", b"--json", b"--invalid-\xff"], "--invalid-\ufffd"),
            ([b"check", b"--json", b"--project", os.fsencode(self.directory) + b"/missing-\xff"], "missing-\ufffd"),
            ([b"check", b"--json", "--非法选项".encode("utf-8")], "--非法选项"),
            ([b"check", b"--json", b"--invalid-\xed\xa0\x80"], "--invalid-\ufffd\ufffd\ufffd"),
        ):
            with self.subTest(arguments=arguments):
                process = subprocess.run([binary, *arguments], cwd=ROOT, capture_output=True,
                                         timeout=8, check=False)
                self.assertEqual(process.returncode, 2)
                report = json.loads(process.stdout.decode("utf-8", errors="strict"))
                self.assertFalse(report["success"])
                diagnostic = report["diagnostics"][0]
                self.assertIn(valid_text, diagnostic["file"] + diagnostic["message"])
                self.assertEqual(process.stderr, b"")

    def test_current_manifest_accepts_valid_utf8_and_escaped_project_roots(self) -> None:
        project = self.directory / '项目"\\root'
        project.mkdir()
        self.write({"package.wd": PUBLIC, "main.ws": 'print("OLD")'}, project=project)
        process, report = self.compile(build=True, project=project)
        self.accepted(process, report)
        before = os.readlink(self.output / "current")
        self.assertEqual(self.manifest()["source_root"], str(project))
        self.write({"main.ws": 'print("NEW")'}, project=project)
        process, report = self.compile(build=True, project=project)
        self.accepted(process, report)
        self.assertNotEqual(os.readlink(self.output / "current"), before)

    def test_non_utf8_path_arguments_fail_before_creating_output(self) -> None:
        self.basic()
        binary, project = os.fsencode(BINARY), os.fsencode(self.project)
        invalid_output = os.fsencode(self.directory) + b"/output-\xff"
        for arguments in (
            [b"build", b"--json", b"--project", project, b"--out", invalid_output],
            [b"build", b"--json", b"--project", project + b"-\xff", b"--out", os.fsencode(self.output)],
            [b"build", b"--json", b"--project", project, b"--out", os.fsencode(self.output), b"missing-\xff.ws"],
        ):
            with self.subTest(arguments=arguments):
                process = subprocess.run([binary, *arguments], capture_output=True, timeout=8, check=False)
                self.assertEqual(process.returncode, 2)
                report = json.loads(process.stdout.decode("utf-8", errors="strict"))
                self.assertFalse(report["success"])
                self.assertIn("COMPILER_PATH_ENCODING", report["diagnostics"][0]["message"])
                self.assertFalse(os.path.lexists(invalid_output))
                self.assertFalse(self.output.exists())

    def test_existing_non_utf8_project_source_and_output_paths_are_rejected(self) -> None:
        # Linux permits arbitrary non-NUL POSIX path bytes. APFS/HFS can reject
        # such names at creation with EILSEQ; that platform cannot supply this
        # fixture, while the argument-level encoding tests still run there.
        temporary_root = "/private/tmp" if Path("/private/tmp").is_dir() else None
        with tempfile.TemporaryDirectory(prefix="ws-invalid-path-", dir=temporary_root) as temporary:
            base = os.fsencode(temporary)
            invalid_project = base + b"/project-\xff"
            try:
                os.mkdir(invalid_project)
            except OSError as error:
                if error.errno in {errno.EILSEQ, errno.EINVAL, errno.ENOTSUP}:
                    self.skipTest(f"filesystem rejects non-UTF-8 names: errno {error.errno}")
                raise
            for name, data in ((b"package.wd", PUBLIC.encode()), (b"main.ws", b'print("test")')):
                with open(invalid_project + b"/" + name, "wb") as handle:
                    handle.write(data)
            binary = os.fsencode(BINARY)

            def reject(project: bytes, output: bytes) -> None:
                process = subprocess.run([binary, b"build", b"--json", b"--project", project,
                                          b"--out", output], capture_output=True, timeout=8, check=False)
                self.assertEqual(process.returncode, 2)
                report = json.loads(process.stdout.decode("utf-8", errors="strict"))
                self.assertFalse(report["success"])
                self.assertIn("COMPILER_PATH_ENCODING", report["diagnostics"][0]["message"])
                self.assertFalse(os.path.lexists(output + b"/.ws-generations"))

            reject(invalid_project, os.fsencode(self.output))
            self.basic()
            invalid_source = os.fsencode(self.project) + b"/source-\xff.ws"
            with open(invalid_source, "wb") as handle:
                handle.write(b"return 1")
            reject(os.fsencode(self.project), os.fsencode(self.output))
            os.unlink(invalid_source)
            invalid_output = base + b"/output-\xff"
            os.mkdir(invalid_output)
            with open(invalid_output + b"/user.txt", "wb") as handle:
                handle.write(b"keep")
            reject(os.fsencode(self.project), invalid_output)
            self.assertEqual(os.listdir(invalid_output), [b"user.txt"])

    def test_binary_string_contents_do_not_require_utf8(self) -> None:
        self.write({"package.wd": PUBLIC, "main.ws": b'local value = "\xff"\nprint(#value)\n'})
        process, report = self.compile(build=True)
        self.accepted(process, report)
        self.assertIn(b"\xff", (self.output / "current/main.lua").read_bytes())
        self.assertEqual(read_source_map(self.output / "current/main.lua.wsmap")["source"], (self.project / "main.ws").read_bytes())

    def test_gen_directives_are_lexical_comments_and_maps_keep_original_bytes(self) -> None:
        sentinel = self.directory / "must-not-exist"
        source = (f'  --ws:gen touch "{sentinel}" macro denied!() require(dynamic)\r\n'
                  'local text = [=[literal\n--ws:gen stays-inside-long-string\n]=]\n'
                  '--[==[\n--ws:gen stays-inside-long-comment\n]==]\n'
                  'local value: integer = 9 // 2\nprint(text,value)\n')
        self.write({"package.wd": PUBLIC, "main.ws": source})
        process, report = self.compile(build=True)
        self.accepted(process, report)
        self.assertFalse(sentinel.exists(), "check/build must never execute directives")
        code = (self.output / "current/main.lua").read_text()
        self.assertIn("9 // 2", code)
        self.assertIn("--ws:gen stays-inside-long-string", code)
        self.assertNotIn("macro denied", code)
        source_map = read_source_map(self.output / "current/main.lua.wsmap")
        self.assertEqual(source_map["source"], source.encode())
        self.assertIn(8, source_map["lines"])
        self.write({"main.ws": '--ws:gen echo ignored\nlocal value: integer = "bad"\nprint(value)'})
        process, report = self.compile()
        self.rejected(process, report, "TYPE_ERROR", exit_code=1)
        error = next(item for item in report["diagnostics"] if item["severity"] == "error")
        self.assertEqual(error["line"], 2)
        self.write({"main.ws": "//ws:gen old-marker-is-not-a-comment\nreturn 1"})
        process, report = self.compile()
        self.rejected(process, report, "SYNTAX_ERROR", exit_code=1)

    def test_script_compilation_synthesizes_metadata_without_changing_sources(self) -> None:
        self.write({"hello.ws": 'local helper=require("helper")\nprint(helper,arg[0],os.getenv("HOME"))\n',
                    "helper.ws": 'return "hello"\n'})
        process, report = self.compile("hello.ws", build=True, options=("--script",))
        self.accepted(process, report)
        self.assertEqual(report["profile"], "ws-run-0.1")
        self.assertFalse((self.project / "package.wd").exists())
        self.assertEqual((self.output / "current/package.wd").read_text(), "return { public = true }")
        self.assertTrue((self.output / "current/helper.lua").is_file())
        process, report = self.compile("hello.ws")
        self.rejected(process, report, "UNCLASSIFIED_SOURCE", exit_code=1)
        self.write({"hello.ws": 'local x=require("private.helper")\nprint(x)',
                    "private/package.wd": 'return {module="private"}', "private/helper.ws": "return 1"})
        process, report = self.compile("hello.ws", options=("--script",))
        self.rejected(process, report, "IMPORT_NOT_ALLOWED", exit_code=1)

    def test_script_profile_keeps_role_type_and_native_api_boundaries(self) -> None:
        self.write({"hello.gen.ws": '--ws:gen never execute\nprint(arg[0])',
                    "unit.test.ws": "return 1", "decl.wd": "return {}"})
        process, report = self.compile("hello.gen.ws", build=True, options=("--script",))
        self.accepted(process, report)
        self.assertTrue((self.output / "current/hello.gen.lua").is_file())
        for entry, expected in (("unit.test.ws", "TEST_SOURCE_FORBIDDEN"), ("decl.wd", "INVALID_ENTRY")):
            with self.subTest(entry=entry):
                process, report = self.compile(entry, options=("--script",))
                self.rejected(process, report, expected, exit_code=1)
        for code, expected in (("local n:integer='bad'\nprint(n)", "TYPE_ERROR"),
                               ('local m=require("ws.module")\nprint(m)', "RUN_NATIVE_API_FORBIDDEN"),
                               ('local m=require("hello.gen")\nprint(m)', "GEN_SOURCE_FORBIDDEN")):
            self.write({"main.ws": code})
            process, report = self.compile("main.ws", options=("--script",))
            self.rejected(process, report, expected, exit_code=1)

    def test_script_default_output_and_exclusive_flags(self) -> None:
        self.write({"hello.ws": "print('script')"})
        process = subprocess.run([str(BINARY), "build", "--script", "--json", "--project", str(self.project), "hello.ws"],
                                 cwd=ROOT, capture_output=True, text=True, timeout=20)
        self.accepted(process, json.loads(process.stdout))
        self.assertTrue((self.project / ".ws-run/current/hello.lua").is_file())
        for conflict in ("--test", "--gen"):
            process, report = self.compile("hello.ws", options=("--script", conflict))
            self.rejected(process, report, "COMPILER_ARGUMENT", exit_code=2)

    def test_compiler_memory_and_time_quotas_preserve_existing_current(self) -> None:
        self.basic()
        process, report = self.compile(build=True)
        self.accepted(process, report)
        before = os.readlink(self.output / "current")
        self.write({"main.ws": "\n".join(f"local value{i}: integer = {i}" for i in range(25000))})
        for options, expected in ((("--max-memory-mb", "16", "--timeout-ms", "60000"), "COMPILER_MEMORY_LIMIT"),
                                  (("--max-memory-mb", "128", "--timeout-ms", "100"), "COMPILER_TIMEOUT")):
            with self.subTest(options=options):
                process, report = self.compile(build=True, options=options)
                self.rejected(process, report, expected, exit_code=2)
                self.assertEqual(os.readlink(self.output / "current"), before)
                self.assertNotIn("Fatal", process.stderr)

    def test_source_file_and_total_snapshot_limits(self) -> None:
        self.basic()
        self.write({"huge.ws": b"-" * (4 * 1024 * 1024 + 1)})
        process, report = self.compile()
        self.rejected(process, report, "COMPILER_SOURCE_LIMIT", exit_code=2)
        (self.project / "huge.ws").unlink()
        comment = b"--" + b"x" * (4 * 1024 * 1024 - 3) + b"\n"
        for i in range(9):
            self.write({f"large{i}.ws": comment})
        process, report = self.compile()
        self.rejected(process, report, "COMPILER_SOURCE_LIMIT", exit_code=2)

    def test_source_file_count_and_nonregular_file_limits(self) -> None:
        self.basic()
        os.mkfifo(self.project / "pipe.ws")
        process, report = self.compile()
        self.rejected(process, report, "COMPILER_SOURCE_LIMIT", exit_code=2)
        (self.project / "pipe.ws").unlink()
        for i in range(1024):
            self.write({f"file{i}.ws": "return 1\n"})
        process, report = self.compile()
        self.rejected(process, report, "COMPILER_SOURCE_LIMIT", exit_code=2)


def main() -> int:
    global BINARY
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--binary", type=Path, default=BINARY)
    arguments = parser.parse_args()
    BINARY = arguments.binary.resolve()
    if not BINARY.is_file():
        parser.error(f"ws binary does not exist: {BINARY}")
    suite = unittest.defaultTestLoader.loadTestsFromTestCase(CompilerScenarios)
    result = unittest.TextTestRunner(verbosity=2).run(suite)
    return 0 if result.wasSuccessful() else 1


if __name__ == "__main__":
    raise SystemExit(main())
