local module = require("ws.module")
print("script VM", module.self())
return module.self(), 6 * 7
