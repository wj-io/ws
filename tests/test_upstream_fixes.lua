-- Regressions for the four upstream fixes pinned in patches/lua/series.json.
assert(_VERSION == "Lua 5.5")
local nan = 0/0
for _ = 1, nan, 1 do error("NaN loop limit must not execute") end
for _ = 1, nan, -1 do error("NaN loop limit must not execute") end
for _ = 1.0, nan, -1 do error("NaN float loop limit must not execute") end
local minus_zero = -0.0
local zero = 0
assert(1/(minus_zero - 0) == 1/(minus_zero - zero))
coroutine.wrap(function()
    local resource <close> = setmetatable({}, {__close = function()
        coroutine.close(coroutine.running())
    end})
    error("original error superseded by closing the running coroutine")
end)()
do
    local n = 1000000
    local old_step = collectgarbage("param", "stepmul", 0)
    local old_mm = collectgarbage("param", "majorminor", 2000)
    collectgarbage(); collectgarbage()
    local t = {}
    for i = 1, n do t[i] = true end
    collectgarbage("step"); collectgarbage("step"); collectgarbage("step")
    for i = 1, n do t[i] = nil end
    t[2*n] = true
    collectgarbage("step")
    collectgarbage("param", "stepmul", old_step)
    collectgarbage("param", "majorminor", old_mm)
end
print("upstream fixes: 4 regressions passed")
