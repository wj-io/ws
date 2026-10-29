local module = require "runtime.module"

local function init()
    local first = module.call("room", "lua", "who")
    local second = module.call("room", "lua", "who")
    assert(first ~= second)
    assert((first == "room#1" or first == "room#17") and (second == "room#1" or second == "room#17"))
    assert(module.call("room#17", "lua", "who") == "room#17")
    assert(module.call("room#1", "lua", "latest") == 10000)
    assert(module.call("room#17", "lua", "original") == 10000)

    assert(module.send("room#1", "lua", "slow"))
    -- The slow handler is waiting in RPC; another coroutine in the same VM runs.
    assert(module.call("room#1", "lua", "busy"))
    assert(module.call("config", "lua", "publish", 12000) == 2)
    assert(module.call("room#1", "lua", "latest") == 12000)
    assert(module.call("room#17", "lua", "latest") == 12000)
    assert(module.call("room#17", "lua", "original") == 10000)

    print("add test", module.call("room#1", "lua", "add", 1, 2))

    for _ = 1, 100 do
        if not module.call("room#1", "lua", "busy") then
            print("DEMO_OK")
            return
        end
        module.sleep(1)
    end
    error("slow handler did not finish")
end

return { init = init }
