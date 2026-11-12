local module=require("ws.module")
---Reply from this independent instance; its runtime name need not equal the definition.
---@param command string Diagnostic operation.
---@return string name Exact instance name.
local function dispatch(command: string): string
   assert(command == "who")
   return module.self()
end
return {dispatch=dispatch}
