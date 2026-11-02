return {
    source_root = "../../build/examples/demo/current",
    modules = {
        config = {
            instance_mode = "singleton",
            entry_script = "config/main.ws",
            startup_export = "init",
            dispatch_export = "dispatch",
            auto_restart = true,
        },
        room = { instance_mode = "multiple", entry_script = "room/main.ws" },
        demo = { instance_mode = "singleton", entry_script = "demo/main.ws" },
    },
    shared = {
        global_config = { publisher = "config", max_bytes = 1048576 },
    },
    start = {
        { name = "config" },
        { name = "room", id = 1 },
        { name = "room", id = 17 },
        { name = "demo" },
    },
}
