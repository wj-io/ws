local module = require "runtime.module"
local shared = require "runtime.shared"
local writer

local function init()
    writer = shared.writer("global_config")
    writer:publish({ limits = { max_online = 10000, max_rooms = 2000 } }, writer:version())
end

local function dispatch(command, value)
    if command == "publish" then
        return writer:publish({ limits = { max_online = value, max_rooms = 2400 } }, writer:version())
    elseif command == "await_version" then
        while writer:version() < value do module.sleep(1) end
        return writer:version()
    end
    error("unknown config command: " .. tostring(command))
end

return { init = init, dispatch = dispatch }
