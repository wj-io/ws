local pricing = require "pricing"
return {
    dispatch = function(command, id, quantity)
        assert(command == "total", "unknown command")
        return pricing.total(id, quantity)
    end,
}
