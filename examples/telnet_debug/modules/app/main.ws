local module = require("ws.module")
local log = require("ws.log")
local conf = require("ws.conf")
local type T = require("ws.types")

local record Options
   port: integer
   conf_file: string | nil
end

local configuration: T.WsConfigFile | nil

local function init(options: Options)
   local path = options.conf_file
   if path then configuration = assert(conf.open(path)) as T.WsConfigFile end
   module.load("ws.telnet_debug", {args={
      host="127.0.0.1", port=options.port or 2323,
   }})
   log.info("example", "message", "stats are disabled until stats on")
end

local function dispatch(operation: string): string
   if operation == "ping" then return "pong" end
   if operation == "reload_conf" then
      local current = configuration
      if not (current is T.WsConfigFile) then error("no configuration file was opened") end
      local changed, detail = (current as T.WsConfigFile):reload(true)
      assert(changed ~= nil,tostring(detail))
      return changed and "configuration reloaded; restart telnet to apply" or "configuration unchanged"
   end
   error("unknown command")
end

return {init=init, dispatch=dispatch}
