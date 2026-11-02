local module = require("ws.module")
local log = require("ws.log")
local util = require("util")

local function init()
   local doubled, label: integer, string = util.pair(21)
   assert(doubled == 42 and label == "typed")
   assert(util.first({21, 42}) == 21)
   assert(util.close_demo())

   -- Existing RPC is a dynamic data boundary; the compiler checks the SDK
   -- signature but does not infer the remote dispatch protocol from strings.
   local first = module.call("worker", "lua", "identity")
   local second = module.call("worker", "lua", "identity")
   assert(first is string and second is string)
   assert(first ~= second)
   assert(first == "worker#1" or first == "worker#17")
   assert(second == "worker#1" or second == "worker#17")
   local sum, instance = module.call("worker#17", "lua", "add", 20, 22)
   assert(sum is integer and instance is string)
   assert(sum == 42 and instance == "worker#17")
   log.info("", "module", module.self(), "sum", sum)
   print("WS_LANGUAGE_RPC_OK", first, second, instance, sum)
end

return { init = init }
