-- Run with the project's internal tool interpreter, without loading a runtime:
-- build/<platform>/tools/lua tests/test_json.lua [lualib/json/json.lua]
local json = assert(loadfile(arg[1] or "lualib/json/json.lua"))()
local checks = 0
local function equal(actual, expected)
   checks = checks + 1
   assert(actual == expected, string.format("expected %q, got %q", tostring(expected), tostring(actual)))
end
local function raises(prefix, fn)
   checks = checks + 1
   local ok, message = pcall(fn)
   assert(not ok and type(message) == "string" and message:find(prefix, 1, true),
      "expected " .. prefix .. ", got " .. tostring(message))
end
local function invalid(source, prefix)
   raises(prefix or "JSON_SYNTAX", function() json.decode(source) end)
end

equal(json.encode(nil), "null")
equal(json.decode("null"), json.null)
equal(json.decode("false"), false)
equal(json.decode("true"), true)
equal(json.encode(json.null), "null")
equal(json.encode({}), "{}")
equal(json.encode(json.array()), "[]")
equal(json.encode(json.decode("[]")), "[]")
equal(json.encode(json.decode("{}")), "{}")
equal(json.is_array(json.array()), true)
equal(json.is_array(json.decode("[]")), true)
equal(json.is_array(json.decode("{}")), false)
equal(json.is_array(json.decode('{"nested":[]}').nested), true)
equal(json.is_array({}), false)
equal(json.is_array({false, json.null}), false)
equal(json.is_array(nil), false)
equal(json.is_array(false), false)
equal(json.is_array(0), false)
equal(json.is_array("[]"), false)
equal(json.is_array(json.null), false)
equal(json.is_array(function() end), false)
local inferred = {1, 2}
equal(json.encode(inferred), "[1,2]")
equal(json.is_array(inferred), false)
equal(json.encode(json.decode("[false,null,0,\"\"]")), "[false,null,0,\"\"]")
equal(json.encode(json.decode('{"n":null,"f":false}')), '{"f":false,"n":null}')
equal(json.encode({z = 3, a = 1, b = 2}), '{"a":1,"b":2,"z":3}')
local shared = {v = true}
equal(json.encode({a = shared, b = shared}), '{"a":{"v":true},"b":{"v":true}}')
local array = {false, json.null, "tail"}
equal(json.array(array), array)
equal(getmetatable(array), nil)
equal(json.encode(array), '[false,null,"tail"]')
array[2] = nil
equal(json.is_array(array), true)
raises("JSON_SPARSE_ARRAY", function() json.encode(array) end)
raises("JSON_SPARSE_ARRAY", function() json.array({[2] = true}) end)
raises("JSON_TABLE_KEYS", function() json.array({key = true}) end)
raises("JSON_TABLE_KEYS", function() json.encode({[1] = true, key = true}) end)
raises("JSON_TABLE_KEYS", function() json.encode({[false] = true}) end)
raises("JSON_TABLE_KEYS", function() json.encode({[0] = true}) end)
raises("JSON_TYPE", function() json.array(json.null) end)
raises("JSON_TYPE", function() json.array(false) end)
raises("JSON_TYPE", function() json.encode(function() end) end)
raises("JSON_TYPE", function() json.decode({}) end)
raises("JSON_NULL_READONLY", function() json.null.field = true end)

local calls = 0
local function callback() calls = calls + 1; error("metamethod was called") end
local foreign = setmetatable({key = true}, {
   __pairs = callback, __index = callback, __len = callback, __tostring = callback, __eq = callback,
})
raises("JSON_METATABLE", function() json.encode(foreign) end)
raises("JSON_METATABLE", function() json.array(foreign) end)
equal(json.is_array(foreign), false)
local marked_with_metatable = json.array()
setmetatable(marked_with_metatable, {
   __pairs = callback, __index = callback, __len = callback, __tostring = callback, __eq = callback,
})
equal(json.is_array(marked_with_metatable), true)
raises("JSON_METATABLE", function() json.encode(setmetatable({}, {__metatable = false})) end)
equal(calls, 0)
local cyclic = {}; cyclic.self = cyclic
raises("JSON_CYCLE", function() json.encode(cyclic) end)

