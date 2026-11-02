local function first<T>(values: {T}): T
   return values[1]
end

local function pair(value: integer): integer, string
   return value * 2, "typed"
end

local function close_demo(): boolean
   local record Resource
      metamethod __close: function(Resource)
   end
   local closed = false
   do
      local resource <close>: Resource = setmetatable({}, {
         __close = function()
            closed = true
         end,
      })
      assert(resource ~= nil)
   end
   return closed
end

return { first = first, pair = pair, close_demo = close_demo }
