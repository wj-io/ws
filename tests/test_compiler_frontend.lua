-- Trusted internal tests install only the WS-owned compiler namespace.
-- Poison legacy compiler imports so an installed upstream package cannot hide
-- an incomplete fork migration, even before the old vendor tree is removed.
table.insert(package.searchers, 1, function(name)
   if name == "tl" or name == "teal" or name:match("^teal%.") then
      error("WS compiler core must not load an upstream compiler namespace: " .. name)
   end
end)
local original_path = package.path
dofile("src/compiler/core_bootstrap.lua").install(os.getenv("WS_COMPILER_CORE_ROOT") or "src/compiler/core")
assert(package.path == original_path, "core bootstrap must not change business module search paths")
local core = require("ws.compiler.core")
assert(core.version() == "1.0.0", "compiler core must expose its own WS version")
local fallback_used = false
local fallback_index = #package.searchers + 1
package.searchers[fallback_index] = function(name)
   if name:match("^ws%.compiler%.core%.") then fallback_used = true; return function() return {} end end
end
for _, name in ipairs({"ws.compiler.core.__missing_fork_probe", "ws.compiler.core...escape"}) do
   local ok = pcall(require, name)
   assert(not ok and not fallback_used, "an incomplete/invalid WS core module must not fall back to another module source")
end
table.remove(package.searchers, fallback_index)
package.preload["ws.compiler.generator"] = function() return dofile("src/compiler/generator.lua") end
package.preload["ws.compiler.directives"] = function() return dofile("src/compiler/directives.lua") end
local frontend = dofile("src/compiler/frontend.lua")
local count = 0
local function run(name, files, entries, expected, sdk, mode, options)
   local result = frontend.compile({files = files, entries = entries or {"main.ws"}, sdk = sdk or {}, mode = mode, options = options})
   if expected == true then
      if not result.ok then
         for _, d in ipairs(result.diagnostics) do io.stderr:write(d.file, ":", d.line, ":", d.column, " ", d.code, " ", d.message, "\n") end
      end
      assert(result.ok, name .. " should pass")
      for path, text in pairs(result.outputs) do
         assert(load(text, "@" .. path, "t", {}), name .. " generated invalid Lua 5.5")
      end
   else
      assert(not result.ok, name .. " should fail")
      assert(next(result.outputs) == nil, name .. " leaked output after failure")
      local found
      for _, d in ipairs(result.diagnostics) do if d.code == expected then found = true end end
      assert(found, name .. " did not produce " .. tostring(expected))
   end
   count = count + 1
   return result
end
local public = 'return { public = true }'
local function project(source, extra)
   local files = {["package.wd"] = public, ["main.ws"] = source}
   for k, v in pairs(extra or {}) do files[k] = v end
   return files
end
local function execute(name, source, extra, sdk, initial_globals)
   local result = run(name, project(source, extra), nil, true, sdk)
   assert(result.default_initialization == "primitive-zero-v1")
   local environment = setmetatable({}, {__index = _G})
   for key, value in pairs(initial_globals or {}) do environment[key] = value end
   environment._G, environment.print = environment, function() end
   local cache = {}
   environment.require = function(name)
      if cache[name] ~= nil then return cache[name] end
      local path = name:gsub("%.", "/") .. ".lua"
      local code = assert(result.outputs[path], "unexpected runtime import: " .. name)
      cache[name] = true
      local value = assert(load(code, "@" .. path, "t", environment))()
      if value ~= nil then cache[name] = value end
      return cache[name]
   end
   assert(load(result.outputs["main.lua"], "@main.lua", "t", environment))()
   return result, environment
end

