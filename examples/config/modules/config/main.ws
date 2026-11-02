local conf = require "ws.conf"
local log = require "ws.log"
local type T = require "ws.types"
local configuration: T.WsConfigFile
local application: table = {
    Port=8080, Message="default message", Region="local", Timeout=5000,
    Peers={"127.0.0.1"},
}
local database: table = {Host="127.0.0.1", Port=3306, MaxConnections=64}
return {init=function()
    -- Relative to runtime.ws; app.conf can be used too.
    local ok, reason, file = conf.load("app.yaml", application, "DATABASE", database)
    assert(ok, reason)
    assert(file is T.WsConfigFile, reason)
    configuration = file
    local version, err = configuration:publish("application")
    assert(version, err)
    local task, watch_error = configuration:watch({interval_ms=1000})
    assert(task, watch_error)
    log.info("config", "load application", application)
    log.info("config", "load database", database)
    log.info("config", "event", "watching", "dataset", "application", "version", version)
end}
