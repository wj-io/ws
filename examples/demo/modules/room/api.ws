local record Api
    add: function(self: Api, a: integer, b: integer): integer
end
function Api:add(a: integer, b: integer): integer
    return a + b
end
return Api