local basic = run("typed generics and Lua 5.5 output", project([[
local function first<T>(values: {T}): T
   return values[1]
end
print(first({42}))
for i = 1, 2 do
   i = i + 1
   print(i)
end
]]), nil, true)
assert(basic.outputs["main.lua"] and basic.outputs["package.wd"] == public)
assert(basic.source_map_kind == "ws-source-map-v1" and #basic.mappings == 1)

run("type error", project('local n: integer = "bad"\nprint(n)'), nil, "TYPE_ERROR")
run("missing ownership", {["main.ws"] = 'print("x")'}, nil, "UNCLASSIFIED_SOURCE")
run("DEL source paths are rejected before generation", {["package.wd"] = public,
   ["main\127.ws"] = 'print("must not publish")'}, {"main\127.ws"}, "INVALID_SOURCE_PATH")
run("metadata is never executed", {["package.wd"] = 'error("executed metadata")', ["main.ws"] = 'print("x")'}, nil, "INVALID_PACKAGE_DECLARATION")
run("metadata line comments", {["package.wd"] = "-- header\nreturn { -- field\n public = true, }; -- end\n", ["main.ws"] = 'print("x")'}, nil, true)
run("metadata long comments rejected", {["package.wd"] = '--[[ comment ]] return { public = true }', ["main.ws"] = 'print("x")'}, nil, "INVALID_PACKAGE_DECLARATION")
run("macro cannot execute", project('local macro spin!() while true do end end\nspin!()'), nil, "MACRO_FORBIDDEN")
run("macro in dependency cannot execute", project('local x = require("other")\nprint(x)', {["other.ws"]='local macro spin!() while true do end end\nspin!()'}), nil, "MACRO_FORBIDDEN")
run("macro spelling in string harmless", project('print("local macro spin!() while true do end end")'), nil, true)
run("dynamic import", project('local name = "other"\nlocal x = require(name)\nprint(x)'), nil, "DYNAMIC_IMPORT_FORBIDDEN")
run("require alias", project('local importer = require\nlocal x = importer("other")\nprint(x)'), nil, "DYNAMIC_IMPORT_FORBIDDEN")
run("computed import", project('local x = require("other" .. "x")\nprint(x)'), nil, "DYNAMIC_IMPORT_FORBIDDEN")
run("escaped import", project('local x = require("\\111ther")\nprint(x)'), nil, "DYNAMIC_IMPORT_FORBIDDEN")
run("missing dependency", project('local x = require("other")\nprint(x)'), nil, "SOURCE_MISSING")
run("dependency errors gate whole graph", project('local x = require("other")\nprint(x)', {["other.ws"]='local n: integer = "bad"\nreturn n'}), nil, "TYPE_ERROR")
run("native io", project('io.open("/tmp/test", "w")'), nil, true)
run("native string.dump", project('local f = function(): integer return 42 end\nprint(string.dump(f))'), nil, true)
run("native globals table", project('print(_G.io)'), nil, true)
run("native loading and inspection types", project([[
local chunk = load("return 42")
local file_chunk = loadfile("helper.lua")
print(chunk, file_chunk, package.path, package.cpath, debug.getinfo(1), os.getenv("PATH"))
print(dofile("helper.lua"), io.popen, os.execute, os.exit, package.loadlib)
]]), nil, true)
run("test source production", project('print("test")', {["main.test.ws"]='print("test")'}), {"main.test.ws"}, "TEST_SOURCE_FORBIDDEN")
run("test source test mode", project('print("test")', {["main.test.ws"]='print("test")'}), {"main.test.ws"}, true, nil, "test")
run("test API production", project('local t = require("ws.test")\nprint(t)'), nil, "TEST_MODE_REQUIRED", {["ws.test"]="local record T end\nreturn T"})

local private_files = {
   ["client/package.wd"] = 'return { module = "client" }',
   ["server/package.wd"] = 'return { module = "server" }',
   ["client/main.ws"] = 'local x = require("server.helper")\nprint(x)',
   ["server/helper.ws"] = 'return 42',
}
run("cross module import", private_files, {"client/main.ws"}, "IMPORT_NOT_ALLOWED")
private_files["client/main.ws"] = 'local type X = require("server.helper")\nlocal x: X = 1\nprint(x)'
run("cross module type import", private_files, {"client/main.ws"}, "IMPORT_NOT_ALLOWED")

run("scope and global ambiguity", project('local x = require("helper")\nprint(x)', {
   ["client/package.wd"] = 'return { module = "client" }',
   ["client/main.ws"] = 'local x = require("helper")\nprint(x)',
   ["client/helper.ws"] = 'return 1', ["helper.ws"] = 'return 2',
}), {"client/main.ws"}, "AMBIGUOUS_SOURCE_PATH")

run("same import name in independent owners", {
   ["a/package.wd"] = 'return { module = "a" }',
   ["b/package.wd"] = 'return { module = "b" }',
   ["a/main.ws"] = 'local h = require("helper")\nlocal x: integer = h.value\nprint(x)',
   ["b/main.ws"] = 'local h = require("helper")\nlocal x: string = h.value\nprint(x)',
   ["a/helper.ws"] = 'return {value = 42}',
   ["b/helper.ws"] = 'return {value = "ok"}',
}, {"a/main.ws", "b/main.ws"}, true)
run("unloaded entry globals cannot leak", project('print(injected)', {
   ["first.ws"] = 'global injected: integer = 42',
}), {"first.ws", "main.ws"}, "TYPE_ERROR")
run("required global declaration follows actual graph", project('local x = require("globals")\nprint(injected, x)', {
   ["globals.ws"] = 'global injected: integer = 42\nreturn true',
}), nil, true)

run("declaration requires implementation", project('local v = require("other")\nprint(v)', {
   ["other.wd"] = 'local record Other value: integer end\nreturn Other',
}), nil, "DECLARATION_WITHOUT_IMPLEMENTATION")
run("type only declaration", project('local type Other = require("other")\nlocal v: Other = {value = 42}\nprint(v.value)', {
   ["other.wd"] = 'local record Other value: integer end\nreturn Other',
}), nil, true)
run("declaration cannot hide implementation type", project('local v = require("other")\nlocal n: integer = v.value\nprint(n)', {
   ["other.wd"] = 'local record Other value: integer end\nreturn Other',
   ["other.ws"] = 'return {value = "wrong"}',
}), nil, "TYPE_ERROR")
local sdk = {
   ["ws.types"] = 'local record Types\n record Options value: integer end\nend\nreturn Types',
   ["ws.module"] = 'local type Types = require("ws.types")\nlocal record Module\n f: function(Types.Options): integer\nend\nreturn Module',
}
run("SDK declaration dependencies", project('local module = require("ws.module")\nprint(module.f({value = 42}))'), nil, true, sdk)
run("SDK type errors", project('local module = require("ws.module")\nprint(module.f({value = "bad"}))'), nil, "TYPE_ERROR", sdk)
run("SDK types no runtime module", project('local types = require("ws.types")\nprint(types)'), nil, "DECLARATION_WITHOUT_IMPLEMENTATION", sdk)
run("type alias cannot promote SDK type-only module", project('local type Types = require("ws.types")\nprint(Types)'), nil, "TYPE_ONLY_IMPORT_USED_AS_VALUE", sdk)
run("type alias cannot promote project type-only module", project('local type Other = require("other")\nprint(Other)', {
   ["other.wd"] = 'local record Other value: integer end\nreturn Other',
}), nil, "TYPE_ONLY_IMPORT_USED_AS_VALUE")
run("type alias cannot bypass implementation checking", project('local type Other = require("other")\nlocal n: integer = Other.value\nprint(n)', {
   ["other.wd"] = 'local record Other value: integer end\nreturn Other',
   ["other.ws"] = 'return {value = "wrong"}',
}), nil, "TYPE_ONLY_IMPORT_USED_AS_VALUE")
run("syntax error dependency", project('local x = require("other")\nprint(x)', {["other.ws"]='local x: ='}), nil, "SYNTAX_ERROR")

-- A failed compilation and a string.dump lookup must not poison the
-- next independent compiler invocation through the core's shared stdlib tables.
run("repeated compiler isolation", project('print(string.upper("ok"))'), nil, true)
local declaration_check = frontend.compile({
   files = {["package.wd"] = public, ["other.wd"] = 'local record Other value: integer end\nreturn Other'},
   entries = {"other.wd"}, sdk = {}, options = {allow_declaration_entries = true},
})
assert(declaration_check.ok and declaration_check.outputs["other.lua"] == nil, "declaration entries must check without emitting an implementation")
count = count + 1

execute("primitive defaults execute with correct Lua numeric subtypes", [[
local integer_value: integer
local number_value: number
local string_value: string
local boolean_value: boolean
assert(integer_value == 0 and math.type(integer_value) == "integer")
assert(number_value == 0.0 and math.type(number_value) == "float")
assert(string_value == "" and boolean_value == false)
]])
execute("mixed no-RHS declarations preserve positional nil defaults", [[
local record Item value: integer end
local a, b, c, d, e: integer, Item, number, boolean, string
assert(a == 0 and b == nil and c == 0.0 and d == false and e == "")
]])
execute("primitive aliases follow resolved types and lexical scopes", [[
local type Amount = number
local type Count = integer
local type CountAgain = Count
local type Text = string
local type Flag = boolean
local a, b, c, d: Amount, CountAgain, Text, Flag
assert(a == 0.0 and math.type(a) == "float" and b == 0 and c == "" and d == false)
do
   local type Count = string
   local inner: Count
   assert(inner == "")
end
local outer: Count
assert(outer == 0)
]])
execute("complex enum union and generic variables keep nil", [[
local record Item value: integer end
local record Handle is userdata end
local enum Mode "ready" "busy" end
local item: Item
local array: {integer}
local map: {string: integer}
local tuple: {integer, string}
local fn: function(): integer
local handle: Handle
local mode: Mode
local union: integer | nil
local unknown: any
assert(item == nil and array == nil and map == nil and tuple == nil)
assert(fn == nil and handle == nil and mode == nil and union == nil and unknown == nil)
local function missing<T>(_: T): T
   local value: T
   return value
end
assert(missing(42) == nil and missing("text") == nil)
]])
execute("business globals are reset by each executed declaration", [[
global integer_value, number_value, string_value, boolean_value: integer, number, string, boolean
assert(integer_value == 0 and number_value == 0.0 and string_value == "" and boolean_value == false)
global complex_value: {string: integer}
assert(complex_value == nil)
global mixed, complex_mixed: integer, {string: integer}
assert(mixed == 0 and complex_mixed == nil)
integer_value = 99
local function reset()
   global integer_value: integer
end
reset()
assert(integer_value == 0)
]], nil, nil, {integer_value = 99, number_value = 99, string_value = "old", boolean_value = true,
   complex_value = {old = 1}, mixed = 99, complex_mixed = {old = 1}})
execute("explicit nil parameters returns and missing fields are unchanged", [[
local value: integer = nil
assert(value == nil)
local function echo(argument: integer): integer
   return argument
end
assert(echo(nil) == nil)
local function empty(): integer
   return
end
assert(empty() == nil)
local record Item value: integer end
local record_value: Item = {}
local map: {string: integer} = {}
assert(record_value.value == nil and map["missing"] == nil)
]])
execute("any RHS preserves Lua multi-return and missing-tail semantics", [[
local calls = 0
local function pair(): integer, integer
   calls = calls + 1
   return 7, nil
end
local a, b: integer, integer = 9
assert(a == 9 and b == nil)
local c, d: integer, integer = pair()
assert(c == 7 and d == nil and calls == 1)
local e, f: integer, integer = nil, 8
assert(e == nil and f == 8)
global ga, gb: integer, integer = 11
assert(ga == 11 and gb == nil)
]])
execute("const defaults and closable complex nil remain safe", [[
local fixed <const>: integer
assert(fixed == 0)
local record Resource
   metamethod __close: function(Resource)
end
do
   local resource <close>: Resource
   assert(resource == nil)
end
]])
run("default initialization does not allow const reassignment", project('local fixed <const>: integer\nfixed = 1'), nil, "TYPE_ERROR")
for _, primitive in ipairs({"integer", "number", "string", "boolean"}) do
   run("default initialization retains close diagnostics for " .. primitive,
       project('local invalid <close>: ' .. primitive .. '\nprint(invalid)'), nil, "TYPE_ERROR")
end
run("defaults do not infer missing variable annotations", project('local missing\nprint(missing)'), nil, "TYPE_ERROR")
local pure_sdk = {
   ["ws.types"] = [[
global sdk_declaration_only: integer
local record Types
   type Amount = number
end
return Types
]],
}
local declared = execute("declaration files and SDK stay pure while aliases default", [[
local type Types = require("ws.types")
local type Item = require("item")
local amount: Types.Amount
local item: Item
assert(amount == 0.0 and math.type(amount) == "float" and item == nil)
assert(sdk_declaration_only == nil and file_declaration_only == nil)
]], { ["item.wd"] = [[
global file_declaration_only: integer
local record Item value: integer end
return Item
]] }, pure_sdk)
assert(declared.outputs["item.lua"] == nil and not declared.outputs["main.lua"]:find('require("ws.types")', 1, true))
for _, source in ipairs(declared.sources) do
   if source.declaration then assert(source.path:match("%.wd$"), "declaration source must use .wd: " .. source.path) end
end

run("legacy declaration cannot be treated as executable source", project('print("ok")', {
   ["legacy.d.ws"] = 'print("MUST_NOT_COMPILE_AS_IMPLEMENTATION")',
}), nil, "DECLARATION_EXTENSION_RENAMED")
run("legacy declaration entry requires explicit migration", {
   ["package.wd"] = public, ["legacy.d.ws"] = 'local record Legacy value: integer end\nreturn Legacy',
}, {"legacy.d.ws"}, "DECLARATION_EXTENSION_RENAMED")
run("legacy declaration rejected even beside canonical replacement", project('print("ok")', {
   ["legacy.wd"] = 'local record Legacy value: integer end\nreturn Legacy',
   ["legacy.d.ws"] = 'local record Legacy value: integer end\nreturn Legacy',
}), nil, "DECLARATION_EXTENSION_RENAMED")

local test_declaration_files = project('local type Shape = require("shape.test")\nlocal shape: Shape = {value=1}\nprint(shape.value)', {
   ["shape.test.wd"] = 'local record Shape value: integer end\nreturn Shape',
})
run("production forbids transitive test declaration imports", test_declaration_files, nil, "TEST_SOURCE_FORBIDDEN")
test_declaration_files["main.test.ws"] = test_declaration_files["main.ws"]
local test_declaration = run("test profile permits type-only test declarations", test_declaration_files, {"main.test.ws"}, true, nil, "test")
assert(test_declaration.outputs["shape.test.lua"] == nil and test_declaration.outputs["shape.test.wd"] == nil)
for _, mode in ipairs({"production", "test"}) do
   local checked = frontend.compile({files = test_declaration_files, entries = {"shape.test.wd"}, sdk = {},
      mode = mode, options = {allow_declaration_entries = true}})
   if mode == "test" then
      assert(checked.ok, "test declaration entry should check in test mode")
      assert(checked.outputs["shape.test.lua"] == nil)
   else
      assert(not checked.ok and next(checked.outputs) == nil)
      local found
      for _, diagnostic in ipairs(checked.diagnostics) do if diagnostic.code == "TEST_SOURCE_FORBIDDEN" then found = true end end
      assert(found, "production declaration entry must report test source isolation")
   end
   count = count + 1
end

local mapped_source = [[local type Count = integer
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
]]
local mapped = run("mapped emission tracks erased types and generated for bindings", project(mapped_source), nil, true)
local mapping = mapped.mappings[1]
assert(mapping.source_text == mapped_source and mapping.kind == "ws-source-map-v1")
assert(table.concat(mapping.generated_to_source, ",") == "0,2,3,0,5,0,7,8,9,10,11,12,13")
assert(mapping.source_to_generated["4"] == nil and mapping.source_to_generated["6"] == nil)
assert(mapping.source_to_generated["8"][1] == 8)
local compiler_i, source_i = 0, 0
for _, binding in ipairs(mapping.bindings) do
   assert(binding.generated_start_line >= 1 and binding.generated_end_line <= #mapping.generated_to_source)
   if binding.name == "i" then
      if binding.kind == "compiler" then compiler_i = compiler_i + 1 else source_i = source_i + 1 end
      assert(binding.generated_start_line == 7 and binding.generated_end_line == 10)
   end
end
assert(compiler_i == 1 and source_i == 1, "for lowering must identify compiler control and source binding separately")
assert(assert(load(mapped.outputs["main.lua"]))() == 43)

local multiline_source = 'local text = [=[first\nsecond\nthird]=]\nreturn text\n'
local multiline = run("multiline string origins follow actual emitted token lines", project(multiline_source), nil, true)
assert(multiline.mappings[1].generated_to_source[2] == 2 and multiline.mappings[1].generated_to_source[3] == 3)
assert(assert(load(multiline.outputs["main.lua"]))() == "first\nsecond\nthird")

local function config(source, extra)
   local files = {["runtime.ws"] = source}
   for path, text in pairs(extra or {}) do files[path] = text end
   return frontend.compile({files = files, entries = {"runtime.ws"}, sdk = {}, root = "/captured/config",
      options = {profile = "config"}})
end
local config_result = config([[
local helper = require("never_execute_during_compilation")
local ok = pcall(function() require("ws.test") end)
local count: integer = 42
return helper({io=io, os=os, debug=debug, package=package, loadfile=loadfile, value=count, ok=ok})
]])
assert(config_result.ok and config_result.profile == "ws-config-0.1")
assert(#config_result.dependencies == 2 and config_result.dependencies[1].deferred)
assert(config_result.outputs["runtime.lua"] and config_result.mappings[1].source == "runtime.ws")
count = count + 1
assert(not config('local value: integer = "wrong"\nreturn value').ok, "trusted config still checks explicit known type errors")
assert(not config('local macro spin!() while true do end end\nspin!()').ok, "config must reject compile-time macros")
assert(not config('return {}', {["helper.ws"] = 'return {}'}).ok, "config compiles one captured source at a time")
count = count + 3
run("business standard libraries remain available after config checking", project('return io.open("unexpected", "w")'), nil, true)

local driver = dofile("src/compiler/driver.lua")
local binary_source = 'local value = "\255"\nreturn value\n'
local binary_input = {files = {["package.wd"] = public, ["main.ws"] = binary_source}, entries = {"main.ws"},
   sdk = {}, mode = "production", root = "/captured/source"}
local binary_result = frontend.compile(binary_input)
assert(binary_result.ok)
local fake_hash = string.rep("a", 64)
local _, report_json, serialized = driver.finalize({build_id = string.rep("b", 64), language_version = frontend.language_version,
   compiler_core = "ws", core_version = core.version(),
   core_origin = {repository = "https://github.com/teal-language/tl", commit = string.rep("c", 40), version = "0.25.0-alpha+dev"},
   teal_base = "0.25.0-alpha+dev", upstream_commit = string.rep("c", 40)},
   binary_input, binary_result, function() return fake_hash end)
assert(report_json:find('"compiler_core":"ws"', 1, true) and serialized:find('"compiler_core":"ws"', 1, true))
assert(report_json:find('"core_version":"' .. core.version() .. '"', 1, true))
assert(report_json:find('"core_origin":', 1, true), "fork provenance is separate from the current compiler identity")
local sidecar = assert(binary_result.outputs["main.lua.wsmap"])
local magic, hash, header, cursor = sidecar:match("^([^\n]+)\n([^\n]+)\n([^\n]+)\n()")
assert(magic == "WSMP1" and hash == fake_hash)
local root_bytes, path_bytes, source_bytes, lines, bindings = header:match("^(%d+) (%d+) (%d+) (%d+) (%d+)$")
root_bytes, path_bytes, source_bytes, lines, bindings = tonumber(root_bytes), tonumber(path_bytes), tonumber(source_bytes), tonumber(lines), tonumber(bindings)
assert(sidecar:sub(cursor, cursor + root_bytes - 1) == binary_input.root); cursor = cursor + root_bytes
assert(sidecar:sub(cursor, cursor + path_bytes - 1) == "main.ws"); cursor = cursor + path_bytes
assert(sidecar:sub(cursor, cursor + source_bytes - 1) == binary_source); cursor = cursor + source_bytes
for i = 1, lines do
   local source_line; source_line, cursor = string.unpack("<I4", sidecar, cursor)
   assert(source_line == binary_result.mappings[1].generated_to_source[i])
end
for _ = 1, bindings do
   local length, first, last, kind; length, first, last, kind, cursor = string.unpack("<I4I4I4B", sidecar, cursor)
   assert(length > 0 and first >= 1 and last <= lines and (kind == 0 or kind == 1))
   cursor = cursor + length
end
assert(cursor == #sidecar + 1, "source map must have no trailing bytes")
assert(not serialized:find("source_text", 1, true) and not serialized:find("generated_to_source", 1, true))
assert(serialized:find("main.lua.wsmap", 1, true))
count = count + 1

run("legacy package metadata is never executable input", { ["package.lua"] = public, ["main.ws"] = 'print("no")'}, nil, "PACKAGE_METADATA_RENAMED")
local metadata_check = frontend.compile({files={["package.wd"]=public},entries={"package.wd"},sdk={},options={allow_declaration_entries=true}})
assert(metadata_check.ok and not metadata_check.outputs["package.lua"] and #metadata_check.mappings==0)
assert(not frontend.compile({files={["package.wd"]=public},entries={"package.wd"},sdk={}}).ok)
count=count+1
run("nested metadata is not an importable declaration", project('local type Package = require("a.package")\nprint(Package)', {
   ["a/package.wd"] = public,
}), nil, "PACKAGE_METADATA_NOT_SCRIPT")
run("ordinary files cannot import tests even under test mode", test_declaration_files, {"main.ws"}, "TEST_SOURCE_FORBIDDEN", nil, "test")
run("ordinary files cannot import ws.test under test mode", project('local test = require("ws.test")\nprint(test)'), nil, "TEST_MODE_REQUIRED", {
   ["ws.test"] = 'local record Test end\nreturn Test',
}, "test")
run("canonical test files can import ws.test", {
   ["package.wd"] = public, ["main.test.ws"] = 'local test = require("ws.test")\nprint(test)',
}, {"main.test.ws"}, true, {["ws.test"]='local record Test end\nreturn Test'}, "test")
run("test privilege does not flow through ordinary helpers", {
   ["package.wd"] = public,
   ["main.test.ws"] = 'local helper = require("helper")\nprint(helper)',
   ["helper.ws"] = 'local test = require("other.test")\nreturn test',
   ["other.test.ws"] = 'return 1',
}, {"main.test.ws"}, "TEST_SOURCE_FORBIDDEN", nil, "test")
run("terminal test role cannot silently resolve to a directory", {
   ["package.wd"] = public, ["main.test.ws"] = 'local test = require("helper.test")\nprint(test)',
   ["helper.test.ws"] = 'return 1', ["helper/test.ws"] = 'return 2',
}, {"main.test.ws"}, "AMBIGUOUS_SOURCE_PATH", nil, "test")
local gen_options = {profile = "gen"}
local gen_source = 'local helper = require("helper")\nlocal file = assert(io.open("generated.ws", "w"))\nfile:write(helper)\nfile:close()\nprint(arg[0], os.getenv("HOME"))'
local gen_files = {["package.wd"]=public,["create.gen.ws"]=gen_source,["helper.ws"]='return "return {}\\n"'}
local gen_result = run("strict generator profile permits typed file helpers", gen_files, {"create.gen.ws"}, true, nil, nil, gen_options)
assert(gen_result.profile == "ws-gen-0.1")
run("server cannot enter a generator", gen_files, {"create.gen.ws"}, "GEN_SOURCE_FORBIDDEN")
run("ordinary gen entry is rejected", gen_files, {"helper.ws"}, "GEN_ENTRY_REQUIRED", nil, nil, gen_options)
run("generator profiles cannot import generators", {
   ["package.wd"]=public,["create.gen.ws"]='local other=require("other.gen")\nprint(other)',["other.gen.ws"]='return {}',
}, {"create.gen.ws"}, "GEN_SOURCE_FORBIDDEN", nil, nil, gen_options)
run("generator profiles cannot use test files", {
   ["package.wd"]=public,["create.gen.ws"]='local test=require("helper.test")\nprint(test)',["helper.test.ws"]='return {}',
}, {"create.gen.ws"}, "TEST_SOURCE_FORBIDDEN", nil, nil, gen_options)
for _, operation in ipairs({'os.execute("echo no")','io.popen("echo no")','os.exit(1)','os.setlocale("C")','os.tmpname()'}) do
   run("generator forbidden capability "..operation, {["package.wd"]=public,["create.gen.ws"]=operation},
       {"create.gen.ws"}, "TYPE_ERROR", nil, nil, gen_options)
end
run("generator business native API is forbidden", {["package.wd"]=public,["create.gen.ws"]='local module=require("ws.module")\nprint(module)'},
   {"create.gen.ws"}, "GEN_NATIVE_API_FORBIDDEN", sdk, nil, gen_options)

local directive_scanner = require("ws.compiler.directives")
local lexical_source = [====[-- --ws:gen ignored-line-comment
local text = [==[
--ws:gen ignored-long-string
]==]
--[=[
--ws:gen ignored-long-comment
]=]
local quoted = "escaped \" --ws:gen ignored-quoted"
local continued = 'escaped\
--ws:gen ignored-short-string'
local value = 9 // 2
	--ws:gen echo actual macro spin!() require(dynamic)
--ws:generate not-a-directive
print(value)
]====]
local masked, discovered = directive_scanner.scan(lexical_source, true)
assert(#masked == #lexical_source and #discovered == 1)
assert(discovered[1].line == 12 and discovered[1].command == 'echo actual macro spin!() require(dynamic)')
assert(masked:find('--ws:gen ignored-long-string',1,true) and masked:find('9 // 2',1,true))
assert(masked:find('--ws:generate not-a-directive',1,true) and not masked:find('echo actual',1,true))
count = count + 1
local crlf_source = '  --ws:gen echo one\r\n--ws:gen\n--ws:genX no\n'
local crlf, crlf_directives = directive_scanner.scan(crlf_source, true)
assert(#crlf_directives == 2 and crlf_directives[1].command == 'echo one' and crlf_directives[2].command == '')
assert(crlf_directives[2].line == 2 and #crlf == #crlf_source)
count = count + 1
local directive_source = '--ws:gen never-execute macro spin!() require(dynamic)\nlocal value: integer = 9 // 2\nreturn value\n'
local directive_result = run("real directives are comments before macro and import gates", project(directive_source), nil, true)
assert(directive_result.mappings[1].source_text == directive_source)
assert(assert(load(directive_result.outputs['main.lua']))() == 4)
assert(directive_result.mappings[1].generated_to_source[2] == 2)
local directive_error = run("directives retain following diagnostic locations", project('--ws:gen echo no\nlocal value: integer = "wrong"\nreturn value'), nil, 'TYPE_ERROR')
assert(directive_error.diagnostics[1].line == 2)
run("near directive names remain ordinary WS comments", project('--ws:generate no\nreturn 1'), nil, true)
run("old slash marker is not a WS comment", project('//ws:gen no\nreturn 1'), nil, 'SYNTAX_ERROR')
local directive_config = config('--ws:gen macro bad!() require(dynamic)\nreturn { source_root = "modules" }')
assert(directive_config.ok and directive_config.mappings[1].source_text:find('--ws:gen',1,true))
count = count + 1
run("directives in test profile are not commands", {["package.wd"]=public,["main.test.ws"]='--ws:gen require(dynamic) macro invalid!()\nreturn 1'}, {'main.test.ws'}, true, nil, 'test')
run("directives in gen profile are not commands", {["package.wd"]=public,["main.gen.ws"]='--ws:gen require(dynamic) macro invalid!()\nreturn 1'}, {'main.gen.ws'}, true, nil, nil, gen_options)

local script_options = {profile = "run"}
local script_result = run("standalone run synthesizes only missing root metadata", {
   ["hello.ws"]='local value=require("helper")\nprint(arg[0],value,os.getenv("HOME"))', ["helper.ws"]='return "hello"',
}, {'hello.ws'}, true, nil, nil, script_options)
assert(script_result.profile == "ws-run-0.1" and script_result.outputs['package.wd'] == 'return { public = true }')
run("standalone run allows an explicit gen entry", {["hello.gen.ws"]='print(arg[0])'}, {'hello.gen.ws'}, true, nil, nil, script_options)
run("standalone run still rejects gen imports", {["hello.ws"]='local x=require("other.gen")\nprint(x)',["other.gen.ws"]='return 1'}, {'hello.ws'}, 'GEN_SOURCE_FORBIDDEN', nil, nil, script_options)
run("standalone run preserves nested private boundaries", {["hello.ws"]='local x=require("private.helper")\nprint(x)', ["private/package.wd"]='return {module="private"}', ["private/helper.ws"]='return 1'}, {'hello.ws'}, 'IMPORT_NOT_ALLOWED', nil, nil, script_options)
run("standalone run cannot import native business APIs", {["hello.ws"]='local module=require("ws.module")\nprint(module)'}, {'hello.ws'}, 'RUN_NATIVE_API_FORBIDDEN', sdk, nil, script_options)
run("standalone run cannot execute tests", {["hello.test.ws"]='return 1'}, {'hello.test.ws'}, 'TEST_SOURCE_FORBIDDEN', nil, nil, script_options)
run("standalone run cannot execute declarations", {["hello.wd"]='return {}'}, {'hello.wd'}, 'INVALID_ENTRY', nil, nil, {profile='run',allow_declaration_entries=true})
run("standalone run cannot execute metadata", {["package.wd"]=public}, {'package.wd'}, 'INVALID_ENTRY', nil, nil, {profile='run',allow_declaration_entries=true})
run("standalone run retains strict type checks", {["hello.ws"]='local n:integer="bad"\nprint(n)'}, {'hello.ws'}, 'TYPE_ERROR', nil, nil, script_options)
run("standalone run does not weaken server ownership", {["hello.ws"]='print("no")'}, {'hello.ws'}, 'UNCLASSIFIED_SOURCE')
run("generator cannot disguise project helpers as reserved ws APIs", {
   ["package.wd"]=public,["hello.gen.ws"]='local x=require("ws.foo")\nprint(x)',["ws/foo.ws"]='return 1',
}, {'hello.gen.ws'}, 'GEN_NATIVE_API_FORBIDDEN', nil, nil, gen_options)
run("standalone run cannot disguise project helpers as reserved ws APIs", {
   ["hello.ws"]='local x=require("ws.foo")\nprint(x)',["ws/foo.ws"]='return 1',
}, {'hello.ws'}, 'RUN_NATIVE_API_FORBIDDEN', nil, nil, script_options)
local admin_sdk = {["ws.module"] = 'local record Api\ncall: function(target:string,protocol:string): integer\nend\nreturn Api'}
local function admin(source, expected, name)
   local result = frontend.compile_admin({name=name or "41/7/console.ws",source=source,sdk=admin_sdk})
   if expected == true then
      if not result.ok then for _,d in ipairs(result.diagnostics) do io.stderr:write(d.code,": ",d.message,"\n") end end
      assert(result.ok)
   else
      assert(not result.ok and next(result.outputs)==nil)
      local found=false;for _,d in ipairs(result.diagnostics) do if d.code==expected then found=true end end
      assert(found,tostring(expected))
   end
   count=count+1;return result
end
local admin_text='--ws:gen must never execute\r\ncounter=counter+1\r\nlocal helper=require("private.helper")\r\nreturn helper.read(counter)\r\n'
local admin_result=admin(admin_text,true)
assert(admin_result.profile=="ws-admin-dynamic-0.1")
assert(admin_result.mappings[1].source_text==admin_text)
local admin_environment={counter=6,require=function(name)assert(name=="private.helper");return {read=function(n)return n end} end}
assert(assert(load(admin_result.outputs["41/7/console.lua"],"=ws.admin/41/7","t",admin_environment))()==7)
assert(admin_environment.counter==7)
admin('local n:integer="bad"','TYPE_ERROR')
admin('local api=require("ws.module"); api.call(123,"lua")','TYPE_ERROR')
admin('local api=require("ws.module"); api.call()','TYPE_ERROR')
admin('--#pragma arity off\nlocal api=require("ws.module"); api.call()','ADMIN_ARITY_REQUIRED')
admin('local api=require("ws.module"); api.call("app","lua")',true)
admin('io.open("bad")',true)
admin('os.execute("bad")',true)
admin('load("return 1")',true)
admin('local h=require(name)','DYNAMIC_IMPORT_FORBIDDEN')
admin('macro bad!(): string return "bad" end','MACRO_FORBIDDEN')
admin('return require("helper.test")','TEST_SOURCE_FORBIDDEN')
admin('return require("helper_test")','TEST_SOURCE_FORBIDDEN')
admin('return require("helper.gen")','GEN_SOURCE_FORBIDDEN')
admin('return require("package")','PACKAGE_METADATA_NOT_SCRIPT')
admin('return require("ws.test")','TEST_MODE_REQUIRED')
admin('return 1','ADMIN_SOURCE_INVALID','bad.test.ws')
admin('return 1','ADMIN_SOURCE_INVALID','bad.gen.ws')
admin('return 1','ADMIN_SOURCE_INVALID','bad.d.ws')
admin(string.rep(' ',65537),'ADMIN_SOURCE_INVALID')
run("admin dynamic mode is not a project CLI profile",project('counter=counter+1'),nil,'INVALID_COMPILER_PROFILE',nil,nil,{profile='admin'})
print("compiler frontend: " .. count .. " cases passed")
