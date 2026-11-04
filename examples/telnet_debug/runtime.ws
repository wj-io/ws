return {
   source_root="../../build/examples/telnet_debug/current",
   -- The cached INI section overrides the explicit port=0 load argument.
   modules={app={entry_script="app/main.ws",startup_args={port=0,conf_file="telnet.ini"}}},
   start={{name="app"}},
}
