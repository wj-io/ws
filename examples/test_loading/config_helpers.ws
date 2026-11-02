-- Trusted configuration code: ordinary host libraries remain available here.
local source = debug.getinfo(1,"S").source:sub(2)
local directory = source:match("^(.*[/])") or "./"
local support = directory .. "support/"
package.path = support .. "?.ws;" .. package.path
local function rejected(fn: (function(): any...), code: string)
    local ok, message = pcall(fn)
    assert(not ok and message is string and message:find(code,1,true),
           "configuration loader did not reject test code")
end
local chunk, message = loadfile(support .. "startup.test.ws")
assert(chunk == nil and message is string and message:find("TEST_SOURCE_FORBIDDEN",1,true))
rejected(function() dofile(support .. "startup.test.ws") end,"TEST_SOURCE_FORBIDDEN")
rejected(function() require "startup.test" end,"TEST_SOURCE_FORBIDDEN")
package.loaded["ws.test"] = {fake=true}
rejected(function() require "ws.test" end,"TEST_MODE_REQUIRED")
package.loaded["ws.test"] = nil
package.preload["ws.test"] = function() error("FORBIDDEN_PRELOAD_EXECUTED") end
rejected(function() require "ws.test" end,"TEST_MODE_REQUIRED")
package.preload["ws.test"] = nil
print("CONFIG_GUARDS_OK")
return dofile(directory .. "runtime.ws")
