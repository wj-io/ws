local navigation = require("navigation")

--- 演示跨文件定义跳转、参数提示与局部函数导航。
---@return string @格式化后的问候语。
local function run_demo(): string
   local user = navigation.make_user(7, "Ada")
   local message = navigation.greet(user.name)

   --- 为问候语添加结束标点。
   ---@param text string @原始问候语。
   ---@return string @带标点的问候语。
   local function finish(text: string): string
      return text .. "!"
   end

   return finish(message)
end

return {run_demo=run_demo}
