local module = require("ws.module")
local native = require("example.native")
local text = require("example.text")
local compat = require("example.compat")

return {init = function()
   assert(native == require("example.native"))
   assert(native.add(20, 22) == 42)
   assert(text.greet("WS") == "hello WS (2)")
   assert(compat.label("WS") == "compat:WS")
   assert(native.next_value() == 1)
   -- The other module has a different VM and a fresh library counter.
   assert(module.call("peer", "lua", "next") == 1)
   assert(native.next_value() == 2)
   print("LUALIB_EXAMPLE_OK")
end}