equal(json.decode([=["\u0000\b\f\n\r\t\/\\\""]=]), "\0\b\f\n\r\t/\\\"")
equal(json.encode("\0\1\8\9\10\12\13\31\"\\"), '"\\u0000\\u0001\\b\\t\\n\\f\\r\\u001f\\\"\\\\"')
equal(json.decode([=["\u4e2d\u6587\ud83d\ude00"]=]), "中文😀")
equal(json.decode('"中文😀"'), "中文😀")
equal(json.encode("中文😀"), '"中文😀"')
equal(json.encode("bad:\255\128:中文"), '"bad:\\u00ff\\u0080:中文"')
equal(json.encode({["\255"] = "\192\175"}), '{"\\u00ff":"\\u00c0\\u00af"}')
equal(json.decode(json.encode("\255")), "ÿ")
raises("JSON_DUPLICATE_KEY", function() json.encode({["\255"] = 1, ["ÿ"] = 2}) end)
equal(json.decode([=["\udbff\udfff"]=]), "\244\143\191\191")
for _, source in ipairs({
   [=["\ud800"]=], [=["\ud800x"]=], [=["\ud800\u0000"]=], [=["\udc00"]=],
   [=["\u123"]=], [=["\u12x4"]=], [=["\x00"]=], '"\0"', '"\n"', '"unterminated',
   '"\\', '"\\u', '"\\ud800\\u',
}) do invalid(source) end
for _, bytes in ipairs({
   "\128", "\191", "\192\175", "\193\191", "\194", "\194\127", "\224\159\191",
   "\225\128", "\237\160\128", "\240\143\191\191", "\240\144\128", "\244\144\128\128", "\245\128\128\128",
}) do invalid('"' .. bytes .. '"', "JSON_UTF8") end

equal(json.decode("9223372036854775807"), math.maxinteger)
equal(json.decode("-9223372036854775808"), math.mininteger)
equal(math.type(json.decode("9007199254740993")), "integer")
equal(json.decode("9007199254740993"), 9007199254740993)
equal(json.encode(math.maxinteger), "9223372036854775807")
equal(json.encode(math.mininteger), "-9223372036854775808")
equal(json.decode("-0"), 0)
equal(json.decode("1.25e+2"), 125)
equal(json.decode("1E-2"), 0.01)
for _, value in ipairs({1.2345678901234567, 1e-300, 1e300, 5e-324, -0.0, 1.7976931348623157e308}) do
   equal(json.decode(json.encode(value)), value)
end
invalid("9223372036854775808", "JSON_NUMBER_RANGE")
invalid("-9223372036854775809", "JSON_NUMBER_RANGE")
invalid("99999999999999999999999999999999999999", "JSON_NUMBER_RANGE")
invalid("1e309", "JSON_NUMBER_RANGE")
for _, value in ipairs({0 / 0, math.huge, -math.huge}) do
   raises("JSON_NUMBER_RANGE", function() json.encode(value) end)
end
for _, source in ipairs({"+1", "01", "-01", "00", "1.", ".1", "-", "1e", "1e+", "1e-", "NaN", "Infinity", "0x10", "1_0"}) do
   invalid(source)
end
for _, source in ipairs({
   "", " ", "\239\187\191null", "null true", "truefalse", "0\0", "\vnull", "[1,]", "[,1]", "[1 2]",
   '{"a":1,}', '{a:1}', '{"a" 1}', '{"a":}', '{"a":1 "b":2}', "{", "[", "true]", "[]x",
}) do invalid(source) end
invalid('{"a":null,"a":false}', "JSON_DUPLICATE_KEY")
invalid('{"a":false,"\\u0061":null}', "JSON_DUPLICATE_KEY")
invalid('{"中文":1,"\\u4e2d\\u6587":2}', "JSON_DUPLICATE_KEY")
equal(json.encode(json.decode(" \t\r\n [ 1 , false , null ] \t\n")), "[1,false,null]")

local nested = true
for _ = 1, 64 do nested = {nested} end
local depth64 = string.rep("[", 64) .. "true" .. string.rep("]", 64)
equal(json.encode(nested), depth64)
equal(json.encode(json.decode(depth64)), depth64)
raises("JSON_DEPTH_LIMIT", function() json.encode({nested}) end)
invalid("[" .. depth64 .. "]", "JSON_DEPTH_LIMIT")

local boundary_string = string.rep("x", 1048574)
equal(#json.encode(boundary_string), 1048576)
equal(#json.decode('"' .. boundary_string .. '"'), 1048574)
raises("JSON_BYTES_LIMIT", function() json.encode(boundary_string .. "x") end)
invalid('"' .. boundary_string .. 'x"', "JSON_BYTES_LIMIT")
raises("JSON_BYTES_LIMIT", function() json.encode(string.rep("\0", 174763)) end)
local escaped = '"' .. string.rep("\\u0000", 174762) .. '"'
equal(#json.decode(escaped), 174762)
local many = json.array()
for index = 1, 49999 do many[index] = false end
local many_text = json.encode(many)
equal(json.encode(json.decode(many_text)), many_text)
many[50000] = false
raises("JSON_NODES_LIMIT", function() json.encode(many) end)
invalid("[" .. string.rep("0,", 49999) .. "0]", "JSON_NODES_LIMIT")
many[50001] = false
raises("JSON_NODES_LIMIT", function() json.array(many) end)
print("JSON_OK " .. checks .. " checks")
