-- Fixed trusted renderer. Input is validated descriptor data, never source code.
-- Generated clients remain ordinary WS modules; all remote effects use MQ/RPC.
local function normalized(text)
   local out, i = {}, 1
   while i <= #text do
      local b, width = text:byte(i), 0
      if b < 128 then width = 1
      elseif b >= 194 and b <= 223 then width = 2
      elseif b >= 224 and b <= 239 then width = 3
      elseif b >= 240 and b <= 244 then width = 4 end
      local valid = width > 0 and i + width - 1 <= #text
      for j = 1, width - 1 do local c=text:byte(i+j);if not c or c<128 or c>191 then valid=false end end
      local second=text:byte(i+1) or 0
      if width==3 and ((b==224 and second<160) or (b==237 and second>=160)) then valid=false end
      if width==4 and ((b==240 and second<144) or (b==244 and second>=144)) then valid=false end
      if valid then out[#out+1]=text:sub(i,i+width-1);i=i+width else out[#out+1]="\239\191\189";i=i+1 end
   end
   return table.concat(out)
end
local function quote(text)
   return string.format("%q", normalized(text))
end
local function json_quote(text)
   return '"' .. normalized(text):gsub('[%z\1-\31\\"]',function(c)
      if c=='"' or c=='\\' then return '\\'..c end
      return string.format('\\u%04x',c:byte())
   end) .. '"'
end
local array_fields={records=true,methods=true,fields=true,parameters=true,returns=true}
local function json(value,array)
   if type(value)=='string' then return json_quote(value) end
   if type(value)=='number' or type(value)=='boolean' then return tostring(value) end
   if value==nil then return 'null' end
   assert(type(value)=='table','NATIVE_EXPORT_SCHEMA: unsupported metadata value')
   local out={}
   if array then for _,v in ipairs(value) do out[#out+1]=json(v) end;return '['..table.concat(out,',')..']' end
   local keys={};for key in pairs(value) do keys[#keys+1]=key end;table.sort(keys)
   for _,key in ipairs(keys) do out[#out+1]=json_quote(key)..':'..json(value[key],array_fields[key]) end
   return '{'..table.concat(out,',')..'}'
end
local function comment(text) return '-- '..normalized(text or ''):gsub('[\r\n]',' ') end
local function minimum(fields)
   local count=#fields
   while count>0 and fields[count].type:sub(-1)=='?' do count=count-1 end
   return count
end

return function(schema)
   local records={};for _,r in ipairs(schema.records) do assert(r.name~='Client','NATIVE_EXPORT_SCHEMA: Client is reserved');records[r.name]=r end
   local types={}
   local function parse(text)
      if types[text] then return types[text] end
      local position=1
      local function one()
         local node
         if text:sub(position,position+7)=='{string:' then
            position=position+8;node={kind='map',element=one()};assert(text:sub(position,position)=='}','NATIVE_EXPORT_SCHEMA: map type');position=position+1
         else
            local name=text:match('^([%a_][%w_]*)',position);assert(name,'NATIVE_EXPORT_SCHEMA: type token');position=position+#name
            node={kind=records[name] and 'record' or name,name=name}
         end
         while true do
            if text:sub(position,position+1)=='[]' then node={kind='array',element=node};position=position+2
            elseif text:sub(position,position)=='?' then node={kind='nullable',element=node};position=position+1
            else break end
         end
         return node
      end
      local node=one();assert(position==#text+1,'NATIVE_EXPORT_SCHEMA: trailing type token');node.key=text;types[text]=node;return node
   end
   for _,r in ipairs(schema.records) do parse(r.name);for _,f in ipairs(r.fields) do parse(f.type) end end
   for _,m in ipairs(schema.methods) do for _,f in ipairs(m.parameters) do parse(f.type) end;for _,f in ipairs(m.returns) do parse(f.type) end end
   parse('any')
   local function key(node)
      if node.kind=='record' then return node.name end
      if node.kind=='array' then return key(node.element)..'[]' end
      if node.kind=='map' then return '{string:'..key(node.element)..'}' end
      if node.kind=='nullable' then return key(node.element)..'?' end
      return node.kind
   end
   local function include(node)
      if node.element then local child=key(node.element);if not types[child] then node.element.key=child;types[child]=node.element end;include(node.element) end
   end
   local pending={};for _,t in pairs(types) do pending[#pending+1]=t end;for _,t in ipairs(pending) do include(t) end
   local function ws_type(node,prefix)
      if node.kind=='record' then return prefix..node.name end
      if node.kind=='ByteBuf' then return '__ws_types.WsByteBuf' end
      if node.kind=='array' then return '{'..ws_type(node.element,prefix)..'}' end
      if node.kind=='map' then return '{string:'..ws_type(node.element,prefix)..'}' end
      if node.kind=='nullable' then return '('..ws_type(node.element,prefix)..' | nil)' end
      return node.kind
   end
   local banner={comment('Generated native contract: '..schema.name..' '..schema.version),comment('Contract: '..schema.contract_id),comment('Generated from explicit trusted native metadata; do not hand-edit.'),''}
   local declaration={table.concat(banner,'\n'),'local type __ws_types = require("ws.types")','','local record __ws_contract'}
   for _,r in ipairs(schema.records) do
      declaration[#declaration+1]='   '..comment(r.description)
      declaration[#declaration+1]='   record '..r.name
      for _,f in ipairs(r.fields) do declaration[#declaration+1]='      '..comment(f.description);declaration[#declaration+1]='      '..f.name..': '..ws_type(parse(f.type),'') end
      declaration[#declaration+1]='   end'
   end
   declaration[#declaration+1]='   record Client'
   for _,m in ipairs(schema.methods) do
      local parameters,returns={},{}
      for i,f in ipairs(m.parameters) do parameters[#parameters+1]=f.name..(i>minimum(m.parameters) and '?' or '')..': '..ws_type(parse(f.type),'') end
      for _,f in ipairs(m.returns) do returns[#returns+1]=ws_type(parse(f.type),'') end
      declaration[#declaration+1]='      '..comment(m.description)
      declaration[#declaration+1]='      '..m.name..': function('..table.concat(parameters,', ')..')'..(#returns>0 and ': '..table.concat(returns,', ') or '')
   end
   declaration[#declaration+1]='   end';declaration[#declaration+1]='end';declaration[#declaration+1]='';declaration[#declaration+1]='return __ws_contract\n'

   local client={table.concat(banner,'\n'),'local module = require("ws.module")','local type __ws_types = require("ws.types")','local type Contract = require("interface")','',
      'local record __Budget remaining: integer end',
      'local function __buffer(value:any):boolean',
      '   if not (value is userdata) or (getmetatable(value) as any) ~= "ws.bytebuf" then return false end',
      '   local __open=pcall(function():integer return (value as __ws_types.WsByteBuf):readable_bytes() end)',
      '   return __open',
      'end',
      'local __checks: {string:function(value:any, depth:integer, _seen:{any:boolean}, budget:__Budget):boolean} = {}',
      'local __fields: {string:{string:string}} = {}'}
   local function emit(text) client[#client+1]=text end
   for _,r in ipairs(schema.records) do local fields={};for _,f in ipairs(r.fields) do fields[#fields+1]='['..quote(f.name)..']='..quote(f.type) end;emit('__fields['..quote(r.name)..'] = {'..table.concat(fields,',')..'}') end
   local ordered={};for name in pairs(types) do ordered[#ordered+1]=name end;table.sort(ordered)
   for _,name in ipairs(ordered) do
      local node=types[name];local kind=node.kind
      emit('__checks['..quote(name)..'] = function(value:any, depth:integer, _seen:{any:boolean}, budget:__Budget):boolean')
      emit('   budget.remaining = budget.remaining - 1')
      emit('   if budget.remaining < 0 or depth > 48 then return false end')
      if kind=='nullable' then
         emit('   if value == nil then return true end');emit('   return __checks['..quote(key(node.element))..'](value,depth,_seen,budget)')
      elseif kind=='nil' then emit('   return value == nil')
      elseif kind=='integer' or kind=='boolean' or kind=='string' then emit('   return value is '..kind)
      elseif kind=='number' then emit('   return value is number and value == value and value ~= math.huge and value ~= -math.huge')
      elseif kind=='ByteBuf' then emit('   return __buffer(value)')
      else
         if kind=='any' then
            emit('   if value == nil or value is boolean or value is string then return true end')
            emit('   if value is number then return value == value and value ~= math.huge and value ~= -math.huge end')
            emit('   if value is userdata then return __buffer(value) end')
         end
         assert(kind=='any' or kind=='array' or kind=='map' or kind=='record','NATIVE_EXPORT_SCHEMA: unknown type')
         emit('   if depth >= 48 or not (value is table) or getmetatable(value) ~= nil or _seen[value] then return false end')
         emit('   _seen[value] = true')
         emit('   local __value = value as {any:any}')
         emit('   local __valid: boolean = true')
         if kind=='record' then
            emit('   for __key,__item in pairs(__value) do')
            emit('      if not (__key is string) then __valid=false;break end')
            emit('      local __expected=__fields['..quote(node.name)..'][__key as string]')
            emit('      if __expected==nil or not __checks[__expected](__item,depth+1,_seen,budget) then __valid=false;break end')
            emit('   end')
            for _,f in ipairs(records[node.name].fields) do local t=parse(f.type);if t.kind~='nullable' and t.kind~='any' and t.kind~='nil' then emit('   if __value['..quote(f.name)..']==nil then __valid=false end') end end
         else
            if kind=='array' then emit('   local __length = #(__value as {any})');emit('   local __count: integer = 0') end
            emit('   for __key,__item in pairs(__value) do')
            if kind=='array' then emit('      __count=__count+1');emit('      if not (__key is integer) or (__key as integer)<1 or (__key as integer)>__length then __valid=false end')
            elseif kind=='map' then emit('      if not (__key is string) then __valid=false end')
            else emit('      if not (__key is string or __key is integer) then __valid=false end') end
            if kind=='any' then emit('      budget.remaining=budget.remaining-1;if budget.remaining<0 then __valid=false;break end') end
            emit('      if not __checks['..quote(kind=='any' and 'any' or key(node.element))..'](__item,depth+1,_seen,budget) then __valid=false;break end')
            emit('   end')
            if kind=='array' then emit('   if __count ~= __length then __valid=false end') end
         end
         emit('   _seen[value] = nil');emit('   return __valid')
      end
      emit('end')
   end
   emit('')
   emit('local function connect(__native_target:string): Contract.Client')
   emit('   local __identity = table.pack(module.call(__native_target,"lua","__ws_native_contract"))')
   emit('   if __identity.n ~= 1 or __identity[1] ~= '..quote(schema.contract_id)..' then error("NATIVE_CONTRACT_MISMATCH") end')
   emit('   local __client: Contract.Client = {}')
   for _,m in ipairs(schema.methods) do
      local parameters,args,returns={}, {},{}
      for i,f in ipairs(m.parameters) do local arg='__arg'..i;args[#args+1]='('..arg..' as __ws_types.WsCodecValue)';parameters[#parameters+1]=arg..(i>minimum(m.parameters) and '?' or '')..': '..ws_type(parse(f.type),'Contract.') end
      for _,f in ipairs(m.returns) do returns[#returns+1]=ws_type(parse(f.type),'Contract.') end
      emit('   __client.'..m.name..' = function('..table.concat(parameters,', ')..')'..(#returns>0 and ': '..table.concat(returns,', ') or ''))
      emit('      local __budget:__Budget={remaining=100000};local __seen:{any:boolean}={}')
      for i,f in ipairs(m.parameters) do emit('      if not __checks['..quote(f.type)..'](__arg'..i..',0,__seen,__budget) then error('..quote('NATIVE_ARGUMENT_TYPE: '..m.name..'.'..f.name)..') end') end
      emit('      local __values=table.pack(module.call(__native_target,"lua",'..quote(m.name)..(#args>0 and ','..table.concat(args,',') or '')..'))')
      emit('      if __values.n < '..minimum(m.returns)..' or __values.n > '..#m.returns..' then error("NATIVE_RETURN_ARITY") end')
      emit('      __budget={remaining=100000};__seen={}')
      for i,f in ipairs(m.returns) do emit('      if not __checks['..quote(f.type)..'](__values['..i..'],0,__seen,__budget) then error('..quote('NATIVE_RETURN_TYPE: '..m.name..'.'..f.name)..') end') end
      local result={};for i,f in ipairs(m.returns) do result[#result+1]='(__values['..i..'] as '..ws_type(parse(f.type),'Contract.')..')' end
      emit('      return '..table.concat(result,', '))
      emit('   end')
   end
   emit('   return __client');emit('end');emit('');emit('return { connect=connect }\n')
   schema.schema_version=1
   return {['package.wd']='return { public = true }\n',['interface.wd']=table.concat(declaration,'\n'),['client.ws']=table.concat(client,'\n'),['schema.json']=json(schema)..'\n'}
end
