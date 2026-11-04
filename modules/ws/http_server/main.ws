local module = require("ws.module")
local http = require("ws.http")
local log = require("ws.log")
local type T = require("ws.types")
local type Http = require("ws.http")
local type P = require("types")

local options: P.Options
local server: Http.Server

local function token(value: string): boolean
   return #value > 0 and value:find("[^!#$%%&'*+%.%^_`|~%w%-]") == nil
end
local parser = {token=token}

local function integer_option(value: any, fallback: integer, minimum: integer, maximum: integer): integer
   if value == nil then return fallback end
   if not (value is integer) or value < minimum or value > maximum then error("invalid HTTP integer option") end
   return value as integer
end

local function configured(arguments: table | nil): P.Options
   local args = (arguments or {}) as {string: any}
   local known: {string: boolean} = {host=true, port=true, backlog=true, routes=true, owner=true, max_clients=true,
      max_header_bytes=true, max_headers=true, max_line_bytes=true, max_body_bytes=true,
      max_response_bytes=true, max_trailer_bytes=true, max_trailers=true, max_chunk_metadata_bytes=true,
      idle_timeout_ms=true, header_timeout_ms=true, body_timeout_ms=true, request_timeout_ms=true,
      write_timeout_ms=true, max_requests=true}
   for key in pairs(args) do if not known[key] then error("unknown HTTP option: " .. key) end end
   local host = args.host
   if host == nil then host = "127.0.0.1" end
   if not (host is string) or #host < 1 or #host > 255 then error("HTTP host must be a numeric IP string") end
   local supplied_routes = args.routes
   if supplied_routes ~= nil and not (supplied_routes is table) then error("HTTP routes must be an array") end
   local input = (supplied_routes or {}) as {any}
   if #input > 128 then error("HTTP routes must contain 0..128 entries") end
   for key in pairs(input as {any: any}) do
      if not (key is integer) or key < 1 or key > #input then error("HTTP routes must be a dense array") end
   end
   for index = 1, #input do if input[index] == nil then error("HTTP routes must be a dense array") end end
   local routes: {P.Route} = {}
   for _, item in ipairs(input) do
      if not (item is table) then error("invalid HTTP route") end
      local route = item as {string: any}
      local route_keys: {string: boolean} = {method=true, path=true, prefix=true, target=true, command=true}
      for key in pairs(route) do if not route_keys[key] then error("unknown HTTP route option") end end
      local method = route.method
      if method == nil then method = "*" end
      local path = route.path
      local target = route.target
      local command = route.command
      if command == nil then command = "http_request" end
      local prefix = route.prefix
      if not (method is string) or method ~= "*" and not parser.token(method) then error("invalid HTTP route method") end
      if not (path is string) or #path < 1 or #path > 8192 or path:sub(1, 1) ~= "/" or path:find("[%z\1-\32\127?#]") then error("invalid HTTP route path") end
      if not (target is string) or #target < 1 or #target > 255 then error("invalid HTTP route target") end
      if not (command is string) or #command < 1 or #command > 255 then error("invalid HTTP route command") end
      if prefix ~= nil and not (prefix is boolean) then error("invalid HTTP route prefix") end
      routes[#routes + 1] = {method=method as string, path=path as string, target=target as string,
         command=command as string, prefix=prefix == true}
   end
   local owner: P.Owner | nil = nil
   local owner_value = args.owner
   if owner_value ~= nil then
      if not (owner_value is table) then error("invalid HTTP owner") end
      local supplied = owner_value as {string: any}
      for key in pairs(supplied) do if key ~= "name" and key ~= "incarnation" then error("unknown HTTP owner option") end end
      local name = supplied.name
      local incarnation = supplied.incarnation
      if not (name is string) or #name < 1 or #name > 255 or not (incarnation is integer) or incarnation < 1 then error("invalid HTTP owner identity") end
      owner = {name=name as string, incarnation=incarnation as integer}
   end
   return {host=host as string, port=integer_option(args.port, 8080, 0, 65535),
      backlog=integer_option(args.backlog, 128, 1, 4096), routes=routes, owner=owner,
      max_clients=integer_option(args.max_clients, 32, 1, 64),
      max_header_bytes=integer_option(args.max_header_bytes, 32768, 1024, 65536),
      max_headers=integer_option(args.max_headers, 100, 1, 512),
      max_line_bytes=integer_option(args.max_line_bytes, 8192, 64, 32768),
      max_body_bytes=integer_option(args.max_body_bytes, 1048576, 0, 1048576),
      max_response_bytes=integer_option(args.max_response_bytes, 1048576, 0, 1048576),
      max_trailer_bytes=integer_option(args.max_trailer_bytes, 8192, 0, 32768),
      max_trailers=integer_option(args.max_trailers, 32, 0, 128),
      max_chunk_metadata_bytes=integer_option(args.max_chunk_metadata_bytes, 65536, 1024, 1048576),
      idle_timeout_ms=integer_option(args.idle_timeout_ms, 30000, 1, 3600000),
      header_timeout_ms=integer_option(args.header_timeout_ms, 10000, 1, 3600000),
      body_timeout_ms=integer_option(args.body_timeout_ms, 30000, 1, 3600000),
      request_timeout_ms=integer_option(args.request_timeout_ms, 5000, 1, 3600000),
      write_timeout_ms=integer_option(args.write_timeout_ms, 5000, 1, 60000),
      max_requests=integer_option(args.max_requests, 100, 1, 10000)}
