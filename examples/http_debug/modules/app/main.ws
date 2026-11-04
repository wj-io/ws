local module = require("ws.module")
local log = require("ws.log")

--- Startup arguments provided by runtime.ws.
---@class Options
---@field port integer Web Debug port, 0..65535; the global section overrides this argument.
local record Options
   port: integer
end

local pings: integer

--- Load the optional Web Debug module; its section supplies the effective port.
---@param options Options Saved startup arguments; this example passes 0, overridden to 8081.
local function init(options: Options)
   local name = module.load("ws.http_debug",{args={host="127.0.0.1",port=options.port or 8081}})
   log.info("example", "message", "web debug example ready", "debug_module", name,
      "stats", "disabled until explicitly enabled")
end

--- Keep a small business target available for the Web Debug console.
---@param command string ping or count.
---@return any result Pong with a counter, or the current counter value.
local function dispatch(command: string): any
   if command == "ping" then
      pings = pings + 1
      return "pong:" .. tostring(pings)
   end
   if command == "count" then return pings end
   error("unknown command")
end

--- Complete cleanup in the old VM before a replacement starts.
---@param reason string stop or restart; errors/timeouts are logged before forced close.
local function shutdown(reason: string)
   log.info("example", "message", "app shutdown", "reason", reason, "pings", pings)
   module.sleep(10)
end

return {init=init,dispatch=dispatch,shutdown=shutdown}
