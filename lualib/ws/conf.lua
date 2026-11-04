-- Trusted factory embedded in ws. Configuration text is data, never Lua code.
local native, shared, module, log = ...
local type, next, rawget, rawset, getmetatable = type, next, rawget, rawset, getmetatable
local error, pcall, select, setmetatable = error, pcall, select, setmetatable
local sub, find, match, gsub, upper, lower = string.sub, string.find, string.match, string.gsub, string.upper, string.lower
local concat, sort = table.concat, table.sort
local tonumber, tostring, huge, max_integer = tonumber, tostring, math.huge, math.maxinteger
local math_type, gmatch = math.type, string.gmatch
local M, File = {}, {}
local states = setmetatable({}, {__mode = "k"})
local MAX_BYTES, MAX_NODES, MAX_DEPTH = 4194304, 100000, 32
local NULL = {} -- Private YAML null marker; never escapes into accepted data.

local function trim(value) return (gsub(gsub(value, "^%s+", ""), "%s+$", "")) end
local function message(value) return type(value) == "string" and value or "non-string error" end
local function argument(description) error("CONF_ARGUMENT: " .. description, 3) end
local function fail(code, description, location)
    error(code .. ": " .. (location and (location .. ": ") or "") .. description, 0)
end
local function finite(value) return value == value and value ~= huge and value ~= -huge end
local function integer(value) return type(value) == "number" and math_type(value) == "integer" end

