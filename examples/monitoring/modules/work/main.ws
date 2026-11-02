local module = require "ws.module"
local function calculate(count: integer): number
    local sum: number = 0.0
    for i=1,count do sum = sum + math.sqrt(i) end
    return sum
end
return {
    init = function()
        while true do
            calculate(20000)
            module.sleep(5)
        end
    end,
    dispatch = function(count: integer): number return calculate(count) end,
}
