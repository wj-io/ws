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
h2 { margin: 0 0 10px; font-size: 16px; }
.api-args { min-height: 110px; }
.hint.small { font-size: 12px; margin: 8px 0 0; }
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
<p class="hint small">standalone 支持 RESP2/RESP3；RESP3 需要 Redis 6+。cluster 当前固定 RESP2。</p>
<div class="actions">
<button onclick="ping()">测试连接</button>
<button class="secondary" onclick="stats()">连接池统计</button>
</div>
</section>
<section class="panel">
<h2>高层 API</h2>
<div class="grid">
<label>Method<select id="api-method" onchange="fillTemplate()">
<option>get</option><option>set</option><option>del</option><option>exists</option>
<option>expire</option><option>ttl</option><option>incr</option>
<option>hget</option><option>hset</option><option>hgetall</option><option>hdel</option>
<option>hexpire</option><option>hpexpire</option><option>hexpireat</option><option>hpexpireat</option><option>httl</option><option>hpttl</option><option>hpersist</option>
<option>lpush</option><option>rpush</option><option>lpop</option><option>rpop</option><option>lrange</option><option>llen</option>
<option>sadd</option><option>srem</option><option>smembers</option><option>sismember</option><option>scard</option>
<option>zadd</option><option>zrem</option><option>zscore</option><option>zrange</option><option>zcard</option>
</select></label>
<label>Args (JSON array)<textarea id="api-args" class="api-args"></textarea></label>
</div>
<p class="hint small">二进制值写成 {"type":"binary","value":"\u0000\u0001"}。读取可传 {"with_ttl":true} 返回 ttl；hset 字段可带 ttl，options 可给默认 ttl。</p>
<div class="actions">
<button onclick="callAPI()">执行高层 API</button>
<button class="secondary" onclick="fillTemplate()">填入示例</button>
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
const apiTemplates = {
  get: ['ws:example:key', {with_ttl: true}],
  set: ['ws:example:key', 'value', {ex: 60}],
  del: ['ws:example:key'],
  exists: ['ws:example:key'],
  expire: ['ws:example:key', 60, {nx: true}],
  ttl: ['ws:example:key'],
  incr: ['ws:counter', 1],
  hget: ['ws:hash', 'field', {with_ttl: true}],
  hset: ['ws:hash', [{field: 'name', value: 'alice'}, {field: 'data', value: {type: 'binary', value: '\u0000\u0001'}, ttl: 120}], {ttl: 60}],
  hgetall: ['ws:hash', {with_ttl: true}],
  hdel: ['ws:hash', ['field']],
  hexpire: ['ws:hash', 60, ['name'], {nx: true}],
  hpexpire: ['ws:hash', 60000, ['name']],
  hexpireat: ['ws:hash', 2000000000, ['name']],
  hpexpireat: ['ws:hash', 2000000000000, ['name']],
  httl: ['ws:hash', ['name']],
  hpttl: ['ws:hash', ['name']],
  hpersist: ['ws:hash', ['name']],
  lpush: ['ws:list', ['a', 'b']],
  rpush: ['ws:list', ['c']],
  lpop: ['ws:list', 1],
  rpop: ['ws:list', 1],
  lrange: ['ws:list', 0, -1],
  llen: ['ws:list'],
  sadd: ['ws:set', ['a', 'b']],
  srem: ['ws:set', ['a']],
  smembers: ['ws:set'],
  sismember: ['ws:set', 'a'],
  scard: ['ws:set'],
  zadd: ['ws:zset', [{score: 1.5, member: 'alice'}, {score: 2, member: 'bob'}]],
  zrem: ['ws:zset', ['alice']],
  zscore: ['ws:zset', 'alice'],
  zrange: ['ws:zset', 0, -1],
  zcard: ['ws:zset'],
};
function fillTemplate() {
  const method = $('api-method').value;
  $('api-args').value = JSON.stringify(apiTemplates[method] || [], null, 2);
}
fillTemplate();
async function callAPI() {
  try {
    let args;
    try { args = JSON.parse($('api-args').value || '[]'); }
    catch (error) { show({ok: false, error: 'ARGS_JSON: ' + String(error)}); return; }
    show(await post('/api/call', {config: config(), method: $('api-method').value, args: args}));
  } catch (error) { show({ok: false, error: String(error)}); }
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

local function call3(target: string, protocol: T.WsProtocol, method: string, first: T.WsCodecValue,
                    second: T.WsCodecValue, third: T.WsCodecValue): any, any
   local ok, value, problem = pcall(module.call, target, protocol, method, first, second, third)
   if not ok then return nil, tostring(value) end
   return value, problem
end

local function call_args(target: string, protocol: T.WsProtocol, method: string,
                         args: {T.WsCodecValue}): any, any
   local count = #args
   if count == 0 then return call0(target, protocol, method) end
   if count == 1 then return call1(target, protocol, method, args[1]) end
   if count == 2 then return call2(target, protocol, method, args[1], args[2]) end
   if count == 3 then return call3(target, protocol, method, args[1], args[2], args[3]) end
   return nil, "TOO_MANY_ARGS"
end

local API_METHODS: {string:boolean} = {
   get=true, set=true, del=true, exists=true, expire=true, ttl=true, incr=true,
   hget=true, hset=true, hgetall=true, hdel=true,
   hexpire=true, hpexpire=true, hexpireat=true, hpexpireat=true,
   httl=true, hpttl=true, hpersist=true,
   lpush=true, rpush=true, lpop=true, rpop=true, lrange=true, llen=true,
   sadd=true, srem=true, smembers=true, sismember=true, scard=true,
   zadd=true, zrem=true, zscore=true, zrange=true, zcard=true,
}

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
   if request.method == "POST" and request.path == "/api/call" then
      local decoded, problem = pcall(json.decode, request.body)
      if not decoded or not (problem is table) then
         return json_response(400, {ok=false, stage="json", error="INVALID_JSON"})
      end
      local body = problem as {string: any}
      local method = body.method
      if not (method is string) or API_METHODS[method] ~= true then
         return json_response(400, {ok=false, stage="call", error="METHOD_NOT_ALLOWED"})
      end
      local raw_args = body.args
      local args: {T.WsCodecValue}
      if raw_args == nil then
         args = {}
      elseif raw_args is {any} then
         args = raw_args as {T.WsCodecValue}
      else
         return json_response(400, {ok=false, stage="call", error="ARGS_ARRAY_REQUIRED"})
      end
      if #args > 8 then
         return json_response(400, {ok=false, stage="call", error="ARGS_ARRAY_REQUIRED"})
      end
      local config = body.config as {string: any} | nil
      if config ~= nil then
         local configured, configure_error = call1(database, "lua", "configure", config)
         if configured == nil then
            return json_response(400, {ok=false, stage="configure", error=configure_error})
         end
      end
      local value, call_error = call_args(database, "lua", method, args)
      if value == nil and call_error ~= nil then
         return json_response(400, {ok=false, stage="call", error=call_error})
      end
      if value == nil then value = json.null end
      return json_response(200, {ok=true, method=method, value=value})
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
