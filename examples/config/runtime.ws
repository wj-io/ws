-- Run from any working directory after make:
-- "$(make -s print-ws-path)" examples/config/runtime.ws
-- Edit app.yaml while this process runs; press Ctrl+C to exit.
return {
    source_root = "../../build/examples/config/current",
    modules = {
        config = {instance_mode = "singleton", entry_script = "config/main.ws", auto_restart = true},
        consumer = {instance_mode = "singleton", entry_script = "consumer/main.ws"},
    },
    shared = {application = {publisher = "config", max_bytes = 1048576}},
    start = {{name = "config"}, {name = "consumer"}},
}
