return {
   source_root = "modules",
   modules = {
      app = {entry_script="app/main.ws"},
      peer = {entry_script="peer/main.ws"},
   },
   start = {{name="peer"}, {name="app"}},
}