end

local function route(head: Http.Request): P.Route | nil
   local selected: P.Route | nil = nil
   for _, item in ipairs(options.routes) do
      local matches = head.path == item.path or item.prefix and head.path:sub(1, #item.path) == item.path and
         (item.path:sub(-1) == "/" or head.path:sub(#item.path + 1, #item.path + 1) == "/")
      if matches and (item.method == "*" or item.method == head.method) then
         if not (selected is P.Route) then selected = item
         elseif #item.path > #selected.path then selected = item end
      end
   end
   return selected
end


local function owner_alive(): boolean
   local owner = options.owner
   if not (owner is P.Owner) then return true end
   local state = module.status(owner.name)
   if not (state is T.WsModuleStatus) then return false end
   return state.incarnation == owner.incarnation and (state.state == "READY" or state.state == "STARTING")
end

-- A successor must release listeners belonging to the previous owner VM before
-- binding. The periodic watcher remains the fallback when no successor starts.
local function retire_previous_owner()
   local owner = options.owner
   if not (owner is P.Owner) then return end
   if not owner_alive() then error("HTTP_OWNER_STALE") end
   local deadline = module.now_ms() + 1000
   local self = module.self()
   for _, name in ipairs(module.list("ws.http_server")) do
      if name ~= self then
         local before = module.status(name)
         if before is T.WsModuleStatus and before.state == "READY" then
            local remaining = deadline - module.now_ms()
            if remaining <= 0 then error("HTTP_OWNER_HANDOFF_TIMEOUT") end
            local ok, result = pcall(module.call_timeout,math.min(100,remaining),name,"lua","status")
            if not owner_alive() then error("HTTP_OWNER_STALE") end
            local current = module.status(name)
            if not (current is T.WsModuleStatus) or current.incarnation ~= before.incarnation then
               error("HTTP_OWNER_HANDOFF_CHANGED")
            end
            local confirmed = current as T.WsModuleStatus
            -- stop closes sockets synchronously, even while the VM drains.
            if confirmed.state == "READY" then
               if not ok or not (result is table) then error("HTTP_OWNER_HANDOFF_FAILED: " .. tostring(result)) end
               local snapshot = result as {string:any}
               local previous = snapshot.owner
               if previous is P.Owner and previous.name == owner.name and previous.incarnation ~= owner.incarnation then
                  module.stop(name)
               end
            elseif confirmed.state ~= "QUIESCING" and confirmed.state ~= "CLOSED" and confirmed.state ~= "FAILED" then
               error("HTTP_OWNER_HANDOFF_CHANGED")
            end
         end
      end
   end
   if not owner_alive() then error("HTTP_OWNER_STALE") end
end

---Optional MQ adapter over the VM-local HTTP component; routes are immutable.
---@param arguments table|nil Network limits, immutable routes and optional lifecycle owner.
local function init(arguments: table | nil)
   options = configured(arguments)
   retire_previous_owner()
   local network: Http.Options = {host=options.host,port=options.port,backlog=options.backlog,max_clients=options.max_clients,max_header_bytes=options.max_header_bytes,max_headers=options.max_headers,max_line_bytes=options.max_line_bytes,max_body_bytes=options.max_body_bytes,max_response_bytes=options.max_response_bytes,max_trailer_bytes=options.max_trailer_bytes,max_trailers=options.max_trailers,max_chunk_metadata_bytes=options.max_chunk_metadata_bytes,idle_timeout_ms=options.idle_timeout_ms,header_timeout_ms=options.header_timeout_ms,body_timeout_ms=options.body_timeout_ms,write_timeout_ms=options.write_timeout_ms,max_requests=options.max_requests}
   server = http.listen(network, function(request: Http.Request): Http.Response
      local selected = route(request)
      if not (selected is P.Route) then return {status=404,body="no matching route\n"} end
      local ok, result = pcall(module.call_timeout,options.request_timeout_ms,selected.target,"lua",selected.command,request as table)
      if not ok then
         local message = tostring(result)
         local status = message:find("TIMEOUT",1,true) and 504 or message:find("BACKPRESSURE",1,true) and 503 or 502
         return {status=status,body=status == 504 and "handler timed out; operation may still complete\n" or "handler unavailable\n"}
      end
      if not (result is table) then return {status=502,body="invalid handler response\n"} end
      local response = result as {string:any}
      response.close_body = true
      return response as Http.Response
   end)
   if options.owner and not owner_alive() then server:close();error("HTTP_OWNER_STALE") end
   if options.owner then
      module.spawn_child(function()
         while not server:status().closed do
            if not owner_alive() then server:close();module.stop(module.self());return end
            module.sleep(1000)
         end
      end)
   end
   local status = server:status()
   log.info("http_server","message","http_server listening","host",status.host,"port",status.port)
end

---Read adapter status; only real sockets can submit routed HTTP requests.
---@param command string Must be status.
---@return table status Network status, immutable route count and optional lifecycle owner.
local function dispatch(command: string): table
   if command ~= "status" then error("unknown HTTP command; only RPC status is available") end
   local status = server:status() as {string:any}
   status.owner = options.owner
   status.route_count = #options.routes
   return status
end

return {init=init,dispatch=dispatch}
