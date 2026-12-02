local tools = require("ws.debug")
local module = require("ws.module")
local admin = require("ws.admin")
local log = require("ws.log")
local http = require("ws.http")
local type Http = require("ws.http")
local conf = require("ws.conf")
local json = require("json")
local assets = require("assets")
local type T = require("ws.types")
local type P = require("types")

local DEFAULT_PORT: integer = 32324
local options: P.Options
local server: Http.Server
local bound_port: integer
local cpu_busy: boolean
local actions: {string: boolean} = {}

local record FailureContext
   method: string
   route: string
   target: string | nil
   incarnation: integer | nil
   expected_incarnation: integer | nil
end

local record ObservedFailure
   incarnation: integer
   failed: boolean
   restart: boolean
   shutdown: boolean
end

local observed_failures: {string: ObservedFailure} = {}
local observed_count: integer
local known_routes: {string:boolean} = {
   ["/"]=true,["/app.js"]=true,["/app.css"]=true,["/licenses.txt"]=true,
   ["/api/v1/tools"]=true,["/api/v1/tools/call"]=true,["/api/v1/meta"]=true,["/api/v1/state"]=true,["/api/v1/capabilities"]=true,
   ["/api/v1/profile"]=true,["/api/v1/stats"]=true,["/api/v1/cpu"]=true,["/api/v1/log"]=true,
   ["/api/v1/log/configure-file"]=true,["/api/v1/exec"]=true,["/api/v1/exec-file"]=true,
   ["/api/v1/modules/load"]=true,["/api/v1/modules/start"]=true,
   ["/api/v1/modules/stop"]=true,["/api/v1/modules/restart"]=true,["/api/v1/hot-update"]=true}
local known_methods: {string:boolean} = {GET=true,HEAD=true,POST=true,PUT=true,DELETE=true,
   OPTIONS=true,PATCH=true,CONNECT=true,TRACE=true}

-- Only fixed routes and explicitly identified module instances enter logs.
-- Unknown paths can themselves contain credentials and are never copied.
local function request_context(req: Http.Request): FailureContext
   return {method=known_methods[req.method] and req.method or "OTHER",
      route=known_routes[req.path] and req.path or "<unmatched>"}
end

local function safe_target(value: any): string | nil
   if not (value is string) or #value < 1 or #value > 127 then return nil end
   if value:match("^[A-Za-z0-9_.%-]+$") or value:match("^[A-Za-z0-9_.%-]+#[1-9]%d*$") then return value as string end
   return nil
end

local function safe_incarnation(value: any): integer | nil
   if value is integer and value > 0 and value <= 9007199254740991 then return value as integer end
   return nil
end

local function identify_target(context: FailureContext, body: {string:any})
   if context.route == "/api/v1/profile" or context.route == "/api/v1/exec" or context.route == "/api/v1/exec-file" or context.route == "/api/v1/hot-update" or context.route == "/api/v1/tools/call" then
      context.target=safe_target(body.instance)
      context.expected_incarnation=safe_incarnation(body.expected_incarnation)
   elseif context.route:sub(1,16) == "/api/v1/modules/" then
      context.target=safe_target(body.name)
      local target: string=context.target or ""
      local id=body.id
      if context.route == "/api/v1/modules/load" and target ~= "" and id is integer
         and id > 0 and id <= 9007199254740991 and not string.find(target as string,"#",1,true) then
         context.target=safe_target((target as string) .. "#" .. tostring(id))
      end
   end
end

-- Diagnostic messages are constants. Never pass raw errors, headers, query,
-- JSON bodies, scripts, arguments, output or returned business values here.
local function write_failure(context: FailureContext, status: integer, code: string, phase: string,
      uncertain: boolean, target?: string, incarnation?: integer)
   log.error("http_debug","event","operation_failed","method",context.method,"route",context.route,
      "phase",phase,"code",code,"status",status,"uncertain",uncertain,
      "target",target or context.target,"incarnation",incarnation or context.incarnation,
      "expected_incarnation",context.expected_incarnation,"summary","HTTP debug operation failed; inspect the response or module state")
