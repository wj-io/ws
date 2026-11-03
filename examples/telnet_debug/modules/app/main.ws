local module = require("ws.module")
local log = require("ws.log")

local record Options
   port: integer
end

local function init(options: Options)
   module.load("ws.telnet_debug", {args={
      host="127.0.0.1", port=options.port or 2323,
   }})
   log.info("example", "message", "stats are disabled until stats on")
end

local function dispatch(operation: string): string
   if operation == "ping" then return "pong" end
   error("unknown command")
end

return {init=init, dispatch=dispatch}
