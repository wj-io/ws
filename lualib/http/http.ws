local module = require("ws.module")
local net = require("ws.net")
local bytebuf = require("ws.bytebuf")
local log = require("ws.log")
local type T = require("ws.types")
local type Http = require("ws.http")

local record I


   record Options
      host: string
      port: integer
      backlog: integer
      max_clients: integer
      max_header_bytes: integer
      max_headers: integer
      max_line_bytes: integer
      max_body_bytes: integer
      max_response_bytes: integer
      max_trailer_bytes: integer
      max_trailers: integer
      max_chunk_metadata_bytes: integer
      idle_timeout_ms: integer
      header_timeout_ms: integer
      body_timeout_ms: integer
      write_timeout_ms: integer
      max_requests: integer
   end

   record Failure
      status: integer
      message: string
   end

   record Head
      method: string
      target: string
      path: string
      query: string
      version: string
      headers: {string: string}
      header_values: {string: {string}}
      length: integer
      chunked: boolean
      keep_alive: boolean
      expect_continue: boolean
   end


   record Connection
      stream: T.WsTcpStream
      peer: T.WsNetAddress
      pending: string
   end

   record Response
      status: integer
      headers: {string: string}
      body: string | T.WsByteBuf | nil
      length: integer
   end
end


local function token(value: string): boolean
   return #value > 0 and value:find("[^!#$%%&'*+%.%^_`|~%w%-]") == nil
end

local function trim(value: string): string
   return (value:gsub("^[ \t]+", ""):gsub("[ \t]+$", ""))
end

local function failure(status: integer, message: string): I.Failure
   return {status=status, message=message}
end

---Parse a field line; reject obs-fold, whitespace before colon and controls.
---@param line string One line without CRLF.
---@return string|nil name Lower-case name, or nil for malformed syntax.
---@return string|nil value Trimmed field value.
local function field(line: string): string | nil, string | nil
   local name, value = line:match("^([^:]+):(.*)$")
   if not name or not value or not token(name) or value:find("[%z\1-\8\10-\31\127]") then return nil, nil end
   return name:lower(), trim(value)
end

local function ipv4(value: string): boolean
   if not value:match("^%d+%.%d+%.%d+%.%d+$") then return false end
   for part in value:gmatch("[^%.]+") do
      if #part > 3 or #part > 1 and part:sub(1, 1) == "0" or (tonumber(part) or 256) > 255 then return false end
   end
   return true
end

local function ipv6(value: string): boolean
   local left, right = value:match("^(.-)::(.-)$")
   if right and right:find("::", 1, true) then return false end
   local count: integer
   local function components(part: string, final: boolean): boolean
      if part == "" then return true end
      local position: integer
      for item in (part .. ":"):gmatch("([^:]*):") do
         position = position + #item + 1
         if item == "" then return false end
         if item:find(".", 1, true) then
            if not final or position ~= #part + 1 or not ipv4(item) then return false end
            count = count + 2
         else
            if #item > 4 or not item:match("^%x+$") then return false end
            count = count + 1
         end
      end
      return true
   end
   if left and right then return components(left, false) and components(right, true) and count < 8 end
   return components(value, true) and count == 8
end

