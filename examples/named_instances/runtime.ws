return {
   source_root="modules",
   modules={
      worker={instance_mode="multiple",entry_script="worker/main.ws"},
      app={instance_mode="singleton",entry_script="app/main.ws"},
   },
   start={{name="app"}},
}
