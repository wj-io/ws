local module = require("ws.module")
local wcp = require("ws.wcp")
local bytebuf = require("ws.bytebuf")
local type T = require("ws.types")

---Exercise two WCP peers in one VM with native ByteBuf messages.
local function init()
   local listener = assert(wcp.listen("127.0.0.1", 0)) as T.WsWcpListener
   local port = (assert(listener:local_address()) as T.WsNetAddress).port
   module.spawn_child(function()
      local peer = assert(listener:accept(2000)) as T.WsWcpSession
      local data, err, link = peer:recv(2000)
      assert(data, err)
      local input = data as T.WsByteBuf
      assert(peer:send(input, link))
      input:close()
      -- listener owns this session and closes it after the echo arrives.
   end)
   local client = assert(wcp.connect("127.0.0.1", port)) as T.WsWcpSession
   local payload = bytebuf.from("hello WCP")
   assert(client:send(payload, 1))
   payload:close()
   local received, err, link = client:recv(2000)
   assert(received, err)
   local reply = received as T.WsByteBuf
   assert(link == 1 and reply:to_string() == "hello WCP")
   reply:close()
   client:close()
   listener:close()
   print("WCP_EXAMPLE_OK")
end

return {init=init}
