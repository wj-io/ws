local module = require("ws.module")
local admin = require("ws.admin")
local conf = require("ws.conf")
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
      if #result > 16 then error("too many arguments") end
      index = next_index
   end
   return result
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
   return string.format("%s state=%s incarnation=%d active=%d queued=%d sessions=%d mq_charged_bytes=%s desired=%s restart_pending=%s\n",
      info.name, info.state, info.incarnation, info.active, info.queued, info.sessions,
      metric(info.mq_charged_bytes), tostring(info.desired), tostring(info.restart_pending)) ..
      "  stats=" .. tostring(info.stats_enabled) .. " lua_heap_bytes=" .. metric(info.lua_heap_bytes) ..
      " buffer_charged_bytes=" .. metric(info.buffer_charged_bytes) .. " task_cpu_ns=" .. metric(info.task_cpu_ns) .. "\n" ..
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
   if action == "status" or action == "reset" or action == "reload" or action == "file_status" or action == "flush" then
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
      if not session.authenticated then return "auth TOKEN | help | quit\n", false end
      return "help | quit | list [DEFINITION] | status INSTANCE | stats on|off|status\n" ..
         "memory [INSTANCE] | cpu [INTERVAL_MS, 1..10000]\n" ..
         "log status|config|configure FILE|level LEVEL [NAME]|enable on|off [NAME]|mute MS [NAME]|unmute ID|mutes|reset|reload|file_status|flush\n" ..
         "load NAME [ID] | start NAME | stop INSTANCE | restart INSTANCE\n" ..
         "exec INSTANCE -- WS_SOURCE | exec INSTANCE (finish with .end; cancel .abort)\n" ..
         "execfile INSTANCE RELATIVE_PATH\n", false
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
   if verb == "exec" then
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
      arity(arguments, 2, 2, "start NAME")
      return "start accepted " .. module.start(arguments[2]) .. "\n", false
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