local function authority(value: string): boolean
   if value == "" or value:find("[^%w%.%-%_:%[%]]") then return false end
   local host: string | nil
   local port: string | nil
   if value:sub(1, 1) == "[" then
      host, port = value:match("^%[([%x:%.]+)%]:(%d+)$")
      if not host then host = value:match("^%[([%x:%.]+)%]$") end
      if not host or not ipv6(host) then return false end
   else
      host, port = value:match("^([%w%.%-%_]+):(%d+)$")
      if not host then host = value:match("^([%w%.%-%_]+)$") end
      if not host then return false end
   end
   if port and (#port > 5 or tonumber(port) == nil or (tonumber(port) or 0) > 65535) then return false end
   return true
end

local function contains(value: string, sought: string): boolean
   for item in (value .. ","):gmatch("([^,]*),") do
      if trim(item):lower() == sought then return true end
   end
   return false
end

---Parse a complete request header block with framing checks before body reads.
---@param lines string[] Request line followed by header lines, without CRLF.
---@param options Options Validated server limits.
---@return Head|nil head Parsed, immutable request metadata.
---@return Failure|nil problem HTTP failure requiring connection closure.
local function head(lines: {string}, options: I.Options): I.Head | nil, I.Failure | nil
   local method, target, version = (lines[1] or ""):match("^([^ ]+) ([^ ]+) (HTTP/%d%.%d)$")
   if not method or not target or not version or not token(method) then return nil, failure(400, "invalid request line") end
   if version ~= "HTTP/1.1" and version ~= "HTTP/1.0" then return nil, failure(505, "HTTP version not supported") end
   if method == "CONNECT" then return nil, failure(501, "CONNECT is not supported") end
   if target:find("[%z\1-\32\127#]") or target:sub(1, 1) ~= "/" and not (target == "*" and method == "OPTIONS") then
      return nil, failure(400, "origin-form request target required")
   end
   local headers: {string: string} = {}
   local values: {string: {string}} = {}
   for index = 2, #lines do
      local name, value = field(lines[index])
      if not name or not value then return nil, failure(400, "invalid header field") end
      if values[name] then
         if name == "host" or name == "content-length" or name == "transfer-encoding" or name == "expect" then
            return nil, failure(400, "repeated framing or routing field")
         end
         table.insert(values[name], value)
         headers[name] = headers[name] .. (name == "cookie" and "; " or ", ") .. value
      else
         values[name] = {value}
         headers[name] = value
      end
   end
   if version == "HTTP/1.1" and not headers.host or headers.host and not authority(headers.host) then
      return nil, failure(400, "one valid Host header required")
   end
   local connection = headers.connection or ""
   if headers.upgrade or contains(connection, "upgrade") then return nil, failure(501, "protocol upgrade is not supported") end
   local transfer = headers["transfer-encoding"]
   local content_length = headers["content-length"]
   if transfer and content_length then return nil, failure(400, "ambiguous request framing") end
   local length: integer = 0
   local chunked: boolean = false
   if transfer then
      if version ~= "HTTP/1.1" then return nil, failure(400, "transfer coding requires HTTP/1.1") end
      if trim(transfer):lower() ~= "chunked" then return nil, failure(501, "unsupported transfer coding") end
      chunked = true
   elseif content_length then
      if not content_length:match("^%d+$") then return nil, failure(400, "invalid Content-Length") end
      -- Compare decimal text before tonumber: never round/overflow lengths.
      local canonical = content_length:gsub("^0+", "")
      if canonical == "" then canonical = "0" end
      local maximum = tostring(options.max_body_bytes)
      if #canonical > #maximum or #canonical == #maximum and canonical > maximum then return nil, failure(413, "request body too large") end
      length = tonumber(canonical) as integer
   end
   local expect = headers.expect
   if expect and (version ~= "HTTP/1.1" or expect:lower() ~= "100-continue") then return nil, failure(417, "expectation not supported") end
   local path, query = target:match("^([^?]*)%?(.*)$")
   return {method=method, target=target, path=path or target, query=query or "", version=version,
      headers=headers, header_values=values, length=length, chunked=chunked,
      keep_alive=not contains(connection, "close") and (version == "HTTP/1.1" or contains(connection, "keep-alive")),
      expect_continue=expect ~= nil and (chunked or length > 0)}, nil
end

---Parse a chunk-size line with bounded hexadecimal arithmetic and extensions.
---@param line string Chunk line without CRLF.
---@param remaining integer Remaining decoded body allowance.
---@return integer|nil length Decoded chunk size.
---@return Failure|nil problem Syntax or size failure.
local function chunk_size(line: string, remaining: integer): integer | nil, I.Failure | nil
   local hex, rest = line:match("^([%x]+)(.*)$")
   if not hex or not rest then return nil, failure(400, "invalid chunk size") end
   local size: integer = 0
   for index = 1, #hex do
      local digit = tonumber(hex:sub(index, index), 16) as integer
      if size > (remaining - digit) // 16 then return nil, failure(413, "request body too large") end
      size = size * 16 + digit
   end
   -- Accept token/quoted-string chunk extensions, including BWS around ';'.
   local offset: integer = 1
   local function space()
      while rest:sub(offset, offset) == " " or rest:sub(offset, offset) == "\t" do offset = offset + 1 end
   end
   local function extension_token(): boolean
      local first = offset
      while offset <= #rest and token(rest:sub(offset, offset)) do offset = offset + 1 end
      return offset > first
   end
   while offset <= #rest do
      space()
      if rest:sub(offset, offset) ~= ";" then return nil, failure(400, "invalid chunk extension") end
      offset = offset + 1
      space()
      if not extension_token() then return nil, failure(400, "invalid chunk extension") end
      space()
      if rest:sub(offset, offset) == "=" then
         offset = offset + 1
         space()
         if rest:sub(offset, offset) == '"' then
            offset = offset + 1
            local closed: boolean = false
            while offset <= #rest do
               local value = string.byte(rest, offset) or 0
               offset = offset + 1
               if value == 34 then closed = true; break
               elseif value == 92 then
                  value = string.byte(rest, offset) or 0
                  offset = offset + 1
                  if value ~= 9 and (value < 32 or value == 127) then return nil, failure(400, "invalid chunk extension") end
               elseif value ~= 9 and (value < 32 or value == 127) then return nil, failure(400, "invalid chunk extension") end
            end
            if not closed then return nil, failure(400, "invalid chunk extension") end
         elseif not extension_token() then return nil, failure(400, "invalid chunk extension") end
      end
   end
   return size, nil
end

local function trailer_allowed(name: string): boolean
   local forbidden: {string: boolean} = {host=true, connection=true, ["content-length"]=true,
      ["transfer-encoding"]=true, trailer=true, te=true, upgrade=true, authorization=true,
      ["proxy-authorization"]=true, cookie=true, ["content-type"]=true,
      ["content-encoding"]=true, ["content-range"]=true, expect=true}
   return not forbidden[name]
end

local parser = {head=head, chunk_size=chunk_size, field=field, token=token, trailer_allowed=trailer_allowed}

local function integer_option(value: any, fallback: integer, minimum: integer, maximum: integer): integer
   if value == nil then return fallback end
   if not (value is integer) or value < minimum or value > maximum then error("invalid HTTP integer option") end
   return value as integer
end

local function configured(arguments: Http.Options | nil): I.Options
   local args = (arguments or {}) as {string: any}
   local known: {string: boolean} = {host=true, port=true, backlog=true, max_clients=true,
      max_header_bytes=true, max_headers=true, max_line_bytes=true, max_body_bytes=true,
      max_response_bytes=true, max_trailer_bytes=true, max_trailers=true, max_chunk_metadata_bytes=true,
      idle_timeout_ms=true, header_timeout_ms=true, body_timeout_ms=true,
      write_timeout_ms=true, max_requests=true}
   for key in pairs(args) do if not known[key] then error("unknown HTTP option: " .. key) end end
   local host = args.host
   if host == nil then host = "127.0.0.1" end
   if not (host is string) or #host < 1 or #host > 255 then error("HTTP host must be a numeric IP string") end
   return {host=host as string, port=integer_option(args.port, 8080, 0, 65535),
      backlog=integer_option(args.backlog, 128, 1, 4096),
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
      write_timeout_ms=integer_option(args.write_timeout_ms, 5000, 1, 60000),
      max_requests=integer_option(args.max_requests, 100, 1, 10000)}
end


---Create an independently owned listener and execute callbacks in this VM.
---@param arguments Http.Options|nil Validated network limits.
---@param handler function(Http.Request):Http.Response Same-VM callback; may yield.
---@return Http.Server server Explicitly closeable listener; no MQ or extra VM.
local function listen(arguments: Http.Options | nil, handler: (function(Http.Request): Http.Response)): Http.Server
   if not (handler is function) then error("HTTP handler must be a function") end
   local options = configured(arguments)
   local listener = assert(net.tcp_listen(options.host, options.port, options.backlog)) as T.WsTcpListener
   local address = assert(listener:local_address()) as T.WsNetAddress
   local closed: boolean
   local clients: integer
   local requests: integer
   local next_client: integer
   local streams: {integer: T.WsTcpStream} = {}
   local function active(): boolean
      if closed then return false end
      local ok, state = pcall(module.status)
      if not ok then return false end
      if state is T.WsModuleStatus then return not closed and (state.state == "READY" or state.state == "STARTING") end
      return false
   end

   local function problem(status: integer, message: string): I.Failure
      return {status=status, message=message}
   end

   local function remaining(deadline: integer): integer
      return math.max(0, deadline - module.now_ms())
   end

   local function read_more(connection: I.Connection, timeout: integer): string | nil
      if timeout <= 0 then return "TIMEOUT" end
      local data, failure = connection.stream:read(4096, timeout)
      if not (data is T.WsByteBuf) then return failure or "EOF" end
      local text = data:to_string()
      data:close()
      if #text == 0 then return "EOF" end
      connection.pending = connection.pending .. text
      return nil
   end

   local function line(connection: I.Connection, deadline: integer, maximum: integer): string | nil, I.Failure | nil
      while true do
         local ending = connection.pending:find("\r\n", 1, true)
         local lf = connection.pending:find("\n", 1, true)
         local cr = connection.pending:find("\r", 1, true)
         if lf and (not ending or lf ~= ending + 1) or cr and cr < #connection.pending and (not ending or cr ~= ending) then
            return nil, problem(400, "CRLF required")
         end
         if ending then
            if ending - 1 > maximum then return nil, problem(431, "HTTP line too long") end
            local value = connection.pending:sub(1, ending - 1)
            connection.pending = connection.pending:sub(ending + 2)
            return value, nil
         end
         if #connection.pending > maximum + 1 then return nil, problem(431, "HTTP line too long") end
         local failure = read_more(connection, remaining(deadline))
         if failure then return nil, problem(failure == "TIMEOUT" and 408 or 400, "incomplete request line") end
      end
   end

   local function bytes(connection: I.Connection, count: integer, deadline: integer): string | nil, I.Failure | nil
      local pieces: {string} = {}
      local needed = count
      while needed > 0 do
         if #connection.pending == 0 then
            local failure = read_more(connection, remaining(deadline))
            if failure then return nil, problem(failure == "TIMEOUT" and 408 or 400, "incomplete request body") end
         end
         local take = math.min(needed, #connection.pending)
         pieces[#pieces + 1] = connection.pending:sub(1, take)
         connection.pending = connection.pending:sub(take + 1)
         needed = needed - take
      end
      return table.concat(pieces), nil
   end

   local function body(connection: I.Connection, head: I.Head): string | nil, {string: string}, I.Failure | nil
      local deadline = module.now_ms() + options.body_timeout_ms
      local trailers: {string: string} = {}
      if not head.chunked then
         local value, failure = bytes(connection, head.length, deadline)
         return value, trailers, failure
      end
      local pieces: {string} = {}
      local total: integer
      local metadata: integer
      while true do
         local value, failure = line(connection, deadline, options.max_line_bytes)
         if not value then return nil, trailers, failure end
         metadata = metadata + #value + 2
         if metadata > options.max_chunk_metadata_bytes then return nil, trailers, problem(413, "chunk metadata too large") end
         local size, chunk_failure = parser.chunk_size(value, options.max_body_bytes - total)
         if not size then return nil, trailers, chunk_failure end
         if size == 0 then break end
         local chunk, read_failure = bytes(connection, size, deadline)
         if not chunk then return nil, trailers, read_failure end
         pieces[#pieces + 1] = chunk
         total = total + size
         local ending, ending_failure = bytes(connection, 2, deadline)
         if ending ~= "\r\n" then
            if ending_failure is I.Failure then return nil, trailers, ending_failure end
            return nil, trailers, problem(400, "chunk CRLF required")
         end
      end
      local trailer_bytes: integer
      local trailer_count: integer
      while true do
         local value, failure = line(connection, deadline, options.max_line_bytes)
         if not value then return nil, trailers, failure end
         if value == "" then break end
         trailer_bytes = trailer_bytes + #value + 2
         trailer_count = trailer_count + 1
         if trailer_bytes > options.max_trailer_bytes or trailer_count > options.max_trailers then return nil, trailers, problem(431, "trailers too large") end
         local name, content = parser.field(value)
         if not name or not content or not parser.trailer_allowed(name) then return nil, trailers, problem(400, "invalid trailer") end
         trailers[name] = trailers[name] and trailers[name] .. ", " .. content or content
      end
      return table.concat(pieces), trailers, nil
   end

   local function write_buffer(stream: T.WsTcpStream, buffer: T.WsByteBuf, deadline: integer): boolean
      local timeout = remaining(deadline)
      if timeout <= 0 then error("HTTP write timeout") end
      local amount, failure = stream:write(buffer, timeout)
      -- A failed write may already have emitted a prefix. Never retry it.
      if amount == nil then error(failure or "HTTP write failed") end
      return true
   end

   local function write_string(stream: T.WsTcpStream, text: string, deadline: integer)
      local buffer = bytebuf.from(text)
      local ok, failure = pcall(write_buffer, stream, buffer, deadline)
      buffer:close()
      if not ok then error(tostring(failure)) end
   end

   local function normalized(value: any): I.Response
      if not (value is table) then error("HTTP handler must return a response table") end
      local raw = value as {string: any}
      local transfer = raw.close_body
      if transfer ~= nil and not (transfer is boolean) then error("invalid HTTP close_body option") end
      local status = raw.status
      if status == nil then status = 200 end
      if not (status is integer) or status < 200 or status > 599 then error("HTTP response status must be 200..599") end
      local headers: {string: string} = {}
      local supplied_headers = raw.headers
      if supplied_headers ~= nil then
         if not (supplied_headers is table) then error("invalid HTTP response headers") end
         for name, content in pairs(supplied_headers as {any: any}) do
            if not (name is string) or not (content is string) or not parser.token(name) or content:find("[%z\1-\8\10-\31\127]") then error("invalid HTTP response header") end
            local key = (name as string):lower()
            if headers[key] ~= nil or key == "content-length" or key == "transfer-encoding" or key == "connection" or key == "upgrade" or key == "trailer" then
               error("HTTP response framing headers are server-owned")
            end
            headers[key] = content as string
         end
      end
      local body_value = raw.body
      local length: integer
      if body_value is string then length = #body_value
      elseif body_value is T.WsByteBuf then length = body_value:readable_bytes()
      elseif body_value ~= nil then error("invalid HTTP response body") end
      if length > options.max_response_bytes then error("HTTP response body too large") end
      local owned: string | T.WsByteBuf | nil = body_value as string | T.WsByteBuf | nil
      if body_value is T.WsByteBuf then owned = body_value:slice() end
      return {status=status as integer, headers=headers, body=owned, length=length}
   end

   local function close_body(value: any)
      if value is table then
         local contents = (value as {string: any}).body
         if contents is T.WsByteBuf then contents:close() end
      end
   end

   local function release_transferred(value: any)
      if value is table then
         local raw = value as {string:any}
         if raw.close_body == true then close_body(value) end
      end
   end

   local function serialize_headers(response: I.Response, keep_alive: boolean): string
      local reasons: {integer: string} = {[200]="OK", [201]="Created", [202]="Accepted", [204]="No Content", [205]="Reset Content",
         [304]="Not Modified", [400]="Bad Request", [401]="Unauthorized", [403]="Forbidden", [404]="Not Found",
         [405]="Method Not Allowed", [408]="Request Timeout", [413]="Content Too Large", [417]="Expectation Failed",
         [431]="Request Header Fields Too Large", [500]="Internal Server Error", [501]="Not Implemented",
         [502]="Bad Gateway", [503]="Service Unavailable", [504]="Gateway Timeout", [505]="HTTP Version Not Supported"}
      local output: {string} = {"HTTP/1.1 " .. tostring(response.status) .. " " .. (reasons[response.status] or "Response") .. "\r\n"}
      local count: integer
      for name, content in pairs(response.headers) do
         count = count + 1
         if count > options.max_headers then error("HTTP response has too many headers") end
         output[#output + 1] = name .. ": " .. content .. "\r\n"
      end
      if response.status ~= 204 and response.status ~= 304 then
         output[#output + 1] = "Content-Length: " .. tostring(response.status == 205 and 0 or response.length) .. "\r\n"
      end
      output[#output + 1] = "Connection: " .. (keep_alive and "keep-alive" or "close") .. "\r\n\r\n"
      local header = table.concat(output)
      if #header > options.max_header_bytes then error("HTTP response headers too large") end
      return header
   end

   local function send_response(connection: I.Connection, response: I.Response, method: string, keep_alive: boolean): boolean
      local no_body = method == "HEAD" or response.status == 204 or response.status == 304 or response.status == 205
      local header = serialize_headers(response, keep_alive)
      local deadline = module.now_ms() + options.write_timeout_ms
      write_string(connection.stream, header, deadline)
      if not no_body and response.length > 0 then
         local contents = response.body
         if contents is string then write_string(connection.stream, contents, deadline)
         elseif contents is T.WsByteBuf then write_buffer(connection.stream, contents, deadline) end
      end
      return true
   end

   local function error_response(connection: I.Connection, failure: I.Failure, method: string)
      local text = failure.message .. "\n"
      local response: I.Response = {status=failure.status, headers={["content-type"]="text/plain; charset=utf-8"}, body=text, length=#text}
      send_response(connection, response, method, false)
   end

   local function serve(connection: I.Connection)
      for index = 1, options.max_requests do
         if not active() then return end
         if #connection.pending == 0 and read_more(connection, options.idle_timeout_ms) then return end
         local deadline = module.now_ms() + options.header_timeout_ms
         local lines: {string} = {}
         local header_bytes: integer
         while true do
            local value, failure = line(connection, deadline, math.min(options.max_line_bytes, options.max_header_bytes - header_bytes))
            if not value then error_response(connection, failure or problem(400, "invalid request"), ""); return end
            header_bytes = header_bytes + #value + 2
            if header_bytes > options.max_header_bytes or value ~= "" and #lines >= options.max_headers + 1 then error_response(connection, problem(431, "request headers too large"), ""); return end
            if value == "" then break end
            lines[#lines + 1] = value
         end
         local head, header_failure = parser.head(lines, options)
         if not (head is I.Head) then
            if header_failure is I.Failure then error_response(connection, header_failure, "")
            else error_response(connection, problem(400, "invalid request"), "") end
            return
         end
         if head.expect_continue then write_string(connection.stream, "HTTP/1.1 100 Continue\r\n\r\n", module.now_ms() + options.write_timeout_ms) end
         local content, trailers, body_failure = body(connection, head)
         if not content then error_response(connection, body_failure or problem(400, "invalid body"), head.method); return end
         requests = requests + 1
         local request: Http.Request = {method=head.method, target=head.target, path=head.path, query=head.query,
            version=head.version, headers=head.headers, header_values=head.header_values, trailers=trailers,
            body=content, peer=connection.peer, request_id=requests}
         local ok, raw = pcall(handler, request)
         if not ok then error_response(connection, problem(500, "HTTP handler failed"), head.method); return end
         local valid, response = pcall(normalized, raw)
         if not valid then release_transferred(raw); error_response(connection, problem(500, "invalid handler response"), head.method); return end
         local keep_alive = head.keep_alive and index < options.max_requests
         if not pcall(serialize_headers, response, keep_alive) then
            close_body(response)
            release_transferred(raw)
            error_response(connection, problem(500, "invalid handler response"), head.method)
            return
         end
         local sent, failure = pcall(send_response, connection, response, head.method, keep_alive)
         close_body(response)
         release_transferred(raw)
         if not sent then error(tostring(failure)) end
         if not keep_alive then return end
      end
   end


   local function close(): boolean
      if closed then return false end
      closed = true
      listener:close()
      for _, stream in pairs(streams) do stream:close() end
      return true
   end

   local function start_connection(stream: T.WsTcpStream, peer: T.WsNetAddress)
      next_client = next_client + 1
      local id = next_client
      clients = clients + 1
      streams[id] = stream
      local started = pcall(module.spawn_child, function()
         pcall(serve, {stream=stream, peer=peer, pending=""} as I.Connection)
         stream:close()
         streams[id] = nil
         clients = clients - 1
      end)
      if not started then streams[id] = nil; clients = clients - 1; stream:close() end
   end

   local function accepting()
      while active() do
         local stream, failure, peer = listener:accept(1000)
         if stream is T.WsTcpStream then
            if clients >= options.max_clients then stream:close()
            else start_connection(stream, peer or {host="", port=0} as T.WsNetAddress) end
         elseif failure ~= "TIMEOUT" then
            if active() then error("HTTP accept failed") end
            return
         end
      end
   end

   local spawned, failure = pcall(module.spawn_child, function()
      local ok = pcall(accepting)
      local was_active = active()
      close()
      if not ok and was_active then log.error("http", "message", "HTTP listener failed") end
   end)
   if not spawned then close(); error(tostring(failure)) end
   log.info("http", "message", "http listening", "host", address.host, "port", address.port)
   return {status=function(_self: Http.Server): Http.Status
      return {host=address.host, port=address.port, clients=clients, requests=requests, closed=closed,
         max_clients=options.max_clients,max_requests=options.max_requests,max_header_bytes=options.max_header_bytes,
         max_body_bytes=options.max_body_bytes,max_response_bytes=options.max_response_bytes}
   end, close=function(_self: Http.Server): boolean return close() end}
end

return {listen=listen}
