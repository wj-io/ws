local repository = require "repository"
local record Pricing
    total: function(id: integer, quantity?: integer): integer
end
function Pricing.total(id: integer, quantity?: integer): integer
    quantity = quantity or 1
    assert(quantity >= 0, "invalid quantity")
    return repository.find(id).price * quantity
end
return Pricing
