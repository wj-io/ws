local generated = require "generated"
return {
    init = function()
        assert(generated.answer == 42)
        print("GENERATED_APP_OK")
    end,
}
