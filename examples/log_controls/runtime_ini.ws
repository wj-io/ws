-- From the repository root: "$(make -s print-ws-path)" examples/log_controls/runtime_ini.ws
return {
    source_root = "../../build/examples/log_controls/current",
    conf_files = {"logging.ini"},
    modules = {
        app = {instance_mode = "singleton", entry_script = "app/main.ws"},
    },
    start = {{name = "app"}},
}
