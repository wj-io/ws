local module = require("ws.module")
local net = require("ws.net")
local type T = require("ws.types")
local port: integer

local function init()
   local socket = assert(net.udp_bind("127.0.0.1", 0)) as T.WsUdpSocket
   port = (assert(socket:local_address()) as T.WsNetAddress).port
   module.spawn_child(function()
      local packet, err, peer, truncated = socket:recvfrom(65507, 1000)
      assert(packet, err)
      assert(peer and not truncated)
      local data = packet as T.WsByteBuf
      local address = peer as T.WsNetAddress
      assert(socket:sendto(data, address.host, address.port, 1000) == data:readable_bytes())
      data:close()
      socket:close()
   end)
end

local function dispatch(): integer
   return port
end

return {init=init, dispatch=dispatch}
