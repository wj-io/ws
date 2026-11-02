-- Trusted factory embedded in ws. The native bridge is never exported.
local native, module = ...
local type, next, rawget, rawlen, rawequal = type, next, rawget, rawlen, rawequal
local getmetatable, setmetatable = getmetatable, setmetatable
local error, pcall, select = error, pcall, select
local pack, unpack, concat = table.pack, table.unpack, table.concat
local sub, find, format = string.sub, string.find, string.format
local min, max, ceil, floor = math.min, math.max, math.ceil, math.floor
local integer = math.type
local M, Context = {}, {}
local descriptors = setmetatable({}, {__mode="k"})
local suites = setmetatable({}, {__mode="k"})
local contexts = setmetatable({}, {__mode="k"})
local special_errors = setmetatable({}, {__mode="k"})
local MAX_DIAGNOSTIC, MAX_ERRORS = 16384, 64

local function argument(message)
    error("TEST_ARGUMENT: " .. message, 3)
end

local function plain(value, name)
    if type(value) ~= "table" or getmetatable(value) ~= nil then
        argument(name .. " must be a plain table")
    end
    return value
end

local function text(value, name, maximum)
    if type(value) ~= "string" or #value == 0 or #value > (maximum or 1024)
        or find(value, "\0", 1, true) then argument(name .. " must be a nonempty bounded string without NUL") end
    return value
end

local function positive(value, name, default, zero, maximum)
    if value == nil then return default end
    if type(value) ~= "number" or integer(value) ~= "integer"
        or value < (zero and 0 or 1) or value > (maximum or 3600000) then
        argument(name .. " is outside its integer range")
    end
    return value
end

local function dense(array, name)
    plain(array, name)
    local length = rawlen(array)
    if length > 10000 then argument(name .. " exceeds 10000 entries") end
    local count = 0
    for key in next, array do
        if type(key) ~= "number" or integer(key) ~= "integer" or key < 1 or key > length then
            argument(name .. " must be a dense array")
        end
        count = count + 1
    end
    if count ~= length then argument(name .. " must be a dense array") end
    return length
end

