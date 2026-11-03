-- Generated native contract: c.counter 1.0.0
-- Contract: fnv1a64:88f0a1c8e0c805cf
-- Generated from explicit trusted native metadata; do not hand-edit.

local module = require("ws.module")
local type __ws_types = require("ws.types")
local type Contract = require("interface")

local record __Budget remaining: integer end
local function __buffer(value:any):boolean
   if not (value is userdata) or (getmetatable(value) as any) ~= "ws.bytebuf" then return false end
   local __open=pcall(function():integer return (value as __ws_types.WsByteBuf):readable_bytes() end)
   return __open
end
local __checks: {string:function(value:any, depth:integer, _seen:{any:boolean}, budget:__Budget):boolean} = {}
local __fields: {string:{string:string}} = {}
__checks["ByteBuf"] = function(value:any, depth:integer, _seen:{any:boolean}, budget:__Budget):boolean
   budget.remaining = budget.remaining - 1
   if budget.remaining < 0 or depth > 48 then return false end
   return __buffer(value)
end
__checks["any"] = function(value:any, depth:integer, _seen:{any:boolean}, budget:__Budget):boolean
   budget.remaining = budget.remaining - 1
   if budget.remaining < 0 or depth > 48 then return false end
   if value == nil or value is boolean or value is string then return true end
   if value is number then return value == value and value ~= math.huge and value ~= -math.huge end
   if value is userdata then return __buffer(value) end
   if depth >= 48 or not (value is table) or getmetatable(value) ~= nil or _seen[value] then return false end
   _seen[value] = true
   local __value = value as {any:any}
   local __valid: boolean = true
   for __key,__item in pairs(__value) do
      if not (__key is string or __key is integer) then __valid=false end
      budget.remaining=budget.remaining-1;if budget.remaining<0 then __valid=false;break end
      if not __checks["any"](__item,depth+1,_seen,budget) then __valid=false;break end
   end
   _seen[value] = nil
   return __valid
end
__checks["integer"] = function(value:any, depth:integer, _seen:{any:boolean}, budget:__Budget):boolean
   budget.remaining = budget.remaining - 1
   if budget.remaining < 0 or depth > 48 then return false end
   return value is integer
end
__checks["string"] = function(value:any, depth:integer, _seen:{any:boolean}, budget:__Budget):boolean
   budget.remaining = budget.remaining - 1
   if budget.remaining < 0 or depth > 48 then return false end
   return value is string
end

local function connect(__native_target:string): Contract.Client
   local __identity = table.pack(module.call(__native_target,"lua","__ws_native_contract"))
   if __identity.n ~= 1 or __identity[1] ~= "fnv1a64:88f0a1c8e0c805cf" then error("NATIVE_CONTRACT_MISMATCH") end
   local __client: Contract.Client = {}
   __client.add = function(__arg1: integer): integer
      local __budget:__Budget={remaining=100000};local __seen:{any:boolean}={}
      if not __checks["integer"](__arg1,0,__seen,__budget) then error("NATIVE_ARGUMENT_TYPE: add.amount") end
      local __values=table.pack(module.call(__native_target,"lua","add",(__arg1 as __ws_types.WsCodecValue)))
      if __values.n < 1 or __values.n > 1 then error("NATIVE_RETURN_ARITY") end
      __budget={remaining=100000};__seen={}
      if not __checks["integer"](__values[1],0,__seen,__budget) then error("NATIVE_RETURN_TYPE: add.value") end
      return (__values[1] as integer)
   end
   __client.get = function(): integer
      local __budget:__Budget={remaining=100000};local __seen:{any:boolean}={}
      local __values=table.pack(module.call(__native_target,"lua","get"))
      if __values.n < 1 or __values.n > 1 then error("NATIVE_RETURN_ARITY") end
      __budget={remaining=100000};__seen={}
      if not __checks["integer"](__values[1],0,__seen,__budget) then error("NATIVE_RETURN_TYPE: get.value") end
      return (__values[1] as integer)
   end
   __client.echo = function(__arg1: __ws_types.WsByteBuf): __ws_types.WsByteBuf
      local __budget:__Budget={remaining=100000};local __seen:{any:boolean}={}
      if not __checks["ByteBuf"](__arg1,0,__seen,__budget) then error("NATIVE_ARGUMENT_TYPE: echo.value") end
      local __values=table.pack(module.call(__native_target,"lua","echo",(__arg1 as __ws_types.WsCodecValue)))
      if __values.n < 1 or __values.n > 1 then error("NATIVE_RETURN_ARITY") end
      __budget={remaining=100000};__seen={}
      if not __checks["ByteBuf"](__values[1],0,__seen,__budget) then error("NATIVE_RETURN_TYPE: echo.value") end
      return (__values[1] as __ws_types.WsByteBuf)
   end
   __client.wait = function(__arg1: integer): integer
      local __budget:__Budget={remaining=100000};local __seen:{any:boolean}={}
      if not __checks["integer"](__arg1,0,__seen,__budget) then error("NATIVE_ARGUMENT_TYPE: wait.delay_ms") end
      local __values=table.pack(module.call(__native_target,"lua","wait",(__arg1 as __ws_types.WsCodecValue)))
      if __values.n < 1 or __values.n > 1 then error("NATIVE_RETURN_ARITY") end
      __budget={remaining=100000};__seen={}
      if not __checks["integer"](__values[1],0,__seen,__budget) then error("NATIVE_RETURN_TYPE: wait.value") end
      return (__values[1] as integer)
   end
   __client.forward = function(__arg1: string, __arg2: integer): integer
      local __budget:__Budget={remaining=100000};local __seen:{any:boolean}={}
      if not __checks["string"](__arg1,0,__seen,__budget) then error("NATIVE_ARGUMENT_TYPE: forward.target") end
      if not __checks["integer"](__arg2,0,__seen,__budget) then error("NATIVE_ARGUMENT_TYPE: forward.amount") end
      local __values=table.pack(module.call(__native_target,"lua","forward",(__arg1 as __ws_types.WsCodecValue),(__arg2 as __ws_types.WsCodecValue)))
      if __values.n < 1 or __values.n > 1 then error("NATIVE_RETURN_ARITY") end
      __budget={remaining=100000};__seen={}
      if not __checks["integer"](__values[1],0,__seen,__budget) then error("NATIVE_RETURN_TYPE: forward.value") end
      return (__values[1] as integer)
   end
   __client.fail = function()
      local __budget:__Budget={remaining=100000};local __seen:{any:boolean}={}
      local __values=table.pack(module.call(__native_target,"lua","fail"))
      if __values.n < 0 or __values.n > 0 then error("NATIVE_RETURN_ARITY") end
      __budget={remaining=100000};__seen={}
      return 
   end
   return __client
end

return { connect=connect }
