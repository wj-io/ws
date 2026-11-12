local module = require("ws.module")
local tools = require("ws.debug")

local cache: {string:string} = {hello="world",user="demo"}

---Return cache metrics from this VM; both debug transports call this function.
---@param _args table Empty validated parameters.
---@return table metrics Current count and owning instance.
local function stats(_args: table): table
   local count: integer
   for _ in pairs(cache) do count=count+1 end
   return {entries=count,instance=module.self()}
end

---List cache contents as rows for the declared Web table and Telnet JSON output.
---@param _args table Empty validated parameters.
---@return table rows A copied list, never a live reference to the cache.
local function items(_args: table): table
   local rows: {table} = {}
   for key,value in pairs(cache) do rows[#rows+1]={key=key,value=value} end
   return rows
end

---Remove a cache entry after explicit confirmation by the management client.
---@param args table Validated required string key.
---@return table result Whether an entry existed.
local function evict(args: table): table
   local input=args as {string:any}
   local key=input.key as string
   local existed=cache[key] ~= nil
   cache[key]=nil
   return {removed=existed,key=key}
end

---Register business tools before loading either optional debug transport.
local function init()
   tools.register({name="cache",title="示例缓存",commands={
      {name="stats",summary="查看缓存统计",handler=stats},
      {name="items",summary="列出缓存条目",handler=items},
      {name="evict",summary="移除指定缓存",mutating=true,confirm="确认移除该缓存？",
         params={{name="key",type="string",required=true,description="缓存键"}},handler=evict},
   },page={title="缓存调试",sections={
      {type="metrics",command="stats"},{type="table",command="items"},{type="form",command="evict"},
   }}})
   module.load("ws.telnet_debug")
   module.load("ws.http_debug")
end
return {init=init}
