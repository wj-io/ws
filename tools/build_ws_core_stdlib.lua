-- WS compiler core standard-library data generator.
-- Derived from the initial fork precompiler.lua; see src/compiler/core/ORIGIN.json.
--[[
Copyright 2019 Hisham Muhammad

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
]]
local root = os.getenv("WS_COMPILER_CORE_ROOT") or "src/compiler/core"
local check, output = false, nil
local index = 1
while arg[index] do
   local value = arg[index]
   if value == "--check" then check = true
   elseif value == "--core" or value == "--output" then
      index = index + 1
      assert(arg[index], value .. " requires a path")
      if value == "--core" then root = arg[index] else output = arg[index] end
   elseif value == "--help" then
      print("Usage: lua tools/build_ws_core_stdlib.lua [--check] [--core DIR] [--output FILE]")
      os.exit(0)
   else error("unknown option: " .. value, 0) end
   index = index + 1
end
output = output or (root .. "/precompiled/default_env.lua")
dofile("src/compiler/core_bootstrap.lua").install(root)
package.preload["ws.compiler.core.precompiled.default_env"] = function() return {} end -- Rebuild solely from declarations, even when the old cache is absent or broken.
local environment = require("ws.compiler.core.environment")
environment.set_require_module_fn(require("ws.compiler.core.check.require_file").require_module)
local env, construct_error = environment.construct({gen_target = "5.5", gen_compat = "off"})
assert(env, construct_error)
local types = require("ws.compiler.core.types")
local typeid_ctr, typevar_ctr = types.internal_get_state()

