---@type WsRuntimeConfig
return {
    source_root = "../../build/examples/debugging/current",
    modules = {
        demo = { instance_mode = "singleton", entry_script = "demo/main.ws" },
    },
    start = { { name = "demo" } },
}
