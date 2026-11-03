-- From the repository root: "$(make -s print-ws-path)" examples/log_controls/runtime_ini.ws
return {
    source_root = "../../build/examples/log_controls/current",
    logging = {config_file = "logging.ini", watch_ms = 1000},
    modules = {
        app = {instance_mode = "singleton", entry_script = "app/main.ws"},
    },
    start = {{name = "app"}},
}
