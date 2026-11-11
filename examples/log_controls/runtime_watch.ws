-- From the repository root: "$(make -s print-ws-path)" examples/log_controls/runtime_watch.ws
return {
    source_root = "../../build/examples/log_controls/current",
    conf_files = {"logging.yaml"},
    modules = {
        app = {instance_mode = "singleton", entry_script = "app/watch.ws"},
    },
    start = {{name = "app"}},
}
