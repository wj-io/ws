-- Run from the repository root after make:
-- "$(make -s print-ws-path)" examples/logging/runtime.ws
return {
    source_root = "modules",
    modules = {
        logger_demo = {instance_mode = "singleton", entry_script = "logger_demo/main.ws"},
    },
    start = {{name = "logger_demo"}},
}
