return {
   source_root="../../build/examples/http_debug/current",
   conf_files={"http_debug.yaml"},
   restart_sources={app={project_root="modules",build_root="../../build/restart/http_debug/app"}},
   modules={app={entry_script="app/main.ws",startup_args={port=0}}},
   start={{name="app"}},
}
