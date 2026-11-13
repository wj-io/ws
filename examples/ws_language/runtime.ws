-- Paths are relative to this configuration file.
return {
   source_root = "modules",
   modules = {
      worker = {
         instance_mode = "multiple",
         entry_script = "worker/main.ws",
         routing = { strategy = "round_robin" },
      },
      client = { entry_script = "client/main.ws" },
   },
   start = {
      { name = "worker", id = 1 },
      { name = "worker", id = 17 },
      { name = "client" },
   },
}
