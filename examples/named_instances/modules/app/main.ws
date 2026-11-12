local module=require("ws.module")
local type T=require("ws.types")
---Start two named worker VMs and address each by its exact runtime identity.
local function init()
   local east=module.start("worker","worker-east")
   local west=module.start("worker","worker-west")
   for _,name in ipairs({east,west}) do
      while true do
         local info=assert(module.status(name)) as T.WsModuleStatus
         if info.state == "READY" then break end
         assert(info.state ~= "FAILED" and info.state ~= "CLOSED",info.state)
         module.sleep(1)
      end
      print(module.call(name,"lua","who"))
   end
   module.stop(east)
   module.stop(west)
end
return {init=init}
