-- 配置仍可使用标准 Lua 加载普通助手，但不能借此执行测试文件。
local source = debug.getinfo(1, "S").source:sub(2)
local directory = source:match("^(.*[/])") or "./"
local support = directory .. "support/"
package.path = support .. "?.lua;" .. package.path

local function rejected(fn, code)
    local ok, message = pcall(fn)
    assert(not ok and type(message) == "string" and message:find(code, 1, true),
           "configuration loader did not reject test code")
end

local chunk, message = loadfile(support .. "startup_test.lua")
assert(chunk == nil and message:find("TEST_SOURCE_FORBIDDEN", 1, true))
rejected(function() dofile(support .. "startup_test.lua") end, "TEST_SOURCE_FORBIDDEN")
rejected(function() require "startup_test" end, "TEST_SOURCE_FORBIDDEN")

-- 即使配置中已有同名缓存或 preload，require 仍必须拒绝。
package.loaded["ws.test"] = {fake=true}
rejected(function() require "ws.test" end, "TEST_MODE_REQUIRED")
package.loaded["ws.test"] = nil
package.preload["ws.test"] = function() error("FORBIDDEN_PRELOAD_EXECUTED") end
rejected(function() require "ws.test" end, "TEST_MODE_REQUIRED")
package.preload["ws.test"] = nil

print("CONFIG_GUARDS_OK")
return dofile(directory .. "runtime.lua")
