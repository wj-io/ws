local module = require "ws.module"
local shared = require "ws.shared"
local type T = require "ws.types"
local writer: T.WsSharedWriter
local function init()
    writer = shared.writer("global_config")
    writer:publish({limits={max_online=10000, max_rooms=2000}}, writer:version())
end
local function dispatch(command: string, value?: integer): integer
    assert(value is integer, "config command requires an integer")
    if command == "publish" then
        return writer:publish({limits={max_online=value, max_rooms=2400}}, writer:version())
    elseif command == "await_version" then
        while writer:version() < value do module.sleep(1) end
        return writer:version()
    end
    error("unknown config command: " .. command)
end
return {init=init, dispatch=dispatch}