local function path_parts(path, code, location)
    if type(path) ~= "string" or path == "" or find(path, "\0", 1, true) then
        fail(code, "expected a nonempty dotted path", location)
    end
    local out, start = {}, 1
    while true do
        local stop = find(path, ".", start, true)
        local part = sub(path, start, stop and stop - 1 or #path)
        if part == "" then fail(code, "empty dotted-path component", location) end
        out[#out + 1] = part
        if #out > MAX_DEPTH then fail("CONF_LIMIT", "path depth exceeds 32", location) end
        if not stop then return out end
        start = stop + 1
    end
end

local function copy_data(value, budget, ancestors, depth, code)
    budget.nodes = budget.nodes + 1
    if budget.nodes > MAX_NODES then fail("CONF_LIMIT", "data exceeds 100000 nodes") end
    local kind = type(value)
    if kind == "string" then
        budget.bytes = budget.bytes + #value
        if budget.bytes > MAX_BYTES then fail("CONF_LIMIT", "data strings exceed 4 MiB") end
        return value
    end
    if kind == "boolean" or kind == "nil" then return value end
    if kind == "number" and finite(value) then return value end
    if kind ~= "table" then fail(code, "configuration must contain plain finite data") end
    if getmetatable(value) ~= nil then fail(code, "configuration tables cannot have metatables") end
    if depth >= MAX_DEPTH then fail("CONF_LIMIT", "data depth exceeds 32") end
    if ancestors[value] then fail(code, "configuration cannot contain cycles") end
    ancestors[value] = true
    local out = {}
    for key, item in next, value do
        if type(key) ~= "string" and not (integer(key) and key > 0) then
            fail(code, "configuration keys must be strings or positive integers")
        end
        local cloned_key = copy_data(key, budget, ancestors, depth + 1, code)
        out[cloned_key] = copy_data(item, budget, ancestors, depth + 1, code)
    end
    ancestors[value] = nil
    return out
end

local function clone(value, code)
    return copy_data(value, {nodes = 0, bytes = 0}, {}, 0, code or "CONF_PARSE")
end

local function checked_path(value, description)
    local ok, result = pcall(path_parts, value, "CONF_ARGUMENT")
    if not ok then argument(description .. ": " .. message(result)) end
    return result
end

local scalar_types = {string = true, integer = true, number = true, boolean = true, duration_ms = true}
local option_names = {section = true, sections = true, vars = true, env = true, types = true,
                      defaults = true, required = true, validate = true, max_bytes = true, format = true}

local function string_map(value, name)
    if value == nil then return {} end
    if type(value) ~= "table" or getmetatable(value) ~= nil then argument(name .. " must be a plain table") end
    local out, count, bytes = {}, 0, 0
    for key, item in next, value do
        if type(key) ~= "string" or type(item) ~= "string" then
            argument(name .. " must map nonempty string keys to strings without NUL")
        end
        count, bytes = count + 1, bytes + #key + #item
        if count > MAX_NODES or bytes > MAX_BYTES then argument(name .. " exceeds 100000 entries or 4 MiB of strings") end
        if key == "" or find(key, "\0", 1, true) or find(item, "\0", 1, true) then
            argument(name .. " must map nonempty string keys to strings without NUL")
        end
        out[key] = item
    end
    return out
end

local function normalize_options(options)
    if options == nil then options = {} end
    if type(options) ~= "table" or getmetatable(options) ~= nil then argument("options must be a plain table") end
    for key in next, options do
        if not option_names[key] then argument("unknown option") end
    end
    local section = rawget(options, "section")
    if section == nil then section = "CONF" end
    if type(section) ~= "string" or trim(section) == "" or find(section, "\0", 1, true) then argument("section must be a nonempty string") end
    section = upper(trim(section))
    if section == "ENV" or section == "SETTING" then argument("ENV and SETTING cannot be the root section") end
    local out = {section = section, sections = {}, vars = string_map(rawget(options, "vars"), "vars"),
                 env = string_map(rawget(options, "env"), "env"), types = {}, required = {}, defaults = {}}
    local sections = string_map(rawget(options, "sections"), "sections")
    for name, target in next, sections do
        local normalized = upper(trim(name))
        if normalized == "" or normalized == "ENV" or normalized == "CONF" or normalized == "SETTING" or normalized == section or out.sections[normalized] then
            argument("section mapping is reserved or duplicated")
        end
        checked_path(target, "section target")
        out.sections[normalized] = target
    end
    local types = string_map(rawget(options, "types"), "types")
    for path, spec in next, types do
        checked_path(path, "type path")
        local base, dimensions = spec, 0
        while sub(base, -2) == "[]" do base, dimensions = sub(base, 1, -3), dimensions + 1 end
        if dimensions > 2 or not scalar_types[base] then argument("unknown configuration type") end
        out.types[path] = {base = base, dimensions = dimensions}
    end
    local defaults = rawget(options, "defaults")
    if defaults ~= nil then
        if type(defaults) ~= "table" then argument("defaults must be a plain table") end
        local ok, result = pcall(clone, defaults, "CONF_ARGUMENT")
        if not ok then argument(message(result)) end
        out.defaults = result
    end
    local required = rawget(options, "required")
    if required ~= nil then
        if type(required) ~= "table" or getmetatable(required) ~= nil then argument("required must be a dense array of paths") end
        local count, bytes = 0, 0
        for key, value in next, required do
            if not integer(key) or key < 1 then argument("required must be a dense array") end
            if type(value) ~= "string" then argument("required paths must be strings") end
            count, bytes = count + 1, bytes + #value
            if count > MAX_NODES or bytes > MAX_BYTES then argument("required exceeds 100000 paths or 4 MiB of strings") end
            checked_path(value, "required path")
            out.required[key] = value
        end
        if count ~= #out.required then argument("required must be a dense array") end
        for i = 1, count do if out.required[i] == nil then argument("required must be a dense array") end end
    end
    out.validate = rawget(options, "validate")
    if out.validate ~= nil and type(out.validate) ~= "function" then argument("validate must be a function") end
    out.max_bytes = rawget(options, "max_bytes")
    if out.max_bytes == nil then out.max_bytes = 1048576 end
    if not integer(out.max_bytes) or out.max_bytes < 1 or out.max_bytes > MAX_BYTES then argument("max_bytes must be an integer from 1 to 4194304") end
    out.format = rawget(options, "format")
    if out.format ~= nil and out.format ~= "ini" and out.format ~= "yaml" then argument("format must be ini or yaml") end
    return out
end

local function unquote(value)
    value = trim(value)
    if #value >= 2 and sub(value, 1, 1) == '"' and sub(value, -1) == '"' then
        return (gsub(sub(value, 2, -2), '\\"', '"'))
    end
    return value
end

local function split_csv(value, location)
    value = trim(value)
    if value == "" then return {} end
    local quotes = 0
    for i = 1, #value do
        if sub(value, i, i) == '"' and (i == 1 or sub(value, i - 1, i - 1) ~= "\\") then quotes = quotes + 1 end
    end
    if quotes == 2 and sub(value, 1, 1) == '"' and sub(value, -1) == '"' then value = unquote(value) end
    local out, chunks, start, quoted = {}, {}, 1, false
    for i = 1, #value do
        local ch = sub(value, i, i)
        if ch == '"' and (i == 1 or sub(value, i - 1, i - 1) ~= "\\") then
            chunks[#chunks + 1] = sub(value, start, i - 1)
            start, quoted = i + 1, not quoted
        elseif ch == "," and not quoted then
            chunks[#chunks + 1] = sub(value, start, i - 1)
            out[#out + 1] = trim(unquote(concat(chunks)))
            if #out > MAX_NODES then fail("CONF_LIMIT", "array has too many elements", location) end
            chunks, start = {}, i + 1
        end
        if #chunks > MAX_NODES then fail("CONF_LIMIT", "too many quoted fragments", location) end
    end
    chunks[#chunks + 1] = sub(value, start)
    out[#out + 1] = trim(unquote(concat(chunks)))
    return out
end

local duration_units = {ns = 0.000001, us = 0.001, ["µs"] = 0.001, ms = 1,
                        s = 1000, m = 60000, h = 3600000, d = 86400000,
                        M = 2592000000, y = 31536000000}

local function duration(value, location)
    if value == "0" then return 0 end
    local sign, start, result = 1, 1, 0
    if sub(value, 1, 1) == "-" then sign, start = -1, 2
    elseif sub(value, 1, 1) == "+" then start = 2 end
    if start > #value then fail("CONF_PARSE", "invalid duration", location) end
    while start <= #value do
        local a, b, number = find(value, "^(%d+%.?%d*)", start)
        if not a then a, b, number = find(value, "^(%.%d+)", start) end
        if not a then fail("CONF_PARSE", "invalid duration", location) end
        start = b + 1
        local unit
        for _, width in next, {3, 2, 1} do
            local candidate = sub(value, start, start + width - 1)
            if duration_units[candidate] then unit = candidate; break end
        end
        if not unit then fail("CONF_PARSE", "invalid duration unit", location) end
        result = result + tonumber(number) * duration_units[unit]
        if not finite(result) then fail("CONF_PARSE", "duration is outside the finite range", location) end
        start = start + #unit
    end
    return sign * result
end

local function convert_scalar(value, base, location)
    value = trim(value)
    if base == "string" then return unquote(value) end
    if base == "boolean" then
        local normalized = lower(value)
        if normalized == "true" or normalized == "1" or normalized == "yes" or normalized == "y" then return true end
        if normalized == "false" or normalized == "0" or normalized == "no" or normalized == "n" then return false end
        fail("CONF_PARSE", "invalid boolean", location)
    end
    if base == "duration_ms" then return duration(value, location) end
    if base == "integer" then
        if not match(value, "^[+-]?%d+$") then fail("CONF_PARSE", "invalid decimal integer", location) end
        local number = tonumber(value)
        if not integer(number) then fail("CONF_PARSE", "integer is outside the Lua integer range", location) end
        return number
    end
    if not match(value, "^[+-]?[%d%.]+[eE]?[+-]?%d*$") then fail("CONF_PARSE", "invalid decimal number", location) end
    local number = tonumber(value)
    if not number or not finite(number) then fail("CONF_PARSE", "invalid finite number", location) end
    return number
end

local function convert(value, spec, location)
    if not spec then return unquote(value) end
    if spec.dimensions == 0 then return convert_scalar(value, spec.base, location) end
    if spec.dimensions == 1 then
        local out = split_csv(value, location)
        for i = 1, #out do out[i] = convert_scalar(out[i], spec.base, location) end
        return out
    end
    local out = {}
    for raw_row in gmatch(value .. "|", "(.-)|") do
        local row = trim(raw_row)
        if row ~= "" then
            local values = split_csv(row, location)
            for i = 1, #values do values[i] = convert_scalar(values[i], spec.base, location) end
            out[#out + 1] = values
            if #out > MAX_NODES then fail("CONF_LIMIT", "array has too many rows", location) end
        end
    end
    return out
end

local function dense_array(value)
    if type(value) ~= "table" or value == NULL or getmetatable(value) ~= nil then return false end
    local count = 0
    for key in next, value do
        if not integer(key) or key < 1 then return false end
        count = count + 1
    end
    if count == 0 then return false end
    if count ~= #value then return false end
    for i = 1, count do if rawget(value, i) == nil then return false end end
    return true
end

local function at_path(data, path)
    local value = data
    for _, part in next, path_parts(path, "CONF_PARSE") do
        if type(value) ~= "table" then return nil end
        value = rawget(value, part)
    end
    return value
end

local function auto_scalar(value)
    value = trim(value)
    if #value >= 2 and sub(value, 1, 1) == '"' and sub(value, -1) == '"' then return unquote(value) end
    if value == "true" then return true end
    if value == "false" then return false end
    if match(value, "^[+-]?[%d%.]+[eE]?[+-]?%d*$") then
        local number = tonumber(value)
        if number and finite(number) then return number end
    end
    return value
end

local function raw_csv(value, location)
    local out, start, quoted = {}, 1, false
    for i = 1, #value do
        local ch = sub(value, i, i)
        if ch == '"' and (i == 1 or sub(value, i - 1, i - 1) ~= "\\") then quoted = not quoted end
        if ch == "," and not quoted then
            out[#out + 1], start = trim(sub(value, start, i - 1)), i + 1
            if #out > MAX_NODES then fail("CONF_LIMIT", "array has too many elements", location) end
        end
    end
    if quoted then fail("CONF_PARSE", "unterminated quoted array element", location) end
    out[#out + 1] = trim(sub(value, start))
    return out
end

local function infer_ini(value, default, location, dimensions)
    local kind = type(default)
    if kind == "string" then return unquote(value) end
    if kind == "boolean" then return convert_scalar(value, "boolean", location) end
    if kind == "number" then return convert_scalar(value, integer(default) and "integer" or "number", location) end
    if kind == "table" and next(default) ~= nil and not dense_array(default) then
        fail("CONF_PARSE", "a scalar cannot replace a configuration mapping", location)
    end
    dimensions = dimensions or 0
    if dimensions > 2 then fail("CONF_PARSE", "INI arrays support at most two dimensions", location) end
    local array = kind == "table" and dense_array(default)
    if array and type(default[1]) == "table" then
        if dimensions >= 1 then fail("CONF_PARSE", "INI arrays support at most two dimensions", location) end
        local out = {}
        for raw_row in gmatch(value .. "|", "(.-)|") do
            local row = trim(raw_row)
            if row ~= "" then out[#out + 1] = infer_ini(row, default[#out + 1] or default[1], location, dimensions + 1) end
        end
        return out
    end
    local trimmed = trim(value)
    local quoted = #trimmed >= 2 and sub(trimmed, 1, 1) == '"' and sub(trimmed, -1) == '"'
    if not array and quoted then return unquote(trimmed) end
    if not array and find(value, "|", 1, true) then
        if dimensions >= 1 then fail("CONF_PARSE", "INI arrays support at most two dimensions", location) end
        local out = {}
        for raw_row in gmatch(value .. "|", "(.-)|") do
            local row = trim(raw_row)
            if row ~= "" then
                local converted = infer_ini(row, {}, location, dimensions + 1)
                out[#out + 1] = type(converted) == "table" and converted or {converted}
            end
        end
        return out
    end
    if array or find(value, ",", 1, true) then
        local pieces = array and split_csv(value, location) or raw_csv(value, location)
        if trim(value) == "" then return {} end
        local out = {}
        for i = 1, #pieces do
            local previous
            if array then previous = rawget(default, i); if previous == nil then previous = rawget(default, 1) end end
            out[i] = infer_ini(pieces[i], previous, location, dimensions + 1)
        end
        return out
    end
    return auto_scalar(value)
end

local function entry_target(options, section, data)
    local exact = options.section_keys and options.section_keys[section]
    if exact then return rawget(data, exact), "", exact end
    local target = section == options.section and "" or section == "SETTING" and "settings" or options.sections[section]
    return data, target
end

local put_path
local function ini_entry(data, options, section, key, value, location, construction)
    local root, target, exact = entry_target(options, section, data)
    if target == nil then return end
    local path = target == "" and key or target .. "." .. key
    if options.bound_names and not exact and target == "" and options.bound_names[path_parts(path, "CONF_PARSE", location)[1]] then
        fail("CONF_BINDING", "root field conflicts with a bound section name", location)
    end
    local converted
    if options.auto then
        local defaults = exact and options.defaults[exact] or options.defaults
        converted = infer_ini(value, at_path(defaults, path), location)
    else converted = convert(value, options.types[path], location) end
    converted = copy_data(converted, construction, {}, 0, "CONF_PARSE")
    put_path(root, path, converted, location, construction)
end

local function charge_path(budget, nodes, bytes, location)
    if not budget then return end
    budget.nodes, budget.bytes = budget.nodes + nodes, budget.bytes + bytes
    if budget.nodes > MAX_NODES then fail("CONF_LIMIT", "configuration construction exceeds 100000 nodes", location) end
    if budget.bytes > MAX_BYTES then fail("CONF_LIMIT", "configuration construction strings exceed 4 MiB", location) end
end

put_path = function(data, path, value, location, budget)
    local parts = path_parts(path, "CONF_PARSE", location)
    local parent = data
    for i = 1, #parts - 1 do
        local found = rawget(parent, parts[i])
        if found == nil then
            charge_path(budget, 2, #parts[i], location)
            found = {}; rawset(parent, parts[i], found)
        elseif type(found) ~= "table" then fail("CONF_PARSE", "scalar conflicts with a nested path", location) end
        parent = found
    end
    local previous = rawget(parent, parts[#parts])
    if type(previous) == "table" and type(value) ~= "table" then fail("CONF_PARSE", "nested path conflicts with a scalar", location) end
    if previous == nil then charge_path(budget, 1, #parts[#parts], location) end
    rawset(parent, parts[#parts], value)
end

local function required_fields(data, options, location)
    for i = 1, #options.required do
        local current = data
        for _, part in next, path_parts(options.required[i], "CONF_ARGUMENT") do
            if type(current) ~= "table" then current = nil; break end
            current = rawget(current, part)
        end
        if current == nil then fail("CONF_REQUIRED", "required configuration path is missing: " .. options.required[i], location) end
    end
end

-- File acceptance freezes the environment before any user validator runs.
-- Readers of a retained section must observe those inputs, not a later env.
local function config_environment(options)
    local environment = options.environment_snapshot and clone(options.environment_snapshot) or native.environment()
    for key, value in next, options.env do environment[key] = value end
    return environment
end

local function parse_ini_impl(text, options, filename)
    if #text > options.max_bytes or #text > MAX_BYTES then fail("CONF_LIMIT", "configuration text exceeds max_bytes", filename) end
    if find(text, "\0", 1, true) then fail("CONF_PARSE", "configuration text contains NUL", filename) end
    local entries, current, line_no = {}, options.implicit_root and options.section or nil, 0
    for raw in gmatch(text .. "\n", "(.-)\n") do
        line_no = line_no + 1
        local line = trim(raw)
        if line ~= "" and sub(line, 1, 1) ~= "#" then
            local location = (filename or "<text>") .. ":" .. line_no
            if sub(line, 1, 1) == "[" and sub(line, -1) == "]" then
                current = upper(trim(sub(line, 2, -2)))
                if current == "" then fail("CONF_SECTION", "empty section name", location) end
                if not options.retain_sections and not options.capture_sections and current ~= "CONF" and current ~= "ENV" and current ~= "SETTING" and current ~= options.section and not options.sections[current] and not (options.section_keys and options.section_keys[current]) then
                    fail("CONF_SECTION", "unregistered section", location)
                end
            else
                if not current then fail("CONF_PARSE", "key/value appears outside a section", location) end
                local equal = find(line, "=", 1, true)
                if not equal then fail("CONF_PARSE", "missing '='", location) end
                local key, value = trim(sub(line, 1, equal - 1)), trim(sub(line, equal + 1))
                if key == "" then fail("CONF_PARSE", "empty key", location) end
                entries[#entries + 1] = {section = current, key = key, value = value, location = location}
                if #entries > MAX_NODES then fail("CONF_LIMIT", "configuration has too many entries", location) end
            end
        end
    end
    local environment = config_environment(options)
    local expanded_bytes = 0
    local function expand(value, location)
        local chunks, start = {}, 1
        while true do
            local first = find(value, "${", start, true)
            if not first then chunks[#chunks + 1] = sub(value, start); break end
            chunks[#chunks + 1] = sub(value, start, first - 1)
            local last = find(value, "}", first + 2, true)
            if not last then chunks[#chunks + 1] = sub(value, first); break end
            local key = trim(sub(value, first + 2, last - 1))
            local replacement = rawget(options.vars, key)
            if replacement == nil then replacement = rawget(environment, key) end
            if replacement == nil then fail("CONF_VARIABLE", "variable is not defined: " .. key, location) end
            chunks[#chunks + 1] = replacement
            start = last + 1
            if #chunks > MAX_NODES then fail("CONF_LIMIT", "too many variable fragments", location) end
        end
        local length = 0
        for i = 1, #chunks do
            length = length + #chunks[i]
            if length > MAX_BYTES - expanded_bytes then fail("CONF_LIMIT", "expanded configuration exceeds 4 MiB", location) end
        end
        expanded_bytes = expanded_bytes + length
        return concat(chunks)
    end
    for i = 1, #entries do
        local entry = entries[i]
        if entry.section == "ENV" then
            local key = expand(entry.key, entry.location)
            if key == "" or find(key, "=", 1, true) then fail("CONF_PARSE", "invalid ENV key", entry.location) end
            environment[key] = expand(entry.value, entry.location)
        end
    end
    -- Count materialization work as it happens, including repeated assignments,
    -- so many deep paths cannot build an oversized temporary tree before the
    -- final accepted-data check gets a chance to run.
    local construction = {nodes = 0, bytes = 0}
    local data = copy_data(options.defaults, construction, {}, 0, "CONF_PARSE")
    local captured = options.capture_sections and {format = "ini", sections = {}} or nil
    if captured then
        -- Keep empty named sections too; an empty override is still a section.
        for raw in gmatch(text .. "\n", "(.-)\n") do
            local line = trim(raw)
            if sub(line, 1, 1) == "[" and sub(line, -1) == "]" then
                local name = upper(trim(sub(line, 2, -2)))
                if name ~= "ENV" then captured.sections[name] = {entries = {}, syntax = {}} end
            end
        end
    end
    local function accept_entry(section, key, value, location)
        if not captured then return ini_entry(data, options, section, key, value, location, construction) end
        local item = captured.sections[section]
        if not item then item = {entries = {}, syntax = {}}; captured.sections[section] = item end
        put_path(item.syntax, key, value, location, construction)
        item.entries[#item.entries + 1] = {key = key, value = value, location = location}
        charge_path(construction, 1, 0, location)
    end
    for i = 1, #entries do
        local entry = entries[i]
        if entry.section ~= "ENV" then
            accept_entry(entry.section, trim(expand(entry.key, entry.location)), expand(entry.value, entry.location), entry.location)
        end
    end
    local keys = {}
    for key in next, environment do if sub(key, 1, 4) == "CFG_" and #key > 4 then keys[#keys + 1] = key end end
    sort(keys)
    for i = 1, #keys do
        accept_entry(options.section, sub(keys[i], 5), expand(environment[keys[i]], "CFG environment"), "CFG environment")
    end
    if captured then
        for _, item in next, captured.sections do item.syntax = nil end
        return captured
    end
    data = clone(data, "CONF_PARSE")
    required_fields(data, options, filename)
    if options.validate then
        local ok, result, explanation = native.validate(options.validate, data)
        if not ok then fail("CONF_VALIDATE", "validator failed: " .. message(result), filename) end
        if result == false then fail("CONF_VALIDATE", type(explanation) == "string" and explanation or "validator rejected configuration", filename) end
        data = clone(data, "CONF_VALIDATE")
        required_fields(data, options, filename)
    end
    return data
end

local yaml_tags = {str = true, int = true, float = true, bool = true, null = true, map = true, seq = true}

local function yaml_environment(options)
    local environment = config_environment(options)
    local bytes = 0
    local function expand(value, location)
        local chunks, start = {}, 1
        while true do
            local first = find(value, "${", start, true)
            if not first then chunks[#chunks + 1] = sub(value, start); break end
            chunks[#chunks + 1] = sub(value, start, first - 1)
            local last = find(value, "}", first + 2, true)
            if not last then chunks[#chunks + 1] = sub(value, first); break end
            local key = trim(sub(value, first + 2, last - 1))
            local replacement = rawget(options.vars, key)
            if replacement == nil then replacement = rawget(environment, key) end
            if replacement == nil then fail("CONF_VARIABLE", "variable is not defined: " .. key, location) end
            chunks[#chunks + 1], start = replacement, last + 1
            if #chunks > MAX_NODES then fail("CONF_LIMIT", "too many variable fragments", location) end
        end
        local length = 0
        for i = 1, #chunks do
            length = length + #chunks[i]
            if length > MAX_BYTES - bytes then fail("CONF_LIMIT", "expanded configuration exceeds 4 MiB", location) end
        end
        bytes = bytes + length
        return concat(chunks)
    end
    return environment, expand
end

local function parse_yaml_ast(ast, options, filename)
    if ast.kind ~= "map" then fail("CONF_PARSE", "YAML root must be a mapping", filename) end
    local environment, expand = yaml_environment(options)
    local anchors, active, construction = {}, {}, {nodes = 0, bytes = 0}
    local function location(node) return (filename or "<text>") .. ":" .. node.line .. ":" .. node.column end
    local function tag_of(node)
        if not node.tag then return nil end
        local tag = match(node.tag, "^tag:yaml.org,2002:(.+)$")
        if not tag or not yaml_tags[tag] then fail("CONF_PARSE", "unsupported YAML tag", location(node)) end
        return tag
    end
    local function collect(node, depth)
        charge_path(construction, 1, node.anchor and #node.anchor or 0, location(node))
        if depth > MAX_DEPTH then fail("CONF_LIMIT", "YAML depth exceeds 32", location(node)) end
        local tag = tag_of(node)
        if (node.kind == "map" and tag and tag ~= "map") or (node.kind == "seq" and tag and tag ~= "seq") then
            fail("CONF_PARSE", "YAML tag does not match its value", location(node))
        end
        if node.anchor then
            if anchors[node.anchor] then fail("CONF_PARSE", "duplicate YAML anchor", location(node)) end
            anchors[node.anchor] = node
        end
        if node.kind == "map" then
            for i = 1, #node.items do collect(node.items[i][1], depth + 1); collect(node.items[i][2], depth + 1) end
        elseif node.kind == "seq" then for i = 1, #node.items do collect(node.items[i], depth + 1) end end
    end
    collect(ast, 0)
    local function dereference(node)
        if node.kind ~= "alias" then return node end
        local target = anchors[node.name]
        if not target or target.line > node.line or (target.line == node.line and target.column >= node.column) then
            fail("CONF_PARSE", "unknown or forward YAML alias", location(node))
        end
        return target
    end
    local function key_of(node)
        node = dereference(node)
        if node.kind ~= "scalar" or (tag_of(node) and tag_of(node) ~= "str") then
            fail("CONF_PARSE", "YAML mapping keys must be strings", location(node))
        end
        local key = trim(expand(node.value, location(node)))
        if key == "<<" then fail("CONF_PARSE", "YAML merge keys are not supported", location(node)) end
        path_parts(key, "CONF_PARSE", location(node))
        return key
    end
    -- ENV is evaluated before all business values, without changing the process
    -- environment. Its order within the source remains significant.
    local top, names, explicit = {}, {}, false
    local processed_env = {}
    local function process_environment(pair)
        local envnode = dereference(pair[2])
        if envnode.kind ~= "map" then fail("CONF_PARSE", "ENV must be a mapping", location(envnode)) end
        local envkeys = {}
        for j = 1, #envnode.items do
            local envpair = envnode.items[j]
            local name, scalar = key_of(envpair[1]), dereference(envpair[2])
            if envkeys[name] then fail("CONF_PARSE", "duplicate ENV key", location(envpair[1])) end
            envkeys[name] = true
            if find(name, "=", 1, true) or scalar.kind ~= "scalar" then fail("CONF_PARSE", "ENV requires scalar string values", location(scalar)) end
            environment[name] = expand(scalar.value, location(scalar))
        end
        processed_env[pair] = true
    end
    -- Literal ENV sections are collected before expanding any business key,
    -- even when the ENV section appears at the end of the YAML source.
    for i = 1, #ast.items do
        local pair, key = ast.items[i], dereference(ast.items[i][1])
        if key.kind == "scalar" and upper(trim(key.value)) == "ENV" then process_environment(pair) end
    end
    for i = 1, #ast.items do
        local pair = ast.items[i]
        local key = key_of(pair[1])
        local normalized = upper(key)
        local reserved = normalized == "ENV" or normalized == "SETTING" or normalized == "CONF" or normalized == options.section or options.sections[normalized] or (options.section_keys and options.section_keys[normalized])
        local identity = reserved and normalized or key
        if names[identity] then fail("CONF_PARSE", "duplicate YAML mapping key", location(pair[1])) end
        names[identity], top[#top + 1] = true, {key = key, normalized = normalized, node = pair[2], reserved = reserved}
        if normalized == options.section then explicit = true end
        if normalized == "ENV" and not processed_env[pair] then process_environment(pair) end
    end
    local resolve
    local PATH_LEAF = {}
    local function mark_path(seen, path, node)
        local parts = path_parts(path, "CONF_PARSE", location(node))
        local current = seen
        for i = 1, #parts do
            if current[PATH_LEAF] then fail("CONF_PARSE", "duplicate or overlapping YAML path", location(node)) end
            local child = current[parts[i]]
            if not child then charge_path(construction, 1, #parts[i], location(node)); child = {}; current[parts[i]] = child end
            current = child
        end
        if current[PATH_LEAF] or next(current) then fail("CONF_PARSE", "duplicate or overlapping YAML path", location(node)) end
        current[PATH_LEAF] = true
    end
    local function scalar_value(node, default, spec)
        local textvalue, tag = expand(node.value, location(node)), tag_of(node)
        if tag == "map" or tag == "seq" then fail("CONF_PARSE", "YAML scalar has a collection tag", location(node)) end
        local plain = not node.quoted and tag == nil
        local normalized = lower(textvalue)
        local null = tag == "null" or (plain and (textvalue == "" or textvalue == "~" or normalized == "null"))
        if null then
            if tag == "null" and textvalue ~= "" and textvalue ~= "~" and normalized ~= "null" then fail("CONF_PARSE", "invalid YAML null", location(node)) end
            return NULL
        end
        if spec and spec.dimensions ~= 0 then fail("CONF_PARSE", "expected a YAML sequence for array type", location(node)) end
        -- Explicit standard tags must describe a valid scalar even when the
        -- receiving object's default requests a different representation.
        if tag == "int" then convert_scalar(textvalue, "integer", location(node))
        elseif tag == "float" then convert_scalar(textvalue, "number", location(node))
        elseif tag == "bool" and textvalue ~= "true" and textvalue ~= "false" then fail("CONF_PARSE", "invalid YAML boolean", location(node)) end
        if spec then return convert_scalar(textvalue, spec.base, location(node)) end
        if options.auto and default ~= nil then
            if type(default) == "table" then fail("CONF_PARSE", "a scalar cannot replace a configuration mapping or sequence", location(node)) end
            if type(default) == "string" then return textvalue end
            if type(default) == "boolean" then return convert_scalar(textvalue, "boolean", location(node)) end
            if type(default) == "number" then return convert_scalar(textvalue, integer(default) and "integer" or "number", location(node)) end
        end
        if tag == "str" or (node.quoted and not tag) then return textvalue end
        if tag == "bool" then
            if textvalue == "true" then return true end
            if textvalue == "false" then return false end
            fail("CONF_PARSE", "invalid YAML boolean", location(node))
        end
        if tag == "int" then return convert_scalar(textvalue, "integer", location(node)) end
        if tag == "float" then return convert_scalar(textvalue, "number", location(node)) end
        if normalized == ".nan" or normalized == ".inf" or normalized == "+.inf" or normalized == "-.inf" then fail("CONF_PARSE", "YAML numbers must be finite", location(node)) end
        return auto_scalar(textvalue)
    end
    resolve = function(node, default, path, depth, spec)
        node = dereference(node)
        local where = location(node)
        charge_path(construction, 1, 0, where)
        if depth > MAX_DEPTH then fail("CONF_LIMIT", "YAML data depth exceeds 32", where) end
        if active[node] then fail("CONF_PARSE", "recursive YAML aliases are not supported", where) end
        active[node] = true
        spec = spec or options.types[path]
        local value
        if node.kind == "scalar" then
            value = scalar_value(node, default, spec)
            if type(value) == "string" then charge_path(construction, 0, #value, where) end
        elseif node.kind == "seq" then
            if spec and spec.dimensions == 0 then fail("CONF_PARSE", "sequence conflicts with a scalar type", where) end
            if options.auto and default ~= nil and (type(default) ~= "table" or (next(default) ~= nil and not dense_array(default))) then fail("CONF_PARSE", "sequence conflicts with a default scalar or mapping", where) end
            value = {}
            local childspec = spec and {base = spec.base, dimensions = spec.dimensions - 1} or nil
            for i = 1, #node.items do
                local previous
                if type(default) == "table" then previous = rawget(default, i); if previous == nil then previous = rawget(default, 1) end end
                value[i] = resolve(node.items[i], previous, path .. "." .. i, depth + 1, childspec)
                if value[i] == NULL then fail("CONF_PARSE", "null sequence elements are not supported", location(node.items[i])) end
            end
        elseif node.kind == "map" then
            if spec then fail("CONF_PARSE", "mapping conflicts with a scalar or array type", where) end
            if default ~= nil and (type(default) ~= "table" or dense_array(default)) then fail("CONF_PARSE", "mapping conflicts with a default scalar or sequence", where) end
            value = default ~= nil and copy_data(default, construction, {}, depth, "CONF_PARSE") or {}
            local seen = {}
            for i = 1, #node.items do
                local pair = node.items[i]
                local key = key_of(pair[1])
                mark_path(seen, key, pair[1])
                if depth == 0 and options.bound_names and options.bound_names[path_parts(key, "CONF_PARSE", location(pair[1]))[1]] then fail("CONF_BINDING", "root field conflicts with a bound section name", location(pair[1])) end
                local fullpath = path == "" and key or path .. "." .. key
                local previous
                if type(default) == "table" then previous = at_path(default, key) end
                local item = resolve(pair[2], previous, fullpath, depth + 1)
                if item == NULL then
                    local parts, parent = path_parts(key, "CONF_PARSE", where), value
                    for j = 1, #parts - 1 do
                        local found = rawget(parent, parts[j])
                        if found == nil then parent = nil; break
                        elseif type(found) ~= "table" then fail("CONF_PARSE", "scalar conflicts with a nested path", where) end
                        parent = found
                    end
                    if parent then rawset(parent, parts[#parts], nil) end
                else put_path(value, key, item, location(pair[1]), construction) end
            end
        else fail("CONF_PARSE", "invalid YAML node", where) end
        active[node] = nil
        return value
    end
    local rootitems, sections = {}, {}
    for i = 1, #top do
        local entry = top[i]
        if entry.normalized == options.section then
            local root = dereference(entry.node)
            if root.kind ~= "map" then fail("CONF_PARSE", "root section must be a mapping", location(root)) end
            rootitems = root.items
        elseif entry.normalized ~= "ENV" then
            if entry.reserved then sections[#sections + 1] = entry
            elseif explicit then
                if not options.retain_sections and not options.capture_sections then fail("CONF_SECTION", "unregistered section beside an explicit root section", location(entry.node)) end
                if dereference(entry.node).kind ~= "map" then fail("CONF_SECTION", "section beside an explicit root must be a mapping", location(entry.node)) end
            else rootitems[#rootitems + 1] = ast.items[i] end
        end
    end
    local rootnode = {kind = "map", items = rootitems, line = ast.line, column = ast.column}
    if options.cached_section then
        local selected
        if options.cached_section == "CONF" then selected = rootnode end
        for i = 1, #top do
            local entry = top[i]
            if entry.normalized == options.cached_section and entry.normalized ~= "ENV" then selected = dereference(entry.node); break end
        end
        if not selected or selected.kind ~= "map" then fail("CONF_SECTION_NOT_FOUND", "section is not available", filename) end
        local result = resolve(selected, options.defaults, "", 0)
        if options.cached_section == "CONF" then
            local overrides = {}
            for key in next, environment do if sub(key, 1, 4) == "CFG_" and #key > 4 then overrides[#overrides + 1] = key end end
            sort(overrides)
            for i = 1, #overrides do ini_entry(result, options, "CONF", sub(overrides[i], 5), expand(environment[overrides[i]], "CFG environment"), "CFG environment", construction) end
        end
        return clone(result, "CONF_PARSE")
    end
    local data = resolve(rootnode, options.defaults, "", 0)
    for i = 1, #sections do
        local entry = sections[i]
        local root, target, exact = entry_target(options, entry.normalized, data)
        if target ~= nil then
            local sectionnode = dereference(entry.node)
            if sectionnode.kind ~= "map" then fail("CONF_PARSE", "section must be a mapping", location(sectionnode)) end
            if exact then root = resolve(sectionnode, options.defaults[exact], "", 1); rawset(data, exact, root)
            else
                local value = resolve(sectionnode, at_path(options.defaults, target), target, 1)
                put_path(data, target, value, location(sectionnode), construction)
            end
        end
    end
    local keys = {}
    for key in next, environment do if sub(key, 1, 4) == "CFG_" and #key > 4 then keys[#keys + 1] = key end end
    sort(keys)
    for i = 1, #keys do ini_entry(data, options, options.section, sub(keys[i], 5), expand(environment[keys[i]], "CFG environment"), "CFG environment", construction) end
    if options.capture_sections then
        local sections = {CONF = true}
        local canonical = {}
        for i = 1, #top do
            local entry = top[i]
            if entry.normalized ~= "ENV" and dereference(entry.node).kind == "map" then
                if canonical[entry.normalized] then fail("CONF_SECTION", "duplicate case-insensitive section name", location(entry.node)) end
                canonical[entry.normalized] = true
                sections[entry.normalized] = true
                -- Validate even unbound sections before accepting the source.
                if explicit and entry.normalized ~= "CONF" and entry.normalized ~= "SETTING" then resolve(entry.node, nil, "", 0) end
            end
        end
        return {format = "yaml", sections = sections, ast = ast,
                environment = clone(options.environment_snapshot), vars = clone(options.vars), filename = filename}
    end
    data = clone(data, "CONF_PARSE")
    required_fields(data, options, filename)
    if options.validate then
        local ok, result, explanation = native.validate(options.validate, data)
        if not ok then fail("CONF_VALIDATE", "validator failed: " .. message(result), filename) end
        if result == false then fail("CONF_VALIDATE", type(explanation) == "string" and explanation or "validator rejected configuration", filename) end
        data = clone(data, "CONF_VALIDATE")
        required_fields(data, options, filename)
    end
    return data
end

local function parse_yaml_impl(text, options, filename)
    if #text > options.max_bytes or #text > MAX_BYTES then fail("CONF_LIMIT", "configuration text exceeds max_bytes", filename) end
    if find(text, "\0", 1, true) then fail("CONF_PARSE", "configuration text contains NUL", filename) end
    return parse_yaml_ast(native.yaml(text), options, filename)
end

local function parse_impl(text, options, filename)
    if options.format == "yaml" then return parse_yaml_impl(text, options, filename) end
    return parse_ini_impl(text, options, filename)
end

local function file_format(path, settings)
    if settings.format == nil then
        local extension = lower(match(path, "%.([^./]+)$") or "")
        settings.format = (extension == "yaml" or extension == "yml") and "yaml" or "ini"
    end
end

function M.parse(text, options)
    native.check()
    if type(text) ~= "string" then argument("text must be a string") end
    local settings = normalize_options(options)
    local ok, result = pcall(parse_impl, text, settings)
    if not ok then return nil, message(result) end
    return result
end

local function file_state(self)
    local state = states[self]
    if not state then argument("expected a ConfigFile") end
    return state
end

local function operation(self, fn)
    native.check()
    local state = file_state(self)
    if state.closed then return nil, "CONF_CLOSED: configuration file is closed" end
    if state.busy then return nil, "CONF_BUSY: configuration operation is already active" end
    state.busy = true
    local ok, result, extra = pcall(fn, state)
    state.busy = false
    if not ok then
        state.last_error = message(result)
        return nil, state.last_error
    end
    if result == nil and extra ~= nil then state.last_error = extra
    else state.last_error = false end
    return result, extra
end

local function read_candidate(path, options)
    local text, read_error = native.read_file(path, options.max_bytes)
    if text == nil then return nil, read_error end
    options.environment_snapshot = native.environment()
    for key, value in next, options.env do options.environment_snapshot[key] = value end
    options.retain_sections = native.registered or false
    local data = parse_impl(text, options, path)
    return data, text
end

local function halt_watch(state)
    local changed = state.watching
    state.watching = false
    state.watch_generation = state.watch_generation + 1
    state.task_id = false
    state.on_error = false
    return changed
end

local FileMT = {
    __index = File,
    __metatable = "ConfigFile",
    __close = function(self) File.close(self) end,
    __gc = function(self) if states[self] then File.close(self) end end,
}

local function new_file(path, settings, data, text, bindings)
    local file = setmetatable({}, FileMT)
    -- All fields subsequently written after native shared publication already
    -- have slots. The binding defaults remain private and immutable.
    states[file] = {path = path, options = settings, data = data, text = text,
                    bindings = bindings or false,
                    writer = false, dataset = false, version = false, busy = false,
                    section_ticket = false, source_version = false, global_version = false,
                    closed = false, watching = false, watch_generation = 0,
                    interval_ms = 1000, task_id = false, on_error = false,
                    last_error = false, last_reported = false, reloads = 0}
    return file
end

local function check_bindings(bindings)
    local seen, budget = {}, {nodes = 0, bytes = 0}
    local function walk(value, depth)
        local kind = type(value)
        charge_path(budget, 1, kind == "string" and #value or 0)
        if kind ~= "table" then
            if kind ~= "nil" and kind ~= "boolean" and kind ~= "string" and not (kind == "number" and finite(value)) then
                fail("CONF_BINDING", "bound objects must contain plain finite data")
            end
            return
        end
        if getmetatable(value) ~= nil then fail("CONF_BINDING", "bound objects cannot have metatables") end
        if depth >= MAX_DEPTH then fail("CONF_LIMIT", "bound object depth exceeds 32") end
        if seen[value] then fail("CONF_BINDING", "bound object trees cannot overlap or contain aliases or cycles") end
        seen[value] = true
        for key, item in next, value do
            if type(key) ~= "string" and not (integer(key) and key > 0) then fail("CONF_BINDING", "bound object keys must be strings or positive integers") end
            walk(key, depth + 1); walk(item, depth + 1)
        end
    end
    for i = 1, #bindings do
        if type(bindings[i].target) ~= "table" then fail("CONF_BINDING", "each bound object must be a plain table") end
        if dense_array(bindings[i].target) then fail("CONF_BINDING", "a root or section object must be a mapping") end
        walk(bindings[i].target, 0)
    end
end

local function binding_patches(bindings, candidate)
    check_bindings(bindings)
    local patches, budget = {}, {nodes = 0, bytes = 0}
    local function append(target, key, value)
        charge_path(budget, 1, 0)
        patches[#patches + 1] = {target, key, value, false}
    end
    local function diff(target, value, depth)
        if depth >= MAX_DEPTH then fail("CONF_LIMIT", "bound object depth exceeds 32") end
        for key, previous in next, target do
            local item = rawget(value, key)
            if item == nil then append(target, key, nil)
            elseif type(previous) == "table" and type(item) == "table" then diff(previous, item, depth + 1)
            elseif previous ~= item then
                if type(item) == "table" then item = copy_data(item, budget, {}, depth + 1, "CONF_BINDING") end
                append(target, key, item)
            end
        end
        for key, item in next, value do
            if rawget(target, key) == nil then
                if type(item) == "table" then item = copy_data(item, budget, {}, depth + 1, "CONF_BINDING") end
                append(target, key, item)
            end
        end
    end
    for i = 1, #bindings do
        local binding = bindings[i]
        if binding.key then diff(binding.target, candidate[binding.key], 0)
        else
            -- Published data combines root fields and named sections, whereas
            -- the root target receives only its own fields.
            local root = {}
            for key, value in next, candidate do if not binding.names[key] then root[key] = value end end
            diff(binding.target, root, 0)
        end
    end
    return patches
end

local function prepare_sections(path, text, settings, expected)
    return native.prepare_sections and native.prepare_sections(path, text, settings.format,
        settings.environment_snapshot, settings.vars, expected or nil) or nil
end

local function check_sections(ticket)
    if native.check_sections then native.check_sections(ticket) end
end

local function commit_sections(state, ticket)
    local source_version, global_version
    if native.commit_sections then source_version, global_version = native.commit_sections(ticket) end
    state.section_ticket = ticket or false
    state.source_version, state.global_version = source_version or false, global_version or false
end

local function open_impl(path, settings)
    local data, text = read_candidate(path, settings)
    if data == nil then return nil, text end
    local ticket = prepare_sections(path, text, settings)
    local file = new_file(path, settings, data, text)
    local state = states[file]
    native.apply({}, function()
        check_sections(ticket)
        commit_sections(state, ticket)
        return true
    end)
    return file
end

---Read a configuration file and atomically retain its original sections.
---@param path string Configuration path relative to the runtime configuration directory.
---@param options? table Existing parser, defaults, validation and resource options.
---@return table|nil file Accepted VM-local handle; closing it does not remove global sections.
---@return string|nil error Failure leaves the process cache unchanged.
function M.open(path, options)
    native.check()
    if type(path) ~= "string" or path == "" or find(path, "\0", 1, true) then argument("path must be a nonempty string without NUL") end
    local settings = normalize_options(options)
    file_format(path, settings)
    local ok, file, failure = pcall(open_impl, path, settings)
    if not ok then return nil, message(file) end
    return file, failure
end

local function load_impl(path, object, ...)
    if type(path) ~= "string" or path == "" or find(path, "\0", 1, true) then argument("filename must be a nonempty string without NUL") end
    local count = select("#", ...)
    if count % 2 ~= 0 then argument("sections must be name/object pairs") end
    if count > MAX_NODES then fail("CONF_LIMIT", "too many section bindings") end
    local names, bindings, section_keys, name_bytes = {}, {}, {}, 0
    bindings[1] = {target = object, key = false, names = names}
    for i = 1, count, 2 do
        local name, target = select(i, ...), select(i + 1, ...)
        if type(name) ~= "string" or trim(name) == "" or trim(name) ~= name or find(name, "\0", 1, true) then argument("section names must be nonempty strings without surrounding whitespace or NUL") end
        name_bytes = name_bytes + #name
        if name_bytes > MAX_BYTES then fail("CONF_LIMIT", "section names exceed 4 MiB") end
        local normalized = upper(name)
        if normalized == "ENV" or normalized == "CONF" or normalized == "SETTING" or section_keys[normalized] then argument("section name is reserved or duplicated") end
        names[name], section_keys[normalized] = true, name
        bindings[#bindings + 1] = {target = target, key = name}
    end
    check_bindings(bindings)
    local settings = normalize_options()
    settings.auto, settings.implicit_root = true, true
    settings.bound_names, settings.section_keys = names, section_keys
    local defaults, budget = {}, {nodes = 0, bytes = 0}
    defaults = copy_data(object, budget, {}, 0, "CONF_BINDING")
    for i = 2, #bindings do
        local binding = bindings[i]
        if rawget(defaults, binding.key) ~= nil then fail("CONF_BINDING", "root field conflicts with a bound section name") end
        charge_path(budget, 1, #binding.key)
        defaults[binding.key] = copy_data(binding.target, budget, {}, 1, "CONF_BINDING")
    end
    settings.defaults = defaults
    file_format(path, settings)
    local data, text = read_candidate(path, settings)
    if data == nil then error(message(text), 0) end
    local patches = binding_patches(bindings, data)
    local ticket = prepare_sections(path, text, settings)
    local file = new_file(path, settings, data, text, bindings)
    local state = states[file]
    native.apply(patches, function()
        check_sections(ticket)
        commit_sections(state, ticket)
        return true
    end)
    return file
end

---Load defaults-backed objects and publish file sections as one accepted source.
---@param filename string YAML/INI path; ordinary sections need not be explicitly bound.
---@param object table Root defaults and update target; failure leaves all targets unchanged.
---@param ... any Optional section name/object pairs.
---@return boolean ok Whether objects and process sections were committed.
---@return string|nil error Failure explanation, including bounded global-cache capacity.
---@return table|nil file Accepted handle for reload/watch; its close retains process sections.
function M.load(filename, object, ...)
    native.check()
    local ok, file = pcall(load_impl, filename, object, ...)
    if not ok then return false, message(file) end
    return true, nil, file
end

---Overlay one retained section onto this VM's own default object without I/O or MQ.
---@param name string Case-insensitive section name; ENV is private to expansion.
---@param object table Plain mapping with defaults; nested identity is retained where possible.
---@return boolean ok False on missing section, invalid data or exhausted resources.
---@return string|nil error Failure leaves object unchanged.
---@return integer|nil version Process configuration generation selected by this read.
function M.load_section(name, object)
    native.check()
    local ok, version = pcall(function()
        if type(name) ~= "string" or name == "" or trim(name) ~= name or find(name, "\0", 1, true) then argument("section name must be nonempty without surrounding whitespace or NUL") end
        local bindings = {{target = object, key = false, names = {}}}
        check_bindings(bindings)
        if not native.section then fail("CONF_SECTION_NOT_FOUND", "no retained configuration section") end
        local candidate, selected = native.section(upper(name), object)
        if candidate == nil then error(message(selected), 0) end
        local patches = binding_patches(bindings, candidate)
        native.apply(patches)
        return selected
    end)
    if not ok then return false, message(version) end
    return true, nil, version
end

function File:get(...)
    native.check()
    local state = file_state(self)
    if state.closed then return nil, "CONF_CLOSED: configuration file is closed" end
    local value = state.data
    local count = select("#", ...)
    if count > MAX_DEPTH then argument("get path exceeds 32 components") end
    for i = 1, count do
        local key = select(i, ...)
        if type(key) ~= "string" and not (integer(key) and key > 0) then argument("get components must be strings or positive integers") end
        if type(value) ~= "table" then return nil end
        value = rawget(value, key)
    end
    if type(value) ~= "table" then return value end
    return clone(value, "CONF_PARSE")
end

function File:values()
    native.check()
    local state = file_state(self)
    if state.closed then return nil, "CONF_CLOSED: configuration file is closed" end
    return clone(state.data, "CONF_PARSE")
end

function File:publish(data_name)
    native.check()
    if type(data_name) ~= "string" or data_name == "" or find(data_name, "\0", 1, true) then argument("data_name must be a nonempty string without NUL") end
    return operation(self, function(state)
        if state.dataset and state.dataset ~= data_name then return nil, "CONF_BOUND: configuration is already bound to another dataset" end
        local ok, writer = pcall(shared.writer, data_name)
        if not ok then return nil, "CONF_PUBLISH: " .. message(writer) end
        if state.writer then writer = state.writer end
        local expected = state.version
        if not expected then
            local version_ok, current = pcall(writer.version, writer)
            if not version_ok then return nil, "CONF_PUBLISH: " .. message(current) end
            expected = current
        end
        local published, version = pcall(writer.publish, writer, state.data, expected)
        if not published then return nil, "CONF_PUBLISH: " .. message(version) end
        state.writer, state.dataset, state.version = writer, data_name, version
        return version
    end)
end

function File:reload(force)
    native.check()
    if force ~= nil and type(force) ~= "boolean" then argument("force must be a boolean") end
    return operation(self, function(state)
        check_sections(state.section_ticket or nil)
        local text, read_error = native.read_file(state.path, state.options.max_bytes)
        if text == nil then return nil, read_error end
        if not force and text == state.text then return false, state.version or nil end
        state.options.environment_snapshot = native.environment()
        for key, value in next, state.options.env do state.options.environment_snapshot[key] = value end
        local candidate = parse_impl(text, state.options, state.path)
        local ticket = prepare_sections(state.path, text, state.options, state.source_version)
        local version = state.version
        local reloads = state.reloads < max_integer and state.reloads + 1 or state.reloads
        local patches = state.bindings and binding_patches(state.bindings, candidate) or {}
        local function commit()
            check_sections(ticket)
            if state.writer then
                local ok, result = pcall(state.writer.publish, state.writer, candidate, state.version)
                if not ok then fail("CONF_PUBLISH", message(result)) end
                version = result
            end
            -- Keep post-CAS helpers at the call depth already exercised by
            -- check_sections and pcall(writer.publish); do not add callbacks
            -- or allocating work between this publication and field commits.
            commit_sections(state, ticket)
            -- No allocation or user callback follows successful shared CAS.
            -- native.apply keeps GC stopped until these existing state slots
            -- and every object patch have committed together.
            state.data, state.text, state.version = candidate, text, version
            state.reloads = reloads
            return true
        end
        native.apply(patches, commit)
        return true, version or nil
    end)
end

local function watch_options(options)
    if options == nil then options = {} end
    if type(options) ~= "table" or getmetatable(options) ~= nil then argument("watch options must be a plain table") end
    for key in next, options do
        if key ~= "interval_ms" and key ~= "on_error" then argument("unknown watch option") end
    end
    local interval = rawget(options, "interval_ms")
    if interval == nil then interval = 1000 end
    if not integer(interval) or interval < 10 or interval > 3600000 then argument("interval_ms must be an integer from 10 to 3600000") end
    local on_error = rawget(options, "on_error")
    if on_error ~= nil and type(on_error) ~= "function" then argument("on_error must be a function") end
    return interval, on_error
end

local function warn_file(path, failure)
    -- Diagnostic failures must not terminate configuration monitoring.
    pcall(log.warn, "config", "file", path, "error", failure)
end

local function watch_loop(file, state, generation)
    local function continuing()
        if state.closed or not state.watching or state.watch_generation ~= generation then return false end
        local current = module.status(module.self())
        return current and current.state ~= "QUIESCING"
    end
    while continuing() do
        -- Polling cadence controls file I/O, while short sleeps keep a long
        -- configured interval from delaying unwatch or module drain/stop.
        local remaining = state.interval_ms
        while remaining > 0 and continuing() do
            local delay = remaining < 100 and remaining or 100
            module.sleep(delay)
            remaining = remaining - delay
        end
        if not continuing() then break end
        local changed, failure = File.reload(file)
        if changed == nil then
            if failure ~= state.last_reported then
                state.last_reported = failure
                warn_file(state.path, failure)
                local callback = state.on_error
                if callback then
                    local ok, callback_error = pcall(callback, failure, file)
                    if not ok then warn_file(state.path, "CONF_CALLBACK: " .. message(callback_error)) end
                end
            end
        else state.last_reported = false end
    end
    if state.watch_generation == generation then
        state.watching, state.task_id, state.on_error = false, false, false
    end
end

function File:watch(options)
    native.check()
    local interval, on_error = watch_options(options)
    return operation(self, function(state)
        if state.watching then return state.task_id end
        if not state.writer and not state.section_ticket then return nil, "CONF_NOT_PUBLISHED: publish before starting a watcher" end
        local generation = state.watch_generation + 1
        local id = module.spawn_child(function() watch_loop(self, state, generation) end)
        state.watch_generation, state.interval_ms = generation, interval
        state.on_error, state.task_id, state.watching = on_error or false, id, true
        state.last_reported = false
        return id
    end)
end

function File:unwatch()
    native.check()
    local state = file_state(self)
    if state.closed then return false end
    if state.busy then return nil, "CONF_BUSY: configuration operation is already active" end
    return halt_watch(state)
end

function File:close()
    local state = file_state(self)
    if state.closed then return false end
    if state.busy then return nil, "CONF_BUSY: configuration operation is already active" end
    halt_watch(state)
    state.closed = true
    state.data, state.text, state.options, state.writer, state.bindings, state.section_ticket = false, false, false, false, false, false
    return true
end

function File:status()
    native.check()
    local state = file_state(self)
    return {path = state.path, dataset = state.dataset or nil, version = state.version or nil,
            source_version = state.source_version or nil, global_version = state.global_version or nil,
            watching = state.watching, interval_ms = state.interval_ms,
            last_error = state.last_error or nil, reloads = state.reloads, closed = state.closed}
end

-- This second factory result is C-private. Business bindings request only M;
-- no AST, frozen environment or control-state reference reaches a module VM.
local Controls = {}

function Controls.capture(text, format, filename, environment, vars)
    -- The caller already enforced its input limit. Retention must accept any
    -- valid public max_bytes value, rather than reapplying the 1 MiB default.
    local settings = normalize_options({format = format, vars = vars, max_bytes = MAX_BYTES})
    settings.environment_snapshot = clone(environment, "CONF_ARGUMENT")
    settings.capture_sections, settings.retain_sections, settings.implicit_root = true, true, true
    return parse_impl(text, settings, filename)
end

function Controls.materialize(snapshot, name, defaults)
    local settings = normalize_options({defaults = defaults, format = snapshot.format, vars = snapshot.vars})
    settings.auto, settings.retain_sections = true, true
    if snapshot.format == "yaml" then
        settings.environment_snapshot = snapshot.environment
        settings.cached_section = name
        return parse_yaml_ast(snapshot.ast, settings, snapshot.filename)
    end
    settings.section = name
    local data = clone(defaults, "CONF_BINDING")
    local construction = {nodes = 0, bytes = 0}
    local section = snapshot.sections[name]
    if not section then fail("CONF_SECTION_NOT_FOUND", "no retained configuration section") end
    for i = 1, #section.entries do
        local entry = section.entries[i]
        ini_entry(data, settings, name, entry.key, entry.value, entry.location, construction)
    end
    return clone(data, "CONF_PARSE")
end

return M, Controls
