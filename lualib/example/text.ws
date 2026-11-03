local native = require("example.native")

local function greet(name: string): string
   return "hello " .. name .. " (" .. tostring(native.add(1, 1)) .. ")"
end

return { greet = greet }
