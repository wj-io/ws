-- Trusted offline helpers. Input strings are parsed as data, never executed.
local M = {}
local null = setmetatable({}, {__json_null=true})
local array_mt = {__json_array=true}
local object_mt = {__json_array=false}

function M.decode(input)
    if type(input) ~= "string" or #input > 16*1024*1024 then error("REPORT_JSON: input exceeds 16MiB", 0) end
    if not utf8.len(input) then error("REPORT_JSON: invalid UTF-8", 0) end
    local position, nodes, length = 1, 0, #input
    local function bad(message) error("REPORT_JSON: "..message.." at byte "..position, 0) end
    local function space()
        while position <= length do
            local b=input:byte(position)
            if b~=32 and b~=9 and b~=10 and b~=13 then break end
            position=position+1
        end
    end
    local function quoted()
        if input:sub(position,position)~='"' then bad("expected string") end
        position=position+1
        local chunks, begin={},position
        while position<=length do
            local byte=input:byte(position)
            if byte==34 then
                chunks[#chunks+1]=input:sub(begin,position-1);position=position+1
                local value=table.concat(chunks)
                if #value>4*1024*1024 then bad("string exceeds 4MiB") end
                return value
            elseif byte==92 then
                chunks[#chunks+1]=input:sub(begin,position-1)
                position=position+1
                local escape=input:sub(position,position)
                local escapes={['"']='"',['\\']='\\',['/']='/',b='\b',f='\f',n='\n',r='\r',t='\t'}
                if escapes[escape] then chunks[#chunks+1]=escapes[escape];position=position+1
                elseif escape=='u' then
                    local hex=input:sub(position+1,position+4)
                    if #hex~=4 or not hex:match('^%x%x%x%x$') then bad("invalid unicode escape") end
                    local code=tonumber(hex,16);position=position+5
                    if code>=0xd800 and code<=0xdbff then
                        if input:sub(position,position+1)~='\\u' then bad("missing low surrogate") end
                        local lowhex=input:sub(position+2,position+5)
                        if not lowhex:match('^%x%x%x%x$') then bad("invalid low surrogate") end
                        local low=tonumber(lowhex,16)
                        if low<0xdc00 or low>0xdfff then bad("invalid low surrogate") end
                        code=0x10000+(code-0xd800)*1024+low-0xdc00;position=position+6
                    elseif code>=0xdc00 and code<=0xdfff then bad("unexpected low surrogate") end
                    chunks[#chunks+1]=utf8.char(code)
                else bad("invalid escape") end
                begin=position
            elseif byte<32 then bad("control character in string")
            else position=position+1 end
        end
        bad("unterminated string")
    end
    local function numeric()
        local begin=position
        if input:sub(position,position)=='-' then position=position+1 end
        local digit=input:sub(position,position)
        if digit=='0' then
            position=position+1
            if input:sub(position,position):match('%d') then bad("leading zero") end
        elseif digit:match('[1-9]') then
            repeat position=position+1 until not input:sub(position,position):match('%d')
        else bad("invalid number") end
        if input:sub(position,position)=='.' then
            position=position+1
            if not input:sub(position,position):match('%d') then bad("missing fractional digits") end
            repeat position=position+1 until not input:sub(position,position):match('%d')
        end
        if input:sub(position,position):match('[eE]') then
            position=position+1
            if input:sub(position,position):match('[+-]') then position=position+1 end
            if not input:sub(position,position):match('%d') then bad("missing exponent digits") end
            repeat position=position+1 until not input:sub(position,position):match('%d')
        end
        local value=tonumber(input:sub(begin,position-1))
        if not value or value==math.huge or value==-math.huge then bad("number outside finite range") end
        return value
    end
    local value
    value=function(depth)
        nodes=nodes+1
        if nodes>1000000 then bad("node limit exceeded") end
        if depth>48 then bad("depth exceeds 48") end
        space()
        local c=input:sub(position,position)
        if c=='"' then return quoted()
        elseif c=='{' then
            position=position+1;space()
            local result=setmetatable({},object_mt)
            if input:sub(position,position)=='}' then position=position+1;return result end
            while true do
                space();local key=quoted();nodes=nodes+1
                if rawget(result,key)~=nil then bad("duplicate object key") end
                space();if input:sub(position,position)~=':' then bad("expected colon") end
                position=position+1;result[key]=value(depth+1);space()
                c=input:sub(position,position);position=position+1
                if c=='}' then return result elseif c~=',' then bad("expected comma or object end") end
            end
        elseif c=='[' then
            position=position+1;space()
            local result=setmetatable({},array_mt)
            if input:sub(position,position)==']' then position=position+1;return result end
            while true do
                result[#result+1]=value(depth+1);space()
                c=input:sub(position,position);position=position+1
                if c==']' then return result elseif c~=',' then bad("expected comma or array end") end
            end
        elseif input:sub(position,position+3)=='true' then position=position+4;return true
        elseif input:sub(position,position+4)=='false' then position=position+5;return false
        elseif input:sub(position,position+3)=='null' then position=position+4;return null
        elseif c=='-' or c:match('%d') then return numeric()
        else bad("unexpected token") end
    end
    local result=value(0);space()
    if position~=length+1 then bad("trailing content") end
    return result
end

local function finite(value) return type(value)=='number' and value==value and value~=math.huge and value~=-math.huge end
local function array(value) return type(value)=='table' and getmetatable(value)~=object_mt and value~=null end
local function scalar(value) return type(value)=='string' or type(value)=='boolean' or finite(value) end
local function median(values)
    table.sort(values)
    local n=#values
    return n%2==1 and values[(n+1)//2] or (values[n//2]+values[n//2+1])/2
end
local scenario_fields={'file','mode','config_fingerprint','dataset_fingerprint','random_seed','kind','warmup_ms','measure_ms','concurrency'}
local function same_scenario(left,right)
    if type(left)~='table' or type(right)~='table' then return false end
    for _,key in ipairs(scenario_fields) do
        if not scalar(left[key]) or left[key]~=right[key] then return false end
    end
    return true
end
local function groups(summary)
    if type(summary)~='table' or summary.schema_version~=1 or not array(summary.results) or #summary.results>10000 then
        error('REPORT_SCHEMA: expected schema_version=1 and bounded results array',0)
    end
    local result,failed={},false
    local statuses={PASS=true,FAIL=true,ERROR=true,SKIP=true,TIMEOUT=true,LEAK=true,CRASH=true,MEASURED=true}
    for _,record in ipairs(summary.results) do
        if type(record)~='table' or type(record.id)~='string' or #record.id>8192 then error('REPORT_SCHEMA: invalid result',0) end
        if not statuses[record.status] then error('REPORT_SCHEMA: unknown result status',0) end
        if record.status~='PASS' and record.status~='SKIP' and record.status~='MEASURED' then failed=true end
        if type(record.benchmark)=='table' then
            local id, repetition=record.id:match('^(.-) %[repeat=(%d+)%]$')
            id=id or record.id
            local group=result[id]
            if not group then group={id=id,values={},scenario=record.scenario,seen={}};result[id]=group end
            local measurement=record.benchmark
            local kind=measurement.kind
            local metric=kind=='micro' and 'ns_per_op' or kind=='rpc' and 'ops_per_second' or nil
            if not repetition or group.seen[repetition] or not metric or
                not same_scenario(group.scenario,record.scenario) or record.status~='PASS' and record.status~='MEASURED' or
                not finite(measurement[metric]) or measurement[metric]<=0 or
                not finite(measurement.operations) or measurement.operations<=0 or
                measurement.errors and measurement.errors~=0 then
                group.invalid=true
            else
                group.seen[repetition]=true;group.values[#group.values+1]=measurement[metric]
                group.metric,group.kind=metric,kind
            end
        end
    end
    for _,group in pairs(result) do
        group.repetitions=#group.values
        if #group.values>0 then group.median=median(group.values);group.minimum=group.values[1];group.maximum=group.values[#group.values] end
        group.seen=nil
    end
    return result,failed
end

function M.validate(summary)
    local _,failed=groups(summary)
    return failed
end

function M.compare(current, baseline, options)
    options=options or {}
    local now,now_failed=groups(current)
    local old,old_failed=groups(baseline)
    local output={status='COMPARABLE',items={},warnings={},variable=options.variable or 'code',gate=options.gate or false}
    local left,right=current.environment,baseline.environment
    local environmental
    if type(left)~='table' or type(right)~='table' then environmental='missing environment metadata'
    else
        local fields={'schema_version','os','os_release','arch','cpu_model','compiler','cflags','cppflags','ldflags','worker_count','profile','random_seed','gc_policy','log_policy','load_generator'}
        if output.variable~='runtime' then
            for _,key in ipairs({'ws_version','lua_base','vm_build_id','ws_binary_fingerprint','wsio_binary_fingerprint','vm_abi','host_abi','compiler_abi'}) do fields[#fields+1]=key end
        else
            for _,key in ipairs({'ws_version','lua_base','vm_build_id','ws_binary_fingerprint','wsio_binary_fingerprint'}) do
                if not scalar(left[key]) or not scalar(right[key]) then environmental='missing '..key end
            end
        end
        for _,key in ipairs(fields) do
            if not scalar(left[key]) or left[key]=='unavailable' or left[key]~=right[key] then environmental='missing or different environment.'..key;break end
        end
        if left.profile~='off' or right.profile~='off' then environmental='profiling enabled; use a separate unprofiled measurement' end
    end
    local ids={}
    for id in pairs(now) do ids[id]=true end
    for id in pairs(old) do ids[id]=true end
    local sorted={};for id in pairs(ids) do sorted[#sorted+1]=id end;table.sort(sorted)
    local inconclusive,regression=false,false
    for _,id in ipairs(sorted) do
        local a,b=now[id],old[id]
        local item={id=id,status='COMPARABLE',current=a,baseline=b}
        local reason=environmental
        if not a or not b then reason=reason or 'benchmark missing from one run'
        elseif a.invalid or b.invalid then reason=reason or 'invalid repetition or inconsistent scenario'
        elseif a.repetitions<3 or b.repetitions<3 then reason=reason or 'at least 3 independent repetitions required'
        elseif a.metric~=b.metric or not same_scenario(a.scenario,b.scenario) then reason=reason or 'different scenario/data/measurement configuration'
        end
        if a and b and a.median and b.median and a.metric==b.metric then
            item.metric=a.metric;item.absolute_delta=a.median-b.median
            item.regression_percent=(a.kind=='micro' and item.absolute_delta or -item.absolute_delta)/b.median*100
        end
        if reason then item.status,item.reason='INCONCLUSIVE',reason;inconclusive=true
        elseif options.gate then
            if a.kind~='micro' then item.status,item.reason='INCONCLUSIVE','ns regression gate only supports micro ns/op';inconclusive=true
            else
                local noise=math.max(a.maximum-a.minimum,b.maximum-b.minimum)
                if noise>options.min_regression_ns and noise/math.min(a.median,b.median)*100>options.max_regression_percent then
                    item.status,item.reason='INCONCLUSIVE','repetition spread exceeds gate budgets';inconclusive=true
                elseif item.absolute_delta>options.min_regression_ns and item.regression_percent>options.max_regression_percent then
                    item.status='REGRESSION';regression=true
                else item.status='WITHIN_CONFIGURED_GATE' end
            end
        end
        output.items[#output.items+1]=item
    end
    if #sorted==0 then inconclusive=true;output.warnings[#output.warnings+1]='no benchmark measurements to compare' end
    if now_failed or old_failed then output.status,output.exit_code='ERROR',1
    elseif regression then output.status,output.exit_code='REGRESSION',1
    elseif inconclusive then output.status,output.exit_code='INCONCLUSIVE',3
    else output.status,output.exit_code=options.gate and 'WITHIN_CONFIGURED_GATE' or 'COMPARABLE',0 end
    if not options.gate then output.warnings[#output.warnings+1]='no performance budget configured; this is not a performance pass/fail decision' end
    return output
end

return M
