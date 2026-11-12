local module = require("ws.module")
local admin = require("ws.admin")
local conf = require("ws.conf")
local tools = require("ws.debug")
local json = require("json")
local log = require("ws.log")
local tool_failures: integer
local tool_log_at: integer = -1000

---Reject invalid terminal tool input without logging parameter text.
---@param code string Fixed validation category supplied only by this parser.
local function tool_reject(code: string)
   if tool_failures<math.maxinteger then tool_failures=tool_failures+1 end
   local now=module.now_ms()
   if now-tool_log_at>=1000 then
      tool_log_at=now
      local delivered,accepted=pcall(log.error,"ws.debug","event","operation_failed",
         "operation","telnet.tool","code",code,"failures",tool_failures)
      if not delivered or accepted == nil then
         pcall(function() io.stderr:write("[ws.debug] terminal tool validation failed\n") end)
      end
   end
   error(code)
end
local type T = require("ws.types")
local type P = require("types")

local function word(text: string, first: integer): string | nil, integer, string | nil
   local index = first
   while string.sub(text, index, index):match("[ \t]") do index = index + 1 end
   if index > #text then return nil, index, nil end
   local quote = ""
   local result: {string} = {}
   while index <= #text do
      local char = string.sub(text, index, index)
      if quote == "" and (char == " " or char == "\t") then break end
      if char == "\\" then
         index = index + 1
         if index > #text then return nil, index, "unfinished escape" end
         result[#result + 1] = string.sub(text, index, index)
      elseif char == "\"" or char == "'" then
         if quote == char then quote = ""
         elseif quote == "" then quote = char
         else result[#result + 1] = char end
      else result[#result + 1] = char end
      index = index + 1
   end
   if quote ~= "" then return nil, index, "unterminated quote" end
   return table.concat(result), index, nil
end

local function words(text: string): {string}
   local result: {string} = {}
   local index: integer = 1
   while index <= #text do
      local value, next_index, problem = word(text, index)
      if problem then error(problem) end
      if not (value is string) then break end
      result[#result + 1] = value
      if #result > 64 then error("too many arguments") end
      index = next_index
   end
   return result
end

---Invoke a shared business tool using the displayed instance generation.
---@param arguments {string} Parsed command words, never evaluated as source.
---@return string output Bounded result or validation error for this session.
local function tool_command(arguments: {string}, maximum: integer): string
   if #arguments < 4 then tool_reject("DEBUG_TOOL_USAGE") end
   local rows=tools.list(arguments[2])
   if #rows ~= 1 then tool_reject("DEBUG_PROVIDER_NOT_READY") end
   local provider=rows[1] as {string:any}
   local selected: {string:any} | nil = nil
   for _, raw in ipairs(provider.tools as {table}) do
      local item=raw as {string:any}
      if item.name == arguments[3] then
         for _, command in ipairs(item.commands as {table}) do
            local entry=command as {string:any}
            if entry.name == arguments[4] then selected=entry end
         end
      end
   end
   if not selected then tool_reject("DEBUG_COMMAND_NOT_FOUND") end
   local schema: {string:string} = {}
   for _, raw in ipairs((selected as {string:any}).params as {table}) do
      local parameter=raw as {string:any}
      schema[parameter.name as string]=parameter.type as string
   end
   local values: {string:any} = {}
   local confirmed: boolean
   local index: integer = 5
   while index<=#arguments do
      local key=arguments[index]
      if key == "--confirm" then confirmed=true;index=index+1
      else
         key=key:match("^%-%-(.+)$") or ""
         local kind=schema[key]
         if not kind or index==#arguments or values[key] ~= nil then tool_reject("DEBUG_ARGUMENT_UNKNOWN_OR_MISSING") end
         local value=arguments[index+1]
         if kind == "string" then values[key]=value
         elseif kind == "boolean" then
            if value ~= "true" and value ~= "false" then tool_reject("DEBUG_ARGUMENT_TYPE") end
            values[key]=value == "true"
         else
            local number=tonumber(value)
            if not number then tool_reject("DEBUG_ARGUMENT_TYPE") end
            values[key]=number
         end
         index=index+2
      end
   end
   local result=tools.call(arguments[2],arguments[3],arguments[4],values,
      {expected_incarnation=provider.incarnation,confirmed=confirmed,max_output_bytes=maximum})
   if not result.ok then return "ERROR " .. (result.error or "DEBUG_FAILED") .. "\n" end
   if result.data == nil then return "null\n" end
   return json.encode(result.data) .. "\n"
end

local function arity(arguments: {string}, minimum: integer, maximum: integer, usage: string)
   if #arguments < minimum or #arguments > maximum then error("usage: " .. usage) end
end

local function number(value: string | nil, fallback: integer, maximum: integer): integer
   if value == nil then return fallback end
   local parsed = tonumber(value)
   if not (parsed is integer) or parsed < 1 or parsed > maximum then error("integer argument is outside its allowed range") end
   return parsed as integer
end

local function boolean(value: string | nil): boolean
   if value == "on" or value == "true" then return true end
   if value == "off" or value == "false" then return false end
   error("expected on or off")
end

local function render_item(value: any, depth: integer, budget: {integer}): string
   if budget[1] <= 0 then return "..." end
   budget[1] = budget[1] - 1
   if value is string then
      if #value > 2048 then return string.format("%q", string.sub(value, 1, 2048)) .. "..." end
      return string.format("%q", value)
   elseif value is table then
      if depth >= 4 then return "{...}" end
      local fields: {string} = {}
      local count: integer
      for key, item in pairs(value) do
         count = count + 1
         if count > 32 then fields[#fields + 1] = "..."; break end
         fields[#fields + 1] = tostring(key) .. "=" .. render_item(item, depth + 1, budget)
         if budget[1] <= 0 then fields[#fields + 1] = "..."; break end
      end
      table.sort(fields)
      return "{" .. table.concat(fields, ", ") .. "}"
   end
   return tostring(value)
end

local function render(value: any): string
   return render_item(value, 0, {128})
end

local function sorted_modules(): {T.WsAdminModuleInfo}
   local result = admin.modules()
   table.sort(result, function(left: T.WsAdminModuleInfo, right: T.WsAdminModuleInfo): boolean
      return left.name < right.name
   end)
   return result
end

local function metric(value: integer | nil): string
   if value is integer then return tostring(value) end
   return "n/a"
end

local function status(info: T.WsAdminModuleInfo): string
   return string.format("%s state=%s incarnation=%d active=%d queued=%d sessions=%d mq_charged_bytes=%s desired=%s restart_pending=%s shutdown_pending=%s\n",
      info.name, info.state, info.incarnation, info.active, info.queued, info.sessions,
      metric(info.mq_charged_bytes), tostring(info.desired), tostring(info.restart_pending), tostring(info.shutdown_pending)) ..
      "  stats=" .. tostring(info.stats_enabled) .. " lua_heap_bytes=" .. metric(info.lua_heap_bytes) ..
      " buffer_charged_bytes=" .. metric(info.buffer_charged_bytes) .. " task_cpu_ns=" .. metric(info.task_cpu_ns) .. "\n" ..
      (info.restart_error and ("  restart_error=" .. info.restart_error .. "\n") or "") ..
      (info.shutdown_error and ("  shutdown_error=" .. info.shutdown_error .. "\n") or "") ..
      (info.failure and ("  failure=" .. info.failure .. "\n") or "")
end

local function limited_append(lines: {string}, text: string, limit: integer, size: integer): integer
   local available = math.max(0, limit - size)
   if #text > available then
      lines[#lines + 1] = string.sub(text, 1, available)
      return limit
   end
   lines[#lines + 1] = text
   return size + #text
end

local function listing(definition: string | nil, limit: integer): string
   local lines: {string} = {}
   local size: integer
   for _, info in ipairs(sorted_modules()) do
      if definition == nil or info.definition == definition then
         if size >= limit then lines[#lines + 1] = "\n[output truncated]\n"; break end
         size = limited_append(lines, status(info), limit, size)
      end
   end
   if #lines == 0 then return "no matching instances\n" end
   return table.concat(lines)
end

local function memory(name: string | nil, limit: integer): string
   if not admin.stats_status().enabled then return "stats disabled; use stats on\n" end
   local lines: {string} = {}
   local size: integer
   for _, info in ipairs(sorted_modules()) do
      if name == nil or name == info.name then
         if size >= limit then lines[#lines + 1] = "\n[output truncated]\n"; break end
         size = limited_append(lines, info.name .. " lua_heap_bytes=" .. metric(info.lua_heap_bytes) ..
            " buffer_charged_bytes=" .. metric(info.buffer_charged_bytes) .. " buffer_views=" .. metric(info.buffer_views) ..
            " buffer_pins=" .. metric(info.buffer_pins) .. " mq_charged_bytes=" .. metric(info.mq_charged_bytes) ..
            " net_sockets=" .. metric(info.net_sockets) ..
            " net_pending=" .. metric(info.net_pending) .. " net_write_bytes=" .. metric(info.net_write_bytes) .. "\n", limit, size)
      end
   end
   if #lines == 0 then return "NO_INSTANCE\n" end
   return table.concat(lines)
end

local function cpu(interval: integer, limit: integer): string
   local initial_state = admin.stats_status()
   if not initial_state.enabled then return "stats disabled; use stats on\n" end
   local before: {string: T.WsAdminModuleInfo} = {}
   for _, info in ipairs(admin.modules()) do before[info.name] = info end
   module.sleep(interval)
   local final_state = admin.stats_status()
   if not final_state.enabled or final_state.generation ~= initial_state.generation then return "STATS_RESET; retry after stats on\n" end
   local lines: {string} = {"CPU: one core = 100%; WS task execution only\n"}
   local size: integer = #lines[1]
   for _, info in ipairs(sorted_modules()) do
      if size >= limit then lines[#lines + 1] = "\n[output truncated]\n"; break end
      local previous = before[info.name]
      local percent = "n/a"
      if previous and previous.incarnation ~= info.incarnation then percent = "INCARNATION_CHANGED"
      elseif previous and (previous.stats_generation ~= info.stats_generation or info.stats_generation ~= initial_state.generation or not info.stats_enabled) then percent = "STATS_RESET"
      elseif previous and previous.cpu_available and info.cpu_available then
         local elapsed = info.sampled_at_ns as integer
         elapsed = elapsed - (previous.sampled_at_ns as integer)
         local used = (info.task_cpu_ns as integer) - (previous.task_cpu_ns as integer)
         if elapsed > 0 and used >= 0 then percent = string.format("%.2f%%", used * 100.0 / elapsed) end
      end
      size = limited_append(lines, info.name .. " cpu=" .. percent .. " cumulative_ns=" .. metric(info.task_cpu_ns) .. "\n", limit, size)
   end
   return table.concat(lines)
end

local function exec_result(result: T.WsAdminExecResult): string
   local lines: {string} = {result.output}
   if #result.output > 0 and string.sub(result.output, -1) ~= "\n" then lines[#lines + 1] = "\n" end
   if result.ok then
      for index, value in ipairs(result.values) do lines[#lines + 1] = "return[" .. tostring(index) .. "]=" .. value .. "\n" end
      lines[#lines + 1] = "OK incarnation=" .. tostring(result.incarnation) .. "\n"
   else lines[#lines + 1] = "ERROR " .. (result.error or "execution failed") .. "\n" end
   if result.truncated then lines[#lines + 1] = "[execution output truncated]\n" end
   return table.concat(lines)
end

local function log_configuration(path: string): table
   local extension = path:lower():match("%.([a-z]+)$")
   if extension ~= "yaml" and extension ~= "yml" and extension ~= "ini" then
      error("log configure requires a .yaml, .yml or .ini data file")
   end
   -- values() is an independent clone. The close binding releases the file on
   -- success and on errors before the snapshot reaches the logger.
   local file <close> = assert(conf.open(path, {max_bytes=65536})) as T.WsConfigFile
   return assert(file:values()) as table
end

local function log_command(arguments: {string}): string
   local action = arguments[2] or "status"
   local request: {string: any} = {}
   if action == "status" or action == "reset" or action == "reload" or action == "config_status" or action == "flush" then
      arity(arguments, 1, 2, "log " .. action)
      request.op = action
   elseif action == "config" then arity(arguments, 2, 2, "log config"); request.op = "get_config"
   elseif action == "configure" then
      arity(arguments, 3, 3, "log configure FILE.yaml|FILE.yml|FILE.ini")
      request.op = "configure"
      request.config = log_configuration(arguments[3])
   elseif action == "mutes" then arity(arguments, 2, 2, "log mutes"); request.op = "list_mutes"
   elseif action == "level" then
      arity(arguments, 3, 4, "log level LEVEL [NAME]")
      request.op = arguments[4] and "set_name_level" or "set_level"
      request.level = arguments[3]
      request.name = arguments[4]
   elseif action == "enable" then
      arity(arguments, 3, 4, "log enable on|off [NAME]")
      request.op = arguments[4] and "set_name_enabled" or "set_enabled"
      request.enabled = boolean(arguments[3])
      request.name = arguments[4]
   elseif action == "mute" then
      arity(arguments, 3, 4, "log mute MS [NAME]")
      request.op = "mute"
      request.duration_ms = number(arguments[3], 0, 86400000)
      local rule: {string: any} = {}
      if arguments[4] then rule.name = arguments[4] end
      request.rule = rule
   elseif action == "unmute" then
      arity(arguments, 3, 3, "log unmute ID")
      request.op = "unmute"
      request.id = number(arguments[3], 0, math.maxinteger)
   else error("unknown log action") end
   return render(admin.log(request)) .. "\n"
end

local function clear_multiline(session: P.Session)
   session.multiline_target = nil
   session.multiline_lines = {}
   session.multiline_bytes = 0
end

local record HelpTopic
   name: string
   syntax: string
   summary: string
   details: string
   public: boolean
end

local help_topics: {HelpTopic} = {
   {name="help",syntax="help [COMMAND]",summary="列出命令，或查看指定命令的详细用法。",public=true,
      details=[[COMMAND 可省略，默认显示命令总览；指定时只显示该命令的参数、默认值和示例。
命令名区分大小写，使用小写。未认证时只开放 help、auth、quit 的帮助。
示例：help；help log；help exec；help help。
帮助只查询说明，不执行被查询的命令，也不会开启统计或改变会话认证。]]},
   {name="auth",syntax="auth TOKEN",summary="使用启动时配置的 token 认证当前连接。",public=true,
      details=[[TOKEN 为必填字符串，与首次加载 telnet_debug 时配置的 1..4096 字节 token 精确匹配；带空格时须引用。
连续 3 次认证失败会关闭连接；成功只作用于当前会话。已认证时返回 already authenticated。
默认未配置 token 的 loopback 终端已认证；非 loopback 启动要求至少 16 字节 token。
示例：auth YOUR_TOKEN。
不会在帮助、日志或命令响应中显示真实 token；Telnet 本身是明文协议。]]},
   {name="quit",syntax="quit",summary="断开当前终端连接，保留框架和其他会话。",public=true,
      details=[[无需参数，也无需认证。返回 bye 后关闭本连接，不停止进程或业务 module。
示例：quit。
多行 exec 收集期间输入的 quit 是源码；先单独输入 .abort 返回命令提示符。]]},
   {name="list",syntax="list [DEFINITION]",summary="查看全部实例，或按定义名称筛选实例。",public=false,
      details=[[DEFINITION 可省略，默认列出当前进程全部已登记实例；指定时精确匹配定义名。
定义名如 room，实例名如 room#7；按实例查询请用 status。
包含 READY、启动/关闭中和保留的 CLOSED/FAILED 记录；没有匹配时返回 no matching instances。
示例：list；list room；list ws.counter。
即时状态快照，不等待实例状态变化；附加 CPU/内存指标需要先 stats on。]]},
   {name="status",syntax="status INSTANCE",summary="查询精确实例状态、世代和生命周期诊断。",public=false,
      details=[[INSTANCE 必填，为精确实例名，如 app 或 room#7；不存在时返回 NO_INSTANCE。
显示 state、incarnation、活跃任务、MQ、等待会话、desired、restart_pending 和 shutdown_pending。
restart_error 是准备/启动诊断；shutdown_error 独立保留最近关闭错误，新 READY 不会清除它。
示例：status room#7；status ws.counter。
返回即时快照；restart accepted 不代表完成，继续查询 pending、state 和 incarnation。]]},
   {name="stats",syntax="stats [on|off|status]",summary="开启、关闭或查询进程资源统计。",public=false,
      details=[[子命令可省略，默认 status；on 开启、off 关闭。布尔参数同时接受 true / false。
统计默认关闭，不随终端加载自动开启；开关作用于整个进程，而非当前会话。
返回 enabled、generation 等当前状态；关闭后 memory/cpu 提示 stats disabled。
示例：stats；stats on；stats off。
开启会增加采集成本；重新开启建立新统计代，不能把不同统计代的 CPU 差值相减。]]},
   {name="memory",syntax="memory [INSTANCE]",summary="查看 Lua 堆、ByteBuf、MQ 和网络资源。",public=false,
      details=[[INSTANCE 可省略，默认列出全部实例；指定时精确匹配实例名，没有匹配时返回 NO_INSTANCE。
前提：stats on；统计关闭时只提示启用操作，不自动开启。
字节指标单位为 bytes，连接、视图、pin、待处理操作是数量；不代表进程全部 RSS。
示例：memory；memory room#7。
即时读取统计快照；输出受终端 max_output_bytes 限制。]]},
   {name="cpu",syntax="cpu [INTERVAL_MS]",summary="等待一段采样间隔，计算各实例任务 CPU 占比。",public=false,
      details=[[INTERVAL_MS 可省略，默认 1000 毫秒；必须为 1..10000 的整数。
前提：stats on；等待时仅挂起本会话任务，同一 worker 继续运行其他任务。
一个核心为 100%，只计 WS 任务执行时间，不计全部进程/内核时间；不重置累计计数。
统计代改变显示 STATS_RESET；实例世代变化显示 INCARNATION_CHANGED；不可用显示 n/a。
示例：cpu；cpu 200。]]},
   {name="log",syntax="log [SUBCOMMAND ...]",summary="管理进程日志等级、开关、配置和临时屏蔽。",public=false,
      details=[[省略子命令默认 status。以下操作复用原生日志配置与控制协议：
  log status             查询计数、覆盖和屏蔽状态。
  log config             查询当前有效配置。
  log level LEVEL [NAME] 设置总等级，或指定日志名等级；LEVEL=debug|info|warn|error。
  log enable on|off [NAME] 设置总开关，或指定日志名开关；也接受 true|false。
  log configure FILE     读取 .yaml/.yml/.ini，最多 64 KiB，验证成功后提交配置。
  log mute MS [NAME]     立即屏蔽 1..86400000 毫秒，到期自动恢复；省略 NAME 匹配全部日志。
  log unmute ID          解除 mutes 返回的正整数规则 ID。
  log mutes              查看尚未过期的屏蔽规则和剩余时间。
  log reset              清除运行时配置覆盖，恢复启动配置基线。
  log reload             重新读取全局 [log] 配置段。
  log config_status        查看已应用的日志配置段状态。
  log flush              检查并刷新日志输出，不等同于 fsync。
level/enable 省略 NAME 控制全局；NAME 为引号空串时只控制默认日志 default。
FILE 相对可信运行配置目录解析，也允许绝对路径；与 execfile 的脚本根不同，不执行配置代码。
示例：log level warn；log level debug "audit"；log level warn ""；log mute 60000 "audit"；log configure conf/log.yaml。
操作作用于整个进程；失败保留原有效配置，不会因为查询帮助执行任何日志操作。]]},
   {name="tools",syntax="tools [INSTANCE]",summary="列出业务工具、参数及实例世代。",public=false,
      details="通过 ws.debug 统一注册；无需业务模块分别实现终端与网页。示例：tools app。"},
   {name="tool",syntax="tool INSTANCE TOOL COMMAND [--key VALUE] [--confirm]",summary="执行已注册的业务工具。",public=false,
      details="参数按注册类型检查，boolean写true/false；有副作用命令需要--confirm。不自动重试。示例：tool app cache stats。"},
   {name="history",syntax="history clear",summary="清除当前连接的命令历史。",public=false,
      details="上下键浏览本连接最近100条/64KiB命令；auth与exec源码不记录，不写磁盘。"},
   {name="load",syntax="load NAME [ID]",summary="加载目录中的 C/WS 具名 module，并等待 READY。",public=false,
      details=[[NAME 必填，如 c.counter、ws.counter 或 ws.http_server；不是任意文件路径。
ID 可省略，遵循已登记的实例模式；多例省略 ID 自动编号。指定 ID 必须是正整数并使用 multiple 模式。
本命令不提供启动参数或其它 load 选项；初始化沿用定义和首次配置的默认参数。
成功返回 READY 加精确实例名；可 yield 等待初始化。默认等待预算为运行配置 call_timeout_ms。
超时结束等待，不保证取消已开始初始化；不会重放。同名单例重复加载复用；CLOSED/FAILED 记录请用 restart。
示例：load ws.counter；load ws.counter 7；load c.counter。]]},
   {name="start",syntax="start NAME [INSTANCE]",summary="启动已定义模块；多例可指定实例名称。",public=false,
      details=[[NAME 必填，为已登记的定义名；不搜索文件系统。支持单例与多例。
返回 start accepted 只表示接纳，不等待 init 完成；已保留的 CLOSED/FAILED 实例请用 restart。
多例省略INSTANCE自动生成NAME#N；指定名称必须全局唯一，不能覆盖已保留记录。
使用原定义参数，不接受新源码路径、编号或启动参数；需要创建目录 module 时使用 load。
示例：start config；start worker worker-east；status worker-east。
启动失败需从后续 state/failure 观察，不能把 accepted 当作 READY。]]},
   {name="stop",syntax="stop INSTANCE",summary="请求停止精确实例，取消尚未提交的重启准备。",public=false,
      details=[[INSTANCE 必填，如 room#7。返回 stop accepted 只表示接纳，不代表已排空或关闭。
存在 shutdown 回调时按预算执行关闭；无回调的普通 stop 保留排空语义。
停止会清除自动重启意图；未提交准备被取消后可见 RESTART_CANCELLED。
示例：stop room#7；status room#7。
查询 shutdown_pending、state、shutdown_error 确认结果。停止本 telnet module 会断开当前连接。]]},
   {name="restart",syntax="restart INSTANCE",summary="保留编号和原参数，异步准备新代码并重建 VM。",public=false,
      details=[[INSTANCE 必填，为 READY/STARTING/QUIESCING/CLOSED/FAILED 的精确实例名；pending 时拒绝重复请求。
返回 restart accepted 只表示接纳。准备时旧 READY 继续服务；准备失败旧 VM 不变，记录 restart_error。
来源由可信 restart_sources 或已发布 current 决定；本命令不接收源码根或输出路径。
保留实例名称、编号和最初启动参数；旧 shutdown/VM 完整退出后才运行新 init，旧状态和协程不保留。
关闭回调失败/超时强制旧关后继续，shutdown_error 独立保留；新 init 失败会进入 FAILED。
示例：restart room#7；status room#7。
以 restart_pending/state/incarnation 和诊断判定完成，不把重启当作保留状态的热更新；重启本终端会断线。]]},
   {name="exec",syntax="exec INSTANCE [-- WS_SOURCE]",summary="直接在目标 VM 执行单行或多行 WS 代码。",public=false,
      details=[[INSTANCE 必填，为精确 READY 实例。带 -- 加空白时，其后源码原样执行，不再按终端参数分词。
省略 -- 和源码进入多行收集：单独一行 .end 执行，.abort 放弃；期间其他命令文本也当源码。
源码最多 64 KiB，单行还受 max_line_bytes 限制。默认超时 1000ms、指令上限 1000000、活动 Lua 分配预算 8MiB。
打印和返回值共享当前 max_output_bytes；本命令不接受预算开关，print 默认仅捕获到终端响应。
示例：exec room#7 -- local m=require("ws.module"); print(m.self()); return 6*7
多行示例：exec room#7，然后输入 return 42，最后单独输入 .end。
等待时可 yield；显示输出、返回值、OK incarnation 或 ERROR。错误/超时不回滚状态或外部副作用。
执行保留目标自身权限，不转交管理权限；不能直接读取业务函数既有 local/upvalue。]]},
   {name="execfile",syntax="execfile INSTANCE RELATIVE_PATH",summary="读取受控脚本文件，在指定目标 VM 中执行。",public=false,
      details=[[INSTANCE 和 RELATIVE_PATH 必填。读取 admin_script_root 内普通 .ws 文件，最多 64 KiB，不执行测试/生成脚本。
admin_script_root 默认可信配置目录；无配置启动时为调用 cwd。不是终端所在源码目录，拒绝越界/逃逸路径。
执行环境、默认 1000ms / 1000000 指令 / 8MiB 活动分配预算、输出限制及错误语义同 exec。
示例：execfile room#7 tools/inspect.ws；execfile app "tools/inspect state.ws"。
可 yield 等待结果，失败不回滚既有副作用。直接输入 exec 不需要预先准备文件或脚本目录。]]},
}

---Render discoverable command help without executing an administrative action.
---@param arguments string[] Parsed help plus zero or one command name.
---@param authenticated boolean Whether this terminal session has authenticated.
---@param options P.Options Current terminal limits; never print its token.
---@return string text Plain text bounded by the terminal output encoder.
local function help_text(arguments: {string}, authenticated: boolean, options: P.Options): string
   arity(arguments, 1, 2, "help [COMMAND]")
   local name = arguments[2]
   if name == nil then
      local lines: {string} = {"命令总览（help COMMAND 查看详细用法）\n"}
      for _, topic in ipairs(help_topics) do
         if authenticated or topic.public then lines[#lines + 1] = "  " .. topic.syntax .. "\n    " .. topic.summary .. "\n" end
      end
      if not authenticated then lines[#lines + 1] = "AUTH_REQUIRED：认证后可查看和使用管理命令；输入 help auth。\n" end
      return table.concat(lines)
   end
   for _, topic in ipairs(help_topics) do
      if topic.name == name then
         if not authenticated and not topic.public then return "AUTH_REQUIRED; use auth TOKEN (help auth)\n" end
         local text = topic.syntax .. "\n" .. topic.summary .. "\n\n" .. topic.details .. "\n"
         text = text .. (topic.public and "权限：无需认证即可查询此命令帮助。\n" or "权限：需认证的管理会话；操作仍遵守目标 VM 和运行时权限。\n")
         if name == "load" then text = text .. "ID 范围：1.." .. tostring(math.maxinteger) .. "。\n" end
         if name == "exec" or name == "execfile" then
            text = text .. "当前终端 max_output_bytes=" .. tostring(options.max_output_bytes) .. " bytes，max_line_bytes=" .. tostring(options.max_line_bytes) .. " bytes。\n"
         end
         return text .. "普通参数支持单/双引号和反斜杠转义，不做 shell 或变量展开；更多命令输入 help。\n"
      end
   end
   return "unknown help topic: " .. name .. "; use help to list supported commands\n"
end

local function handle(session: P.Session, line: string, options: P.Options): string, boolean
   if session.multiline_target then
      if line == ".abort" then clear_multiline(session); return "aborted\n", false end
      if line == ".end" then
         local target = session.multiline_target as string
         local source = table.concat(session.multiline_lines, "\n")
         clear_multiline(session)
         return exec_result(admin.exec(target, source, {max_output_bytes=options.max_output_bytes})), false
      end
      if session.multiline_bytes + #line + 1 > 65536 then
         clear_multiline(session)
         return "SOURCE_LIMIT (64 KiB); aborted\n", false
      end
      session.multiline_lines[#session.multiline_lines + 1] = line
      session.multiline_bytes = session.multiline_bytes + #line + 1
      return "", false
   end
   local verb, after_verb, problem = word(line, 1)
   if problem then error(problem) end
   if not verb or verb == "" then return "", false end
   if verb == "quit" then return "bye\n", true end
   if verb == "help" then
      return help_text(words(line), session.authenticated, options), false
   end
   if verb == "auth" then
      if session.authenticated then return "already authenticated\n", false end
      local arguments = words(line)
      if #arguments == 2 and arguments[2] == options.token then
         session.authenticated = true
         return "authenticated\n", false
      end
      session.auth_failures = session.auth_failures + 1
      return "authentication failed\n", session.auth_failures >= 3
   end
   if not session.authenticated then return "AUTH_REQUIRED; use auth TOKEN\n", false end
   if verb == "tools" then
      local arguments=words(line)
      if #arguments>2 then error("usage: tools [INSTANCE]") end
      return json.encode(tools.list(arguments[2])) .. "\n",false
   elseif verb == "tool" then return tool_command(words(line),options.max_output_bytes),false
   elseif verb == "exec" then
      local target, next_index, target_error = word(line, after_verb)
      if target_error then error(target_error) end
      if not target or target == "" then error("usage: exec INSTANCE [-- WS_SOURCE]") end
      local rest = string.sub(line, next_index)
      local separator_start, separator_end = rest:find("^[ \t]*%-%-[ \t]")
      if separator_start then
         local source = string.sub(rest, (separator_end as integer) + 1)
         return exec_result(admin.exec(target, source, {max_output_bytes=options.max_output_bytes})), false
      elseif rest:match("^[ \t]*$") then
         session.multiline_target = target
         session.multiline_lines = {}
         session.multiline_bytes = 0
         return "enter WS source; .end executes, .abort cancels (64 KiB maximum)\n", false
      end
      error("usage: exec INSTANCE -- WS_SOURCE")
   end
   local arguments = words(line)
   if verb == "list" then
      arity(arguments, 1, 2, "list [DEFINITION]")
      return listing(arguments[2], options.max_output_bytes), false
   elseif verb == "status" then
      arity(arguments, 2, 2, "status INSTANCE")
      local info = admin.status(arguments[2])
      return info and status(info) or "NO_INSTANCE\n", false
   elseif verb == "stats" then
      arity(arguments, 1, 2, "stats on|off|status")
      local action = arguments[2] or "status"
      if action ~= "status" then admin.set_stats(boolean(action)) end
      return render(admin.stats_status()) .. "\n", false
   elseif verb == "memory" then
      arity(arguments, 1, 2, "memory [INSTANCE]")
      return memory(arguments[2], options.max_output_bytes), false
   elseif verb == "cpu" then
      arity(arguments, 1, 2, "cpu [INTERVAL_MS]")
      return cpu(number(arguments[2], 1000, 10000), options.max_output_bytes), false
   elseif verb == "log" then return log_command(arguments), false
   elseif verb == "load" then
      arity(arguments, 2, 3, "load NAME [ID]")
      local loaded: string
      if arguments[3] then loaded = module.load(arguments[2], {instance_mode="multiple", id=number(arguments[3], 0, math.maxinteger)})
      else loaded = module.load(arguments[2]) end
      return "READY " .. loaded .. "\n", false
   elseif verb == "start" then
      arity(arguments, 2, 3, "start NAME [INSTANCE]")
      return "start accepted " .. module.start(arguments[2],arguments[3]) .. "\n", false
   elseif verb == "stop" then
      arity(arguments, 2, 2, "stop INSTANCE")
      module.stop(arguments[2])
      return "stop accepted " .. arguments[2] .. "\n", false
   elseif verb == "restart" then
      arity(arguments, 2, 2, "restart INSTANCE")
      return "restart accepted " .. module.restart(arguments[2]) .. "\n", false
   elseif verb == "execfile" then
      if #arguments ~= 3 then error("usage: execfile INSTANCE RELATIVE_PATH") end
      return exec_result(admin.exec_file(arguments[2], arguments[3], {max_output_bytes=options.max_output_bytes})), false
   end
   return "unknown command; use help\n", false
end

return {handle=handle, clear_multiline=clear_multiline}