end

local function record_failure(context: FailureContext, status: integer, code: string, phase: string,
      uncertain?: boolean, target?: string, incarnation?: integer)
   -- False means filtered and nil,error means an output failure. Both, and a
   -- thrown logger error, leave the original HTTP outcome unchanged. There is
   -- no WS stderr API; do not replace this with print or recursive logging.
   pcall(write_failure,context,status,code,phase,uncertain or false,target,incarnation)
end

local function has_diagnostic(value: any): boolean
   return value is string and #value > 0
end

local function observe_module(context: FailureContext, row: {string:any}, next_seen: {string:ObservedFailure})
   local name=safe_target(row.name)
   local incarnation=safe_incarnation(row.incarnation)
   if not name or not incarnation then return end
   local failed=row.state == "FAILED" or has_diagnostic(row.failure)
   local restart=has_diagnostic(row.restart_error)
   local shutdown=has_diagnostic(row.shutdown_error)
   local previous=observed_failures[name]
   if not previous and observed_count >= 1024 then return end
   if not previous then observed_count=observed_count+1 end
   if failed and (not previous or previous.incarnation ~= incarnation or not previous.failed) then
      record_failure(context,200,"MODULE_FAILED","module",false,name,incarnation)
   end
   if restart and (not previous or previous.incarnation ~= incarnation or not previous.restart) then
      record_failure(context,200,"RESTART_FAILED","restart",false,name,incarnation)
   end
   if shutdown and (not previous or previous.incarnation ~= incarnation or not previous.shutdown) then
      record_failure(context,200,"SHUTDOWN_FAILED","shutdown",false,name,incarnation)
   end
   next_seen[name]={incarnation=incarnation,failed=failed,restart=restart,shutdown=shutdown}
end

local function observe_result(context: FailureContext, value: any)
   if not (value is table) then return end
   local result=value as {string:any}
   if context.route == "/api/v1/exec" or context.route == "/api/v1/exec-file" then
      context.incarnation=safe_incarnation(result.incarnation)
      if result.ok == false then record_failure(context,200,"EXECUTION_FAILED","execution") end
   elseif context.route == "/api/v1/log" or context.route == "/api/v1/log/configure-file" then
      if result.ok == false then record_failure(context,200,"LOG_OPERATION_FAILED","log") end
   elseif context.route == "/api/v1/state" then
      local modules=result.modules
      if modules is table then
         local next_seen: {string:ObservedFailure} = {}
         observed_count=0
         for _, row in ipairs(modules as {any}) do
            if row is table then observe_module(context,row as {string:any},next_seen) end
         end
         observed_failures=next_seen
         observed_count=0
         for _ in pairs(next_seen) do observed_count=observed_count+1 end
      end
   elseif context.route:sub(1,16) == "/api/v1/modules/" then
      local state=result.status
      if state is table then observe_module(context,state as {string:any},observed_failures) end
   end
end

local function integer(value: any, fallback: integer, low: integer, high: integer): integer
   if value == nil then return fallback end
   if not (value is integer) or value < low or value > high then error("invalid integer option") end
   return value as integer
end

local function text(value: any, field: string, limit: integer): string
   if not (value is string) or #value < 1 or #value > limit or value:find("%z") then error("invalid " .. field) end
   return value as string
end

