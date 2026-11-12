local module = require("ws.module")
local net = require("ws.net")
local bytebuf = require("ws.bytebuf")
local log = require("ws.log")
local terminal = require("terminal")
local commands = require("commands")
local admin = require("ws.admin")
local conf = require("ws.conf")
local type T = require("ws.types")
local type P = require("types")

local DEFAULT_PORT: integer = 32323
local options: P.Options
local listener: T.WsTcpListener
local bound_port: integer
local clients: integer
local next_client: integer
local sessions: {integer: P.Session} = {}

local function integer_option(value: any, fallback: integer, minimum: integer, maximum: integer): integer
   if value == nil then return fallback end
   if not (value is integer) or value < minimum or value > maximum then error("invalid telnet integer option") end
   return value as integer
end

local function configured(arguments: table | nil): P.Options
   local args = (arguments or {}) as {string: any}
   local known: {string: boolean} = {host=true, port=true, max_clients=true, idle_timeout_ms=true,
      write_timeout_ms=true, max_line_bytes=true, max_output_bytes=true, token=true}
   for key in pairs(args) do if not known[key] then error("unknown telnet option") end end
   local host_value = args.host
   if host_value == nil then host_value = "127.0.0.1" end
   if not (host_value is string) then error("host must be a numeric IP string") end
   local host = host_value as string
   local token: string | nil = nil
   local token_value = args.token
   if token_value ~= nil then
      if not (token_value is string) then error("invalid telnet authentication token") end
      token = token_value as string
      if #token < 1 or #token > 4096 then error("invalid telnet authentication token") end
   end
   local loopback = host == "::1" or host == "0:0:0:0:0:0:0:1" or host:match("^127%.%d+%.%d+%.%d+$") ~= nil
   if not loopback and (not token or #token < 16) then error("non-loopback telnet requires a token of at least 16 bytes") end
   return {host=host, token=token,
      port=integer_option(args.port, DEFAULT_PORT, 0, 65535),
      max_clients=integer_option(args.max_clients, 4, 1, 64),
      idle_timeout_ms=integer_option(args.idle_timeout_ms, 300000, 1, 3600000),
      write_timeout_ms=integer_option(args.write_timeout_ms, 5000, 1, 60000),
      max_line_bytes=integer_option(args.max_line_bytes, 8192, 1, 65536),
      max_output_bytes=integer_option(args.max_output_bytes, 65536, 1024, 1048576)}
end

---Resolve startup options once: defaults, explicit args, then the shared conf section.
---@param arguments? table Original module arguments; never mutate the saved startup table.
---@return P.Options options Strictly validated effective options before any socket is bound.
local function startup_options(arguments: table | nil): P.Options
   local merged: {string:any} = {host="127.0.0.1",port=DEFAULT_PORT,max_clients=4,
      idle_timeout_ms=300000,write_timeout_ms=5000,max_line_bytes=8192,max_output_bytes=65536}
   local supplied = (arguments or {}) as {string:any}
   for key, value in pairs(supplied) do merged[key]=value end
   -- token has no fake default: a section may add a new string field.
   local loaded, problem = conf.load_section("telnet_debug",merged)
   if not loaded then
      local message = tostring(problem or "CONF_SECTION_LOAD_FAILED")
      if not message:match("^CONF_SECTION_NOT_FOUND") then error(message) end
   end
   return configured(merged)
end

local function active(): boolean
   local state = module.status()
   if state is T.WsModuleStatus then return state.state == "READY" or state.state == "STARTING" end
   return false
end

local function send_raw(stream: T.WsTcpStream, text: string)
   for offset = 1, #text, 4096 do
      local buffer = bytebuf.from(string.sub(text, offset, offset + 4095))
      local ok, written, failure = pcall(function(): integer | nil, string | nil
         local amount, problem = stream:write(buffer, options.write_timeout_ms)
         return amount, problem
      end)
      buffer:close()
      if not ok or written == nil then error(failure or "connection write failed") end
   end
end

local function send_text(stream: T.WsTcpStream, text: string)
   local marker = "\r\n[output truncated]\r\n"
   local encoded, truncated = terminal.encode(text, options.max_output_bytes)
   if truncated then
      local shortened = terminal.encode(text, options.max_output_bytes - #marker)
      encoded = shortened .. marker
   end
   send_raw(stream, encoded)
end

local function serve(session: P.Session)
   send_raw(session.stream,string.char(255,251,1,255,251,3,255,253,3))
   send_text(session.stream, "WS telnet_debug\n" .. (session.authenticated and "use help for commands\n" or "authentication required; use auth TOKEN\n"))
   send_raw(session.stream, "ws> ")
   local parser = terminal.new()
   while active() do
      local data = session.stream:read(4096, options.idle_timeout_ms)
      if not (data is T.WsByteBuf) then return end
      local input = data:to_string()
      data:close()
      parser.history_enabled=session.authenticated
      local events, problem = terminal.feed(parser, input, options.max_line_bytes)
      if problem then send_text(session.stream, problem .. "\n"); return end
      for _, event in ipairs(events) do
         if event.kind == "reply" then send_raw(session.stream, event.value)
         elseif event.kind == "echo" then send_text(session.stream,event.value)
         elseif event.kind == "redraw" then
            send_raw(session.stream,"\r\27[2K" .. (session.multiline_target and "...> " or "ws> "))
            send_text(session.stream,event.value)
         elseif event.kind == "close" then return
         elseif event.kind == "alive" then send_text(session.stream, "WS alive\n")
         elseif event.kind == "abort" then
            commands.clear_multiline(session)
            send_text(session.stream, "aborted\n")
            send_raw(session.stream, "ws> ")
         elseif event.kind == "line" then
            -- Never log command text: authentication and scripts can contain
            -- secrets. Each failed command remains local to this connection.
            local ok: boolean
            local output: string
            local close_session: boolean
            if event.value == "history clear" and session.authenticated and not session.multiline_target then
               parser.history={};parser.history_bytes=0;parser.history_index=1;parser.history_draft=""
               ok=true;output="history cleared\n";close_session=false
            else
               ok,output,close_session=pcall(commands.handle,session,event.value,options)
            end
            if ok then
               send_text(session.stream, output)
               if close_session then return end
            else
               commands.clear_multiline(session)
               send_text(session.stream, "ERROR " .. tostring(output) .. "\n")
            end
            send_raw(session.stream, session.multiline_target and "...> " or "ws> ")
         end
      end
   end
end

local function start_session(stream: T.WsTcpStream)
   next_client = next_client + 1
   local id = next_client
   local session: P.Session = {stream=stream, authenticated=options.token == nil,
      auth_failures=0, multiline_lines={}, multiline_bytes=0}
   clients = clients + 1
   sessions[id] = session
   local spawned = pcall(module.spawn_child, function()
      pcall(serve, session)
      stream:close()
      sessions[id] = nil
      clients = clients - 1
   end)
   if not spawned then
      sessions[id] = nil
      clients = clients - 1
      stream:close()
   end
end

local function accepting()
   while active() do
      local stream, failure = listener:accept(1000)
      if stream is T.WsTcpStream then
         if clients >= options.max_clients then stream:close()
         else start_session(stream) end
      elseif failure ~= "TIMEOUT" then
         -- Stop/fail closes every owner socket and wakes this wait. Never
         -- retry CLOSED, MODULE_STOPPING or another permanent accept failure.
         if active() then error("telnet accept failed") end
         return
      end
   end
end

local function init(arguments: table | nil)
   admin.stats_status() -- Check the host's trusted system-module admission before bind.
   options = startup_options(arguments)
   listener = assert(net.tcp_listen(options.host, options.port)) as T.WsTcpListener
   local address = assert(listener:local_address()) as T.WsNetAddress
   bound_port = address.port
   module.spawn_child(function()
      local ok = pcall(accepting)
      listener:close()
      if not ok and active() then module.fail("telnet listener failed") end
   end)
   log.info("telnet_debug", "message", "telnet_debug listening", "host", address.host, "port", bound_port)
   -- The long-lived accept loop is a child; initialization must finish so the
   -- named module becomes READY and module.load can return to its caller.
end

local function dispatch(command: string): any
   if command ~= "status" then error("unknown telnet command; only RPC status is available") end
   return {host=options.host, port=bound_port, clients=clients, max_clients=options.max_clients,
      auth_required=options.token ~= nil, max_line_bytes=options.max_line_bytes,
      max_output_bytes=options.max_output_bytes}
end

return {init=init, dispatch=dispatch}
