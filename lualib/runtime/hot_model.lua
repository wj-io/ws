-- M0 executable specification. This module does not implement a managed Lua VM.
local M = {}

local realms = setmetatable({}, { __mode = "k" })
local references = setmetatable({}, { __mode = "k" })
local environments = setmetatable({}, { __mode = "k" })
local script_references = setmetatable({}, { __mode = "k" })
local prepared_batches = setmetatable({}, { __mode = "k" })
local plans = setmetatable({}, { __mode = "k" })
local callbacks = setmetatable({}, { __mode = "k" })
local Realm, Context, Callback = {}, {}, {}
local realm_mt = { __index = Realm }
local callback_mt = { __index = Callback }

local function fail(code, detail)
    error(code .. (detail and (": " .. detail) or ""), 0)
end

local function plain(value, what)
    if type(value) ~= "table" or getmetatable(value) ~= nil then
        fail("INVALID_MODEL_INPUT", what .. " must be a plain table")
    end
    return value
end

local function identity(value, what)
    if type(value) ~= "string" or value == "" then
        fail("INVALID_MODEL_INPUT", what .. " must be a nonempty string")
    end
    return value
end

local function copy_map(source)
    local result = {}
    for key, value in next, source do result[key] = value end
    return result
end

local function literal(value, active)
    local kind = type(value)
    if kind == "nil" or kind == "boolean" or kind == "string" then return value end
    if kind == "number" then
        if value ~= value or value == math.huge or value == -math.huge then
            fail("INVALID_MODEL_INPUT", "initializer must contain finite numbers")
        end
        return value
    end
    if kind ~= "table" or getmetatable(value) ~= nil then
        fail("PREPARE_EFFECT_FORBIDDEN", "initializer must be literal data")
    end
    active = active or {}
    if active[value] then fail("INVALID_MODEL_INPUT", "cyclic initializer") end
    active[value] = true
    local result = {}
    for key, item in next, value do
        if type(key) ~= "string" and (type(key) ~= "number" or math.type(key) ~= "integer") then
            fail("INVALID_MODEL_INPUT", "initializer key must be a string or integer")
        end
        result[key] = literal(item, active)
    end
    active[value] = nil
    return result
end

local function id_list(value, label)
    if value == nil then return {} end
    plain(value, label)
    local result, seen, count = {}, {}, 0
    for key, item in next, value do
        if type(key) ~= "number" or math.type(key) ~= "integer" or key < 1 then
            fail("INVALID_MODEL_INPUT", label .. " must be an array")
        end
        identity(item, label)
        if seen[item] then fail("INVALID_MODEL_INPUT", "duplicate " .. label .. " identity") end
        seen[item], count = true, count + 1
        result[key] = item
    end
    for index = 1, count do
        if result[index] == nil then fail("INVALID_MODEL_INPUT", label .. " must be dense") end
    end
    table.sort(result)
    return result
end

local function same_list(a, b)
    if #a ~= #b then return false end
    for i = 1, #a do if a[i] ~= b[i] then return false end end
    return true
end

local function state(realm)
    local value = realms[realm]
    if not value then fail("INVALID_REALM") end
    return value
end

local function stack(s)
    local thread = coroutine.running()
    local current = s.contexts[thread]
    if not current then
        current = {}
        s.contexts[thread] = current
    end
    return current
end

