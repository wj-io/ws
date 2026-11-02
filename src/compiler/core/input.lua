-- WS compiler core canonical source; provenance and MIT license: ORIGIN.json, LICENSE.
local check = require("ws.compiler.core.check.check")

local parser = require("ws.compiler.core.parser")


local environment = require("ws.compiler.core.environment")



local input = {}


function input.check(env, filename, code)
   if env.loaded and env.loaded[filename] then
      return env.loaded[filename]
   end

   local program, syntax_errors = parser.parse(code, filename)

   if (not env.keep_going) and #syntax_errors > 0 then
      return environment.register_failed(env, filename, syntax_errors)
   end

   local result = check.check(program, env, filename)

   result.syntax_errors = syntax_errors

   return result
end

return input
