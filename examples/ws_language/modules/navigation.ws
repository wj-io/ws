--- 导航与文档注释示例的用户记录。
---@class NavigationUser
---@field id integer @用户编号。
---@field name string @用于显示的名称。
local record NavigationUser
   id: integer
   name: string
end

--- 根据编号和名称创建示例用户。
---@param id integer @用户编号。
---@param name string @用于显示的名称。
---@return NavigationUser @新的用户记录。
local function make_user(id: integer, name: string): NavigationUser
   return {id=id, name=name}
end

--- 为指定名称生成问候语。
---@param name string @用于显示的名称。
---@return string @问候语。
local function greet(name: string): string
   return "Hello, " .. name
end

--- 显示用户编号及名称。
---@param user NavigationUser @待显示的用户。
---@return string @显示文本。
local function describe(user: NavigationUser): string
   return tostring(user.id) .. ": " .. user.name
end

return {make_user=make_user, greet=greet, describe=describe}
