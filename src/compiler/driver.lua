-- Pure-data CLI/manifest layer. Native code owns capture, quotas and publishing.
local M = {}
local array_mt = {}
local function array(value) return setmetatable(value or {}, array_mt) end
local function quote(value)
   local out, i = {'"'}, 1
   while i <= #value do
      local byte = value:byte(i)
      if byte == 34 or byte == 92 then out[#out+1] = '\\' .. string.char(byte)
      elseif byte < 32 or byte == 127 then out[#out+1] = string.format('\\u%04x', byte)
      elseif byte < 128 then out[#out+1] = string.char(byte)
      else
         local width = byte >= 0xc2 and byte <= 0xdf and 2 or byte >= 0xe0 and byte <= 0xef and 3 or byte >= 0xf0 and byte <= 0xf4 and 4 or 0
         local valid = width > 0 and i + width - 1 <= #value
         if valid then
            for j=1,width-1 do local next_byte=value:byte(i+j); if next_byte < 128 or next_byte > 191 then valid=false end end
            local second=value:byte(i+1)
            if (byte == 0xe0 and second < 0xa0) or (byte == 0xed and second >= 0xa0) or
               (byte == 0xf0 and second < 0x90) or (byte == 0xf4 and second >= 0x90) then valid=false end
         end
         if valid then out[#out+1]=value:sub(i,i+width-1); i=i+width-1
         else out[#out+1]=string.format('\\u%04x',byte) end
      end
      i=i+1
   end
   out[#out+1]='"'; return table.concat(out)
end
local function json(value, depth)
   depth=depth or 0
   if depth>64 then error('COMPILER_JSON_DEPTH') end
   local kind=type(value)
   if kind=='nil' then return 'null' end
   if kind=='string' then return quote(value) end
   if kind=='boolean' or kind=='number' then return tostring(value) end
   if kind~='table' then error('COMPILER_JSON_VALUE') end
   local parts={}
   if getmetatable(value)==array_mt or #value>0 then
      for i,item in ipairs(value) do parts[i]=json(item,depth+1) end
      return '['..table.concat(parts,',')..']'
   end
   local keys={};for key in pairs(value) do keys[#keys+1]=key end;table.sort(keys)
   for _,key in ipairs(keys) do parts[#parts+1]=quote(key)..':'..json(value[key],depth+1) end
   return '{'..table.concat(parts,',')..'}'
end
local function sorted_keys(value)
   local keys={};for key in pairs(value) do keys[#keys+1]=key end;table.sort(keys);return keys
end

local function source_map_bytes(root, mapping, generated_hash)
   local source = mapping.source_text
   local lines, bindings = mapping.generated_to_source, mapping.bindings
   if type(source)~='string' or #source>4194304 or #lines>1048576 or #bindings>65536 then
      error('COMPILER_OUTPUT_LIMIT: invalid or oversized source map')
   end
   local parts={'WSMP1\n',generated_hash,'\n',string.format('%d %d %d %d %d\n',
      #root,#mapping.source,#source,#lines,#bindings),root,mapping.source,source}
   for _,line in ipairs(lines) do
      if math.type(line)~='integer' or line<0 or line>mapping.source_lines then error('COMPILER_SOURCE_MAP: invalid original source line') end
      parts[#parts+1]=string.pack('<I4',line)
   end
   for _,binding in ipairs(bindings) do
      if type(binding.name)~='string' or #binding.name==0 or #binding.name>512 or binding.generated_start_line<1 or
         binding.generated_end_line<binding.generated_start_line or binding.generated_end_line>#lines then
         error('COMPILER_SOURCE_MAP: invalid binding range')
      end
      local kind=binding.kind=='source' and 0 or binding.kind=='compiler' and 1
      if not kind then error('COMPILER_SOURCE_MAP: invalid binding kind') end
      parts[#parts+1]=string.pack('<I4I4I4B',#binding.name,binding.generated_start_line,binding.generated_end_line,kind)
      parts[#parts+1]=binding.name
   end
   local bytes=table.concat(parts)
   if #bytes>8388608 then error('COMPILER_OUTPUT_LIMIT: source map exceeds 8 MiB') end
   return bytes
end

function M.finalize(frontend, input, result, hash)
   local diagnostics=array()
   local total=#result.diagnostics
   for i=1,math.min(total,1000) do
      local item=result.diagnostics[i]
      local path=item.file
      if path=='<project>' then path=input.root
      elseif path:sub(1,1)~='@' and path:sub(1,1)~='/' then path=input.root..'/'..path end
      diagnostics[#diagnostics+1]={file=path,line=item.line or 1,column=item.column or 1,
         severity=item.severity or 'error',code=item.code or 'WS_ERROR',message=(item.message or ''):sub(1,4096)}
   end
   local report={schema_version=1,success=result.ok,language='ws',language_version=frontend.language_version,
      compiler_build_id=frontend.build_id,compiler_core=frontend.compiler_core,core_version=frontend.core_version,
      core_origin=frontend.core_origin,teal_base=frontend.teal_base,teal_commit=frontend.upstream_commit,
      target_lua='5.5',default_initialization=result.default_initialization,column_encoding='utf8',mode=input.mode,diagnostics=diagnostics,
      diagnostics_truncated=total>#diagnostics,profile=result.profile,source_map_kind=result.source_map_kind}
   if not result.ok then return report,json(report),nil end
   local mappings=array()
   for _,mapping in ipairs(result.mappings) do
      local generated=result.outputs[mapping.output]
      if type(generated)~='string' then error('COMPILER_SOURCE_MAP: generated output is missing') end
      local generated_hash=hash(generated)
      local path=mapping.output..'.wsmap'
      if result.outputs[path] then error('COMPILER_SOURCE_MAP: source map output collision') end
      result.outputs[path]=source_map_bytes(input.root,mapping,generated_hash)
      mappings[#mappings+1]={source=mapping.source,output=mapping.output,map_file=path,
         generated_sha256=generated_hash,source_map_kind='ws-source-map-v1',
         source_lines=mapping.source_lines,generated_lines=#mapping.generated_to_source,
         binding_count=#mapping.bindings}
   end
   local sources,outputs=array(),array()
   for _,path in ipairs(sorted_keys(input.files)) do
      sources[#sources+1]={path=path,sha256=hash(input.files[path]),bytes=#input.files[path]}
   end
   local output_bytes=0
   for _,path in ipairs(sorted_keys(result.outputs)) do
      local code=result.outputs[path]; output_bytes=output_bytes+#code
      outputs[#outputs+1]={path=path,sha256=hash(code),bytes=#code}
   end
   if output_bytes>67108864 then error('COMPILER_OUTPUT_LIMIT: generated files and source maps exceed 64 MiB') end
   local identity={compiler=frontend.build_id,mode=input.mode,entries=array(input.entries),sources=sources,outputs=outputs}
   local build_id=hash(json(identity))
   local manifest={schema_version=1,language='ws',language_version=frontend.language_version,build_id=build_id,
      compiler_build_id=frontend.build_id,compiler_core=frontend.compiler_core,core_version=frontend.core_version,
      core_origin=frontend.core_origin,teal_base=frontend.teal_base,teal_commit=frontend.upstream_commit,target_lua='5.5',
      profile=result.profile,default_initialization=result.default_initialization,mode=input.mode,source_root=input.root,entries=array(input.entries),
      inputs=sources,outputs=outputs,dependencies=array(result.dependencies),
      mappings=mappings,source_map_kind=result.source_map_kind,
      managed_vm=false,hot_reload='experimental-model-only'}
   report.build_id,report.files=build_id,outputs
   local manifest_json=json(manifest)
   -- The native publisher uses the same bounded file reader when validating
   -- a previous generation. Never publish a manifest it cannot read again.
   if #manifest_json>4194304 then error('COMPILER_OUTPUT_LIMIT: generation manifest exceeds 4 MiB') end
   return report,json(report),manifest_json
end

function M.failure(root, message)
   local code=message:match('^([A-Z][A-Z0-9_]+)') or 'COMPILER_FAILURE'
   local report={schema_version=1,success=false,column_encoding='utf8',diagnostics=array({
      {file=root,line=1,column=1,severity='error',code=code,message=message:sub(1,4096)}})}
   return json(report)
end

function M.report_json(report, output_directory)
   if output_directory then report.output_directory=output_directory end
   return json(report)
end

function M.report_text(report)
   local lines={}
   for _,item in ipairs(report.diagnostics) do
      lines[#lines+1]=string.format('%s:%d:%d: %s %s: %s\n',item.file,item.line,item.column,item.severity,item.code,item.message)
   end
   return table.concat(lines)
end

return M
