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
local names = {"ws.types", "ws.module", "ws.log", "ws.conf", "ws.shared", "ws.test"}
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
local type T = require("ws.types")
local record App
   init: function(args: T.WsCodecValue)
end
function App.init(_: T.WsCodecValue)
   module.sleep(0)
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
}
for _, case in ipairs(negative) do
   local failures = check(case[2])
   assert(#failures > 0, "expected rejection: " .. case[1])
end
-- API coverage is checked by the generator; this checks the language's useful
-- boundaries, not a mirror assertion for every declaration line.
print("WS SDK declarations: 6 loaded; valid framework usage and " .. #negative .. " negative boundaries passed")
