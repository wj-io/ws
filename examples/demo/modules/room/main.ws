local module = require "ws.module"
local shared = require "ws.shared"
local api = require "api"
local type T = require "ws.types"
local config: T.WsSharedHandle
local original: T.WsSharedSnapshot
local busy = false
local function online(value: T.WsSharedValue): integer
    assert(value is integer, "max_online must be an integer")
    return value
end
local function init()
    config = shared.open("global_config")
    original = config:snapshot()
end
local function dispatch(command: string, ...: any): any...
    if command == "who" then return module.self()
    elseif command == "latest" then
        local value = config:get("limits", "max_online")
        return online(value)
    elseif command == "original" then return online(original:get("limits", "max_online"))
    elseif command == "busy" then return busy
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
    elseif command == "add" then
        local a, b = ...
        assert(a is integer and b is integer, "add requires two integers")
        return api:add(a, b)
    end
    error("unknown room command: " .. command)
end
return {init=init, dispatch=dispatch}
