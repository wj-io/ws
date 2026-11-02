local module = require("ws.module")
local net = require("ws.net")
local bytebuf = require("ws.bytebuf")
local type T = require("ws.types")
local port: integer

local function init()
   local listener = assert(net.tcp_listen("127.0.0.1", 0)) as T.WsTcpListener
   local address = assert(listener:local_address()) as T.WsNetAddress
   port = address.port
   module.spawn_child(function()
      local stream = assert(listener:accept(1000)) as T.WsTcpStream
      listener:close()
      -- TCP has no message boundary. This demo's fixed frame is two bytes;
      -- receive in one-byte chunks and compose without copying the payload.
      local first = assert(stream:read(1, 1000)) as T.WsByteBuf
      local second = assert(stream:read(1, 1000)) as T.WsByteBuf
      local frame = bytebuf.compose({first, second})
      first:close()
      second:close()
      assert(module.send("relay", "lua", "store", frame))
      frame:close()
      -- A fresh readonly wrapper survives the sender wrapper being closed.
      local result = module.call("relay", "lua", "take") as T.WsByteBuf
      assert(result:to_string() == "ws")
      assert(stream:write(result, 1000) == 2)
      result:close()
      stream:close()
   end)
end

local function dispatch(): integer
   return port
end

return {init=init, dispatch=dispatch}
