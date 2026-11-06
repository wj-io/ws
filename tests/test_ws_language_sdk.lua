-- Internal compiler regression. Never execute declarations or business code.
local core_root, sdk_root = arg[1] or os.getenv("WS_COMPILER_CORE_ROOT") or "src/compiler/core", arg[2] or "language/sdk"
table.insert(package.searchers, 1, function(name)
   if name == "tl" or name == "teal" or name:match("^teal%.") then
      error("SDK checks must use WS compiler core, not an installed upstream package: " .. name)
   end
end)
local original_path = package.path
dofile("src/compiler/core_bootstrap.lua").install(core_root)
assert(package.path == original_path, "core bootstrap must not modify normal package.path")
local core = require("ws.compiler.core")
local input = require("ws.compiler.core.input")

local sdk = {}
local names = {"ws.types", "ws.module", "ws.log", "ws.conf", "ws.shared", "ws.test", "ws.net", "ws.bytebuf", "ws.wcp", "ws.admin"}
for _, name in ipairs(names) do
   local file = assert(io.open(sdk_root .. "/" .. name:gsub("%.", "/") .. ".wd", "rb"))
   sdk[name] = assert(file:read("*a"))
   file:close()
end

local function check(code)
   local compiler = core.compiler({gen_target="5.5", gen_compat="off", feat_arity="on"})
   local env = compiler.env
   env.require_module = function(self, name)
      if self.modules[name] then return self.modules[name], self.module_filenames[name] end
      if not sdk[name] then return nil end
      local filename = "@sdk/" .. name:gsub("%.", "/") .. ".wd"
      self.module_filenames[name] = filename
      local result = input.check(self, filename, sdk[name])
      self.modules[name] = result.type
      return result.type, filename
   end
   local _, check_error = assert(compiler:input(code, "sdk_probe.ws")):check()
   local errors = {}
   local function append(list)
      for _, err in ipairs(list or {}) do
         errors[#errors + 1] = (err.filename or err.f or "") .. ":" .. err.y .. ":" .. err.x .. ": " .. err.msg
      end
   end
   append(check_error.syntax_errors)
   append(check_error.type_errors)
   for _, loaded in pairs(env.loaded) do
      if loaded.filename ~= "sdk_probe.ws" then
         append(loaded.syntax_errors)
         append(loaded.type_errors)
      end
   end
   return errors, env
end

local valid = [[
local module = require("ws.module")
local log = require("ws.log")
local conf = require("ws.conf")
local shared = require("ws.shared")
local test = require("ws.test")
local wcp = require("ws.wcp")
local net = require("ws.net")
local bytebuf = require("ws.bytebuf")
local admin = require("ws.admin")
local type T = require("ws.types")
local record App
   init: function(args: T.WsCodecValue)
end
function App.init(_: T.WsCodecValue)
   admin.set_stats(false)
   print(admin.stats_status().enabled, admin.modules())
   local execution = admin.exec("echo", "return 42", {timeout_ms=1000, memory_limit_bytes=8388608})
   print(execution.ok, execution.output, execution.values)
   admin.log({op="status"})
   local listener = assert(wcp.listen("127.0.0.1", 0, {mtu=1200, links={{id=1, policy="control"}}})) as T.WsWcpListener
   listener:close()
   module.sleep(0)
   local native_target = module.load("c.counter", {instance_mode="singleton", args={initial=1}, timeout_ms=1000})
   module.call(native_target, "lua", "get")
   module.status()
   module.spawn("workers")
   module.send("echo", "lua", "ping", 42)
   local reply = module.call("echo", "lua", "ping", 42) as integer
   print(reply)
   log.info(nil)
   log.debug("app", "value", 42)
   log.set_level("warn")
   log.set_output(nil, {type="console", stream="stderr"})
   local limits = log.get_limits()
   log.set_limits(limits)
   local file, err = conf.open("app.yaml", {format="yaml"})
   if file is T.WsConfigFile then
      local scoped <close> = file
      print(file:get("server", "port"))
      file:close()
   else
      error(err)
   end
   local defaults: table = {port=8000}
   conf.load("app.ini", defaults)
   conf.open("app.ini", {validate=function(candidate: table): boolean
      print(candidate)
      return true
   end})
   local writer = shared.writer("config")
   writer:publish({count=1}, writer:version())
   local snapshot <close> = shared.open("config"):snapshot()
   local count = snapshot:get("count")
   if count is number then print(count + 1) end
   print(snapshot:version())
   local data <close> = bytebuf.alloc(64, 4096)
   data:write_int(42, 4, "be", true):write_float(1.5, 8, "le")
   local value: integer = data:read_int(4, "be", true)
   local fraction: number = data:read_float(8, "le")
   print(value, fraction, data:reader_index(), data:writer_index())
   data:clear():write("header")
   local view <close> = data:slice(0, 3)
   local copy <close> = view:copy()
   local combined <close> = bytebuf.compose({view, copy})
   print(combined:to_string(), bytebuf.stats().cow_copied_bytes)
   module.send("echo", "lua", "buffer", combined)
   local listener, listen_error = net.tcp_listen("127.0.0.1", 0, 128)
   if listener is T.WsTcpListener then
      local address = listener:local_address()
      if address is T.WsNetAddress then print(address.host, address.port) end
      local stream, accept_error, peer = listener:accept(100)
      if stream is T.WsTcpStream then
         local received, read_error = stream:read(1024, 100)
         if received is T.WsByteBuf then
            local count, write_error, partial = stream:write(received, 100)
            print(count, write_error, partial)
            received:close()
         else print(read_error) end
         stream:shutdown_write()
         stream:close()
      else print(accept_error, peer) end
      listener:close()
   else print(listen_error) end
   local datagram = net.udp_bind("127.0.0.1", 0)
   if datagram is T.WsUdpSocket then
      local packet, receive_error, peer, truncated = datagram:recvfrom(1024, 100)
      if packet is T.WsByteBuf and peer is T.WsNetAddress then
         datagram:sendto(packet, peer.host, peer.port, 100)
         packet:close()
      else print(receive_error, truncated) end
      datagram:close()
   end
   print(net.stats().backend)
end
local suite = test.suite({name="SDK", benchmarks={
   test.bench("return value", function(): integer return 2+3 end),
}, cases={
   test.case("methods", function(t: T.WsTestContext)
      t:eq(1, 1)
      t:truthy(true)
      t:deep_eq({}, {})
      t:raises(function() error("expected") end)
      t:eventually(function(): boolean return true end)
   end),
}})
print(suite)
return App
]]
local errors, env = check(valid)
assert(#errors == 0, table.concat(errors, "\n"))
for _, name in ipairs(names) do assert(env.modules[name], "declaration not checked: " .. name) end

local negative = {
   {"API argument type", [[local m=require("ws.module") m.sleep("bad")]]},
   {"unsupported protocol", [[local m=require("ws.module") m.send("echo", "tcp", 1)]]},
   {"log level enum", [[local log=require("ws.log") log.set_level("trace")]]},
   {"record option spelling", [[local log=require("ws.log") log.set_limits({max_dept=3})]]},
   {"file output enum", [[local log=require("ws.log") log.set_output(nil, {type="socket"})]]},
   {"native view writes", [[local s=require("ws.shared") local v=s.open("x"):snapshot():root() v["x"]=1]]},
   {"native handle construction", [[local type T=require("ws.types") local h:T.WsSharedHandle={} print(h)]]},
   {"codec function", [[local m=require("ws.module") m.send("echo", "lua", function() end)]]},
   {"missing required argument", [[local m=require("ws.module") m.send("echo")]]},
   {"network port type", [[local n=require("ws.net") n.tcp_connect("127.0.0.1", "bad")]]},
   {"network write requires ByteBuf", [[local type T=require("ws.types") local s:T.WsTcpStream=nil s:write("bad")]]},
   {"ByteBuf endian enum", [[local b=require("ws.bytebuf") b.alloc():write_int(1,4,"middle",true)]]},
   {"ByteBuf opaque construction", [[local type T=require("ws.types") local b:T.WsByteBuf={} print(b)]]},
   {"ByteBuf compose argument", [[local b=require("ws.bytebuf") b.compose({"raw"})]]},
   {"configuration startup args remain plain data", [[local type T=require("ws.types") local b=require("ws.bytebuf") local definition:T.WsModuleDefinition={entry_script="main.ws",startup_args=b.from("not IPC data")} print(definition)]]},
   {"socket is not a cross-VM codec value", [[local type T=require("ws.types") local m=require("ws.module") local socket:T.WsTcpStream=nil m.send("echo","lua",socket)]]},
   {"load instance mode enum", [[local m=require("ws.module") m.load("c.counter",{instance_mode="pool"})]]},
   {"load args table", [[local m=require("ws.module") m.load("c.counter",{args=42})]]},
   {"load instance id type", [[local m=require("ws.module") m.load("c.counter",{instance_mode="multiple",id="17"})]]},
   {"admin statistics requires boolean", [[local a=require("ws.admin") a.set_stats("on")]]},
   {"admin execution budget type", [[local a=require("ws.admin") a.exec("room", "return 1", {memory_limit_bytes="small"})]]},
}
for _, case in ipairs(negative) do
   local failures = check(case[2])
   assert(#failures > 0, "expected rejection: " .. case[1])
end
-- API coverage is checked by the generator; this checks the language's useful
-- boundaries, not a mirror assertion for every declaration line.
print("WS SDK declarations: " .. #names .. " loaded; valid framework usage and " .. #negative .. " negative boundaries passed")
