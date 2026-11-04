#!/usr/bin/env python3
"""Static archive/source linking, embedded execution and publication acceptance."""
from __future__ import annotations

from build_paths import default_binary, default_build_dir
import argparse
import json
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import tempfile
import sys
import unittest

ROOT = Path(__file__).resolve().parents[1]
BINARY = default_binary()
BUILD = default_build_dir()


def command(arguments, **kwargs):
    return subprocess.run([str(x) for x in arguments], capture_output=True, text=True, timeout=60, **kwargs)


class EmbeddedLibraries(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory(prefix="ws-lualib-e2e-")
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name)
        self.project = self.root / "sources"
        self.project.mkdir()
        (self.project / "package.wd").write_text('return {module="app"}\n')

    def ws(self, arguments, expected=0):
        result = command([BINARY, *arguments], cwd=self.root)
        self.assertEqual(result.returncode, expected, result.stdout + result.stderr)
        return result.stdout + result.stderr

    def test_strict_run_and_types(self):
        source = self.project / "main.ws"
        source.write_text('''local native=require("example.native")
local text=require("example.text")
local compat=require("example.compat")
assert(native==require("example.native"))
assert(native.add(20,22)==42 and native.next_value()==1)
assert(text.greet("WS")=="hello WS (2)")
assert(compat.label("WS")=="compat:WS")
print("EMBEDDED_OK")
''')
        self.assertIn("EMBEDDED_OK", self.ws(["run", source]))
        source.write_text('local native=require("example.native")\nnative.add("wrong",1)\n')
        output = self.ws(["check", "--json", "--project", self.project], expected=1)
        self.assertIn("error", output)

    def test_two_vm_states_and_detached_executable(self):
        for name in ("app", "peer"):
            directory = self.project / name
            directory.mkdir()
            (directory / "package.wd").write_text('return {module="' + name + '"}')
            (directory / "main.ws").write_text((ROOT / f"examples/lualib/modules/{name}/main.ws").read_text())
        self.ws(["build", "--project", self.project, "--out", self.root / "compiled"])
        configuration = self.root / "runtime.lua"
        configuration.write_text('return {source_root="compiled/current",modules={app={entry_script="app/main.lua"},peer={entry_script="peer/main.lua"}},start={{name="peer"},{name="app"}}}')
        detached = self.root / "deployment/bin/ws"
        detached.parent.mkdir(parents=True)
        shutil.copy2(BINARY, detached)
        provider = "libwsio." + ("dylib" if sys.platform == "darwin" else "so")
        library_directory = detached.parent.parent / "lib"
        library_directory.mkdir()
        shutil.copy2(BUILD / "lib" / provider, library_directory / provider)
        result = command([detached, configuration], cwd=self.root)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn("LUALIB_EXAMPLE_OK", result.stdout)

    def test_generator_and_test_profiles(self):
        (self.project / "work.gen.ws").write_text('local text=require("example.text")\nprint(text.greet("generator"))\n')
        self.assertIn("hello generator (2)", self.ws(["gen", "--project", self.project]))
        (self.project / "main.test.ws").write_text('''local test=require("ws.test")
local type T=require("ws.types")
local native=require("example.native")
return test.suite {name="linked",before_each=function(t: T.WsTestContext)
   t:raises(function() t:mock_import("example.native", {}) end, "TEST_IMPORT_FORBIDDEN")
end,cases={
   test.case("native",function() assert(native.add(1,2)==3) end),
}}
''')
        self.assertIn("0 failed", self.ws(["test", "--project", self.project]))

    def test_config_requires_opt_in_in_both_languages(self):
        for suffix in ("lua", "ws"):
            path = self.root / ("runtime." + suffix)
            path.write_text('local native=require("example.native")\nreturn {}\n')
            result = command([BINARY, path], cwd=self.root)
            self.assertNotEqual(result.returncode, 0, result.stdout + result.stderr)
            expected = "LUALIB_PROFILE_FORBIDDEN" if suffix == "lua" else "unavailable in config profile"
            self.assertIn(expected, result.stdout + result.stderr)

    def test_project_source_cannot_be_silently_shadowed(self):
        directory = self.project / "example"
        directory.mkdir()
        (directory / "native.ws").write_text("return {add=function(): integer return 1 end}")
        (self.project / "main.ws").write_text('local n=require("example.native")\nreturn n\n')
        self.assertIn("LUALIB_NAME_CONFLICT", self.ws(["check", "--project", self.project], expected=1))
        # Lua compatibility must enforce the same rule at actual require time.
        lua = self.root / "legacy"
        (lua / "app/example").mkdir(parents=True)
        (lua / "app/package.wd").write_text('return {module="app"}')
        (lua / "app/example/native.lua").write_text("return {}")
        (lua / "app/main.lua").write_text('local n=require("example.native");return {}')
        configuration = self.root / "runtime.lua"
        configuration.write_text('return {source_root="legacy",modules={app={entry_script="app/main.lua"}},start={{name="app"}}}')
        self.assertIn("LUALIB_NAME_CONFLICT", self.ws([configuration], expected=1))

    def test_project_declaration_cannot_grant_implementation(self):
        (self.project / "fake.wd").write_text("local record Fake value:integer end\nreturn Fake")
        (self.project / "main.ws").write_text('local fake=require("fake")\nprint(fake.value)')
        self.assertIn("DECLARATION_WITHOUT_IMPLEMENTATION", self.ws(["check", "--project", self.project], expected=1))

    def test_sdk_and_catalog_are_published_together(self):
        sys.path.insert(0, str(ROOT / "tools"))
        from ws_lualib import discover
        declarations = {row["name"]: row["declaration"] for row in discover(ROOT)["exports"]}
        sdk = json.loads((ROOT / "language/sdk/index.json").read_text())
        catalog = json.loads((BUILD / "lualib/catalog.json").read_text())
        modules = {row["name"]: row for row in sdk["modules"]}
        for row in catalog["exports"]:
            declared = modules[row["name"]]
            self.assertEqual(declared["origin"], "lualib")
            self.assertEqual((ROOT / "language/sdk" / declared["path"]).read_bytes(),
                             declarations[row["name"]].read_bytes())
        self.assertEqual({x["name"] for x in catalog["exports"]},
                         {x["name"] for x in sdk["modules"] if x.get("origin") == "lualib"})


