return {
   source_root="../../build/examples/named_instances/current",
   modules={
      worker={instance_mode="multiple",entry_script="worker/main.ws"},
      app={instance_mode="singleton",entry_script="app/main.ws"},
   },
   start={{name="app"}},
}