-- SHA-256 associates generated data with its captured declaration bytes. The
-- build's Python verifier checks these digests without needing a Lua tool yet.
local function sha256(source)
   local mask = 0xffffffff
   local constants = {
      0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
      0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
      0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
      0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
      0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
      0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
      0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
      0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2,
   }
   local state = {0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19}
   local function rotate(value, count) return ((value >> count) | (value << (32 - count))) & mask end
   local padded = source .. "\128" .. string.rep("\0", (55 - #source) % 64) .. string.pack(">I8", #source * 8)
   for offset = 1, #padded, 64 do
      local words = {}
      for index = 1, 16 do words[index] = string.unpack(">I4", padded, offset + (index - 1) * 4) end
      for index = 17, 64 do
         local a, b = words[index - 15], words[index - 2]
         local s0, s1 = rotate(a, 7) ~ rotate(a, 18) ~ (a >> 3), rotate(b, 17) ~ rotate(b, 19) ~ (b >> 10)
         words[index] = (words[index - 16] + s0 + words[index - 7] + s1) & mask
      end
      local a,b,c,d,e,f,g,h = table.unpack(state)
      for index = 1, 64 do
         local s1, choose = rotate(e, 6) ~ rotate(e, 11) ~ rotate(e, 25), (e & f) ~ ((~e) & g)
         local first = (h + s1 + choose + constants[index] + words[index]) & mask
         local s0, majority = rotate(a, 2) ~ rotate(a, 13) ~ rotate(a, 22), (a & b) ~ (a & c) ~ (b & c)
         a,b,c,d,e,f,g,h = (first + s0 + majority) & mask,a,b,c,(d + first) & mask,e,f,g
      end
      local values = {a,b,c,d,e,f,g,h}
      for index = 1, 8 do state[index] = (state[index] + values[index]) & mask end
   end
   for index, value in ipairs(state) do state[index] = string.format("%08x", value) end
   return table.concat(state)
end
assert(sha256("") == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855")
assert(sha256("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad")

local put = table.insert
local format = string.format

local SHORT_NAME = 5
local N_LOCAL_STRINGS = 50
local STRING_RC_LIMIT = 3















local keywords = {
   ["and"] = true,
   ["break"] = true,
   ["do"] = true,
   ["else"] = true,
   ["elseif"] = true,
   ["end"] = true,
   ["false"] = true,
   ["for"] = true,
   ["function"] = true,
   ["goto"] = true,
   ["if"] = true,
   ["in"] = true,
   ["local"] = true,
   ["nil"] = true,
   ["not"] = true,
   ["or"] = true,
   ["repeat"] = true,
   ["return"] = true,
   ["then"] = true,
   ["true"] = true,
   ["until"] = true,
   ["while"] = true,
}

local function default_sort(a, b)
   local ta = type(a)
   local tb = type(b)
   if ta == "number" and tb == "number" then
      return tonumber(a) < tonumber(b)
   elseif ta == "number" then
      return true
   elseif tb == "number" then
      return false
   else
      return tostring(a) < tostring(b)
   end
end

local function sortedpairs(tbl)
   local keys = {}
   for k, _ in pairs(tbl) do
      table.insert(keys, k)
   end
   table.sort(keys, default_sort)
   local i = 1
   return function()
      local key = keys[i]
      i = i + 1
      return key, tbl[key]
   end
end

local persist
do

   local function is_dot(ps, k)
      if ps.dot[k] then
         return true
      end
      if keywords[k] then
         return false
      end
      if not k:match("^[a-zA-Z][a-zA-Z0-9_]*$") then
         return false
      end
      ps.dot[k] = true
      return true
   end


   local function calc_rc(ps, obj)
      if type(obj) == "table" then
         if ps.table_rc[obj] then
            ps.table_rc[obj] = ps.table_rc[obj] + 1
            return
         end
         ps.table_rc[obj] = 1

         for k, v in pairs(obj) do
            if type(k) == "string" then
               calc_rc(ps, k)
            end
            if type(v) == "table" or type(v) == "string" then
               calc_rc(ps, v)
            end
         end
      elseif type(obj) == "string" then
         if ps.string_rc[obj] then
            ps.string_rc[obj] = ps.string_rc[obj] + 1
            return
         end
         ps.string_rc[obj] = 1
      end
   end



   local function should_inline_string(ps, k)
      return #k < SHORT_NAME or ps.string_rc[k] < STRING_RC_LIMIT
   end



   local function load_top_strings(ps)
      local strings = {}
      for k, _ in pairs(ps.string_rc) do
         if not should_inline_string(ps, k) then
            table.insert(strings, k)
         end
      end
      table.sort(strings, function(a, b)
         if ps.string_rc[a] == ps.string_rc[b] then
            return a > b
         end
         return ps.string_rc[a] > ps.string_rc[b]
      end)
      for i = #strings, N_LOCAL_STRINGS + 1, -1 do
         table.remove(strings, i)
      end
      for i, s in ipairs(strings) do
         ps.string_map[s] = i
      end
      ps.string_arr = strings
      ps.string_ctr = #strings
   end



   local function get_string(ps, k)
      if should_inline_string(ps, k) then
         return string.format("%q", k)
      end

      local n = ps.string_map[k]
      if not n then
         n = ps.string_ctr + 1
         ps.string_arr[n] = k
         ps.string_map[k] = n
         ps.string_ctr = n
      end
      if n <= N_LOCAL_STRINGS then
         return "K" .. tostring(n)
      else
         return "K[" .. tostring(n - N_LOCAL_STRINGS) .. "]"
      end
   end

   local recurse


   local function put_k_v(ps, out, k, v, do_dot)
      local val
      if type(v) == "table" then
         val = recurse(ps, v)
      elseif type(v) == "string" then
         val = get_string(ps, v)
      else
         val = tostring(v)
      end
      if type(k) == "string" and #k < SHORT_NAME and is_dot(ps, k) then
         if do_dot then
            put(out, ".")
         end
         put(out, k)
      else
         put(out, "[")
         if type(k) == "string" then
            put(out, get_string(ps, k))
         else
            put(out, tostring(k))
         end
         put(out, "]")
      end
      put(out, "=")
      put(out, val)
   end

   local function print_table_to(out, tbl, ps, do_subtables)
      put(out, "{")
      local any_subtable = false
      for k, v in sortedpairs(tbl) do
         if (type(v) == "table") and (not do_subtables) then
            any_subtable = true
         else
            put_k_v(ps, out, k, v, false)
            put(out, ",")
         end
      end
      put(out, "}")
      return any_subtable
   end

   recurse = function(ps, tbl)
      if ps.table_map[tbl] then
         return "T" .. tostring(ps.table_map[tbl])
      end

      if ps.table_rc[tbl] == 1 then
         local imm = {}
         print_table_to(imm, tbl, ps, true)
         return table.concat(imm)
      end

      ps.table_ctr = ps.table_ctr + 1
      local n = ps.table_ctr
      local name = "T" .. tostring(n)
      ps.table_map[tbl] = n

      local inits = {}
      local any_subtable = false
      put(inits, "local ")
      put(inits, name)
      put(inits, " = ")
      any_subtable = print_table_to(inits, tbl, ps, false)
      put(inits, "\n")
      ps.table_inits[n] = inits

      if any_subtable then
         local subtables = {}
         for k, v in sortedpairs(tbl) do
            if type(v) == "table" then
               put(subtables, name)
               put_k_v(ps, subtables, k, v, true)
               put(subtables, "\n")
            end
         end
         ps.table_subtables[n] = subtables
      end

      return name
   end

   local function flush_vars_vals(out, vars, vals, top)
      if #vals == 0 then
         return
      end
      if top then
         put(out, "local ")
         put(out, table.concat(vars, ","))
         put(out, "=")
         put(out, table.concat(vals, ","))
         put(out, "\n")
      else
         put(out, "local K={")
         put(out, table.concat(vals, ","))
         put(out, "}\n")
      end
   end

   persist = function(tbl)
      local ps = {
         table_ctr = 0,
         table_map = {},
         table_inits = {},
         table_subtables = {},
         table_rc = {},
         dot = {},
         string_ctr = 0,
         string_map = {},
         string_arr = {},
         string_rc = {},
      }
      calc_rc(ps, tbl)
      load_top_strings(ps)

      local t = recurse(ps, tbl)

      local out = {}
      local vars, vals = {}, {}
      local top = true
      for i, k in ipairs(ps.string_arr) do
         if top and i > N_LOCAL_STRINGS then
            flush_vars_vals(out, vars, vals, top)
            vars, vals = {}, {}
            top = false
         end
         table.insert(vals, format("%q", k))
         if top then
            table.insert(vars, "K" .. tostring(i))
            if i % 10 == 0 then
               flush_vars_vals(out, vars, vals, top)
               vars, vals = {}, {}
            end
         end
      end
      flush_vars_vals(out, vars, vals, top)

      for _, cs in ipairs(ps.table_inits) do
         for _, c in ipairs(cs) do
            table.insert(out, c)
         end
      end
      table.insert(out, "local T0 = ")
      table.insert(out, t)
      table.insert(out, "\n")
      for i = 1, #ps.table_inits do
         local cs = ps.table_subtables[i]
         if cs then
            for _, c in ipairs(cs) do
               table.insert(out, c)
            end
         end
      end
      return out
   end
end

local out = persist(env.globals)

put(out, "\nreturn { globals = T0, typeid_ctr = ")
put(out, tostring(typeid_ctr))
put(out, ", typevar_ctr = ")
put(out, tostring(typevar_ctr))
put(out, "}\n")

local generated = "-- Generated by tools/build_ws_core_stdlib.lua from default/*.wd; do not edit by hand.\n" ..
   "-- WS-STDLIB-SOURCES " .. sha256(require("ws.compiler.core.default.prelude")) .. " " .. sha256(require("ws.compiler.core.default.stdlib")) .. "\n" .. table.concat(out)
local current = io.open(output, "rb")
local existing = current and current:read("a") or nil
if current then current:close() end
if check then
   if existing ~= generated then
      io.stderr:write("WS compiler core standard library is stale: ", output, "\n")
      os.exit(1)
   end
   print("WS compiler core standard library is current")
elseif existing == generated then
   print("WS compiler core standard library unchanged")
else
   local temporary = output .. ".tmp-" .. tostring(os.time()) .. "-" .. tostring(math.random(1, 2147483647))
   local file = assert(io.open(temporary, "wb"))
   local ok, message = file:write(generated)
   local closed, close_message = file:close()
   if not ok or not closed then os.remove(temporary); error(message or close_message, 0) end
   local renamed, rename_message = os.rename(temporary, output)
   if not renamed then os.remove(temporary); error(rename_message, 0) end
   print("WS compiler core standard library rebuilt: " .. output)
end
