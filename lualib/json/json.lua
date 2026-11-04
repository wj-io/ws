-- Original WS JSON implementation. It is embedded Lua compatibility source,
-- with bounded input/output and no application metamethod dispatch.
local type, error, next = type, error, next
local rawget, rawequal = rawget, rawequal
local getmetatable, setmetatable = getmetatable, setmetatable
local byte, sub, char, format, gsub = string.byte, string.sub, string.char, string.format, string.gsub
local concat, sort = table.concat, table.sort
local tonumber, tostring = tonumber, tostring
local math_type, huge = math.type, math.huge

local MAX_BYTES, MAX_DEPTH, MAX_NODES = 1048576, 64, 50000
local arrays = setmetatable({}, {__mode = "k"})
local null = setmetatable({}, {
   __newindex = function() error("JSON_NULL_READONLY: json.null cannot be modified", 2) end,
   __metatable = "json.null",
})
local M = {null = null}

local function fail(code, detail)
   error(code .. ": " .. detail, 0)
end

-- Keep the number of temporary fragments bounded, including escape-heavy
-- strings. The byte check happens before substring allocation or concat.
local function builder(limit)
   local parts, blocks, count, total = {}, {}, 0, 0
   local function append(value, first, last)
      local length = first and (last - first + 1) or #value
      if length <= 0 then return end
      if length > limit - total then
         fail("JSON_BYTES_LIMIT", "maximum 1048576 bytes exceeded")
      end
      total = total + length
      count = count + 1
      parts[count] = first and sub(value, first, last) or value
      if count == 1024 then
         blocks[#blocks + 1] = concat(parts)
         parts, count = {}, 0
      end
   end
   local function finish()
      if count > 0 then blocks[#blocks + 1] = concat(parts) end
      return concat(blocks)
   end
   return append, finish
end

-- Return the byte width of one Unicode scalar, or nil for an invalid byte.
local function utf8_width(source, index)
   local a, b, c, d = byte(source, index, index + 3)
   if not a then return nil end
   if a < 128 then return 1 end
   if not b or b < 128 or b > 191 then return nil end
   if a >= 194 and a <= 223 then return 2 end
   if not c or c < 128 or c > 191 then return nil end
   if a == 224 and b >= 160 then return 3 end
   if a >= 225 and a <= 236 then return 3 end
   if a == 237 and b <= 159 then return 3 end
   if a >= 238 and a <= 239 then return 3 end
   if not d or d < 128 or d > 191 then return nil end
   if a == 240 and b >= 144 then return 4 end
   if a >= 241 and a <= 243 then return 4 end
   if a == 244 and b <= 143 then return 4 end
   return nil
end

local escapes = {
   [8] = "\\b", [9] = "\\t", [10] = "\\n", [12] = "\\f", [13] = "\\r",
   [34] = '\\"', [92] = "\\\\",
}

local function encode_string(value, append)
   if #value > MAX_BYTES - 2 then
      fail("JSON_BYTES_LIMIT", "maximum 1048576 bytes exceeded")
   end
   append('"')
   local index, start = 1, 1
   while index <= #value do
      local b = byte(value, index)
      local escaped = escapes[b]
      local width = 1
      if b >= 128 then width = utf8_width(value, index) end
      if b < 32 or escaped or not width then
         append(value, start, index - 1)
         append(escaped or format("\\u%04x", b))
         index = index + 1
         start = index
      else
         index = index + width
      end
   end
   append(value, start, #value)
   append('"')
end

-- Invalid input bytes are displayed as U+00XX. Detect keys that would become
-- identical after that replacement so encode cannot emit duplicate JSON keys.
-- Called only after the encoded key passed the output byte budget.
local function key_identity(value)
   local append, finish
   local index, start = 1, 1
   while index <= #value do
      local b, width = byte(value, index), 1
      if b >= 128 then width = utf8_width(value, index) end
      if width then
         index = index + width
      else
         if not append then append, finish = builder(MAX_BYTES) end
         append(value, start, index - 1)
         append(char(192 + (b >> 6), 128 + (b & 63)))
         index = index + 1
         start = index
      end
   end
   if not append then return value end
   append(value, start, #value)
   return finish()
end

-- Inspect raw keys only. Numeric keys must form exactly 1..count; marked
-- arrays stay arrays when empty, while an unmarked empty table is an object.
local function shape(value, array_required)
   if getmetatable(value) ~= nil then
      fail("JSON_METATABLE", "tables with metatables are not JSON values")
   end
   local count, maximum, numeric, textual, keys = 0, 0, false, false, {}
   local key_bytes = 0
   for key in next, value do
      count = count + 1
      if count > MAX_NODES then
         fail("JSON_NODES_LIMIT", "maximum 50000 nodes exceeded")
      end
      if type(key) == "number" and math_type(key) == "integer" and key >= 1 then
         numeric = true
         if key > maximum then maximum = key end
      elseif type(key) == "string" then
         if array_required then fail("JSON_TABLE_KEYS", "array keys must be dense positive indices") end
         key_bytes = key_bytes + #key
         if key_bytes > MAX_BYTES then fail("JSON_BYTES_LIMIT", "maximum 1048576 bytes exceeded") end
         textual = true
         keys[#keys + 1] = key
      else
         fail("JSON_TABLE_KEYS", "keys must be strings or dense positive array indices")
      end
      if numeric and textual then
         fail("JSON_TABLE_KEYS", "mixed array and object keys are not supported")
      end
   end
   if array_required and textual then
      fail("JSON_TABLE_KEYS", "array keys must be dense positive indices")
   end
   if numeric or array_required then
      if maximum ~= count then
         fail("JSON_SPARSE_ARRAY", "array indices must be dense from 1")
      end
      return true, count
   end
   sort(keys)
   return false, keys
end

--- Mark a dense plain table as a JSON array; nil creates a new empty array.
--- Does not yield, copy elements, or install a metatable. Shape is rechecked
--- during encode; use json.null for a null element rather than a Lua nil hole.
---@param values? table Dense 1-based table, with at most 50000 entries; no metatable.
---@return table values The same table, or a new table when omitted; raises on invalid shape.
function M.array(values)
   if values == nil then values = {} end
   if type(values) ~= "table" or rawequal(values, null) then
      fail("JSON_TYPE", "array expects a plain table or nil")
   end
   shape(values, true)
   arrays[values] = true
   return values
end

--- Check only the VM-local array marker installed by array() or decode().
--- Does not yield, iterate keys, inspect metatables, infer shape, or validate
--- later mutations. An unmarked dense table returns false even if encode()
--- would infer an array; a marked table remains true after invalid mutation.
---@param value any Value to inspect; all unmarked/non-table values return false.
---@return boolean marked Whether this library instance has an explicit array marker.
function M.is_array(value)
   return type(value) == "table" and rawget(arrays, value) == true
end

--- Encode JSON without yielding or invoking application metamethods.
--- Limits: 1 MiB output, 64 container levels, 50000 values including containers.
--- nil/json.null encode as null. Valid UTF-8 is retained; each invalid byte is
--- escaped as U+00XX for diagnostic display, not lossless binary transport.
---@param value any JSON-compatible value; finite numbers and plain tables only.
---@return string source Deterministic JSON; raises JSON_* on invalid input or exhausted budget.
function M.encode(value)
   local append, finish = builder(MAX_BYTES)
   local active, nodes = {}, 0
   local write
   write = function(current, depth)
      nodes = nodes + 1
      if nodes > MAX_NODES then fail("JSON_NODES_LIMIT", "maximum 50000 nodes exceeded") end
      local kind = type(current)
      if current == nil or rawequal(current, null) then
         append("null")
      elseif kind == "boolean" then
         append(current and "true" or "false")
      elseif kind == "string" then
         encode_string(current, append)
      elseif kind == "number" then
         if current ~= current or current == huge or current == -huge then
            fail("JSON_NUMBER_RANGE", "non-finite numbers are not supported")
         end
         -- Lua integers keep all 64 bits. A float uses sufficient significant
         -- digits to round-trip, with a JSON decimal separator in every locale.
         append(math_type(current) == "integer" and tostring(current)
            or (gsub(format("%.17g", current), ",", ".")))
      elseif kind == "table" then
         if depth >= MAX_DEPTH then fail("JSON_DEPTH_LIMIT", "maximum 64 container levels exceeded") end
         if active[current] then fail("JSON_CYCLE", "cyclic tables are not supported") end
         local is_array, entries = shape(current, arrays[current])
         active[current] = true
         if is_array then
            append("[")
            for index = 1, entries do
               if index > 1 then append(",") end
               write(rawget(current, index), depth + 1)
            end
            append("]")
         else
            append("{")
            local identities = {}
            for index = 1, #entries do
               if index > 1 then append(",") end
               local key = entries[index]
               encode_string(key, append)
               local identity = key_identity(key)
               if identities[identity] then
                  fail("JSON_DUPLICATE_KEY", "invalid UTF-8 replacement produces duplicate object keys")
               end
               identities[identity] = true
               append(":")
               write(rawget(current, key), depth + 1)
            end
            append("}")
         end
         active[current] = nil
      else
         fail("JSON_TYPE", "unsupported value type " .. kind)
      end
   end
   write(value, 0)
   return finish()
end

local function unicode(codepoint)
   if codepoint < 128 then return char(codepoint) end
   if codepoint < 2048 then
      return char(192 + (codepoint >> 6), 128 + (codepoint & 63))
   end
   if codepoint < 65536 then
      return char(224 + (codepoint >> 12), 128 + ((codepoint >> 6) & 63), 128 + (codepoint & 63))
   end
   return char(240 + (codepoint >> 18), 128 + ((codepoint >> 12) & 63),
      128 + ((codepoint >> 6) & 63), 128 + (codepoint & 63))
end

local decode_escapes = {
   [34] = '"', [47] = "/", [92] = "\\", [98] = "\b", [102] = "\f",
   [110] = "\n", [114] = "\r", [116] = "\t",
}

--- Decode strict JSON without yielding; duplicate keys and invalid UTF-8 fail.
--- Limits: 1 MiB input, 64 container levels, 50000 values including containers.
--- Integer tokens must fit signed 64-bit; decimal/exponent tokens use finite
--- Lua floating point. Decoded arrays retain their shape; null is json.null.
---@param source string Complete UTF-8 JSON text without a BOM or trailing data.
---@return any value Decoded JSON value; raises JSON_* with byte position on invalid input.
function M.decode(source)
   if type(source) ~= "string" then fail("JSON_TYPE", "decode expects a string") end
   local length = #source
   if length > MAX_BYTES then fail("JSON_BYTES_LIMIT", "maximum 1048576 bytes exceeded") end
   local index, nodes = 1, 0
   local function syntax(detail, code)
      fail(code or "JSON_SYNTAX", detail .. " at byte " .. tostring(index))
   end
   local function whitespace()
      while true do
         local b = byte(source, index)
         if b == 32 or b == 9 or b == 10 or b == 13 then index = index + 1 else return end
      end
   end
   local function hex4()
      local number = 0
      for offset = 0, 3 do
         local b = byte(source, index + offset)
         local digit
         if b and b >= 48 and b <= 57 then digit = b - 48
         elseif b and b >= 65 and b <= 70 then digit = b - 55
         elseif b and b >= 97 and b <= 102 then digit = b - 87
         else syntax("expected four hexadecimal digits") end
         number = (number << 4) | digit
      end
      index = index + 4
      return number
   end
   local function read_string()
      index = index + 1
      local append, finish = builder(MAX_BYTES)
      local start = index
      while index <= length do
         local b = byte(source, index)
         if b == 34 then
            append(source, start, index - 1)
            index = index + 1
            return finish()
         elseif b == 92 then
            append(source, start, index - 1)
            index = index + 1
            local escape = byte(source, index)
            local decoded = decode_escapes[escape]
            if decoded then
               append(decoded)
               index = index + 1
            elseif escape == 117 then
               index = index + 1
               local codepoint = hex4()
               if codepoint >= 55296 and codepoint <= 56319 then
                  if byte(source, index) ~= 92 or byte(source, index + 1) ~= 117 then
                     syntax("high surrogate requires a low surrogate")
                  end
                  index = index + 2
                  local low = hex4()
                  if low < 56320 or low > 57343 then syntax("invalid low surrogate") end
                  codepoint = 65536 + ((codepoint - 55296) << 10) + low - 56320
               elseif codepoint >= 56320 and codepoint <= 57343 then
                  syntax("unpaired low surrogate")
               end
               append(unicode(codepoint))
            else
               syntax("invalid string escape")
            end
            start = index
         elseif b < 32 then
            syntax("unescaped control byte in string")
         elseif b >= 128 then
            local width = utf8_width(source, index)
            if not width then syntax("invalid UTF-8 in string", "JSON_UTF8") end
            index = index + width
         else
            index = index + 1
         end
      end
      syntax("unterminated string")
   end
   local function is_digit(b) return b and b >= 48 and b <= 57 end
   local function read_number()
      local start, integer = index, true
      if byte(source, index) == 45 then index = index + 1 end
      local b = byte(source, index)
      if b == 48 then
         index = index + 1
         if is_digit(byte(source, index)) then syntax("leading zero in number") end
      elseif b and b >= 49 and b <= 57 then
         repeat index = index + 1 until not is_digit(byte(source, index))
      else
         syntax("expected number digit")
      end
      if byte(source, index) == 46 then
         integer = false
         index = index + 1
         if not is_digit(byte(source, index)) then syntax("expected fraction digit") end
         repeat index = index + 1 until not is_digit(byte(source, index))
      end
      b = byte(source, index)
      if b == 69 or b == 101 then
         integer = false
         index = index + 1
         b = byte(source, index)
         if b == 43 or b == 45 then index = index + 1 end
         if not is_digit(byte(source, index)) then syntax("expected exponent digit") end
         repeat index = index + 1 until not is_digit(byte(source, index))
      end
      local value = tonumber(sub(source, start, index - 1))
      if not value or value ~= value or value == huge or value == -huge then
         syntax("number is outside the finite Lua number range", "JSON_NUMBER_RANGE")
      end
      if integer and math_type(value) ~= "integer" then
         syntax("integer is outside the signed 64-bit range", "JSON_NUMBER_RANGE")
      end
      return value
   end
   local read_value
   read_value = function(depth)
      nodes = nodes + 1
      if nodes > MAX_NODES then syntax("maximum 50000 nodes exceeded", "JSON_NODES_LIMIT") end
      whitespace()
      local b = byte(source, index)
      if b == 34 then return read_string() end
      if b == 45 or is_digit(b) then return read_number() end
      if b == 123 or b == 91 then
         if depth >= MAX_DEPTH then syntax("maximum 64 container levels exceeded", "JSON_DEPTH_LIMIT") end
         local object, value = b == 123, {}
         if not object then arrays[value] = true end
         index = index + 1
         whitespace()
         local closing = object and 125 or 93
         if byte(source, index) == closing then index = index + 1; return value end
         local count = 0
         while true do
            if object then
               if byte(source, index) ~= 34 then syntax("expected object key string") end
               local key = read_string()
               if rawget(value, key) ~= nil then syntax("duplicate object key", "JSON_DUPLICATE_KEY") end
               whitespace()
               if byte(source, index) ~= 58 then syntax("expected colon after object key") end
               index = index + 1
               value[key] = read_value(depth + 1)
            else
               count = count + 1
               value[count] = read_value(depth + 1)
            end
            whitespace()
            local separator = byte(source, index)
            index = index + 1
            if separator == closing then return value end
            if separator ~= 44 then syntax("expected comma or container end") end
            whitespace()
         end
      end
      if sub(source, index, index + 3) == "true" then index = index + 4; return true end
      if sub(source, index, index + 4) == "false" then index = index + 5; return false end
      if sub(source, index, index + 3) == "null" then index = index + 4; return null end
      syntax("expected JSON value")
   end
   local value = read_value(0)
   whitespace()
   if index <= length then syntax("trailing input") end
   return value
end

return M
