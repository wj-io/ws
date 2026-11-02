-- Evaluation only. Run with the internal Lua 5.5.1 tool, not a business VM.
local repo, target = assert(arg[1]), assert(arg[2])
local source_file, output_file, include_path = arg[3], arg[4], arg[5]
package.path = (include_path or "") .. repo .. "/?.lua;" .. repo .. "/?/init.lua;" .. package.path
local tl = require("tl")

local array_mt = {}
local function array(value) return setmetatable(value or {}, array_mt) end
local function quote(value)
   return '"' .. value:gsub('[%z\1-\31\\"]', function(c)
      return string.format('\\u%04x', string.byte(c))
   end) .. '"'
end
local function json(value)
   local kind = type(value)
   if kind == "nil" then return "null" end
   if kind == "string" then return quote(value) end
   if kind == "boolean" or kind == "number" then return tostring(value) end
   assert(kind == "table")
   local parts = {}
   if getmetatable(value) == array_mt then
      for i, item in ipairs(value) do parts[i] = json(item) end
      return "[" .. table.concat(parts, ",") .. "]"
   end
   local keys = {}
   for key in pairs(value) do keys[#keys + 1] = key end
   table.sort(keys)
   for _, key in ipairs(keys) do parts[#parts + 1] = quote(key) .. ":" .. json(value[key]) end
   return "{" .. table.concat(parts, ",") .. "}"
end
local function diagnostics(input)
   local result = array()
   for _, item in ipairs(input or {}) do
      result[#result + 1] = {line=item.y, column=item.x, message=item.msg}
   end
   return result
end

local function compile(code)
   local env, err = tl.new_env({defaults={gen_target=target, gen_compat="off", feat_arity="on"}})
   if not env then return {compiler_error=err} end
   local ok, generated, result = pcall(tl.gen, code, env)
   if not ok then return {compiler_error=tostring(generated)} end
   return {
      syntax_errors=diagnostics(result.syntax_errors), type_errors=diagnostics(result.type_errors),
      warnings=diagnostics(result.warnings), generated=generated or false,
      generated_despite_type_errors=generated ~= nil and #(result.type_errors or {}) > 0,
   }
end

local cases = {
   {"wrong_arg", [[local function add(a: number, b: number): number return a + b end
print(add(1, 'bad'))]]},
   {"wrong_field", [[local record User id: integer end
local u: User = {id = 1}
print(u.missing)]]},
   {"missing_module", [[local dep = require('ws_evaluation_missing_module_74123')
print(dep)]]},
   {"nil_direct_flow", [[local s: string = nil
print(#s)]]},
   {"nil_argument", [[local function size(s: string): integer return #s end
print(size(nil))]]},
   {"missing_record_field", [[local record User id: integer end
local u: User = {}
print(u.id + 1)]]},
   {"missing_map_key", [[local scores: {string: number} = {}
print(scores['nobody'] + 1)]]},
   {"cast_assertion", [[local record User id: integer end
local raw: any = 'not_a_user'
local u = raw as User
print(u.id + 1)]]},
   {"dynamic_require", [[local path: string = 'ws_evaluation_missing_module_74123'
local dep = require(path)
print(dep)]]},
   {"generic", [[local function identity<T>(value: T): T return value end
local answer: integer = identity(42)
print(answer)]]},
   {"nominal_ids", [[local type UserId = integer
local type OrderId = integer
local function query(id: UserId): UserId return id end
local order: OrderId = 12
print(query(order))]]},
   {"total_record", [[local record User id: integer end
local u <total>: User = {}
print(u)]]},
   {"total_record_nil", [[local record User id: integer end
local u <total>: User = {id = nil}
print(u.id + 1)]]},
   {"numeric_for", [[local sum: integer = 0
for i = 1, 3 do sum = sum + i end
print(sum)]]},
   {"mutable_for", [[for i = 1, 3 do
   i = i + 1
end]]},
   {"close", [[local record Resource
   metamethod __close: function(Resource)
end
local h <close>: Resource = setmetatable({}, {__close = function() print('CLOSED') end})
print('BODY')]]},
   {"named_vararg", [[local function count(...args: boolean): integer, boolean
   return args.n, args[1]
end
print(count(true, false))]]},
   {"multiple_returns", [[local function values(): integer, nil, string return 7, nil, 'end' end
local a, b, c = values()
assert(a == 7 and b == nil and c == 'end')
print('MULTI_OK')]]},
   {"coroutine", [[local co = coroutine.create(function(): integer
   coroutine.yield(7)
   return 9
end)
local ok, value = coroutine.resume(co)
assert(ok and value == 7)
local done, final_value = coroutine.resume(co)
assert(done and final_value == 9)
print('CO_OK')]]},
}

local report = {compiler_version=tl.version(), lua_version=_VERSION, target=target,
               detected_lua55_target=(tl.target_from_lua_version("Lua 5.5")) or false}
if source_file then
   local input = assert(io.open(source_file, "rb")); local text = input:read("*a"); input:close()
   report.result = compile(text)
   if output_file and report.result.generated and not report.result.compiler_error and
      #report.result.syntax_errors == 0 and #report.result.type_errors == 0 then
      local file = assert(io.open(output_file, "wb")); file:write(report.result.generated); file:close()
   end
else
   report.cases = array()
   for _, case in ipairs(cases) do
      local result = compile(case[2]); result.name = case[1]; result.source = case[2]
      if result.generated then
         local captured = array()
         local globals = setmetatable({print=function(...)
            local values = {}
            for i=1, select("#", ...) do values[i] = tostring(select(i, ...)) end
            captured[#captured + 1] = table.concat(values, "\t")
         end}, {__index=_G})
         local fn, load_error = load(result.generated, "@" .. case[1] .. ".lua", "t", globals)
         result.load_success = fn ~= nil
         if not fn then result.load_error = load_error end
         if fn and #result.syntax_errors == 0 and #result.type_errors == 0 then
            local run_ok, run_error = pcall(fn)
            result.run_success, result.output = run_ok, captured
            if not run_ok then result.run_error = tostring(run_error):match("^[^\n]+") end
         end
      end
      report.cases[#report.cases + 1] = result
   end
end
print(json(report))
