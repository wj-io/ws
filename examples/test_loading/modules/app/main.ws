local value = require "value"
return {init=function()
    assert(value.answer == 42)
    print("PRODUCTION_GUARDS_OK")
end}
