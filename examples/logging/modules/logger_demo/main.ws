local log = require "ws.log"

local record Application region: string end
global application: Application
return {init = function()
    application = {region = "local"}
    log.set_format("{sys.time} [{sys.level}] [{sys.name}] {sys.moduleid} thread={sys.thread} co={sys.coroutine} {sys.file}:{sys.line} region={global.application.region} {fields}")
    log.set_level("debug")
    log.set_output(nil, {type = "console", stream = "stderr"})
    -- build/ already exists after make. File parents must exist.
    log.set_output("audit", {
        type = "file", filename = "build/logging-example.log",
        max_bytes = 65536, interval = "day", max_files = 3,
    })
    log.set_name_level("audit", "info")

    assert(log.info("", "event", "started", "options", {port = 8080, region = "local"}))
    assert(not log.debug("audit", "event", "filtered"))
    -- is_enabled also lets callers avoid constructing an expensive argument.
    if log.is_enabled("audit", "info") then
        local ok, err = log.info("audit", "event", "login", "user", {id = 17, role = "admin"})
        assert(ok, err)
    end
    local ok, err = log.flush()
    assert(ok, err)
    print("LOGGING_DEMO_OK: build/logging-example.log")
end}
