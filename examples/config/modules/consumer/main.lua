local module = require "ws.module"
local shared = require "ws.shared"
local log = require "ws.log"

return {init = function()
    local values = shared.open("application")
    local previous
    while module.status().state ~= "QUIESCING" do
        local ok, message, version = pcall(values.get, values, "Message")
        if ok and version ~= previous then
            previous = version
            -- A snapshot keeps related values on the same data version.
            local snapshot <close> = values:snapshot()
            log.info("consumer", "version", snapshot:version(),
                "message", snapshot:get("Message"), "port", snapshot:get("Port"))
        end
        module.sleep(500)
    end
end}
