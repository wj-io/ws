return {
   source_root = "../../build/examples/lualib/current",
   modules = {
      app = {entry_script="app/main.ws"},
      peer = {entry_script="peer/main.ws"},
   },
   start = {{name="peer"}, {name="app"}},
}
