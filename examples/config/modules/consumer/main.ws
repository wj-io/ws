local module = require "ws.module"
local shared = require "ws.shared"
local log = require "ws.log"
local type T = require "ws.types"
return {init=function()
    local values = shared.open("application")
    local previous: integer = 0
    while true do
        local info = module.status()
        if info is T.WsModuleStatus and info.state == "QUIESCING" then return end
        local ok, _message, version = pcall(values.get, values, "Message")
        if ok and version is integer and version ~= previous then
            previous = version
            local snapshot <close> = values:snapshot()
            log.info("consumer", "version", snapshot:version(),
                "message", snapshot:get("Message"), "port", snapshot:get("Port"))
        end
        module.sleep(500)
    end
end}
