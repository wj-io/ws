local module = require("ws.module")
local type T = require("ws.types")
local value: integer

local record Options
   initial: integer
   delay_ms: integer
end

local function init(options: Options)
   value = options.initial or 0
   if options.delay_ms then module.sleep(options.delay_ms) end
end

local function dispatch(command: string, argument: any, amount: integer): any
   if command == "add" then
      assert(argument is integer)
      value = value + argument
      return value
   elseif command == "get" then
      return value
   elseif command == "echo" then
      assert(argument is T.WsByteBuf)
      return argument
   elseif command == "wait" then
      assert(argument is integer)
      local captured = value
      module.sleep(argument)
      return captured
   elseif command == "forward" then
      assert(argument is string)
      return module.call(argument, "lua", "add", amount)
   elseif command == "fail" then
      module.fail("WS counter failure")
   end
   error("unknown counter command")
end

return {init=init, dispatch=dispatch}