local function render(value)
    local chunks, bytes, nodes, seen = {}, 0, 0, {}
    local function add(part)
        if bytes >= MAX_DIAGNOSTIC then return end
        local remaining = MAX_DIAGNOSTIC - bytes
        if #part > remaining then part = sub(part, 1, remaining) end
        chunks[#chunks + 1], bytes = part, bytes + #part
    end
    local visit
    visit = function(item, depth)
        nodes = nodes + 1
        if nodes > 256 then add("<node-limit>"); return end
        local kind = type(item)
        if kind == "string" then
            local prefix = #item > 1024 and sub(item, 1, 1024) or item
            add(format("%q", prefix))
            if #item > 1024 then add("<string-limit>") end
        elseif kind == "nil" then add("nil")
        elseif kind == "boolean" then add(item and "true" or "false")
        elseif kind == "number" then add(format("%s", item))
        elseif kind ~= "table" then add("<" .. kind .. ">")
        elseif seen[item] then add("<cycle>")
        elseif depth >= 3 then add("<depth-limit>")
        else
            seen[item] = true
            add("{")
            local count = 0
            for key, child in next, item do
                count = count + 1
                if count > 32 then add("<item-limit>"); break end
                if count > 1 then add(", ") end
                add("["); visit(key, depth + 1); add("]="); visit(child, depth + 1)
                if bytes >= MAX_DIAGNOSTIC or nodes > 256 then break end
            end
            add("}")
            seen[item] = nil
        end
    end
    visit(value, 0)
    return concat(chunks)
end

local function context(self)
    local state = contexts[self]
    if not state or state.closed then argument("test context is no longer active") end
    return state
end

local function message(value)
    if type(value) == "string" then return #value > MAX_DIAGNOSTIC and sub(value, 1, MAX_DIAGNOSTIC) or value end
    local special = special_errors[value]
    return special and special.message or render(value)
end

local function record(state, phase, kind, value)
    if #state.errors < MAX_ERRORS then
        state.errors[#state.errors + 1] = {phase=phase, kind=kind, message=message(value)}
    else state.errors_truncated = true end
    if kind == "assert" then state.failed = true else state.errored = true end
end

local function assertion(self, detail)
    local state = context(self)
    detail = message(detail)
    record(state, state.phase, "assert", detail)
    native.mark_failure(detail)
    local marker = {}
    special_errors[marker] = {kind="assert", message=detail}
    error(marker, 0)
end

function Context:fail(detail)
    assertion(self, detail or "explicit test failure")
end

function Context:eq(actual, expected, detail)
    context(self)
    if not rawequal(actual, expected) then
        assertion(self, (detail and message(detail) .. ": " or "") ..
            "expected " .. render(expected) .. ", got " .. render(actual))
    end
    return true
end

local function deep_equal(actual, expected)
    local pairs_seen, nodes = {}, 0
    local compare
    compare = function(left, right, depth)
        nodes = nodes + 1
        if nodes > 10000 then return nil, "deep comparison exceeds 10000 nodes" end
        if rawequal(left, right) then return true end
        if type(left) ~= "table" or type(right) ~= "table" then return false end
        if depth >= 32 then return nil, "deep comparison exceeds depth 32" end
        local row = pairs_seen[left]
        if row and row[right] then return true end
        if not row then row = {}; pairs_seen[left] = row end
        row[right] = true
        for key, item in next, left do
            nodes = nodes + 1
            if nodes > 10000 then return nil, "deep comparison exceeds 10000 nodes" end
            local same, reason = compare(item, rawget(right, key), depth + 1)
            if not same then return same, reason end
        end
        for key in next, right do
            nodes = nodes + 1
            if nodes > 10000 then return nil, "deep comparison exceeds 10000 nodes" end
            if rawget(left, key) == nil then return false end
        end
        return true
    end
    return compare(actual, expected, 0)
end

function Context:deep_eq(actual, expected, detail)
    context(self)
    local same, reason = deep_equal(actual, expected)
    if not same then
        assertion(self, (detail and message(detail) .. ": " or "") .. (reason or
            ("expected " .. render(expected) .. ", got " .. render(actual))))
    end
    return true
end

function Context:truthy(value, detail)
    context(self)
    if not value then assertion(self, detail or ("expected truthy, got " .. render(value))) end
    return true
end

function Context:raises(fn, contains)
    context(self)
    if type(fn) ~= "function" then argument("raises requires a function") end
    if contains ~= nil and type(contains) ~= "string" then argument("raises contains must be a literal string") end
    local ok, failure = pcall(fn)
    if ok then assertion(self, "expected a business error, function returned normally") end
    if special_errors[failure] then error(failure, 0) end
    local detail = type(failure) == "string" and failure or render(failure)
    if contains and not find(detail, contains, 1, true) then
        assertion(self, "error did not contain " .. render(contains) .. ": " .. message(detail))
    end
    return failure
end

function Context:skip(reason)
    local state = context(self)
    reason = text(reason, "skip reason")
    state.skipped = reason
    local marker = {}
    special_errors[marker] = {kind="skip", message=reason}
    error(marker, 0)
end

function Context:defer(fn)
    local state = context(self)
    if type(fn) ~= "function" then argument("defer requires a function") end
    if state.running_defer then argument("defer cannot register another defer") end
    if #state.defers >= 1024 then argument("too many deferred cleanup functions") end
    state.defers[#state.defers + 1] = fn
end

function Context:eventually(predicate, options)
    context(self)
    if type(predicate) ~= "function" then argument("eventually requires a predicate") end
    options = options == nil and {} or plain(options, "eventually options")
    for key in next, options do
        if key ~= "timeout_ms" and key ~= "interval_ms" then argument("unknown eventually option") end
    end
    local timeout = positive(rawget(options, "timeout_ms"), "timeout_ms", 1000)
    local interval = positive(rawget(options, "interval_ms"), "interval_ms", 10)
    if native.remaining_ms then timeout = min(timeout, max(0, native.remaining_ms())) end
    local deadline = native.now_ns() + timeout * 1000000
    local detail
    while true do
        local ready, why = native.call_no_yield(predicate)
        if ready == true then return true end
        if ready ~= false and ready ~= nil then argument("eventually predicate must return a boolean") end
        detail = why
        local remaining = deadline - native.now_ns()
        if remaining <= 0 then
            assertion(self, "eventually timed out" .. (detail ~= nil and (": " .. message(detail)) or ""))
        end
        module.sleep(min(interval, max(1, ceil(remaining / 1000000))))
    end
end

function Context:mock_import(name, replacement)
    context(self)
    if type(name) ~= "string" then argument("mock_import name must be a string") end
    return native.mock_import(name, replacement)
end

function Context:write_file(path, bytes)
    context(self)
    if type(path) ~= "string" or type(bytes) ~= "string" then argument("write_file requires path and bytes strings") end
    return native.write_file(path, bytes)
end

local function descriptor(kind, name, fn, options)
    text(name, kind .. " name", 512)
    if type(fn) ~= "function" then argument(kind .. " body must be a function") end
    options = options == nil and {} or plain(options, kind .. " options")
    local out = {name=name, fn=fn, kind=kind}
    local allowed = kind == "case" and {timeout_ms=true, skip=true} or
        {timeout_ms=true, skip=true, kind=true, warmup_ms=true, measure_ms=true, repeats=true, concurrency=true}
    for key in next, options do if not allowed[key] then argument("unknown " .. kind .. " option") end end
    if rawget(options, "timeout_ms") ~= nil then out.timeout_ms = positive(options.timeout_ms, "timeout_ms") end
    if rawget(options, "skip") ~= nil then out.skip = text(options.skip, "skip reason") end
    if kind == "bench" then
        out.bench_kind = options.kind or "micro"
        if out.bench_kind ~= "micro" and out.bench_kind ~= "rpc" then argument("benchmark kind must be micro or rpc") end
        out.warmup_ms = positive(options.warmup_ms, "warmup_ms", 1000, true)
        out.measure_ms = positive(options.measure_ms, "measure_ms", 3000)
        out.repeats = positive(options.repeats, "repeats", 5, false, 1000)
        out.concurrency = positive(options.concurrency, "concurrency", 1, false, 1024)
        if out.bench_kind == "micro" and out.concurrency ~= 1 then argument("micro concurrency must be 1") end
    end
    descriptors[out] = kind
    return out
end

function M.case(name, fn, options) return descriptor("case", name, fn, options) end
function M.bench(name, fn, options) return descriptor("bench", name, fn, options) end

function M.suite(spec)
    plain(spec, "suite")
    text(rawget(spec, "name"), "suite name", 512)
    local out = {name=spec.name, cases={}, benchmarks={}}
    for _, hook in next, {"before_each", "after_each"} do
        local fn = rawget(spec, hook)
        if fn ~= nil and type(fn) ~= "function" then argument(hook .. " must be a function") end
        out[hook] = fn
    end
    for _, field in next, {"cases", "benchmarks"} do
        local source = rawget(spec, field)
        if source ~= nil then
            local count, names = dense(source, field), {}
            for i=1,count do
                local item = rawget(source, i)
                local wanted = field == "cases" and "case" or "bench"
                if descriptors[item] ~= wanted then argument(field .. " must contain test." .. wanted .. " descriptors") end
                if names[item.name] then argument("duplicate " .. wanted .. " name: " .. item.name) end
                names[item.name] = true
                out[field][i] = item
            end
        end
    end
    if #out.cases == 0 and #out.benchmarks == 0 then argument("suite must contain cases or benchmarks") end
    suites[out] = true
    return out
end

function M._collect(suite)
    if not suites[suite] then
        -- Discovery also visits helper-only *.test.ws exports. Only plain
        -- tables qualify; malformed entries must not silently become helpers.
        if type(suite) == "table" and getmetatable(suite) == nil then
            return {name="<helper>", cases={}, benchmarks={}, helper=true}
        end
        argument("entry must return test.suite")
    end
    local result = {name=suite.name, cases={}, benchmarks={}}
    for _, field in next, {"cases", "benchmarks"} do
        for i, item in next, suite[field] do
            local metadata = {name=item.name, timeout_ms=item.timeout_ms, skip=item.skip}
            if field == "benchmarks" then
                metadata.kind, metadata.warmup_ms = item.bench_kind, item.warmup_ms
                metadata.measure_ms, metadata.repeats, metadata.concurrency = item.measure_ms, item.repeats, item.concurrency
            end
            result[field][i] = metadata
        end
    end
    return result
end

local function invoke(state, phase, fn, t)
    state.phase = phase
    local ok, failure = pcall(fn, t)
    if not ok then
        local special = special_errors[failure]
        if not special then record(state, phase, "error", failure) end
    end
    return ok
end

local function micro_run(t, item, milliseconds, measured)
    local deadline = native.now_ns() + milliseconds * 1000000
    local count, batches, work_ns, batch_size, sink = 0, 0, 0, item._batch_size or 1
    local samples = {}
    local started = native.now_ns()
    while native.now_ns() < deadline do
        native.begin_micro()
        local begin = native.now_ns()
        local ok, failure = pcall(function()
            for _=1,batch_size do sink = item.fn(t) end
        end)
        local elapsed = native.now_ns() - begin
        native.end_micro()
        if not ok then error(failure, 0) end
        count, batches, work_ns = count + batch_size, batches + 1, work_ns + elapsed
        if measured and #samples < 128 then samples[#samples + 1] = {operations=batch_size, elapsed_ns=elapsed} end
        if elapsed > 0 then batch_size = max(1, min(1000000, floor(batch_size * 5000000 / elapsed))) end
        module.sleep(0)
    end
    -- Keep only the last return live; never accumulate arbitrary result objects.
    if type(sink) == "number" then count = count + (sink == sink and 0 or 0) end
    item._batch_size = batch_size
    return {operations=count, batches=batches, work_ns=work_ns, elapsed_ns=native.now_ns()-started,
            batch_samples=samples, retained_batches=#samples,
            batch_samples_truncated=batches > #samples and measured or false}
end

local function rpc_run(t, item, milliseconds, measured)
    local state = context(t)
    local started = native.now_ns()
    local deadline = started + milliseconds * 1000000
    local running, operations, failed, late, completed_window = item.concurrency, 0, 0, 0, 0
    local values, total, minimum, maximum = {}, 0
    local worker_error
    for _=1,item.concurrency do
        module.spawn_child(function()
            local ok, failure = pcall(function()
                while native.now_ns() < deadline do
                    local begin = native.now_ns()
                    local completed, result = pcall(item.fn, t)
                    local finish = native.now_ns()
                    if not completed then
                        failed = failed + 1
                        if not worker_error then worker_error = result end
                        break
                    end
                    local elapsed = finish-begin
                    operations, total = operations+1, total+elapsed
                    if finish <= deadline then completed_window=completed_window+1 else late=late+1 end
                    minimum = minimum and min(minimum, elapsed) or elapsed
                    maximum = maximum and max(maximum, elapsed) or elapsed
                    if measured and #values < 4096 then values[#values+1]=elapsed end
                    module.sleep(0)
                end
            end)
            if not ok then failed=failed+1; if not worker_error then worker_error=failure end end
            running = running-1
        end)
    end
    while running > 0 do module.sleep(1) end
    local result = {operations=operations, errors=failed, late_completions=late, completed_in_window=completed_window,
        elapsed_ns=native.now_ns()-started, measure_ns=milliseconds*1000000, total_latency_ns=total,
        latency_min_ns=minimum, latency_max_ns=maximum, latencies_ns=values,
        retained_latencies=#values, latency_coverage=operations>0 and #values/operations or 0,
        latency_samples_truncated=measured and operations>#values or false, concurrency=item.concurrency}
    if measured and #values > 0 and operations == #values then
        table.sort(values)
        result.latency_p50_ns=values[max(1,ceil(#values*0.50))]
        result.latency_p95_ns=values[max(1,ceil(#values*0.95))]
        if #values >= 1000 then result.latency_p99_ns=values[ceil(#values*0.99)] end
    end
    if state.failed and not worker_error then worker_error="benchmark assertion failed" end
    return result, worker_error
end

local function benchmark(t, item)
    local run = item.bench_kind == "micro" and micro_run or rpc_run
    local warmup
    if item.warmup_ms > 0 then
        local failure
        warmup, failure = run(t, item, item.warmup_ms, false)
        if failure then return {kind=item.bench_kind, warmup=warmup}, failure end
    end
    local result, failure = run(t, item, item.measure_ms, true)
    result.kind, result.warmup_ms, result.measure_ms = item.bench_kind, item.warmup_ms, item.measure_ms
    result.warmup = warmup
    if result.operations > 0 then
        if item.bench_kind == "micro" then result.ns_per_op=result.work_ns/result.operations end
        result.ops_per_second=(result.completed_in_window or result.operations)*1000000000/
            (result.measure_ns or max(1,result.elapsed_ns))
    end
    if result.operations == 0 and not failure then failure="BENCH_NO_SAMPLES: no completed operations" end
    return result, failure
end

function M._run(suite, name, kind)
    if not suites[suite] then argument("entry must return test.suite") end
    if kind ~= "case" and kind ~= "bench" then argument("unknown execution kind") end
    local selected
    for _, item in next, kind == "bench" and suite.benchmarks or suite.cases do
        if item.name == name then selected=item; break end
    end
    if not selected then error("SOURCE_CHANGED: selected test no longer exists",0) end
    local state = {errors={}, defers={}, phase="setup"}
    local t = setmetatable({}, {__index=Context, __metatable="ws.test context"})
    contexts[t] = state
    local started, measurement = native.now_ns()
    if selected.skip then state.skipped=selected.skip
    else
        native.phase("setup")
        local ready = not suite.before_each or invoke(state, "setup", suite.before_each, t)
        if ready and not state.skipped then
            native.phase("body")
            invoke(state, "body", function()
                if kind == "bench" then
                    local failure
                    measurement, failure=benchmark(t, selected)
                    if failure then error(failure,0) end
                else selected.fn(t) end
            end, t)
        end
        native.phase("cleanup")
        if suite.after_each then invoke(state, "after_each", suite.after_each, t) end
        state.phase, state.running_defer = "defer", true
        for i=#state.defers,1,-1 do
            local fn=state.defers[i]; state.defers[i]=nil
            invoke(state, "defer", fn, t)
        end
    end
    state.closed=true
    return {status=state.errored and "ERROR" or state.failed and "FAIL" or state.skipped and "SKIP" or "PASS",
        errors=state.errors, errors_truncated=state.errors_truncated or false, skip=state.skipped,
        duration_ns=native.now_ns()-started, benchmark=measurement}
end

return M
