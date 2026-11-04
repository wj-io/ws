local http = require("ws.http")
local json = require("json")
local module = require("ws.module")
local log = require("ws.log")
local type H = require("ws.http")

--- Startup arguments provided by runtime.ws.
---@class Options
---@field port integer TCP listen port, 0..65535; 0 allocates a free port.
local record Options
   port: integer
end

local server: H.Server
local handled: integer

--- Handle a complete HTTP request in this business module's VM.
--- The counter is an ordinary shared upvalue; no MQ call is needed here.
---@param request H.Request Complete bounded request; body is a byte string.
---@return H.Response Complete response; the HTTP layer owns wire framing.
local function handle(request: H.Request): H.Response
   handled = handled + 1
   if request.method == "GET" or request.method == "HEAD" then
      if request.path == "/" then
         return {headers={["content-type"]="text/plain; charset=utf-8"},
            body="WS HTTP example\nGET /status\nGET /wait\nPOST /echo\n"}
      elseif request.path == "/status" then
         return {headers={["content-type"]="application/json; charset=utf-8"},
            body=json.encode({module=module.self(),handled=handled,request_id=request.request_id})}
      elseif request.path == "/wait" then
         module.sleep(50)
         return {headers={["content-type"]="text/plain; charset=utf-8"},body="waited 50 ms\n"}
      end
   elseif request.method == "POST" and request.path == "/echo" then
      return {headers={["content-type"]="application/octet-stream"},body=request.body}
   end
   return {status=404,headers={["content-type"]="text/plain; charset=utf-8"},body="not found\n"}
end

--- Start the HTTP component inside this VM; no extra module is loaded.
---@param options Options Startup settings; port 0 asks the OS for a free port.
local function init(options: Options)
   server = http.listen({host="127.0.0.1",port=options.port or 8080,max_clients=16},handle)
   local status = server:status()
   log.info("example", "message", "http example listening", "module", module.self(),
      "host", status.host, "port", status.port)
end

--- Query or close the component through the existing business module's MQ.
---@param command string ping, http_status or close_http.
---@return any result Pong, an HTTP status snapshot, or whether close changed state.
local function dispatch(command: string): any
   if command == "ping" then return "pong" end
   if command == "http_status" then return server:status() end
   if command == "close_http" then return server:close() end
   error("unknown command")
end

return {init=init,dispatch=dispatch}
