local type T = require("ws.types")
local pending: T.WsByteBuf

local function dispatch(operation: string, value: T.WsByteBuf): T.WsByteBuf | boolean
   if operation == "store" then
      pending = value
      return true
   end
   assert(operation == "take")
   local result = pending
   pending = nil
   return result
end

return {dispatch=dispatch}
