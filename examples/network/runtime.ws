return {
   source_root = "../../build/examples/network/current",
   modules = {
      relay = {entry_script = "relay/main.ws"},
      tcp = {entry_script = "tcp/main.ws"},
      udp = {entry_script = "udp/main.ws"},
      client = {entry_script = "client/main.ws"},
   },
   start = {{name="relay"}, {name="tcp"}, {name="udp"}, {name="client"}},
}
