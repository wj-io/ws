local conf = require "ws.conf"
local log = require "ws.log"
local configuration
local application = {
    Port = 8080, Message = "default message", Region = "local", Timeout = 5000,
    Peers = {"127.0.0.1"},
}
local database = {Host = "127.0.0.1", Port = 3306, MaxConnections = 64}

return {init = function()
    -- Relative to runtime.lua, independently of the shell working directory.
    -- app.conf can be used here too; .yaml/.yml select YAML automatically.
    local ok, reason, file = conf.load("app.yaml", application, "DATABASE", database)
    assert(ok, reason)
    configuration = file
    local version, err = configuration:publish("application")
    assert(version, err)
    local task, watch_error = configuration:watch({interval_ms = 1000})
    assert(task, watch_error)
    log.info("config","load application",application)
    log.info("config","load database",database)
    log.info("config", "event", "watching", "dataset", "application", "version", version)
end}
