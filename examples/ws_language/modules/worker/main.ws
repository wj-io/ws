local module = require("ws.module")
local util = require("util")

local function dispatch(command: string, ...: any): any...
   if command == "identity" then
      return module.self()
   elseif command == "add" then
      local a, b = ...
      assert(a is integer and b is integer)
      return util.first({a + b}), module.self()
   end
   error("unknown command: " .. command)
end

return { dispatch = dispatch }