class BuildLibraries(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory(prefix="ws-lualib-build-")
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name)
        self.package = self.root / "lualib/archive"
        self.package.mkdir(parents=True)
        self.build = self.root / "output"
        (self.build / "tools").mkdir(parents=True)
        (self.build / "tools/lua").symlink_to(BUILD / "tools/lua")
        (self.build / "lua").mkdir()
        (self.build / "lua/src").symlink_to(BUILD / "lua/src")
        self.cc = shlex.split(os.environ.get("CC", "cc"))
        self.flags = shlex.split(os.environ.get("CPPFLAGS", "")) + shlex.split(os.environ.get("CFLAGS", "-O2 -g"))
        self.ldflags = shlex.split(os.environ.get("LDFLAGS", ""))

    def build_catalog(self, expected=0):
        result = command(["python3", ROOT / "tools/build_lualib.py", "--root", self.root, "--build", self.build], cwd=ROOT)
        self.assertEqual(result.returncode, expected, result.stdout + result.stderr)
        return result.stdout + result.stderr

    def save(self, exports, build=None):
        (self.package / "library.json").write_text(json.dumps({"format_version": 1, "id": "archive", "build": build or {}, "exports": exports}))

    def test_static_archive_link_init_and_incremental_dependencies(self):
        (self.package / "value.wd").write_text("local record Value value: integer end\nreturn Value\n")
        (self.package / "helper.c").write_text("int helper(void) { return 17; }\n")
        result = command([*self.cc, *self.flags, "-c", self.package / "helper.c", "-o", self.package / "helper.o"])
        self.assertEqual(result.returncode, 0, result.stderr)
        result = command([*shlex.split(os.environ.get("AR", "ar")), "rcs", self.package / "libfixture.a", self.package / "helper.o"])
        self.assertEqual(result.returncode, 0, result.stderr)
        (self.package / "value.h").write_text("#define EXTRA_VALUE 0\n")
        (self.package / "binding.c").write_text('''#include "lua.h"
#include "lauxlib.h"
#include "value.h"
#include <stdlib.h>
#include <stdio.h>
extern int helper(void);
int luaopen_archive_value(lua_State *L) {
 const char *p=getenv("WS_LUALIB_OPEN_MARKER");
 if(p) {FILE *f=fopen(p,"w"); if(f) {fputs("opened",f);fclose(f);}}
 lua_newtable(L);lua_pushinteger(L,helper()+EXTRA_VALUE);lua_setfield(L,-2,"value");return 1;
}
''')
        self.save([dict(name="archive.value", kind="c", entry="luaopen_archive_value", declaration="value.wd")],
                  dict(sources=["binding.c"], archives=["libfixture.a"]))
        marker = self.root / "opened"
        previous = os.environ.get("WS_LUALIB_OPEN_MARKER")
        os.environ["WS_LUALIB_OPEN_MARKER"] = str(marker)
        self.addCleanup(lambda: os.environ.pop("WS_LUALIB_OPEN_MARKER", None) if previous is None else os.environ.__setitem__("WS_LUALIB_OPEN_MARKER", previous))
        self.build_catalog()
        self.assertFalse(marker.exists(), "the build executed luaopen")
        header = self.build / "include/ws_lualib_registry.h"
        ready = self.build / "lualib/.ready"
        before = (header.stat().st_mtime_ns, ready.stat().st_mtime_ns)
        self.build_catalog()
        self.assertEqual(before, (header.stat().st_mtime_ns, ready.stat().st_mtime_ns))
        harness = self.root / "main.c"
        harness.write_text('''#include "lualib/library.h"
#include "lauxlib.h"
#include <assert.h>
int main(void) {lua_State *L=luaL_newstate();assert(L);
 assert(ws_lualib_require(L,"archive.value",WS_LUALIB_SERVER)==1);
 lua_getfield(L,-1,"value");assert(lua_tointeger(L,-1)==17);lua_close(L);return 0;}
''')
        executable = self.root / "archive-test"
        link = [*self.cc, *self.flags, *self.ldflags, "-I" + str(ROOT / "src"), "-I" + str(BUILD / "lua/src"),
                "-I" + str(self.build / "include"), harness, ROOT / "src/lualib/library.c", "@" + str(self.build / "lualib/link.rsp"),
                BUILD / "lib/liblua.a", "-lm", "-pthread", "-o", executable]
        result = command(link)
        self.assertEqual(result.returncode, 0, result.stderr)
        result = command([executable])
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertTrue(marker.exists())
        (self.package / "value.h").write_text("#define EXTRA_VALUE 1\n")
        self.build_catalog()
        self.assertNotEqual(before[1], ready.stat().st_mtime_ns)
        (self.package / "library.json").unlink()
        self.build_catalog()
        self.assertNotIn("luaopen_archive_value", header.read_text())
        self.assertFalse((self.build / "lualib/link.rsp").read_text().strip())

    def test_ws_contract_and_macro_errors_and_lua_non_execution(self):
        (self.package / "value.wd").write_text("local record Value value: integer end\nreturn Value\n")
        (self.package / "bad.ws").write_text('return {value="wrong"}\n')
        self.save([dict(name="archive.value", kind="ws", source="bad.ws", declaration="value.wd")])
        self.assertIn("error", self.build_catalog(expected=1).lower())
        (self.package / "compat.lua").write_text('error("LIBRARY_MUST_NOT_EXECUTE_DURING_BUILD")\n')
        self.save([dict(name="archive.value", kind="lua", source="compat.lua", declaration="value.wd")])
        self.build_catalog()
        (self.package / "value.wd").write_text("local record Value\n macroexp value(): integer return 1 end\nend\nreturn Value\n")
        self.assertIn("MACRO_FORBIDDEN", self.build_catalog(expected=1))


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--binary", type=Path, default=BINARY)
    parser.add_argument("--build", type=Path, default=BUILD)
    args, rest = parser.parse_known_args()
    BINARY, BUILD = args.binary.resolve(), args.build.resolve()
    unittest.main(argv=[__file__, *rest])
