local repository = require "repository"
return {
    total = function(id, quantity)
        quantity = quantity or 1
        assert(quantity >= 0, "invalid quantity")
        return repository.find(id).price * quantity
    end,
}
