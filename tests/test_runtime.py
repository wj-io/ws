#!/usr/bin/env python3
"""Black-box acceptance scenarios for the independent-VM runtime."""

from __future__ import annotations

from build_paths import default_binary
import argparse
from pathlib import Path
import subprocess
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]
BINARY = default_binary()


def module_definition(name: str, *, mode: str = "singleton", extra: str = "") -> str:
    return (
        f'{name} = {{instance_mode="{mode}", entry_script="{name}/main.lua"'
        + (", " + extra if extra else "")
        + "}"
    )


class RuntimeScenarios(unittest.TestCase):
    maxDiff = None

    def run_fixture(
        self,
        sources: dict[str, str],
        definitions: list[str],
        starts: str,
        *,
        shared: str = "{}",
        max_steps: int | None = 100000,
    ) -> subprocess.CompletedProcess[str]:
        with tempfile.TemporaryDirectory(prefix="ws-runtime-") as temporary:
            directory = Path(temporary)
            for relative, text in sources.items():
                target = directory / "modules" / relative
                target.parent.mkdir(parents=True, exist_ok=True)
                target.write_text(text, encoding="utf-8")
            for definition in definitions:
                name = definition.split("=", 1)[0].strip()
                path = directory / "modules" / name / "package.wd"
                path.parent.mkdir(parents=True, exist_ok=True)
                if not path.exists():
                    path.write_text(f'return {{module="{name}"}}\n', encoding="utf-8")
            config = directory / "runtime.lua"
            config.write_text(
                'return {source_root="modules", modules={'
                + ",".join(definitions)
                + "}, shared="
                + shared
                + ", start={"
                + starts
                + "}}\n",
                encoding="utf-8",
            )
            return subprocess.run(
                [str(BINARY)]
                + ([] if max_steps is None else ["--max-steps", str(max_steps)])
                + [str(config)],
                cwd=directory,
                capture_output=True,
                text=True,
                timeout=12,
                check=False,
            )

    def assert_success(self, result: subprocess.CompletedProcess[str], marker: str) -> None:
        output = result.stdout + result.stderr
        self.assertEqual(result.returncode, 0, output)
        self.assertIn(marker, result.stdout, output)

    def run_config_fixture(
        self, prelude: str, helpers: dict[str, str], *, symlinks: dict[str, str] | None = None
    ) -> subprocess.CompletedProcess[str]:
        with tempfile.TemporaryDirectory(prefix="ws-config-loaders-") as temporary:
            directory = Path(temporary)
            for relative, text in {
                "modules/app/package.wd": 'return {module="app"}\n',
                "modules/app/main.lua": "return {}\n",
                **helpers,
            }.items():
                target = directory / relative
                target.parent.mkdir(parents=True, exist_ok=True)
                target.write_text(text, encoding="utf-8")
            for relative, target in (symlinks or {}).items():
                (directory / relative).symlink_to(target)
            (directory / "runtime.lua").write_text(
                prelude + '\nreturn {source_root="modules",modules={app={entry_script="app/main.lua"}},'
                'start={{name="app"}}}\n', encoding="utf-8"
            )
            return subprocess.run([str(BINARY), "runtime.lua"], cwd=directory,
                                  capture_output=True, text=True, timeout=8, check=False)

    def test_cli_version_and_argument_validation(self) -> None:
        result = subprocess.run([str(BINARY), "--version"], capture_output=True, text=True, check=False)
        self.assert_success(result, "5.5.1")
        self.assertEqual(result.stdout.splitlines()[0], "ws " + (ROOT / "VERSION").read_text().strip())
        self.assertIn("LuaBase=5.5.1", result.stdout)
        for option in ("--help", "-h"):
            result = subprocess.run([str(BINARY), option], capture_output=True, text=True, check=False)
            self.assert_success(result, "Usage: ws ")
            self.assertIn("ws --version", result.stdout)
            self.assertNotIn("ws log ", result.stdout)
        result = subprocess.run([str(BINARY), "log", "--help"], capture_output=True, text=True)
        self.assertEqual(result.returncode, 2)
        self.assertNotIn("Usage: ws log", result.stdout)
        for value in ("-1", "0", "18446744073709551616"):
            with self.subTest(max_steps=value):
                result = subprocess.run(
                    [str(BINARY), "--max-steps", value, "missing.lua"],
                    capture_output=True, text=True, check=False,
                )
                self.assertEqual(result.returncode, 2)
                self.assertIn("invalid --max-steps", result.stderr)

    def test_default_scheduler_budget_allows_more_than_one_million_rounds(self) -> None:
        result = self.run_fixture(
            {"app/main.lua": '''
local module = require "ws.module"
return {init=function()
    for _=1,1000001 do module.sleep(0) end
    print("UNLIMITED_SCHEDULER_OK")
end}
'''},
            [module_definition("app")], '{name="app"}', max_steps=None,
        )
        self.assert_success(result, "UNLIMITED_SCHEDULER_OK")

    def test_explicit_scheduler_budget_still_limits_idle_waits(self) -> None:
        result = self.run_fixture(
            {"app/main.lua": '''
local module = require "ws.module"
return {init=function()
    print("WAIT_STARTED")
    module.sleep(60000)
    print("WAIT_COMPLETED")
end}
'''},
            [module_definition("app")], '{name="app"}', max_steps=5,
        )
        self.assertEqual(result.returncode, 1, result.stdout + result.stderr)
        self.assertIn("STEP_BUDGET_EXCEEDED", result.stdout + result.stderr)
        self.assertIn("WAIT_STARTED", result.stdout)
        self.assertNotIn("WAIT_COMPLETED", result.stdout)

    def test_production_rejects_test_entries_and_transitive_imports_before_execution(self) -> None:
        for kind in ("entry", "direct", "transitive"):
            with self.subTest(kind=kind):
                sources = {
                    "app/unsafe_test.lua": 'print("FORBIDDEN_TEST_EXECUTED");error("TEST_FILE_EXECUTED")\n',
                    "app/indirect.lua": 'return require "unsafe_test"\n',
                    "app/main.lua": "return {}\n",
                }
                definition = module_definition("app")
                if kind == "entry":
                    definition = 'app={entry_script="app/unsafe_test.lua"}'
                else:
                    target = "unsafe_test" if kind == "direct" else "indirect"
                    sources["app/main.lua"] = f'local forbidden=require "{target}";return {{}}\n'
                result = self.run_fixture(sources, [definition], '{name="app"}')
                output = result.stdout + result.stderr
                self.assertEqual(result.returncode, 1, output)
                self.assertIn("TEST_SOURCE_FORBIDDEN", output)
                self.assertNotIn("FORBIDDEN_TEST_EXECUTED", result.stdout)
                self.assertNotIn("TEST_FILE_EXECUTED", output)

    def test_production_config_rejects_test_filenames_and_symlink_targets(self) -> None:
        for kind in ("direct", "target_alias", "name_alias"):
            with self.subTest(kind=kind), tempfile.TemporaryDirectory(prefix="ws-config-test-guard-") as temporary:
                directory = Path(temporary)
                actual = directory / ("normal.lua" if kind == "name_alias" else "unsafe_test.lua")
                actual.write_text('print("FORBIDDEN_CONFIG_EXECUTED");return {}\n', encoding="utf-8")
                selected = actual
                if kind != "direct":
                    selected = directory / ("alias_test.lua" if kind == "name_alias" else "runtime.lua")
                    selected.symlink_to(actual.name)
                result = subprocess.run([str(BINARY), str(selected)], cwd=directory,
                                        capture_output=True, text=True, timeout=8, check=False)
                output = result.stdout + result.stderr
                self.assertNotEqual(result.returncode, 0, output)
                self.assertIn("TEST_SOURCE_FORBIDDEN", output)
                self.assertNotIn("FORBIDDEN_CONFIG_EXECUTED", result.stdout)

    def test_production_config_nested_loaders_reject_test_sources_before_execution(self) -> None:
        for loader in ("dofile", "loadfile", "require", "lua_searcher"):
            for kind in ("direct", "target_alias", "name_alias"):
                with self.subTest(loader=loader, kind=kind):
                    actual = "normal.lua" if kind == "name_alias" else "unsafe_test.lua"
                    selected = actual if kind == "direct" else (
                        "alias_test.lua" if kind == "name_alias" else "normal_alias.lua"
                    )
                    if loader == "require":
                        prelude = f'package.path="./?.lua";require "{selected.removesuffix(".lua")}"'
                    elif loader == "lua_searcher":
                        prelude = ('package.path="./?.lua";'
                                   f'local fn=package.searchers[2]("{selected.removesuffix(".lua")}");'
                                   'if type(fn)=="function" then fn() end')
                    elif loader == "loadfile":
                        prelude = (f'local ok,fn,err=pcall(loadfile,"{selected}");'
                                   'assert(ok,"LOADFILE_MUST_RETURN_ERROR");'
                                   'if not fn then error(err) end;fn()')
                    else:
                        prelude = f'dofile("{selected}")'
                    result = self.run_config_fixture(
                        prelude,
                        {actual: 'print("FORBIDDEN_NESTED_CONFIG_EXECUTED");error("NESTED_TEST_EXECUTED")\n'},
                        symlinks={} if kind == "direct" else {selected: actual},
                    )
                    output = result.stdout + result.stderr
                    self.assertNotEqual(result.returncode, 0, output)
                    self.assertIn("TEST_SOURCE_FORBIDDEN", output)
                    self.assertNotIn("FORBIDDEN_NESTED_CONFIG_EXECUTED", result.stdout)
                    self.assertNotIn("NESTED_TEST_EXECUTED", output)

    def test_production_config_require_rejects_test_library_even_if_cached_or_preloaded(self) -> None:
        for kind, prelude in {
            "loaded": 'package.loaded["ws.test"]={fake=true}',
            "preload": 'package.preload["ws.test"]=function() print("FORBIDDEN_TEST_PRELOAD_EXECUTED");return {} end',
            "file": 'package.path="./?.lua"',
        }.items():
            with self.subTest(kind=kind):
                result = self.run_config_fixture(
                    prelude + ';require "ws.test"',
                    {"ws/test.lua": 'print("FORBIDDEN_CONFIG_TEST_LIBRARY_EXECUTED");return {}\n'},
                )
                output = result.stdout + result.stderr
                self.assertNotEqual(result.returncode, 0, output)
                self.assertIn("TEST_MODE_REQUIRED", output)
                self.assertNotIn("FORBIDDEN_TEST_PRELOAD_EXECUTED", result.stdout)
                self.assertNotIn("FORBIDDEN_CONFIG_TEST_LIBRARY_EXECUTED", result.stdout)

    def test_production_config_still_loads_normal_helpers(self) -> None:
        result = self.run_config_fixture(
            'package.path="./?.lua";local a=dofile("data.lua");'
            'local fn,err=loadfile("data.lua");assert(fn,err);local b=fn();'
            'local c=require "data";assert(a.value==42 and b.value==42 and c.value==42);'
            'print("NORMAL_CONFIG_LOADERS_OK")',
            {"data.lua": "return {value=42}\n"},
        )
        self.assert_success(result, "NORMAL_CONFIG_LOADERS_OK")

    def test_demo_shared_live_snapshot_rpc_wait_and_routing(self) -> None:
        result = subprocess.run(
            [str(BINARY), str(ROOT / "examples/demo/runtime.ws")],
            cwd=ROOT,
            capture_output=True,
            text=True,
            timeout=12,
            check=False,
        )
        self.assert_success(result, "DEMO_OK")
        self.assertIn("ROOM_CONTINUATION_OK", result.stdout)

    def test_rpc_preserves_nil_binary_values_and_nested_data(self) -> None:
        result = self.run_fixture(
            {
                "echo/main.lua": r'''
return { dispatch = function(command, ...)
    assert(command == "echo")
    return select("#", ...), ...
end }
''',
                "client/main.lua": r'''
local module = require "ws.module"
return { init = function()
    local binary = "a" .. string.char(0) .. "b"
    local result = table.pack(module.call("echo", "lua", "echo", nil, 42, false, binary, {a={1,2}}, nil))
    assert(result.n == 7 and result[1] == 6 and result[2] == nil)
    assert(result[3] == 42 and result[4] == false and result[5] == binary)
    assert(result[6].a[1] == 1 and result[6].a[2] == 2 and result[7] == nil)
    print("RPC_VALUES_OK")
end }
''',
            },
            [module_definition("echo"), module_definition("client")],
            '{name="echo"},{name="client"}',
        )
        self.assert_success(result, "RPC_VALUES_OK")

    def test_same_module_call_yields_without_reentering_vm(self) -> None:
        result = self.run_fixture(
            {
                "server/main.lua": r'''
local module = require "ws.module"
local entered = false
return { dispatch = function(command)
    if command == "inner" then assert(entered); return 41 end
    assert(command == "outer")
    entered = true
    local result = module.call(module.self(), "lua", "inner")
    entered = false
    return result + 1
end }
''',
                "client/main.lua": r'''
local module = require "ws.module"
return { init = function()
    assert(module.call("server", "lua", "outer") == 42)
    print("SELF_CALL_OK")
end }
''',
            },
            [module_definition("server"), module_definition("client")],
            '{name="server"},{name="client"}',
        )
        self.assert_success(result, "SELF_CALL_OK")

    def test_function_payload_and_function_response_cannot_cross_vms(self) -> None:
        result = self.run_fixture(
            {
                "server/main.lua": r'''
local calls = 0
return { dispatch = function(command)
    if command == "count" then return calls end
    if command == "function" then return function() return "private" end end
    calls = calls + 1
    return true
end }
''',
                "client/main.lua": r'''
local module = require "ws.module"
return { init = function()
    local ok, err = pcall(module.call, "server", "lua", "bad_argument", {nested=function() end})
    assert(not ok and tostring(err):find("BAD_PAYLOAD", 1, true), tostring(err))
    assert(module.call("server", "lua", "count") == 0)
    ok, err = pcall(module.call, "server", "lua", "function")
    assert(not ok and tostring(err):find("BAD_PAYLOAD", 1, true), tostring(err))
    assert(module.call("server", "lua", "count") == 0)
    print("NO_FUNCTION_TRANSFER_OK")
end }
''',
            },
            [module_definition("server"), module_definition("client")],
            '{name="server"},{name="client"}',
        )
        self.assert_success(result, "NO_FUNCTION_TRANSFER_OK")

    def test_unknown_exact_instance_never_falls_back_to_group(self) -> None:
        result = self.run_fixture(
            {
                "room/main.lua": r'''
local module = require "ws.module"
return { dispatch = function() return module.self() end }
''',
                "client/main.lua": r'''
local module = require "ws.module"
return { init = function()
    local ok, err = pcall(module.call, "room#999", "lua", "who")
    assert(not ok and tostring(err):find("NO_INSTANCE", 1, true), tostring(err))
    assert(module.call("room#17", "lua", "who") == "room#17")
    assert(module.call("room", "lua", "who") == "room#17")
    print("EXACT_NO_FALLBACK_OK")
end }
''',
            },
            [module_definition("room", mode="multiple"), module_definition("client")],
            '{name="room",id=17},{name="client"}',
        )
        self.assert_success(result, "EXACT_NO_FALLBACK_OK")

    def test_spawn_number_reservations_and_singleton_deduplication(self) -> None:
        result = self.run_fixture(
            {
                "room/main.lua": r'''
local module = require "ws.module"
return { dispatch = function() return module.self() end }
''',
                "single/main.lua": r'''
return {dispatch=function() return true end}
''',
                "client/main.lua": r'''
local module = require "ws.module"
return { init = function()
    local before = module.status("single").incarnation
    local ok, name, err = pcall(module.start, "single")
    assert(not ok or name == "single" or name == nil, tostring(err))
    assert(module.status("single").incarnation == before)
    local auto = module.spawn("room", {})
    assert(auto == "room#2", tostring(auto))
    local next_auto = module.spawn("room", {})
    assert(next_auto == "room#3", tostring(next_auto))
    ok, name, err = pcall(module.spawn, "room", {id=17})
    assert(not ok or name == nil)
    assert(tostring(ok and err or name):find("INSTANCE_ID_CONFLICT", 1, true))
    for _=1,100 do
        if module.status(next_auto).state == "READY" then break end
        module.sleep(1)
    end
    assert(module.call(auto, "lua", "who") == "room#2")
    assert(module.call(next_auto, "lua", "who") == "room#3")
    print("NUMBERING_OK")
end }
''',
            },
            [
                module_definition("room", mode="multiple"),
                module_definition("single"),
                module_definition("client"),
            ],
            '{name="room",id=1},{name="room",id=17},{name="single"},{name="client"}',
        )
        self.assert_success(result, "NUMBERING_OK")

    def test_framework_scope_and_native_lua_loaders_inside_runtime(self) -> None:
        result = self.run_fixture(
            {
                "private/main.lua": r'''
local secret = require "secret"
local helper = require "public.helper"
return { init = function()
    assert(secret.secret == "private")
    local ok, err = pcall(helper.steal)
    assert(not ok and tostring(err):find("IMPORT_NOT_ALLOWED", 1, true), tostring(err))
end, dispatch = function() return true end }
''',
                "private/secret.lua": 'return { secret="private" }\n',
                "public/package.wd": 'return {public=true}\n',
                "public/helper.lua": r'''
return { steal = function() return require "private.secret" end }
''',
                "client/main.lua": r'''
local helper = require "public.helper"
return { init = function()
    for name, entry in pairs({module="call", shared="open", log="info", conf="load"}) do
        local api = require("ws." .. name)
        assert(type(api[entry]) == "function", "missing ws." .. name .. "." .. entry)
        local ok = pcall(require, "runtime." .. name)
        assert(not ok, "old framework namespace is still exported: runtime." .. name)
    end
    local ok, err = pcall(require, "private.secret")
    assert(not ok and tostring(err):find("IMPORT_NOT_ALLOWED", 1, true), tostring(err))
    ok, err = pcall(helper.steal)
    assert(not ok and tostring(err):find("IMPORT_NOT_ALLOWED", 1, true), tostring(err))
    assert(type(package.searchers) == "table" and type(package.loadlib) == "function")
    assert(type(debug.getinfo) == "function" and type(debug.sethook) == "function")
    assert(type(os.execute) == "function" and type(os.exit) == "function")
    assert(require("io") == io and require("os") == os and require("package") == package)
    assert(_G.io == io and debug.getinfo(load).what == "C")
    assert(assert(load("return 40+2"))() == 42)
    assert(assert(load(string.dump(function() return 42 end)))() == 42)
    local chunks = {"return ", "42"}
    assert(assert(load(function() return table.remove(chunks, 1) end))() == 42)
    local file = assert(io.open("native-fixture.lua", "w"))
    assert(file:write("return {value=42}"))
    assert(file:close())
    package.path = "./?.lua"
    local native = require("native-fixture")
    assert(native.value == 42 and package.loaded["native-fixture"] == native)
    assert(require("native-fixture") == native)
    assert(assert(loadfile("native-fixture.lua"))().value == 42)
    assert(dofile("native-fixture.lua").value == 42)
    assert(os.remove("native-fixture.lua"))
    package.preload["private.secret"] = function() return {native=true} end
    assert(require("private.secret").native)
    table.insert(package.searchers, function(name)
        if name == "custom-native" then return function() return 42 end end
    end)
    assert(require("custom-native") == 42)
    print("LOADER_BOUNDARY_OK")
end }
''',
            },
            [module_definition("private"), module_definition("client")],
            '{name="private"},{name="client"}',
        )
        self.assert_success(result, "LOADER_BOUNDARY_OK")

    def test_startup_error_is_an_observable_process_failure(self) -> None:
        result = self.run_fixture(
            {"broken/main.lua": 'return {init=function() error("EXPECTED_STARTUP_FAILURE") end}\n'},
            [module_definition("broken")],
            '{name="broken"}',
        )
        self.assertNotEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn("EXPECTED_STARTUP_FAILURE", result.stdout + result.stderr)

    def test_queue_backpressure_rejects_without_losing_accepted_messages(self) -> None:
        result = self.run_fixture(
            {
                "server/main.lua": r'''
local count = 0
return {dispatch=function(command)
    if command == "increment" then count = count + 1; return true end
    assert(command == "count")
    return count
end}
''',
                "client/main.lua": r'''
local module = require "ws.module"
return {init=function()
    assert(module.send("server", "lua", "increment"))
    assert(module.send("server", "lua", "increment"))
    local accepted, err = module.send("server", "lua", "increment")
    assert(accepted == nil and err:find("BACKPRESSURE", 1, true), tostring(err))
    module.sleep(1)
    assert(module.call("server", "lua", "count") == 2)
    print("BACKPRESSURE_OK")
end}
''',
            },
            [module_definition("server", extra="mq_capacity=2"), module_definition("client")],
            '{name="server"},{name="client"}',
        )
        self.assert_success(result, "BACKPRESSURE_OK")

    def test_full_exact_instance_does_not_redirect_but_group_can_select_another(self) -> None:
        result = self.run_fixture(
            {
                "room/main.lua": r'''
local module = require "ws.module"
return {dispatch=function() return module.self() end}
''',
                "client/main.lua": r'''
local module = require "ws.module"
return {init=function()
    assert(module.send("room#1", "lua", "who"))
    local accepted, err = module.send("room#1", "lua", "who")
    assert(accepted == nil and err:find("BACKPRESSURE", 1, true), tostring(err))
    assert(module.call("room", "lua", "who") == "room#17")
    print("FULL_EXACT_NO_REDIRECT_OK")
end}
''',
            },
            [module_definition("room", mode="multiple", extra="mq_capacity=1"), module_definition("client")],
            '{name="room",id=1},{name="room",id=17},{name="client"}',
        )
        self.assert_success(result, "FULL_EXACT_NO_REDIRECT_OK")

    def test_timeout_removes_unclaimed_request_and_does_not_replay_claimed_request(self) -> None:
        result = self.run_fixture(
            {
                "queued/main.lua": r'''
local module = require "ws.module"
local executed = 0
return {dispatch=function(command)
    if command == "hold" then module.sleep(30); return true end
    if command == "queued" then executed = executed + 1; return true end
    assert(command == "count")
    return executed
end}
''',
                "claimed/main.lua": r'''
local module = require "ws.module"
local completed = 0
return {dispatch=function(command)
    if command == "slow" then module.sleep(10); completed=completed+1; return "late reply" end
    assert(command == "count")
    return completed
end}
''',
                "client/main.lua": r'''
local module = require "ws.module"
return {init=function()
    assert(module.send("queued", "lua", "hold"))
    local ok, err = pcall(module.call_timeout, 1, "queued", "lua", "queued")
    assert(not ok and tostring(err):find("TIMEOUT", 1, true), tostring(err))
    ok, err = pcall(module.call_timeout, 1, "claimed", "lua", "slow")
    assert(not ok and tostring(err):find("TIMEOUT", 1, true), tostring(err))
    module.sleep(40)
    assert(module.call("queued", "lua", "count") == 0)
    assert(module.call("claimed", "lua", "count") == 1)
    print("TIMEOUT_NO_REPLAY_OK")
end}
''',
            },
            [
                module_definition("queued", extra="max_active=1"),
                module_definition("claimed"),
                module_definition("client"),
            ],
            '{name="queued"},{name="claimed"},{name="client"}',
        )
        self.assert_success(result, "TIMEOUT_NO_REPLAY_OK")

    def test_pull_credits_unassigned_timeout_and_exact_instance_are_separate(self) -> None:
        result = self.run_fixture(
            {
                "pool/main.lua": r'''
local module = require "ws.module"
local active, completed = 0, 0
local function consume(command, value)
    if command == "pause" then
        module.pause_consumer()
        module.spawn_child(function() module.sleep(15); module.resume_consumer() end)
        return true
    end
    if command == "count" then return completed end
    if command == "direct" then return module.self() end
    assert(command == "job")
    active = active + 1
    assert(active == 1, "consumer credit exceeded")
    module.sleep(2)
    active = active - 1
    completed = completed + 1
    return module.self(), value
end
return {init=function()
    module.consume{protocol="lua", handler=consume, max_inflight=1}
end, dispatch=function(command)
    error("pull work reached ordinary dispatch: " .. tostring(command))
end}
''',
                "client/main.lua": r'''
local module = require "ws.module"
return {init=function()
    assert(module.call("pool#1", "lua", "pause"))
    assert(module.call("pool#17", "lua", "pause"))
    assert(module.send("pool", "lua", "job", 7))
    local ok, err = pcall(module.call_timeout, 1, "pool", "lua", "job", 99)
    assert(not ok and tostring(err):find("TIMEOUT", 1, true), tostring(err))
    ok, err = pcall(module.call_timeout, 1, "pool#17", "lua", "job", 98)
    assert(not ok and tostring(err):find("TIMEOUT", 1, true), tostring(err))
    assert(module.call("pool#17", "lua", "direct") == "pool#17")
    local initial = 0
    for _=1,100 do
        initial = module.call("pool#1", "lua", "count") + module.call("pool#17", "lua", "count")
        if initial == 1 then break end
        module.sleep(1)
    end
    assert(initial == 1)
    local results, done = {}, 0
    for value=1,4 do
        module.spawn_child(function(index)
            local owner, echoed = module.call("pool", "lua", "job", index)
            assert(echoed == index)
            results[owner] = true
            done = done + 1
        end, value)
    end
    for _=1,100 do
        if done == 4 then break end
        module.sleep(1)
    end
    assert(done == 4 and results["pool#1"] and results["pool#17"])
    local total = module.call("pool#1", "lua", "count") + module.call("pool#17", "lua", "count")
    assert(total == 5, "timed out group or exact RPC was executed")
    print("PULL_CREDITS_OK")
end}
''',
            },
            [
                module_definition("pool", mode="multiple", extra='routing={mode="pull"}'),
                module_definition("client"),
            ],
            '{name="pool",id=1},{name="pool",id=17},{name="client"}',
        )
        self.assert_success(result, "PULL_CREDITS_OK")

    def test_pull_singleton_uses_consumer_and_claimed_handler_survives_registration_change(self) -> None:
        result = self.run_fixture(
            {
                "pool/main.lua": r'''
local module = require "ws.module"
local old_count, new_count = 0, 0
local function newer(command)
    if command == "counts" then return old_count,new_count end
    assert(command == "job")
    new_count = new_count + 1
    return "new"
end
local function original(command)
    if command == "replace" then
        module.consume{handler=newer,max_inflight=2}
        return true
    end
    assert(command == "job")
    old_count = old_count + 1
    return "old"
end
return {init=function() module.consume{handler=original,max_inflight=2} end,
dispatch=function() error("pull work reached ordinary dispatch") end}
''',
                "single/main.lua": r'''
local module = require "ws.module"
return {init=function()
    module.consume{handler=function(command) assert(command == "job"); return "singleton-consumer" end}
end,dispatch=function() error("singleton pull work reached ordinary dispatch") end}
''',
                "client/main.lua": r'''
local module = require "ws.module"
return {init=function()
    assert(module.send("pool", "lua", "job"))
    assert(module.call("pool#1", "lua", "replace"))
    local old, new = module.call("pool#1", "lua", "counts")
    assert(old == 1 and new == 0, tostring(old) .. ":" .. tostring(new))
    assert(module.call("pool", "lua", "job") == "new")
    old, new = module.call("pool#1", "lua", "counts")
    assert(old == 1 and new == 1)
    assert(module.call("single", "lua", "job") == "singleton-consumer")
    print("PULL_HANDLER_GENERATION_OK")
end}
''',
            },
            [
                module_definition("pool", mode="multiple", extra='routing={mode="pull"}'),
                module_definition("single", extra='routing={mode="pull"}'),
                module_definition("client"),
            ],
            '{name="pool",id=1},{name="single"},{name="client"}',
        )
        self.assert_success(result, "PULL_HANDLER_GENERATION_OK")

    def test_publisher_auto_restart_keeps_data_and_replaces_incarnation(self) -> None:
        result = self.run_fixture(
            {
                "config/main.lua": r'''
local module = require "ws.module"
local shared = require "ws.shared"
local writer
return {init=function()
    writer = shared.writer("global_config")
    if writer:version() == 0 then writer:publish({value=41},0) end
end, dispatch=function(command)
    if command == "crash" then module.fail("EXPECTED_RECOVERABLE_FAILURE") end
    if command == "publish" then return writer:publish({value=42},writer:version()) end
    return writer:version()
end}
''',
                "client/main.lua": r'''
local module = require "ws.module"
local shared = require "ws.shared"
return {init=function()
    local handle = shared.open("global_config")
    local original <close> = handle:snapshot()
    local before = module.status("config").incarnation
    local ok, err = pcall(module.call, "config", "lua", "crash")
    assert(not ok, tostring(err))
    assert(handle:get("value") == 41)
    for _=1,100 do
        local status = module.status("config")
        if status.state == "READY" and status.incarnation ~= before then break end
        module.sleep(1)
    end
    local after = module.status("config")
    assert(after.state == "READY" and after.incarnation ~= before)
    assert(module.call("config", "lua", "version") == 1)
    assert(module.call("config", "lua", "publish") == 2)
    assert(handle:get("value") == 42 and original:get("value") == 41)
    print("PUBLISHER_RESTART_OK")
end}
''',
            },
            [
                module_definition("config", extra="auto_restart=true,restart={min_delay_ms=2,max_delay_ms=4,max_attempts=3}"),
                module_definition("client"),
            ],
            '{name="config"},{name="client"}',
            shared='{global_config={publisher="config",max_bytes=1048576}}',
        )
        self.assert_success(result, "PUBLISHER_RESTART_OK")

    def test_stop_during_restart_backoff_prevents_automatic_resurrection(self) -> None:
        result = self.run_fixture(
            {
                "server/main.lua": r'''
local module = require "ws.module"
return {dispatch=function() module.fail("EXPECTED_STOP_DURING_BACKOFF") end}
''',
                "client/main.lua": r'''
local module = require "ws.module"
return {init=function()
    local before = module.status("server").incarnation
    assert(not pcall(module.call, "server", "lua", "crash"))
    assert(module.stop("server"))
    module.sleep(30)
    local status = module.status("server")
    assert(status.incarnation == before and (status.state == "CLOSED" or status.state == "FAILED"))
    print("STOP_BACKOFF_OK")
end}
''',
            },
            [
                module_definition("server", extra="auto_restart=true,restart={min_delay_ms=20,max_delay_ms=20,max_attempts=3}"),
                module_definition("client"),
            ],
            '{name="server"},{name="client"}',
        )
        self.assert_success(result, "STOP_BACKOFF_OK")

    def test_nonstring_handler_errors_are_errors_and_caught_calls_can_continue(self) -> None:
        result = self.run_fixture(
            {
                "server/main.lua": r'''
return {dispatch=function(command)
    if command == "fail" then error({kind="EXPECTED_TABLE_ERROR"}) end
    return 42
end}
''',
                "client/main.lua": r'''
local module = require "ws.module"
return {init=function()
    for _=1,20 do
        local ok, err = pcall(module.call, "server", "lua", "fail")
        assert(not ok and tostring(err):find("HANDLER_ERROR", 1, true), tostring(err))
        assert(module.call("server", "lua", "healthy") == 42)
    end
    assert(module.status().sessions == 0)
    assert(module.stats().live_calls == 0)
    print("NONSTRING_ERROR_OK")
end}
''',
            },
            [module_definition("server"), module_definition("client")],
            '{name="server"},{name="client"}',
        )
        self.assert_success(result, "NONSTRING_ERROR_OK")

    def test_non_yieldable_c_callback_rejects_rpc_before_enqueue(self) -> None:
        result = self.run_fixture(
            {
                "server/main.lua": r'''
local count = 0
return {dispatch=function(command)
    if command == "increment" then count=count+1; return count end
    assert(command == "count")
    return count
end}
''',
                "client/main.lua": r'''
local module = require "ws.module"
return {init=function()
    local ok = pcall(table.sort, {3,2,1}, function(a,b)
        module.call("server", "lua", "increment")
        return a < b
    end)
    assert(not ok)
    module.sleep(1)
    assert(module.call("server", "lua", "count") == 0)
    assert(module.status().sessions == 0)
    print("NON_YIELDABLE_NO_ENQUEUE_OK")
end}
''',
            },
            [module_definition("server"), module_definition("client")],
            '{name="server"},{name="client"}',
        )
        self.assert_success(result, "NON_YIELDABLE_NO_ENQUEUE_OK")

    def test_entry_export_lookup_errors_are_protected_from_lua_panic(self) -> None:
        result = self.run_fixture(
            {"broken/main.lua": r'''
return setmetatable({}, {__index=function() error("EXPECTED_ENTRY_LOOKUP_FAILURE") end})
'''},
            [module_definition("broken")],
            '{name="broken"}',
        )
        output = result.stdout + result.stderr
        self.assertGreater(result.returncode, 0, output)
        self.assertTrue("EXPECTED_ENTRY_LOOKUP_FAILURE" in output or "INVALID_ENTRY" in output, output)
        self.assertNotIn("PANIC", output)

    def test_managed_coroutines_cannot_be_resumed_or_closed_by_business_tasks(self) -> None:
        result = self.run_fixture(
            {
                "client/main.lua": r'''
local module = require "ws.module"
return {init=function()
    local managed = coroutine.running()
    local finished = false
    module.spawn_child(function()
        local ok, err = pcall(coroutine.resume, managed)
        assert(not ok and tostring(err):find("MANAGED_COROUTINE", 1, true), tostring(err))
        ok, err = pcall(coroutine.close, managed)
        assert(not ok and tostring(err):find("MANAGED_COROUTINE", 1, true), tostring(err))
        local user = coroutine.create(function() coroutine.yield("plain"); return 42 end)
        local resumed, value = coroutine.resume(user)
        assert(resumed and value == "plain")
        resumed, value = coroutine.resume(user)
        assert(resumed and value == 42)
        assert(coroutine.close(user))
        finished = true
    end)
    for _=1,100 do
        if finished then print("MANAGED_COROUTINE_OWNERSHIP_OK"); return end
        module.sleep(1)
    end
    error("child did not finish")
end}
''',
            },
            [module_definition("client")],
            '{name="client"}',
        )
        self.assert_success(result, "MANAGED_COROUTINE_OWNERSHIP_OK")

    def test_spawn_child_preserves_same_vm_references_nil_arguments_and_large_stack(self) -> None:
        result = self.run_fixture(
            {
                "client/main.lua": r'''
local module = require "ws.module"
local shared = require "ws.shared"
return {init=function()
    local writer = shared.writer("global_config")
    writer:publish({value=41}, 0)
    local snapshot <close> = shared.open("global_config"):snapshot()
    local view = snapshot:root()
    local object = {value=1}
    local fn = function(value) return value + 1 end
    local arguments = table.pack(object, object, fn, nil, snapshot, view)
    for index=1,48 do arguments.n=arguments.n+1; arguments[arguments.n]=index end
    arguments.n = arguments.n + 1 -- preserve a final nil as well as the middle nil
    local finished = false
    module.spawn_child(function(...)
        local received = table.pack(...)
        assert(received.n == 55 and received[4] == nil and received[55] == nil)
        assert(rawequal(received[1], object) and rawequal(received[2], object))
        assert(rawequal(received[1], received[2]) and rawequal(received[3], fn))
        assert(rawequal(received[5], snapshot) and rawequal(received[6], view))
        assert(received[5]:get("value") == 41 and received[6].value == 41)
        for index=1,48 do assert(received[index+6] == index) end
        received[1].value = received[3](41)
        received[2].child_mutation = true
        finished = true
    end, table.unpack(arguments, 1, arguments.n))
    for _=1,100 do
        if finished then
            assert(object.value == 42 and object.child_mutation)
            print("CHILD_REFERENCE_ARGUMENTS_OK")
            return
        end
        module.sleep(1)
    end
    error("child task did not finish")
end}
''',
            },
            [module_definition("client")],
            '{name="client"}',
            shared='{global_config={publisher="client",max_bytes=1048576}}',
        )
        self.assert_success(result, "CHILD_REFERENCE_ARGUMENTS_OK")

    def test_error_close_callback_can_spawn_without_losing_other_tasks(self) -> None:
        result = self.run_fixture(
            {
                "client/main.lua": r'''
local module = require "ws.module"
return {init=function()
    local closed, spawned, sibling = false, false, false
    module.spawn_child(function()
        local cleanup <close> = setmetatable({}, {__close=function()
            closed = true
            module.spawn_child(function() spawned = true end)
        end})
        error("EXPECTED_CHILD_CLOSE_ERROR")
    end)
    module.spawn_child(function() sibling = true end)
    for _=1,100 do
        if closed and spawned and sibling then print("CLOSE_TASK_QUEUE_SURVIVED"); return end
        module.sleep(1)
    end
    error("task list lost close-spawned or sibling task")
end}
''',
            },
            [module_definition("client")],
            '{name="client"}',
        )
        output = result.stdout + result.stderr
        self.assertGreater(result.returncode, 0, output)
        self.assertIn("EXPECTED_CHILD_CLOSE_ERROR", output)
        self.assertIn("CLOSE_TASK_QUEUE_SURVIVED", result.stdout)
        self.assertNotIn("PANIC", output)

    def test_pull_group_capacity_covers_claimed_work_until_handler_finishes(self) -> None:
        result = self.run_fixture(
            {
                "gate/main.lua": r'''
local module = require "ws.module"
local released, started, done = false, 0, 0
return {dispatch=function(command)
    if command == "mark_started" then started=started+1; return started end
    if command == "started" then return started end
    if command == "release" then released=true; return true end
    if command == "mark_done" then done=done+1; return done end
    if command == "done" then return done end
    assert(command == "await_release")
    while not released do module.sleep(1) end
    return true
end}
''',
                "pool/main.lua": r'''
local module = require "ws.module"
return {init=function()
    module.consume{max_inflight=1,handler=function(command)
        assert(command == "job")
        module.call("gate", "lua", "mark_started")
        module.call("gate", "lua", "await_release")
        module.call("gate", "lua", "mark_done")
        return true
    end}
end}
''',
                "client/main.lua": r'''
local module = require "ws.module"
return {init=function()
    assert(module.send("pool", "lua", "job"))
    for _=1,100 do
        if module.call("gate", "lua", "started") == 1 then break end
        module.sleep(1)
    end
    assert(module.call("gate", "lua", "started") == 1)
    local accepted, err = module.send("pool", "lua", "job")
    assert(accepted == nil and tostring(err):find("BACKPRESSURE", 1, true), tostring(err))
    assert(module.call("gate", "lua", "release"))
    for _=1,100 do
        accepted, err = module.send("pool", "lua", "job")
        if accepted then break end
        assert(tostring(err):find("BACKPRESSURE", 1, true), tostring(err))
        module.sleep(1)
    end
    assert(accepted)
    for _=1,100 do
        if module.call("gate", "lua", "done") == 2 then print("CLAIMED_GROUP_BUDGET_OK"); return end
        module.sleep(1)
    end
    error("accepted jobs did not finish")
end}
''',
            },
            [
                module_definition("gate"),
                module_definition("pool", mode="multiple", extra='routing={mode="pull"},mq_capacity=1'),
                module_definition("client"),
            ],
            '{name="gate"},{name="pool",id=1},{name="client"}',
        )
        self.assert_success(result, "CLAIMED_GROUP_BUDGET_OK")


    def test_traffic_and_load_strategies_avoid_the_busier_instance(self) -> None:
        for strategy in ("least_traffic", "least_load"):
            with self.subTest(strategy=strategy):
                result = self.run_fixture(
                    {
                        "pool/main.lua": '''
local module = require "ws.module"
return {dispatch=function(command)
    if command == "wait" then module.sleep(1); return end
    if command == "touch" then return end
    assert(command == "who")
    return module.self()
end}
''',
                        "client/main.lua": '''
local module = require "ws.module"
return {init=function()
    -- All four sends are admitted before this task yields. #1 has both
    -- more bytes and more queued work. The last exact send is to #17,
    -- so a round-robin implementation would wrap to #1 instead.
    for _=1,3 do assert(module.send("pool#1", "lua", "wait", string.rep("x", 1024))) end
    assert(module.send("pool#17", "lua", "touch"))
    assert(module.call("pool", "lua", "who") == "pool#17")
    print("ADAPTIVE_ROUTING_OK")
end}
''',
                    },
                    [
                        module_definition("pool", mode="multiple", extra=f'routing={{strategy="{strategy}"}},max_active=1'),
                        module_definition("client"),
                    ],
                    '{name="pool",id=1},{name="pool",id=17},{name="client"}',
                )
                self.assert_success(result, "ADAPTIVE_ROUTING_OK")

    def test_address_nul_and_nonstring_values_cannot_alias_valid_targets(self) -> None:
        result = self.run_fixture(
            {
                "server/main.lua": '''
local calls = 0
return {dispatch=function(command)
    if command == "count" then return calls end
    calls = calls + 1
end}
''',
                "client/main.lua": '''
local module = require "ws.module"
return {init=function()
    local before = module.stats().messages_accepted
    local nul = string.char(0)
    assert(not pcall(module.call, "server" .. nul .. "hidden", "lua", "run"))
    assert(not pcall(module.call, "server", "lua" .. nul .. "hidden", "run"))
    assert(not pcall(module.send, "server" .. nul, "lua", "run"))
    assert(not pcall(module.call, 123, "lua", "run"))
    assert(module.stats().messages_accepted == before)
    assert(module.call("server", "lua", "count") == 0)
    print("ROUTE_NAMES_OK")
end}
''',
            },
            [module_definition("server"), module_definition("client")],
            '{name="server"},{name="client"}',
        )
        self.assert_success(result, "ROUTE_NAMES_OK")


    def test_named_start_routing_reservations_and_restart(self):
        result=self.run_fixture({
            'worker/main.lua': 'local m=require("ws.module");return {dispatch=function() return m.self() end}',
            'other/main.lua': 'return {dispatch=function() return "other" end}',
            'client/main.lua': r'''
local m=require("ws.module")
local function ready(name,old)
 for i=1,1000 do
  local s=assert(m.status(name))
  if s.state=="READY" and not s.restart_pending and (not old or s.incarnation~=old) then return s end
  assert(s.state~="FAILED",s.restart_error);m.sleep(1)
 end
 error("not ready")
end
return {init=function()
 local east=m.start("worker","east")
 local west=m.start("worker","west")
 assert(east=="east" and west=="west")
 ready(east);ready(west)
 assert(m.call(east,"lua","who")==east and m.call(west,"lua","who")==west)
 local list=m.list("worker");assert(#list==2)
 local ok,err=pcall(m.start,"other","east")
 assert(not ok and tostring(err):find("INSTANCE_NAME_CONFLICT",1,true))
 local collision=m.start("worker","worker")
 ready(collision)
 assert(m.call("worker","lua","who")=="worker") -- exact custom name wins
 local old=m.status(east).incarnation
 assert(m.restart(east)==east);ready(east,old)
 assert(m.call(east,"lua","who")==east)
 m.stop(west)
 while m.status(west).state~="CLOSED" do m.sleep(1) end
 ok,err=pcall(m.start,"worker",west)
 assert(not ok and tostring(err):find("INSTANCE_NAME_CONFLICT",1,true))
 ok,err=pcall(m.call,"missing-name","lua","who")
 assert(not ok and tostring(err):find("NO_INSTANCE",1,true))
 print("NAMED_START_OK")
end}
'''},[module_definition('worker',mode='multiple'),module_definition('other',mode='multiple'),module_definition('client')],'{name="client"}')
        self.assert_success(result,'NAMED_START_OK')

    def test_named_start_number_identity_and_global_singleton_collision(self):
        result=self.run_fixture({
            'worker/main.lua': 'local m=require("ws.module");return {dispatch=function() return m.self() end}',
            'solo/main.lua': 'return {dispatch=function() return "solo" end}',
            'client/main.lua': r'''
local m=require("ws.module")
return {init=function()
 assert(m.start("worker","worker#17")=="worker#17")
 for _,id in ipairs({1,17}) do
  local ok,err=pcall(m.spawn,"worker",{id=id})
  assert(not ok and tostring(err):find("INSTANCE_ID_CONFLICT",1,true))
 end
 assert(m.start("worker")=="worker#2")
 assert(m.start("worker","solo")=="solo")
 local ok,err=pcall(m.start,"solo")
 assert(not ok and tostring(err):find("INSTANCE_NAME_CONFLICT",1,true))
 ok,err=pcall(m.start,"solo","renamed")
 assert(not ok and tostring(err):find("SINGLETON_NAME_FIXED",1,true))
 for _,name in ipairs({"bad name","bad#0","bad#-1","bad\n#2",string.rep("x",81)}) do
  ok,err=pcall(m.start,"worker",name)
  assert(not ok and tostring(err):find("INVALID_INSTANCE_NAME",1,true))
 end
 ok,err=pcall(m.start,"not_registered")
 assert(not ok and tostring(err):find("NO_MODULE",1,true))
 print("NAMED_IDENTITY_OK")
end}
'''},[module_definition('worker',mode='multiple'),module_definition('solo'),module_definition('client')],'{name="client"}')
        self.assert_success(result,'NAMED_IDENTITY_OK')

    def test_named_start_cannot_impersonate_builtin_debug_module(self):
        result=self.run_fixture({
            'worker/main.lua': 'return {dispatch=function() return pcall(require,"ws.admin") end}',
            'client/main.lua': r'''
local m=require("ws.module")
return {init=function()
 local name=m.start("worker","ws.telnet_debug")
 while m.status(name).state~="READY" do m.sleep(1) end
 local allowed=m.call(name,"lua","probe");assert(not allowed)
 local ok,err=pcall(m.load,"ws.telnet_debug")
 assert(not ok and (tostring(err):find("INSTANCE_NAME_CONFLICT",1,true) or tostring(err):find("MODULE_NAME_CONFLICT",1,true)))
 assert(m.call(name,"lua","probe")==false)
 print("NAMED_BUILTIN_TRUST_OK")
end}
'''},[module_definition('worker',mode='multiple'),module_definition('client')],'{name="client"}')
        self.assert_success(result,'NAMED_BUILTIN_TRUST_OK')


def main() -> int:
    global BINARY
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--binary", type=Path, default=BINARY)
    arguments = parser.parse_args()
    BINARY = arguments.binary.resolve()
    if not BINARY.is_file():
        parser.error(f"runtime binary does not exist: {BINARY}")
    suite = unittest.defaultTestLoader.loadTestsFromTestCase(RuntimeScenarios)
    result = unittest.TextTestRunner(verbosity=2).run(suite)
    return 0 if result.wasSuccessful() else 1


if __name__ == "__main__":
    raise SystemExit(main())
