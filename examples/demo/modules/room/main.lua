local module = require "runtime.module"
local shared = require "runtime.shared"
local api = require "api"
local config, original
local busy = false

local function init()
    config = shared.open("global_config")
    original = config:snapshot()
end

local function dispatch(command,...)
    if command == "who" then
        return module.self()
    elseif command == "latest" then
        return config:get("limits", "max_online")
    elseif command == "original" then
        return original:get("limits", "max_online")
    elseif command == "busy" then
        return busy
    elseif command == "slow" then
        busy = true
        local held <close> = config:snapshot()
        assert(held:get("limits", "max_online") == 10000)
        module.call("config", "lua", "await_version", 2)
        assert(held:get("limits", "max_online") == 10000)
        assert(config:get("limits", "max_online") == 12000)
        busy = false
        print("ROOM_CONTINUATION_OK", module.self())
        return true
    end
    if command and api[command] then
        return api[command](api, ...)
    end
    error("unknown room command: " .. tostring(command))
end

return { init = init, dispatch = dispatch }
