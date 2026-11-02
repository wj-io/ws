local pricing = require "pricing"
return {dispatch=function(command: string, id: integer, quantity: integer): integer
    assert(command == "total", "unknown command")
    return pricing.total(id, quantity)
end}
