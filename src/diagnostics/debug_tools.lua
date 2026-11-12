-- Private validation/dispatch helpers. Handlers never leave their owning VM.
local function object(v)
   assert(type(v)=='table' and getmetatable(v)==nil,'DEBUG_SCHEMA: plain table required')
   return v
end
local function text(v, fallback, maximum)
   v=v==nil and fallback or v
   assert(type(v)=='string' and #v<=maximum and not v:find('%z'),'DEBUG_SCHEMA: invalid text')
   return v
end
local function name(v)
   v=text(v,nil,64)
   assert(v:match('^[a-zA-Z][a-zA-Z0-9_%-]*$'),'DEBUG_SCHEMA: invalid name')
   return v
end
local function array(v,maximum)
   object(v)
   local n=#v
   assert(n<=maximum,'DEBUG_SCHEMA: array limit')
   for k in pairs(v) do assert(math.type(k)=='integer' and k>=1 and k<=n,'DEBUG_SCHEMA: dense array required') end
   return v
end
local function keys(v,allowed)
   for k in pairs(v) do assert(allowed[k],'DEBUG_SCHEMA: unknown field') end
end
local function validate(spec)
   object(spec);keys(spec,{name=true,title=true,commands=true,page=true})
   local d={name=name(spec.name),title=text(spec.title,spec.name,256),commands={}}
   local handlers,seen={},{}
   for _,c in ipairs(array(spec.commands,32)) do
      object(c);keys(c,{name=true,summary=true,params=true,handler=true,mutating=true,confirm=true})
      local n=name(c.name)
      assert(not seen[n] and type(c.handler)=='function','DEBUG_SCHEMA: duplicate command or missing handler')
      assert(c.mutating==nil or type(c.mutating)=='boolean','DEBUG_SCHEMA: mutating must be boolean')
      seen[n]=true;handlers[n]=c.handler
      local out={name=n,summary=text(c.summary,'',1024),mutating=c.mutating or false,params={}}
      if c.confirm~=nil then out.confirm=text(c.confirm,nil,256) end
      local names={}
      for _,p in ipairs(array(c.params or {},16)) do
         object(p);keys(p,{name=true,type=true,required=true,description=true})
         local pn=name(p.name)
         assert(not names[pn] and pn~='confirm','DEBUG_SCHEMA: duplicate or reserved parameter');names[pn]=true
         assert(p.type=='string' or p.type=='integer' or p.type=='number' or p.type=='boolean','DEBUG_SCHEMA: invalid parameter type')
         assert(p.required==nil or type(p.required)=='boolean','DEBUG_SCHEMA: required must be boolean')
         out.params[#out.params+1]={name=pn,type=p.type,required=p.required or false,description=text(p.description,'',1024)}
      end
      d.commands[#d.commands+1]=out
   end
   assert(#d.commands>0,'DEBUG_SCHEMA: commands required')
   if spec.page~=nil then
      local p=object(spec.page);keys(p,{title=true,sections=true})
      d.page={title=text(p.title,d.title,256),sections={}}
      local layouts={}
      for _,s in ipairs(array(p.sections or {},32)) do
         object(s);keys(s,{type=true,command=true})
         assert(s.type=='table' or s.type=='metrics' or s.type=='form' or s.type=='json','DEBUG_SCHEMA: invalid section type')
         assert(seen[s.command] and not layouts[s.command],'DEBUG_SCHEMA: unknown or duplicate section command')
         layouts[s.command]=true
         d.page.sections[#d.page.sections+1]={type=s.type,command=s.command}
      end
   end
   return d,handlers
end
local function invoke(entry,command,args,confirmed)
   object(args)
   local selected
   for _,c in ipairs(entry.descriptor.commands) do if c.name==command then selected=c;break end end
   assert(selected,'DEBUG_COMMAND_NOT_FOUND')
   assert(not selected.mutating or confirmed,'DEBUG_CONFIRM_REQUIRED')
   local known={}
   for _,p in ipairs(selected.params) do
      known[p.name]=true
      local v=args[p.name]
      if v==nil then assert(not p.required,'DEBUG_ARGUMENT_REQUIRED')
      elseif p.type=='integer' then assert(math.type(v)=='integer','DEBUG_ARGUMENT_TYPE')
      else assert(type(v)==p.type,'DEBUG_ARGUMENT_TYPE') end
      if type(v)=='number' then assert(v==v and v~=math.huge and v~=-math.huge,'DEBUG_ARGUMENT_TYPE') end
      if type(v)=='string' then assert(#v<=16384,'DEBUG_ARGUMENT_LIMIT') end
   end
   for k in pairs(args) do assert(known[k],'DEBUG_ARGUMENT_UNKNOWN') end
   return entry.handlers[command](args)
end
return {validate=validate,invoke=invoke}