local function current_segment(s)
    local frames = stack(s)
    return frames[#frames]
end

local function environment(s, env)
    local value = environments[env]
    if not value or value.realm ~= s.realm then fail("FOREIGN_ENVIRONMENT") end
    return value
end

local function get_reference(s, id, env)
    identity(id, "FunctionID")
    env = env or s.default_environment
    local data = environment(s, env)
    local cached = data.references[id]
    if cached then return cached end
    local reference = {}
    references[reference] = { realm = s.realm, id = id, environment = env }
    setmetatable(reference, {
        __call = function(ref, ...) return Realm.call(s.realm, ref, ...) end,
        __tostring = function() return "ModelFunctionRef(" .. id .. ",env=" .. data.id .. ")" end,
        __metatable = "M0 ModelFunctionRef",
    })
    data.references[id] = reference
    s.reference_generation = s.reference_generation + 1
    return reference
end

local function require_reference(s, reference)
    local data = references[reference]
    if not data or data.realm ~= s.realm then fail("FOREIGN_REFERENCE") end
    return data
end

local function add_function(s, lease, id)
    if lease.bindings[id] then return end
    local impl = s.functions[id]
    if not impl then fail("VERSION_CONFLICT", "missing function " .. id) end
    lease.bindings[id] = impl
    for _, dependency in ipairs(impl.deps) do add_function(s, lease, dependency) end
    for _, name in ipairs(impl.imports) do
        if not lease.scripts[name] then
            local script = s.scripts[name]
            if not script then fail("VERSION_CONFLICT", "missing script " .. name) end
            lease.scripts[name] = script
            for _, slot in next, script do
                if slot.kind == "function" then add_function(s, lease, slot.id) end
            end
        end
    end
end

local function capture(s, reference)
    local data = require_reference(s, reference)
    local lease = { bindings = {}, scripts = {}, publication = s.publication, root = data.id }
    add_function(s, lease, data.id)
    return lease
end

local function invoke(s, segment, reference, ...)
    local data = require_reference(s, reference)
    local impl = segment.lease.bindings[data.id]
    if not impl then fail("VERSION_CONFLICT", "undeclared dependency " .. data.id) end
    local env = environment(s, data.environment)
    for _, id in ipairs(impl.captures) do
        if not env.cells[id] then fail("INCOMPATIBLE_ENVIRONMENT", id) end
    end
    local ctx = setmetatable({
        _realm = s.realm, _segment = segment, _environment = data.environment,
        _captures = impl.capture_set, _active = true,
    }, { __index = Context })
    local cleanup <close> = setmetatable({}, { __close = function()
        ctx._active, ctx._segment = false, nil
    end })
    local result = table.pack(pcall(impl.body, ctx, ...))
    if not result[1] then error(result[2], 0) end
    return table.unpack(result, 2, result.n)
end

local function enter_with_lease(s, lease, reference, ...)
    s.next_segment = s.next_segment + 1
    local segment = { id = s.next_segment, lease = lease, owner = tostring(coroutine.running()) }
    local frames = stack(s)
    frames[#frames + 1] = segment
    s.active_segments[segment] = true
    local cleanup <close> = setmetatable({}, { __close = function()
        s.active_segments[segment] = nil
        assert(frames[#frames] == segment, "corrupted model segment stack")
        frames[#frames] = nil
    end })
    local result = table.pack(pcall(invoke, s, segment, reference, ...))
    if not result[1] then error(result[2], 0) end
    return table.unpack(result, 2, result.n)
end

function M.new()
    local realm = setmetatable({}, realm_mt)
    local s = {
        realm = realm, publication = 0, reference_generation = 0,
        functions = {}, scripts = {}, cell_initializers = {},
        next_environment = 0, next_implementation = 0, next_segment = 0,
        contexts = setmetatable({}, { __mode = "k" }),
        active_segments = setmetatable({}, { __mode = "k" }),
        implementations = setmetatable({}, { __mode = "v" }),
        environment_set = setmetatable({}, { __mode = "k" }),
        callback_set = setmetatable({}, { __mode = "k" }),
        prepared_set = setmetatable({}, { __mode = "k" }),
        script_refs = setmetatable({}, { __mode = "v" }),
    }
    realms[realm] = s
    s.default_environment = Realm.new_environment(realm, {})
    return realm
end

function Realm:publication() return state(self).publication end

function Realm:new_environment(initializers)
    local s = state(self)
    plain(initializers, "environment initializers")
    local cells = {}
    for id, value in next, initializers do
        identity(id, "CellID")
        cells[id] = { value = literal(value) }
    end
    local env = {}
    s.next_environment = s.next_environment + 1
    environments[env] = { realm = self, id = s.next_environment, cells = cells,
        references = setmetatable({}, { __mode = "v" }) }
    s.environment_set[env] = true
    s.reference_generation = s.reference_generation + 1
    return env
end

function Realm:cell(id, env)
    local s = state(self)
    identity(id, "CellID")
    local cell = environment(s, env or s.default_environment).cells[id]
    if not cell then fail("UNKNOWN_CELL", id) end
    return cell
end

function Realm:ref(id, env) return get_reference(state(self), id, env) end

function Realm:script(name)
    local s = state(self)
    identity(name, "ScriptID")
    local reference = s.script_refs[name]
    if reference then return reference end
    reference = {}
    script_references[reference] = { realm = self, name = name }
    setmetatable(reference, {
        __index = function(_, key)
            local segment = current_segment(s)
            local script = segment and segment.lease.scripts[name] or s.scripts[name]
            if segment and not segment.lease.scripts[name] then
                fail("VERSION_CONFLICT", "undeclared script " .. name)
            end
            if not script then fail("NO_SCRIPT", name) end
            local slot = script[key]
            if not slot then return nil end
            if slot.kind == "function" then return get_reference(s, slot.id) end
            return slot.value
        end,
        __newindex = function() fail("READ_ONLY_SCRIPT_REF") end,
        __metatable = "M0 ModelScriptRef",
    })
    s.script_refs[name] = reference
    return reference
end

function Realm:call(reference, ...)
    local s = state(self)
    local segment = current_segment(s)
    if segment then return invoke(s, segment, reference, ...) end
    return enter_with_lease(s, capture(s, reference), reference, ...)
end

function Realm:entry(reference, ...)
    local s = state(self)
    return enter_with_lease(s, capture(s, reference), reference, ...)
end

function Context:call(id_or_reference, ...)
    local s = state(self._realm)
    if not self._active or current_segment(s) ~= self._segment then fail("STALE_CONTEXT") end
    local reference = id_or_reference
    if type(reference) == "string" then reference = get_reference(s, reference, self._environment) end
    return invoke(s, self._segment, reference, ...)
end

function Context:script(name)
    if not self._active or current_segment(state(self._realm)) ~= self._segment then fail("STALE_CONTEXT") end
    if not self._segment.lease.scripts[name] then fail("VERSION_CONFLICT", "undeclared script " .. name) end
    return Realm.script(self._realm, name)
end

function Context:cell(id)
    if not self._active or current_segment(state(self._realm)) ~= self._segment then fail("STALE_CONTEXT") end
    if not self._captures[id] then fail("UNDECLARED_CAPTURE", id) end
    return Realm.cell(self._realm, id, self._environment)
end

function Realm:prepare(batch, expected_publication)
    local s = state(self)
    if expected_publication ~= s.publication then fail("VERSION_CONFLICT", "prepare baseline") end
    plain(batch, "batch")
    for key in next, batch do
        if key ~= "functions" and key ~= "scripts" and key ~= "cells" then
            fail("INVALID_MODEL_INPUT", "unknown batch field")
        end
    end
    local source_functions = rawget(batch, "functions") or {}
    local source_scripts = rawget(batch, "scripts") or {}
    local source_cells = rawget(batch, "cells") or {}
    plain(source_functions, "functions")
    plain(source_scripts, "scripts")
    plain(source_cells, "cells")
    local target_functions = copy_map(s.functions)
    local target_scripts = copy_map(s.scripts)
    local initializers, cells = copy_map(s.cell_initializers), {}
    for id, value in next, source_cells do
        identity(id, "CellID")
        local cloned = literal(value)
        if initializers[id] == nil then
            initializers[id], cells[id] = true, { value = cloned }
        end -- Existing Cell initializers are deliberately ignored.
    end
    local new_impls = {}
    for id, spec in next, source_functions do
        identity(id, "FunctionID")
        if spec == false then
            target_functions[id] = nil
        else
            plain(spec, "function descriptor")
            for key in next, spec do
                if key ~= "body" and key ~= "deps" and key ~= "imports" and key ~= "captures" then
                    fail("INVALID_MODEL_INPUT", "unknown function field")
                end
            end
            local body = rawget(spec, "body")
            if type(body) ~= "function" then fail("INVALID_MODEL_INPUT", "body must be a function") end
            local deps = id_list(rawget(spec, "deps"), "dependencies")
            local imports = id_list(rawget(spec, "imports"), "imports")
            local captures = id_list(rawget(spec, "captures"), "captures")
            for _, cellid in ipairs(captures) do
                if initializers[cellid] == nil then fail("UNKNOWN_CELL", cellid) end
            end
            local previous = s.functions[id]
            if previous and previous.body == body and same_list(previous.deps, deps)
                and same_list(previous.imports, imports) and same_list(previous.captures, captures) then
                target_functions[id] = previous
            else
                local capture_set = {}
                for _, cellid in ipairs(captures) do capture_set[cellid] = true end
                local impl = { id = id, body = body, deps = deps, imports = imports,
                    captures = captures, capture_set = capture_set }
                new_impls[#new_impls + 1] = impl
                target_functions[id] = impl
            end
        end
    end
    for name, exports in next, source_scripts do
        identity(name, "ScriptID")
        if exports == false then target_scripts[name] = nil
        else
            plain(exports, "script exports")
            local script = {}
            for key, value in next, exports do
                identity(key, "export name")
                if type(value) == "string" then
                    script[key] = { kind = "function", id = identity(value, "FunctionID") }
                else
                    plain(value, "state export")
                    local id = identity(rawget(value, "cell"), "CellID")
                    if initializers[id] == nil then fail("UNKNOWN_CELL", id) end
                    for field in next, value do
                        if field ~= "cell" then fail("INVALID_MODEL_INPUT", "unknown state export field") end
                    end
                    local old = s.scripts[name] and s.scripts[name][key]
                    if old and old.kind == "state" and old.cell == id then script[key] = old
                    else script[key] = { kind = "new_state", cell = id } end
                end
            end
            target_scripts[name] = script
        end
    end
    for id, impl in next, target_functions do
        for _, dependency in ipairs(impl.deps) do
            if not target_functions[dependency] then fail("UNRESOLVED_DEPENDENCY", id .. " -> " .. dependency) end
        end
        for _, name in ipairs(impl.imports) do
            if not target_scripts[name] then fail("UNRESOLVED_IMPORT", id .. " -> " .. name) end
        end
    end
    for name, script in next, target_scripts do
        for key, slot in next, script do
            if slot.kind == "function" and not target_functions[slot.id] then
                fail("UNRESOLVED_EXPORT", name .. "." .. key)
            end
        end
    end
    local prepared = {}
    prepared_batches[prepared] = { realm = self, baseline = s.publication, status = "PREPARED",
        functions = target_functions, scripts = target_scripts, cells = cells,
        initializers = initializers, new_implementations = new_impls }
    s.prepared_set[prepared] = true
    return prepared
end

local function check_prepared(s, prepared)
    local candidate = prepared_batches[prepared]
    if not candidate or candidate.realm ~= s.realm then fail("FOREIGN_PREPARED") end
    if candidate.status ~= "PREPARED" then fail("PREPARED_CONSUMED", candidate.status) end
    if candidate.baseline ~= s.publication then fail("STALE_PLAN", "publication changed") end
    return candidate
end

local function validate_environments(s, candidate)
    for env in next, s.environment_set do
        local data = environment(s, env)
        for id in next, data.references do
            local impl = candidate.functions[id]
            if impl then
                for _, cellid in ipairs(impl.captures) do
                    if not data.cells[cellid] and not (env == s.default_environment and candidate.cells[cellid]) then
                        fail("INCOMPATIBLE_ENVIRONMENT", "env=" .. data.id .. " needs " .. cellid)
                    end
                end
            end
        end
    end
end

function Realm:plan(prepared)
    local s = state(self)
    local candidate = check_prepared(s, prepared)
    validate_environments(s, candidate)
    local plan = {}
    plans[plan] = { realm = self, prepared = prepared, reference_generation = s.reference_generation,
        baseline = s.publication, status = "PLANNED" }
    return plan
end

function Realm:commit(plan, expected_publication)
    local s = state(self)
    local data = plans[plan]
    if not data or data.realm ~= self then fail("FOREIGN_PLAN") end
    if data.status ~= "PLANNED" then fail("PLAN_CONSUMED", data.status) end
    if expected_publication ~= s.publication or data.baseline ~= s.publication then
        fail("VERSION_CONFLICT", "commit baseline")
    end
    if data.reference_generation ~= s.reference_generation then fail("STALE_PLAN", "reference set changed") end
    local candidate = check_prepared(s, data.prepared)
    validate_environments(s, candidate)
    local default = environment(s, s.default_environment)
    local published_scripts = {}
    for name, script in next, candidate.scripts do
        local exports = {}
        for key, slot in next, script do
            if slot.kind == "new_state" then
                local cell = candidate.cells[slot.cell] or default.cells[slot.cell]
                exports[key] = { kind = "state", cell = slot.cell, value = rawget(cell, "value") }
            else exports[key] = slot end
        end
        published_scripts[name] = exports
    end
    for id, cell in next, candidate.cells do default.cells[id] = cell end
    s.publication = s.publication + 1
    for _, impl in ipairs(candidate.new_implementations) do
        s.next_implementation = s.next_implementation + 1
        impl.serial, impl.publication = s.next_implementation, s.publication
        s.implementations[impl.serial] = impl
    end
    s.functions, s.scripts, s.cell_initializers = candidate.functions, published_scripts, candidate.initializers
    candidate.status, data.status = "COMMITTED", "COMMITTED"
    -- Prepared/plan handles may be cached; they must not pin retired code graphs.
    candidate.functions, candidate.scripts, candidate.cells = nil, nil, nil
    candidate.initializers, candidate.new_implementations = nil, nil
    data.prepared = nil
    return s.publication
end

function Realm:abort(prepared)
    local s = state(self)
    local candidate = prepared_batches[prepared]
    if not candidate or candidate.realm ~= self then fail("FOREIGN_PREPARED") end
    if candidate.status == "COMMITTED" then fail("PREPARED_CONSUMED", "COMMITTED") end
    if candidate.status == "ABORTED" then return false end
    candidate.status = "ABORTED"
    candidate.functions, candidate.scripts, candidate.cells = nil, nil, nil
    candidate.initializers, candidate.new_implementations = nil, nil
    return true
end

function Realm:callback(reference, mode)
    local s = state(self)
    require_reference(s, reference)
    mode = mode or "independent"
    if mode ~= "independent" and mode ~= "fixed" then fail("INVALID_CALLBACK_MODE") end
    local callback = setmetatable({}, callback_mt)
    callbacks[callback] = { realm = self, reference = reference, mode = mode,
        lease = mode == "fixed" and capture(s, reference) or nil }
    s.callback_set[callback] = true
    return callback
end

function Callback:fire(...)
    local data = callbacks[self]
    if not data or not data.reference then fail("CALLBACK_RELEASED") end
    local s = state(data.realm)
    local lease = data.lease or capture(s, data.reference)
    return enter_with_lease(s, lease, data.reference, ...)
end

function Callback:migrate()
    local data = callbacks[self]
    if not data or not data.reference then fail("CALLBACK_RELEASED") end
    if data.mode == "fixed" then data.lease = capture(state(data.realm), data.reference) end
end

function Callback:release()
    local data = callbacks[self]
    if not data or not data.reference then return false end
    data.reference, data.lease = nil, nil
    return true
end

function Realm:diagnostics()
    local s = state(self)
    local result = { publication = s.publication, implementations = {}, segments = {}, callbacks = {}, prepared = {} }
    for serial, impl in next, s.implementations do
        result.implementations[#result.implementations + 1] = {
            serial = serial, function_id = impl.id, created_at = impl.publication,
            current = s.functions[impl.id] == impl,
        }
    end
    local function describe(lease)
        local retained = {}
        for id, impl in next, lease.bindings do retained[#retained + 1] = { id = id, serial = impl.serial } end
        table.sort(retained, function(a, b) return a.id < b.id end)
        return retained
    end
    for segment in next, s.active_segments do
        result.segments[#result.segments + 1] = { id = segment.id, owner = segment.owner,
            publication = segment.lease.publication, retained = describe(segment.lease) }
    end
    for callback in next, s.callback_set do
        local data = callbacks[callback]
        if data.reference then
            result.callbacks[#result.callbacks + 1] = {
                mode = data.mode, publication = data.lease and data.lease.publication or nil,
                retained = data.lease and describe(data.lease) or {},
            }
        end
    end
    for prepared in next, s.prepared_set do
        local candidate = prepared_batches[prepared]
        if candidate.status == "PREPARED" then
            local ids = {}
            for id in next, candidate.functions do ids[#ids + 1] = id end
            table.sort(ids)
            result.prepared[#result.prepared + 1] = { baseline = candidate.baseline, functions = ids }
        end
    end
    table.sort(result.implementations, function(a, b) return a.serial < b.serial end)
    return result
end

return M
