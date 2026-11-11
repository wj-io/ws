local http = require("ws.http")
local json = require("json")
local module = require("ws.module")
local log = require("ws.log")
local type H = require("ws.http")
local type T = require("ws.types")

local record Options
   port: integer | nil
end

local server: H.Server
local database: string

local HTML = [=[
<!doctype html>
<html lang="zh-CN">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>WS Redis</title>
<style>
:root { color-scheme: light dark; font-family: ui-sans-serif, system-ui, sans-serif; }
body { margin: 0; background: #f4f6f8; color: #17202a; }
main { max-width: 1080px; margin: 0 auto; padding: 24px; }
h1 { margin: 0 0 4px; font-size: 24px; }
p.hint { margin: 0 0 18px; color: #5b6b7b; }
.panel { background: #fff; border: 1px solid #dbe2ea; border-radius: 12px; padding: 16px; margin-bottom: 16px; }
.grid { display: grid; grid-template-columns: repeat(auto-fit, minmax(160px, 1fr)); gap: 10px; }
label { display: flex; flex-direction: column; gap: 4px; font-size: 13px; color: #425466; }
input, select, textarea { border: 1px solid #c8d2dd; border-radius: 8px; padding: 8px; font: inherit; }
textarea { width: 100%; min-height: 64px; box-sizing: border-box; resize: vertical; font-family: ui-monospace, monospace; }
button { border: 0; border-radius: 8px; padding: 9px 14px; background: #dc2626; color: #fff; font: inherit; cursor: pointer; }
button.secondary { background: #e2e8f0; color: #17202a; }
pre { background: #0f172a; color: #fecaca; border-radius: 10px; padding: 14px; overflow: auto; min-height: 140px; }
</style>
</head>
<body>
<main>
<h1>WS Redis</h1>
<p class="hint">填写连接信息后执行命令。凭据只随本次请求发送到本机 HTTP 服务，不写入页面存储。请勿把此示例暴露到非可信网络。</p>
<p class="hint">web-v2 · 连接默认来自 database.ini；修改后需重启示例并刷新页面</p>
<section class="panel">
<div class="grid">
<label>Host<input id="host" value="127.0.0.1"></label>
<label>Port<input id="port" type="number" value="6379"></label>
<label>Username<input id="username" value=""></label>
<label>Password<input id="password" type="password" value=""></label>
<label>Database<input id="database" type="number" value="0"></label>
<label>Mode<select id="mode"><option value="standalone">standalone</option><option value="cluster">cluster</option></select></label>
<label>Protocol<select id="protocol"><option value="3">RESP3</option><option value="2">RESP2</option></select></label>
<label>Initial nodes<input id="initial_nodes" placeholder="10.0.0.1:6379,10.0.0.2:6379"></label>
</div>
<div class="actions">
<button onclick="ping()">测试连接</button>
<button class="secondary" onclick="stats()">连接池统计</button>
</div>
</section>
<section class="panel">
<div class="grid">
<label>Command<input id="name" value="GET"></label>
<label>Args (JSON array)<input id="args" value='["ws:example:key"]'></label>
</div>
<div class="actions">
<button onclick="run()">执行命令</button>
</div>
</section>
<section class="panel"><pre id="out">等待操作…</pre></section>
</main>
<script>
const $ = id => document.getElementById(id);
function config() {
  const value = {
    mode: $('mode').value,
    protocol: Number($('protocol').value)
  };
  if ($('host').value) value.host = $('host').value;
  if ($('port').value) value.port = Number($('port').value);
  if ($('username').value) value.username = $('username').value;
  if ($('password').value) value.password = $('password').value;
  if ($('database').value !== '') value.database = Number($('database').value);
  if ($('initial_nodes').value) value.initial_nodes = $('initial_nodes').value;
  return value;
}
async function loadConfig() {
  try {
    const response = await fetch('/api/config');
    const value = await response.json();
    if (!value.ok || !value.config) return;
    const c = value.config;
    $('host').value = c.host || '';
    $('port').value = c.port || 6379;
    $('username').value = c.username || '';
    $('database').value = c.database === undefined ? 0 : c.database;
    $('mode').value = c.mode || 'standalone';
    $('protocol').value = c.protocol || 3;
    $('initial_nodes').value = c.initial_nodes || '';
    $('password').value = '';
    $('password').placeholder = c.has_password ? '留空沿用 database.ini 密码' : '';
  } catch (error) { /* keep the form usable if the config endpoint is unavailable */ }
}
loadConfig();
async function post(path, body) {
  const response = await fetch(path, {method: 'POST', headers: {'content-type': 'application/json'}, body: JSON.stringify(body)});
  const text = await response.text();
  try { return JSON.parse(text); }
  catch (error) { return {ok: false, status: response.status, error: 'NON_JSON: ' + text.slice(0, 300)}; }
}
function show(value) { $('out').textContent = JSON.stringify(value, null, 2); }
async function ping() {
  try { show(await post('/api/ping', {config: config()})); }
  catch (error) { show({ok: false, error: String(error)}); }
}
async function stats() {
  try { show(await post('/api/stats', {config: config()})); }
  catch (error) { show({ok: false, error: String(error)}); }
}
async function run() {
  try {
    let args;
    try { args = JSON.parse($('args').value || '[]'); }
    catch (error) { show({ok: false, error: 'ARGS_JSON: ' + String(error)}); return; }
    show(await post('/api/command', {config: config(), name: $('name').value, args: args}));
  } catch (error) { show({ok: false, error: String(error)}); }
}
</script>
</body>
</html>
]=]

local function json_response(status: integer, value: any): H.Response
   local ok, body = pcall(json.encode, value)
   if not ok then
      body = '{"ok":false,"error":"JSON_ENCODE"}'
      status = 500
   end
   return {status=status, headers={["content-type"]="application/json; charset=utf-8"}, body=body}
end

local function call0(target: string, protocol: T.WsProtocol, method: string): any, any
   local ok, value, problem = pcall(module.call, target, protocol, method)
   if not ok then return nil, tostring(value) end
   return value, problem
end

local function call1(target: string, protocol: T.WsProtocol, method: string, argument: T.WsCodecValue): any, any
   local ok, value, problem = pcall(module.call, target, protocol, method, argument)
   if not ok then return nil, tostring(value) end
   return value, problem
end

local function call2(target: string, protocol: T.WsProtocol, method: string, first: T.WsCodecValue, second: T.WsCodecValue): any, any
   local ok, value, problem = pcall(module.call, target, protocol, method, first, second)
   if not ok then return nil, tostring(value) end
   return value, problem
end

local function handle_inner(request: H.Request): H.Response
   if request.method == "GET" and request.path == "/" then
      return {headers={["content-type"]="text/html; charset=utf-8"}, body=HTML}
   end
   if request.method == "GET" and request.path == "/api/config" then
      local config, config_error = call0(database, "lua", "config")
      if config == nil then
         return json_response(400, {ok=false, stage="config", error=config_error})
      end
      return json_response(200, {ok=true, config=config})
   end
   if request.method == "GET" and request.path == "/api/stats" then
      local stats = call0(database, "lua", "stats")
      return json_response(200, {ok=true, stats=stats})
   end
   if request.method == "POST" and (request.path == "/api/command" or request.path == "/api/ping" or
      request.path == "/api/stats") then
      local decoded, problem = pcall(json.decode, request.body)
      if not decoded or not (problem is table) then
         return json_response(400, {ok=false, stage="json", error="INVALID_JSON"})
      end
      local body = problem as {string: any}
      local config = body.config as {string: any} | nil
      if config == nil then
         return json_response(400, {ok=false, stage="config", error="CONFIG_REQUIRED"})
      end
      local configured, configure_error = call1(database, "lua", "configure", config)
      if configured == nil then
         return json_response(400, {ok=false, stage="configure", error=configure_error})
      end
      if request.path == "/api/ping" then
         local alive, ping_error = call0(database, "lua", "ping")
         if alive == nil then
            return json_response(400, {ok=false, stage="ping", error=ping_error})
         end
         return json_response(200, {ok=true})
      end
      if request.path == "/api/stats" then
         local stats = call0(database, "lua", "stats")
         return json_response(200, {ok=true, stats=stats})
      end
      local name = body.name
      if not (name is string) or #name == 0 then
         return json_response(400, {ok=false, stage="command", error="COMMAND_REQUIRED"})
      end
      local args = body.args
      if args ~= nil and not (args is table) then
         return json_response(400, {ok=false, stage="command", error="ARGS_ARRAY_REQUIRED"})
      end
      local command_args = args as T.WsCodecValue
      local value, command_error = call2(database, "lua", "command", name, command_args)
      if value == nil and command_error ~= nil then
         return json_response(400, {ok=false, stage="command", error=command_error})
      end
      if value == nil then value = json.null end
      return json_response(200, {ok=true, value=value})
   end
   return {status=404, headers={["content-type"]="text/plain; charset=utf-8"}, body="not found\n"}
end

local function handle(request: H.Request): H.Response
   local ok, result = pcall(handle_inner, request)
   if not ok then
      log.error("example", "message", "redis web handler failed")
      return json_response(500, {ok=false, stage="handler", error=tostring(result)})
   end
   return result as H.Response
end

local function init(options: Options)
   database = module.load("ws.redis")
   server = http.listen({host="127.0.0.1", port=options.port or 8082, max_clients=16, max_body_bytes=1048576}, handle)
   local status = server:status()
   log.info("example", "message", "redis example listening", "host", status.host, "port", status.port)
end

local function dispatch(command: string): any
   if command == "stats" then local value = call0(database, "lua", "stats"); return value end
   if command == "close_http" then return server:close() end
   error("unknown redis command")
end

return {init=init, dispatch=dispatch}