local function configured(arguments: table | nil): P.Options
   local args = (arguments or {}) as {string: any}
   local known: {string: boolean} = {host=true,port=true,token=true,max_clients=true,allowed_hosts=true}
   for key in pairs(args) do if not known[key] then error("unknown http_debug option") end end
   local host_value=args.host
   if host_value == nil then host_value="127.0.0.1" end
   local host = text(host_value, "host", 128):lower()
   local token: string | nil = nil
   if args.token ~= nil then
      token = text(args.token, "token", 4096)
      if not token:match("^[!-~]+$") then error("token must contain visible ASCII without spaces") end
   end
   local loopback = host == "::1" or host == "0:0:0:0:0:0:0:1" or host:match("^127%.%d+%.%d+%.%d+$") ~= nil
   if not loopback and (not token or #token < 16) then error("non-loopback http_debug requires a token of at least 16 bytes") end
   local hosts: {string} = {}
   if args.allowed_hosts ~= nil then
      local hosts_value = args.allowed_hosts
      if not (hosts_value is table) then error("invalid allowed_hosts") end
      local raw = args.allowed_hosts as {any}
      if #raw > 32 then error("too many allowed_hosts") end
      local count: integer
      for key in pairs(raw as table) do
         if not (key is integer) or key < 1 or key > #raw then error("allowed_hosts must be dense") end
         count=count+1
      end
      if count ~= #raw then error("allowed_hosts must be dense") end
      for _, value in ipairs(raw) do
         local item = text(value, "allowed_hosts", 255):lower()
         if not item:match("^[%w%.%-%[%]:]+$") then error("invalid allowed_hosts") end
         table.insert(hosts, item)
      end
   end
   return {host=host,token=token,allowed_hosts=hosts,port=integer(args.port,DEFAULT_PORT,0,65535),max_clients=integer(args.max_clients,32,1,64)}
end

---Resolve effective options once before binding: defaults, load args, then the retained section.
---@param arguments? table Original startup arguments; the saved argument table is never mutated.
---@return P.Options options Strictly validated options; only an absent section uses the earlier values.
local function startup_options(arguments: table | nil): P.Options
   local merged: {string:any} = {host="127.0.0.1",port=DEFAULT_PORT,max_clients=32,allowed_hosts={}}
   local supplied = (arguments or {}) as {string:any}
   for key, value in pairs(supplied) do merged[key]=value end
   -- Keep the optional token absent so a retained section may supply a string.
   local loaded, problem = conf.load_section("http_debug",merged)
   if not loaded then
      local message = tostring(problem or "CONF_SECTION_LOAD_FAILED")
      if not message:match("^CONF_SECTION_NOT_FOUND") then error(message) end
   end
   return configured(merged)
end

local function capabilities(): table
   local info = admin.runtime_info()
   return {hot_update={supported=info.hot_update_supported,mode=info.hot_update_mode,
      reason="当前执行内核尚未实现保留状态及旧协程的完整代码热更新；重启不会作为热更新执行。"},
      profiling={supported=info.profiling_web_supported,function_metrics=info.profiling_metrics_supported,mode="lua-samples-calls",min_duration_ms=100,max_duration_ms=1000000,
         reason="按精确实例与世代采集 WS/Lua 指令栈，100..1000000ms 到时自动停止；不采集时不安装采样 hook。"}}
end

local function response(context: FailureContext, status: integer, value: any): P.Response
   local ok, body = pcall(json.encode, value)
   if not ok then
      status = 507
      record_failure(context,status,"RESPONSE_LIMIT","response",true)
      body = '{"ok":false,"error":{"code":"RESPONSE_LIMIT","message":"响应超过 JSON 安全预算；操作可能已经执行，请先查询状态。","uncertain":true}}'
   end
   return {status=status,headers={["Content-Type"]="application/json; charset=utf-8",["Cache-Control"]="no-store",
      ["X-Content-Type-Options"]="nosniff",["Content-Security-Policy"]="default-src 'none'; frame-ancestors 'none'"},body=body as string}
end

local function failure(context: FailureContext, status: integer, code: string, message: string, uncertain?: boolean): P.Response
   record_failure(context,status,code,"request",uncertain)
   return response(context,status,{ok=false,error={code=code,message=message,uncertain=uncertain or false}})
end

local function success(context: FailureContext, value: any): P.Response
   local observed=pcall(observe_result,context,value)
   if not observed then record_failure(context,200,"DIAGNOSTIC_OBSERVATION_FAILED","observation") end
   return response(context,200,{ok=true,data=value})
end

local function host_allowed(host: string): boolean
   host = host:lower()
   local suffix = ":" .. tostring(bound_port)
   if #host > #suffix and host:sub(-#suffix) == suffix then host = host:sub(1,-#suffix-1)
   elseif bound_port ~= 80 then return false end
   if host == "localhost" or host == "127.0.0.1" or host == "[::1]" then return true end
   local bound = options.host:find(":",1,true) and ("[" .. options.host .. "]") or options.host
   if options.host ~= "0.0.0.0" and options.host ~= "::" and host == bound then return true end
   for _, allowed in ipairs(options.allowed_hosts) do if host == allowed then return true end end
   return false
end

local function query_op(query: string): string
   if query == "" then return "status" end
   local op = query:match("^op=([a-z_]+)$")
   if not op or not ({status=true,get_config=true,list_mutes=true,config_status=true} as {string:boolean})[op] then error("invalid log query") end
   return op
end

local function object(body: string): {string: any}
   local value = json.decode(body)
   if not (value is table) or value == json.null or json.is_array(value) then error("JSON object required") end
   for key in pairs(value as table) do if not (key is string) then error("JSON object required") end end
   return value as {string:any}
end

local function limited_modules(): {T.WsAdminModuleInfo}
   local result = admin.modules()
   if #result > 1000 then error("module list exceeds 1000-instance Web response limit") end
   return result
end

local function exec_options(value: any, expected: any): T.WsAdminExecOptions
   local raw: {string:any} = {}
   if value ~= nil then
      if not (value is table) or value == json.null or json.is_array(value) then error("invalid exec options") end
      raw=value as {string:any}
   end
   local known: {string:boolean} = {timeout_ms=true,instruction_limit=true,max_output_bytes=true,memory_limit_bytes=true,echo_print=true}
   for key in pairs(raw) do if not known[key] then error("unknown exec option") end end
   local echo=raw.echo_print
   if echo == nil then echo=true end
   if not (echo is boolean) then error("echo_print must be boolean") end
   local incarnation: integer | nil = nil
   if expected ~= nil then incarnation=integer(expected,1,1,9007199254740991) end
   return {timeout_ms=integer(raw.timeout_ms,1000,1,60000),instruction_limit=integer(raw.instruction_limit,1000000,1000,100000000),
      max_output_bytes=integer(raw.max_output_bytes,65536,1024,524288),memory_limit_bytes=integer(raw.memory_limit_bytes,8388608,65536,67108864),
      echo_print=echo as boolean,expected_incarnation=incarnation}
end

local function cpu_sample(body: {string:any}): table
   if cpu_busy then error("CPU_SAMPLE_BUSY") end
   local interval = integer(body.interval_ms,200,50,2000)
   cpu_busy = true
   local ok, result = pcall(function(): table
      local before: {string:T.WsAdminModuleInfo} = {}
      local generation = admin.stats_status().generation
      for _, row in ipairs(limited_modules()) do before[row.name]=row end
      module.sleep(interval)
      local state = admin.stats_status()
      local rows: {table} = {}
      for _, row in ipairs(limited_modules()) do
         local previous = before[row.name]
         local percent: number | table = json.null
         if state.enabled and state.generation == generation and previous and previous.incarnation == row.incarnation
            and previous.cpu_available and row.cpu_available and previous.task_cpu_ns and row.task_cpu_ns
            and previous.sampled_at_ns and row.sampled_at_ns then
            local elapsed = (row.sampled_at_ns as integer) - (previous.sampled_at_ns as integer)
            local used = (row.task_cpu_ns as integer) - (previous.task_cpu_ns as integer)
            if elapsed > 0 and used >= 0 then percent=used*100.0/elapsed end
         end
         local output = row as {string:any}
         output.cpu_percent=percent
         table.insert(rows,output)
      end
      return {modules=json.array(rows),stats_generation=state.generation}
   end)
   cpu_busy = false
   if not ok then error(result) end
   return result as table
end

local function execute(path: string, body: {string:any}): any
   if path == "/api/v1/profile" then
      local op=text(body.op,"op",16)
      if op ~= "start" and op ~= "stop" and op ~= "status" and op ~= "result" then error("PROFILE_OPERATION") end
      if op == "start" then
         text(body.instance,"instance",127)
         if not safe_incarnation(body.expected_incarnation) then error("PROFILE_INCARNATION") end
         integer(body.duration_ms,0,100,1000000)
         if body.function_metrics ~= nil and type(body.function_metrics) ~= "boolean" then error("PROFILE_METRICS_OPTION") end
      elseif op ~= "status" and not safe_incarnation(body.id) then error("PROFILE_ID_REQUIRED") end
      local result=admin.profile(body) as {string:any}
      if result.state == "failed" then error("PROFILE_RESULT_LIMIT") end
      local profile=result.profile
      if profile is table then
         local data=profile as {string:any}
         for _,key in ipairs({"frames","invocations","traceEvents","coroutines","sample_metadata"}) do
            local collection=data[key]
            if collection is table then json.array(collection as table) end
         end
         local speed=data.speedscope as {string:any}
         if speed then
            local shared=speed.shared as {string:any}
            json.array(shared.frames as table)
            local profiles=speed.profiles as {{string:any}}
            json.array(profiles)
            for _,entry in ipairs(profiles) do
               json.array(entry.samples as table);json.array(entry.weights as table)
               for _,sample in ipairs(entry.samples as {table}) do json.array(sample) end
            end
         end
      end
      return result
   elseif path == "/api/v1/tools/call" then
      local target=text(body.instance,"instance",127)
      local budget=exec_options(body.options,body.expected_incarnation) as {string:any}
      budget.echo_print=false
      if body.expected_incarnation == nil then error("DEBUG_EXPECTED_INCARNATION_REQUIRED") end
      if body.confirmed ~= nil and type(body.confirmed) ~= "boolean" then error("DEBUG_CONFIRM_REQUIRED") end
      budget.confirmed=body.confirmed == true
      if type(body.args) ~= "table" or body.args == json.null or json.is_array(body.args) then error("DEBUG_ARGUMENT_TYPE") end
      local result=tools.call(target,text(body.tool,"tool",64),text(body.command,"command",64),body.args as table,budget)
      if not result.ok then
         -- Business exceptions can contain secrets; HTTP exposes a fixed safe summary.
         error("DEBUG_EXECUTION_FAILED: operation failed or result is uncertain; inspect business state before retry")
      end
      return {data=result.data,incarnation=result.incarnation}
   elseif path == "/api/v1/stats" then
      local enabled = body.enabled
      if not (enabled is boolean) then error("enabled must be boolean") end
      admin.set_stats(body.enabled as boolean)
      return admin.stats_status()
   elseif path == "/api/v1/cpu" then return cpu_sample(body)
   elseif path == "/api/v1/log" then
      if body.level == json.null then body.level=nil end
      return admin.log(body)
   elseif path == "/api/v1/log/configure-file" then
      local filename = text(body.filename,"filename",4096)
      if not filename:match("%.ya?ml$") and not filename:match("%.ini$") then error("log configure requires YAML or INI") end
      local file <close> = assert(conf.open(filename,{max_bytes=65536})) as T.WsConfigFile
      return admin.log({op="configure",config=file:values()})
   elseif path == "/api/v1/exec" or path == "/api/v1/exec-file" then
      local instance = text(body.instance,"instance",127)
      local budgets=exec_options(body.options,body.expected_incarnation)
      local source = path == "/api/v1/exec" and text(body.source,"source",65536) or text(body.filename,"filename",4096)
      if actions[instance] then error("INSTANCE_ACTION_BUSY") end
      actions[instance]=true
      local ok, result = pcall(function(): T.WsAdminExecResult
         if path == "/api/v1/exec" then return admin.exec(instance,source,budgets) end
         return admin.exec_file(instance,source,budgets)
      end)
      actions[instance]=nil
      if not ok then error(result) end
      local output = result as T.WsAdminExecResult
      json.array(output.values)
      return output
   elseif path == "/api/v1/modules/load" then
      local name = text(body.name,"name",95)
      local mode: T.WsInstanceMode | nil = nil
      if body.instance_mode ~= nil then
         if body.instance_mode ~= "singleton" and body.instance_mode ~= "multiple" then error("invalid instance_mode") end
         mode=body.instance_mode as T.WsInstanceMode
      end
      local id: integer | nil = nil
      if body.id ~= nil then id=integer(body.id,1,1,9007199254740991) end
      local restart_value = body.auto_restart
      if restart_value ~= nil and not (restart_value is boolean) then error("auto_restart must be boolean") end
      local args_value = body.args
      if args_value ~= nil and (not (args_value is table) or args_value == json.null or json.is_array(args_value)) then error("args must be an object") end
      return {name=module.load(name,{instance_mode=mode,id=id,args=body.args as table,auto_restart=body.auto_restart as boolean,timeout_ms=60000})}
   elseif path == "/api/v1/modules/start" or path == "/api/v1/modules/stop" or path == "/api/v1/modules/restart" then
      local name = text(body.name,"name",127)
      -- A handler cannot reliably return a response after stopping its transport.
      if name == module.self() then error("DEBUG_SELF_ACTION_FORBIDDEN") end
      if path == "/api/v1/modules/start" and actions[name] then error("INSTANCE_ACTION_BUSY") end
      if path == "/api/v1/modules/start" then
         local instance_name=body.instance_name
         if instance_name ~= nil then name=module.start(name,text(instance_name,"instance_name",127))
         else
            local current=module.status(name)
            if current is T.WsModuleStatus and (current.state == "CLOSED" or current.state == "FAILED") then module.restart(name)
            else name=module.start(name) end
         end
      elseif path == "/api/v1/modules/stop" then module.stop(name)
      else module.restart(name) end
      return {name=name,accepted=true,status=module.status(name)}
   end
   error("UNKNOWN_ENDPOINT")
end

local function handle(req: P.Request, context: FailureContext): P.Response
   local host = req.headers.host or ""
   if not host_allowed(host) then return failure(context,403,"HOST_FORBIDDEN","Host 未在监听地址或 allowed_hosts 中。") end
   local origin = req.headers.origin
   if origin and origin ~= "http://" .. host then return failure(context,403,"ORIGIN_FORBIDDEN","仅允许同源访问。") end
   if req.method ~= "GET" and req.method ~= "HEAD" and req.method ~= "POST" then return failure(context,405,"METHOD_NOT_ALLOWED","仅支持 GET、HEAD 和 POST。") end
   if req.path:sub(1,8) ~= "/api/v1/" then
      if req.method == "POST" then return failure(context,405,"METHOD_NOT_ALLOWED","静态资源只读。") end
      local asset = assets[req.path]
      if not asset then return failure(context,404,"NOT_FOUND","资源不存在。") end
      return {status=200,headers={["Content-Type"]=asset.content_type,["Cache-Control"]="no-store",["X-Content-Type-Options"]="nosniff",
         ["Content-Security-Policy"]="default-src 'self'; script-src 'self'; style-src 'self' 'unsafe-inline'; connect-src 'self'; object-src 'none'; base-uri 'none'; frame-ancestors 'none'"},body=asset.body}
   end
   if req.path == "/api/v1/meta" and (req.method == "GET" or req.method == "HEAD") then
      return success(context,{auth_required=options.token~=nil,version=admin.runtime_info().ws_version,capabilities=capabilities()})
   end
   if options.token and req.headers.authorization ~= "Bearer " .. options.token then return failure(context,401,"AUTH_REQUIRED","请输入有效的访问令牌。") end
   if req.headers["x-ws-debug-request"] ~= "1" then return failure(context,403,"REQUEST_HEADER_REQUIRED","缺少 X-WS-Debug-Request: 1。") end
   if req.method == "GET" or req.method == "HEAD" then
      if req.path == "/api/v1/state" then return success(context,{version=admin.runtime_info().ws_version,stats=admin.stats_status(),
         modules=json.array(limited_modules()),capabilities=capabilities(),server={host=options.host,port=bound_port,module_name=module.self(),debug_module_name=module.self()}})
      elseif req.path == "/api/v1/profile" then return success(context,admin.profile({op="status"}))
      elseif req.path == "/api/v1/capabilities" then return success(context,capabilities())
      elseif req.path == "/api/v1/tools" then
         local providers=tools.list()
         for _, raw in ipairs(providers) do
            local provider=raw as {string:any}
            local definitions=provider.tools as {table}
            provider.tools=json.array(definitions)
            for _, value in ipairs(definitions) do
               local definition=value as {string:any}
               local commands=definition.commands as {table}
               definition.commands=json.array(commands)
               for _, entry in ipairs(commands) do
                  local command=entry as {string:any}
                  command.params=json.array(command.params as {table})
               end
               if type(definition.page) == "table" then
                  local page=definition.page as {string:any}
                  page.sections=json.array(page.sections as {table})
               end
            end
         end
         return success(context,{providers=json.array(providers)})
      elseif req.path == "/api/v1/log" then return success(context,admin.log({op=query_op(req.query)})) end
      return failure(context,404,"NOT_FOUND","接口不存在。")
   end
   local content_type = (req.headers["content-type"] or ""):lower()
   if content_type:match("^%s*([^;%s]+)") ~= "application/json" then return failure(context,415,"JSON_REQUIRED","请使用 application/json。") end
   local body = object(req.body)
   identify_target(context,body)
   if req.path == "/api/v1/hot-update" then return failure(context,501,"HOT_UPDATE_UNAVAILABLE","当前引擎尚未实现完整代码热更新；接口已预留，不会自动重启目标。") end
   local ok, result = pcall(execute,req.path,body)
   if not ok then
      local message=tostring(result):sub(1,2048)
      for _, code in ipairs({"ADMIN_INSTANCE_CHANGED","NO_INSTANCE","MODULE_NOT_READY","INSTANCE_ACTION_BUSY","RESTART_BUSY","RESTART_PENDING","MODULE_BUSY","PROFILE_BUSY","DAP_ACTIVE","PROFILE_NOT_FOUND"}) do
         if message:find(code,1,true) then return failure(context,409,code,message,false) end
      end
      if req.path == "/api/v1/tools/call" then
         return failure(context,400,"DEBUG_EXECUTION_FAILED","业务工具执行失败或结果不确定，请先查询业务状态再决定是否重试。",true)
      end
      if req.path == "/api/v1/profile" then
         return failure(context,400,"PROFILE_FAILED","采集请求失败，请检查目标世代、采集时长与会话状态。",false)
      end
      local timed_out=message:find("TIMEOUT",1,true) ~= nil
      return failure(context,timed_out and 504 or 400,timed_out and "OPERATION_RESULT_UNKNOWN" or "OPERATION_FAILED",message,true)
   end
   return success(context,result)
end

--- Process HTTP requests only through a private callback held by this VM.
local function receive(req: Http.Request): Http.Response
   local context=request_context(req)
   local ok, result = pcall(handle,req as P.Request,context)
   if not ok then return failure(context,400,"INVALID_REQUEST",tostring(result):sub(1,2048)) as Http.Response end
   return result as Http.Response
end

--- Start the optional web console on the reusable, VM-local HTTP component.
---@param arguments? table Host/port, token, client limit and allowed hosts; the http_debug section overrides them for this init.
local function init(arguments: table | nil)
   admin.stats_status()
   options=startup_options(arguments)
   server=http.listen({host=options.host,port=options.port,max_clients=options.max_clients,
      max_body_bytes=1048576,max_response_bytes=1048576},receive)
   bound_port=server:status().port
   local url_host=options.host:find(":",1,true) and ("[" .. options.host .. "]") or options.host
   log.info("http_debug","message","http_debug listening","host",options.host,"port",bound_port,"url","http://" .. url_host .. ":" .. tostring(bound_port))
end

--- Only public status is exposed over MQ. HTTP handlers are VM-local callbacks.
---@param command string status.
---@return table result Listener status without credentials.
local function dispatch(command: string): table
   if command ~= "status" then
      record_failure({method="MQ",route="<mq>"},403,"ADMIN_FORBIDDEN","mq",false,module.self())
      error("ADMIN_FORBIDDEN: HTTP handlers are not an MQ interface")
   end
   return {host=options.host,port=bound_port,auth_required=options.token~=nil}
end
return {init=init,dispatch=dispatch}
