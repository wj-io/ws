local module = require("ws.module")
local bytebuf = require("ws.bytebuf")
local counter = require("contracts.client")

local function init()
   -- module.load waits for init, including the C init's managed sleep.
   local native = module.load("c.counter", {args={initial=10, delay_ms=5}})
   local scripted = module.load("ws.counter", {args={initial=30}})
   assert(module.load("c.counter") == native)
   local client = counter.connect(native)
   assert(client.get() == 10)
   assert(client.add(2) == 12)
   assert(client.wait(1) == 12)
   assert(client.forward(scripted, 5) == 35)

   local data = bytebuf.from("native ByteBuf")
   local echoed = client.echo(data)
   data:clear():write("changed")
   data:close()
   assert(echoed:to_string() == "native ByteBuf")
   echoed:close()
   module.stop(native)
   module.stop(scripted)
   print("NATIVE_MODULE_EXAMPLE_OK")
end

return {init=init}
