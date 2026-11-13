---@type WsRuntimeConfig
return {
    source_root = "modules",
    modules = {
        demo = { instance_mode = "singleton", entry_script = "demo/main.ws" },
    },
    start = { { name = "demo" } },
}
