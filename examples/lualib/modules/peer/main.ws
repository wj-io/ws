local native = require("example.native")

return {dispatch = function(operation: string): integer
   assert(operation == "next")
   return native.next_value()
end}
