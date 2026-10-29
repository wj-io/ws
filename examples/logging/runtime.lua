-- Run from the repository root after make:
-- build/bin/ws examples/logging/runtime.lua
return {
    source_root = "modules",
    modules = {
        logger_demo = {instance_mode = "singleton", entry_script = "logger_demo/main.lua"},
    },
    start = {{name = "logger_demo"}},
}
