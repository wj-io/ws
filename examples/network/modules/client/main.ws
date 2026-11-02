local module = require("ws.module")
local net = require("ws.net")
local bytebuf = require("ws.bytebuf")
local type T = require("ws.types")

local function init()
   local tcp_port = module.call("tcp", "lua", "port") as integer
   local tcp = assert(net.tcp_connect("127.0.0.1", tcp_port, 1000)) as T.WsTcpStream
   local message = bytebuf.from("ws")
   assert(tcp:write(message, 1000) == 2)
   message:close()
   assert(tcp:shutdown_write())
   local response = ""
   while #response < 2 do
      local part = assert(tcp:read(2, 1000)) as T.WsByteBuf
      response = response .. part:to_string()
      part:close()
   end
   assert(response == "ws")
   local ended, reason = tcp:read(1, 1000)
   assert(ended == nil and reason == "EOF")
   tcp:close()

   local udp_port = module.call("udp", "lua", "port") as integer
   local udp = assert(net.udp_connect("127.0.0.1", udp_port)) as T.WsUdpSocket
   local empty = bytebuf.from("")
   assert(udp:send(empty, 1000) == 0)
   empty:close()
   local packet, err, peer, truncated = udp:recvfrom(16, 1000)
   assert(packet, err)
   assert(peer and not truncated)
   local address = peer as T.WsNetAddress
   local data = packet as T.WsByteBuf
   assert(address.port == udp_port and data:readable_bytes() == 0)
   data:close()
   udp:close()
   print("NETWORK_EXAMPLE_OK", net.stats().backend)
end

return {init=init}
