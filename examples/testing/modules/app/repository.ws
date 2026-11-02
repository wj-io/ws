local record Repository
    record Item
        id: integer
        price: integer
    end
    find: function(id: integer): Item
end
function Repository.find(id: integer): Repository.Item
    return {id=id, price=12}
end
return Repository
