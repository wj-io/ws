-- Compatibility example: embedded source, not an independently typed WS file.
local M = {}
function M.label(value)
   return "compat:" .. value
end
return M
