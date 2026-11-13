-- Pick an unused port for automated smoke checks.
return {
   source_root="modules",
   modules={app={entry_script="app/main.ws",startup_args={port=0,conf_file="telnet_auto.yaml"}}},
   start={{name="app"}},
}
