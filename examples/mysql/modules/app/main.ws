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
<title>WS MySQL</title>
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
textarea { width: 100%; min-height: 120px; box-sizing: border-box; resize: vertical; }
button { border: 0; border-radius: 8px; padding: 9px 14px; background: #2563eb; color: #fff; font: inherit; cursor: pointer; }
button.secondary { background: #e2e8f0; color: #17202a; }
button:disabled { opacity: .6; cursor: wait; }
.actions { display: flex; gap: 8px; flex-wrap: wrap; margin-top: 12px; }
pre { background: #0f172a; color: #dbeafe; border-radius: 10px; padding: 14px; overflow: auto; min-height: 140px; }
#summary { margin-bottom: 8px; color: #425466; font-size: 13px; }
.table-wrap { max-height: 60vh; overflow: auto; border: 1px solid #dbe2ea; border-radius: 10px; }
table { border-collapse: collapse; width: 100%; font-size: 13px; }
th, td {
  border-bottom: 1px solid #e8edf2;
  padding: 7px 9px;
  text-align: left;
  vertical-align: top;
  white-space: pre-wrap;
  overflow-wrap: anywhere;
  word-break: break-word;
}
thead th { position: sticky; top: 0; z-index: 1; background: #fff; white-space: nowrap; }
th { position: sticky; top: 0; background: #f8fafc; z-index: 1; }
td.null { color: #94a3b8; font-style: italic; }
tr:last-child td { border-bottom: 0; }
h2 { margin: 0 0 10px; font-size: 16px; }
.api-args { min-height: 120px; }
.hint.small { font-size: 12px; margin: 8px 0 0; }
</style>
</head>
<body>
<main>
<h1>WS MySQL</h1>
<p class="hint">填写连接信息后执行 SQL。凭据只随本次请求发送到本机 HTTP 服务，不写入页面存储。请勿把此示例暴露到非可信网络。</p>
<p class="hint">web-v2 · 连接默认来自 database.ini；修改后需重启示例并刷新页面</p>
<section class="panel">
<div class="grid">
<label>Host<input id="host" value="127.0.0.1"></label>
<label>Port<input id="port" type="number" value="3306"></label>
<label>User<input id="user" value="root"></label>
<label>Password<input id="password" type="password" value=""></label>
<label>Database<input id="database" value="test"></label>
<label>Charset<input id="charset" value="utf8mb4"></label>
</div>
<div class="actions">
<button onclick="ping()">测试连接</button>
<button class="secondary" onclick="stats()">连接池统计</button>
</div>
</section>
<section class="panel">
<h2>结构化 API</h2>
<div class="grid">
<label>Method<select id="api-method" onchange="fillTemplate()">
<option>insert</option><option>update</option><option>select</option><option>create_table</option>
</select></label>
<label>Args (JSON array)<textarea id="api-args" class="api-args"></textarea></label>
</div>
<p class="hint small">二进制值写成 {"type":"binary","value":"\u0000\u0001"}；普通字符串直接传。</p>
<div class="actions">
<button onclick="callAPI()">执行结构化 API</button>
<button class="secondary" onclick="fillTemplate()">填入示例</button>
</div>
</section>
<section class="panel">
<label>SQL<textarea id="sql">SELECT 1 AS ok</textarea></label>
<div class="actions">
<button onclick="query()">执行查询</button>
<button class="secondary" onclick="execute()">执行写入</button>
</div>
</section>
<section class="panel"><div id="summary"></div><div id="table-wrap" class="table-wrap"></div><pre id="out" hidden>等待操作…</pre></section>
</main>
<script>
const $ = id => document.getElementById(id);
function config() {
  const value = {};
  if ($('host').value) value.host = $('host').value;
  if ($('port').value) value.port = Number($('port').value);
  if ($('user').value) value.user = $('user').value;
  if ($('password').value) value.password = $('password').value;
  if ($('database').value) value.database = $('database').value;
  if ($('charset').value) value.charset = $('charset').value;
  return value;
}
async function loadConfig() {
  try {
    const response = await fetch('/api/config');
    const value = await response.json();
    if (!value.ok || !value.config) return;
    const c = value.config;
    $('host').value = c.host || '';
    $('port').value = c.port || 3306;
    $('user').value = c.user || '';
    $('database').value = c.database || '';
    $('charset').value = c.charset || 'utf8mb4';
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
function showJSON(value) {
  $('table-wrap').replaceChildren();
  $('summary').textContent = '';
  $('out').hidden = false;
  $('out').textContent = JSON.stringify(value, null, 2);
}
function text(value) {
  if (value === null || value === undefined) return 'NULL';
  if (typeof value === 'object') return JSON.stringify(value);
  const string = String(value);
  if (/[\u0000-\u0008\u000B\u000C\u000E-\u001F\u007F]/.test(string)) {
    let escaped = '';
    for (const ch of string) {
      const code = ch.codePointAt(0);
      escaped += (code < 32 || code === 127)
        ? '\\x' + code.toString(16).padStart(2, '0')
        : ch;
    }
    return escaped;
  }
  return string;
}
function showTable(value) {
  const result = value.result;
  const columns = result.columns;
  const rows = result.rows;
  $('out').hidden = true;
  $('out').textContent = '';
  $('summary').textContent = '返回 ' + rows.length + ' 行' +
    (result.truncated ? '（已截断，请加 LIMIT）' : '');
  const table = document.createElement('table');
  const head = document.createElement('thead');
  const headRow = document.createElement('tr');
  for (const name of columns) {
    const th = document.createElement('th');
    th.textContent = name;
    headRow.appendChild(th);
  }
  head.appendChild(headRow);
  table.appendChild(head);
  const body = document.createElement('tbody');
  for (const row of rows) {
    const tr = document.createElement('tr');
    for (let index = 0; index < columns.length; index += 1) {
      const td = document.createElement('td');
      const cell = row[index];
      if (cell === null || cell === undefined) td.className = 'null';
      td.textContent = text(cell);
      tr.appendChild(td);
    }
    body.appendChild(tr);
  }
  table.appendChild(body);
  $('table-wrap').replaceChildren(table);
}
function show(value) {
  if (value && value.ok && value.result && Array.isArray(value.result.columns) && Array.isArray(value.result.rows)) {
    showTable(value);
    return;
  }
  showJSON(value);
}
const apiTemplates = {
  insert: ['users', [
    {column: 'name', value: 'alice'},
    {column: 'data', type: 'blob', value: '\u0000\u0001'},
    {column: 'note', type: 'null'},
  ]],
  update: ['users', [
    {column: 'name', value: 'bob'},
  ], [
    {column: 'id', value: 1},
  ]],
  select: ['users', ['id', 'name'], [{column: 'id', value: 1}], {max_rows: 100}],
  create_table: ['users_demo', [
    {name: 'id', type: 'bigint', primary: true, auto_increment: true},
    {name: 'name', type: 'varchar(64)', null: false},
    {name: 'data', type: 'blob'},
    {name: 'kind', type: 'varchar(16)', default: 'normal'},
  ], {if_not_exists: true}],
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
async function ping() {
  try { show(await post('/api/ping', {config: config()})); }
  catch (error) { show({ok: false, error: String(error)}); }
}
async function stats() {
  try { show(await post('/api/stats', {config: config()})); }
  catch (error) { show({ok: false, error: String(error)}); }
}
async function query() {
  try { show(await post('/api/query', {config: config(), sql: $('sql').value})); }
  catch (error) { show({ok: false, error: String(error)}); }
}
async function execute() {
  try { show(await post('/api/execute', {config: config(), sql: $('sql').value})); }
  catch (error) { show({ok: false, error: String(error)}); }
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

--- Call the native module and convert raised dispatch errors into values.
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

local function call2(target: string, protocol: T.WsProtocol, method: string, first: T.WsCodecValue,
                    second: T.WsCodecValue): any, any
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

local function call4(target: string, protocol: T.WsProtocol, method: string, first: T.WsCodecValue,
                    second: T.WsCodecValue, third: T.WsCodecValue, fourth: T.WsCodecValue): any, any
   local ok, value, problem = pcall(module.call, target, protocol, method, first, second, third, fourth)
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
   if count == 4 then return call4(target, protocol, method, args[1], args[2], args[3], args[4]) end
   return nil, "TOO_MANY_ARGS"
end

local API_METHODS: {string:boolean} = {insert=true, update=true, select=true, create_table=true}

local function normalize(result: any): any
   local value = result as {string: any}
   local columns = value.columns as {string} | nil
   local rows = value.rows as {any} | nil
   local output: {string: any} = {
      ok=true,
      columns=columns,
      affected_rows=value.affected_rows,
      insert_id=value.insert_id,
      warning_count=value.warning_count,
      info=value.info,
      truncated=value.truncated == true,
   }
   if rows ~= nil and columns ~= nil then
      local data: {any} = {}
      local limit = math.min(#rows, 500)
      for index = 1, limit do
         local row = rows[index] as {string: any}
         local cells: {any} = {}
         for column = 1, #columns do
            local column_name = columns[column] as string
            local cell = row[column_name]
            if cell == nil then cells[column] = json.null else cells[column] = cell end
         end
         data[index] = cells
      end
      output.rows = json.array(data)
      output.truncated = output.truncated or #rows > limit
   end
   return output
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
      if config == nil then
         return json_response(400, {ok=false, stage="config", error="CONFIG_REQUIRED"})
      end
      local configured, configure_error = call1(database, "lua", "configure", config)
      if configured == nil then
         return json_response(400, {ok=false, stage="configure", error=configure_error})
      end
      local value, call_error = call_args(database, "lua", method, args)
      if value == nil and call_error ~= nil then
         return json_response(400, {ok=false, stage="call", error=call_error})
      end
      if value ~= nil and (value is table) then value = normalize(value) end
      return json_response(200, {ok=true, method=method, result=value})
   end
   if request.method == "POST" and (request.path == "/api/query" or request.path == "/api/execute" or
      request.path == "/api/ping" or request.path == "/api/stats") then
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
      local sql = body.sql
      if not (sql is string) or #sql == 0 then
         return json_response(400, {ok=false, stage="sql", error="SQL_REQUIRED"})
      end
      local method = request.path == "/api/execute" and "execute" or "query"
      local options = {max_rows=500, max_bytes=4194304} as T.WsCodecValue
      local result, query_error = call2(database, "lua", method, sql, options)
      if result == nil then
         return json_response(400, {ok=false, stage="query", error=query_error})
      end
      return json_response(200, {ok=true, result=normalize(result)})
   end
   return {status=404, headers={["content-type"]="text/plain; charset=utf-8"}, body="not found\n"}
end

local function handle(request: H.Request): H.Response
   local ok, result = pcall(handle_inner, request)
   if not ok then
      log.error("example", "message", "mysql web handler failed")
      return json_response(500, {ok=false, stage="handler", error=tostring(result)})
   end
   return result as H.Response
end

local function init(options: Options)
   database = module.load("ws.mysql")
   server = http.listen({host="127.0.0.1", port=options.port or 8081, max_clients=16, max_body_bytes=1048576}, handle)
   local status = server:status()
   log.info("example", "message", "mysql example listening", "host", status.host, "port", status.port)
end

local function dispatch(command: string): any
   if command == "stats" then local value = call0(database, "lua", "stats"); return value end
   if command == "close_http" then return server:close() end
   error("unknown mysql command")
end

return {init=init, dispatch=dispatch}
