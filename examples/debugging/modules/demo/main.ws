local module = require "ws.module"
local log = require "ws.log"
local record DebugState
    count: integer
    label: string
end
local function increment(state: DebugState): integer
    local previous = state.count
    state.count = previous + 1 -- 直接在此 WS 源码行设置断点，观察局部变量。
    return state.count
end
return {init = function()
    local state: DebugState = {count=0, label="debug-demo"}
    for _ = 1, 120 do
        local count = increment(state)
        log.info(nil, "module", module.self(), "count", count)
        module.sleep(1000)
    end
end}
