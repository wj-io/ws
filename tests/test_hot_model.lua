package.path = "lualib/?.lua;" .. package.path
local hot = require "runtime.hot_model"
local passed = 0

local function check(name, fn)
    local ok, err = pcall(fn)
    if not ok then error("hot model: " .. name .. ": " .. tostring(err), 0) end
    passed = passed + 1
    print("ok hot-model " .. name)
end

local function rejects(code, fn)
    local ok, err = pcall(fn)
    assert(not ok, "expected " .. code)
    assert(tostring(err):find(code, 1, true), tostring(err))
end

local function publish(realm, batch)
    local prepared = realm:prepare(batch, realm:publication())
    local plan = realm:plan(prepared)
    return realm:commit(plan, realm:publication()), prepared, plan
end

local function resume(thread, ...)
    local values = table.pack(coroutine.resume(thread, ...))
    assert(values[1], tostring(values[2]))
    return table.unpack(values, 2, values.n)
end

local function versions(realm, id)
    local found = {}
    for _, impl in ipairs(realm:diagnostics().implementations) do
        if impl.function_id == id then found[#found + 1] = impl.created_at end
    end
    table.sort(found)
    return table.concat(found, ",")
end

check("cached refs and scripts follow future compatible entries", function()
    local realm = hot.new()
    publish(realm, {
        cells = { count = 0 },
        functions = {
            a = { deps = { "b" }, body = function(ctx, x) return ctx:call("b", x) end },
            b = { captures = { "count" }, body = function(ctx, x)
                local count = ctx:cell("count")
                count.value = count.value + 1
                return "v1:" .. x, count.value
            end },
        },
        scripts = { b = { handle = "b" } },
    })
    local script, a = realm:script("b"), realm:ref("a")
    local cached = script.handle
    local count = realm:cell("count")
    assert(cached == realm:ref("b"))
    assert(a("x") == "v1:x")
    publish(realm, { cells = { count = 999 }, functions = {
        b = { captures = { "count" }, body = function(ctx, x)
            local value = ctx:cell("count")
            value.value = value.value + 1
            return "v2:" .. x, value.value
        end },
    } })
    local result, n = cached("y")
    assert(result == "v2:y" and n == 2)
    assert(script.handle == cached and realm:cell("count") == count)
    assert(a("z") == "v2:z")
    assert(count.value == 3)
end)

check("old first import survives export deletion across V2 and V3", function()
    local realm = hot.new()
    publish(realm, { functions = {
        b = { imports = { "c" }, body = function(ctx)
            coroutine.yield("old-b-wait")
            return ctx:script("c").f()
        end },
        c = { body = function() return "c-v1" end },
        unused = { body = function() return "unrelated-v1" end },
    }, scripts = { c = { f = "c" } } })
    local cached = realm:ref("b")
    local thread = coroutine.create(function() return cached() end)
    assert(resume(thread) == "old-b-wait")
    local d = realm:diagnostics()
    assert(#d.segments == 1)
    assert(#d.segments[1].retained == 2)
    publish(realm, { functions = {
        b = { body = function() return "b-v2" end }, c = false, unused = false,
    }, scripts = { c = false } })
    assert(cached() == "b-v2")
    collectgarbage("collect")
    assert(versions(realm, "unused") == "", "old segment pinned unrelated code")
    publish(realm, { functions = { b = { body = function() return "b-v3" end } } })
    assert(cached() == "b-v3")
    assert(resume(thread) == "c-v1")
    collectgarbage("collect")
    assert(versions(realm, "c") == "", "finished segment retained deleted dependency")
    assert(versions(realm, "b") == "3")
end)

check("coroutines have separate version stacks", function()
    local realm = hot.new()
    publish(realm, { functions = {
        a = { deps = { "b" }, body = function(ctx)
            coroutine.yield("v1")
            return ctx:call("b")
        end }, b = { body = function() return 1 end },
    } })
    local a = realm:ref("a")
    local old = coroutine.create(function() return a() end)
    assert(resume(old) == "v1")
    publish(realm, { functions = {
        a = { deps = { "b" }, body = function(ctx)
            coroutine.yield("v2")
            return ctx:call("b")
        end }, b = { body = function() return 2 end },
    } })
    local new = coroutine.create(function() return a() end)
    assert(resume(new) == "v2")
    assert(realm:ref("b")() == 2)
    assert(resume(old) == 1)
    assert(resume(new) == 2)
    assert(#realm:diagnostics().segments == 0)
end)

check("independent callback enters new code then restores old frame", function()
    local realm = hot.new()
    local event
    publish(realm, { functions = {
        run = { deps = { "value" }, body = function(ctx)
            coroutine.yield("wait")
            local fresh = event:fire()
            return fresh, ctx:call("value")
        end }, value = { body = function() return "old" end },
    } })
    event = realm:callback(realm:ref("value"))
    local thread = coroutine.create(function() return realm:ref("run")() end)
    assert(resume(thread) == "wait")
    publish(realm, { functions = { value = { body = function() return "new" end } } })
    local fresh, continuation = resume(thread)
    assert(fresh == "new" and continuation == "old")
end)

check("prepare has no user execution or partial state update", function()
    local realm = hot.new()
    publish(realm, { cells = { count = 7 }, functions = {
        f = { captures = { "count" }, body = function(ctx) return ctx:cell("count").value end },
    } })
    local count, executions = realm:cell("count"), 0
    rejects("UNRESOLVED_DEPENDENCY", function()
        realm:prepare({ cells = { count = 999, new = 123 }, functions = {
            f = { deps = { "missing" }, body = function() executions = executions + 1 end },
        } }, 1)
    end)
    assert(executions == 0 and realm:publication() == 1 and count.value == 7)
    rejects("UNKNOWN_CELL", function() realm:cell("new") end)
    rejects("PREPARE_EFFECT_FORBIDDEN", function()
        realm:prepare({ cells = { x = function() executions = executions + 1 end } }, 1)
    end)
    local bad_key = setmetatable({}, { __tostring = function() executions = executions + 1; return "key" end })
    rejects("INVALID_MODEL_INPUT", function() realm:prepare({ [bad_key] = true }, 1) end)
    rejects("INVALID_MODEL_INPUT", function()
        realm:prepare({ functions = { f = { body = function() end, deps = {
            [1] = "a", [3] = "b", [4] = "c", [6] = "d",
        } } } }, 1)
    end)
    assert(executions == 0)
    local input = { functions = { f = { body = function() return "sealed" end } }, cells = { other = { x = 1 } } }
    local prepared = realm:prepare(input, 1)
    input.functions.f.body = function() return "mutated after prepare" end
    input.cells.other.x = 999
    assert(realm:ref("f")() == 7)
    realm:commit(realm:plan(prepared), 1)
    assert(realm:ref("f")() == "sealed" and realm:cell("other").value.x == 1)
    assert(count.value == 7)
end)

check("stale plans foreign handles abort and duplicate commits", function()
    local realm, foreign = hot.new(), hot.new()
    publish(realm, { functions = { f = { body = function() return 1 end } } })
    local prepared = realm:prepare({ functions = { f = { body = function() return 2 end } } }, 1)
    local plan = realm:plan(prepared)
    realm:ref("f") -- New registered reference invalidates a previously computed plan.
    rejects("STALE_PLAN", function() realm:commit(plan, 1) end)
    rejects("FOREIGN_PREPARED", function() foreign:plan(prepared) end)
    local next_plan = realm:plan(prepared)
    realm:commit(next_plan, 1)
    rejects("PLAN_CONSUMED", function() realm:commit(next_plan, 2) end)
    rejects("PREPARED_CONSUMED", function() realm:abort(prepared) end)
    local aborted = realm:prepare({}, 2)
    local aborted_plan = realm:plan(aborted)
    assert(realm:abort(aborted) and not realm:abort(aborted))
    rejects("PREPARED_CONSUMED", function() realm:commit(aborted_plan, 2) end)
    local stale = realm:prepare({}, 2)
    publish(realm, {})
    rejects("STALE_PLAN", function() realm:plan(stale) end)
    rejects("VERSION_CONFLICT", function() realm:prepare({}, 2) end)
end)

check("factory environments preserve separate cells and common sharing", function()
    local realm = hot.new()
    local function increment(ctx)
        local counter = ctx:cell("counter")
        counter.value = counter.value + 1
        return counter.value
    end
    publish(realm, { cells = { counter = 0 }, functions = {
        increment = { captures = { "counter" }, body = increment },
        read = { captures = { "counter" }, body = function(ctx) return ctx:cell("counter").value end },
    } })
    local e1, e2 = realm:new_environment({ counter = 0 }), realm:new_environment({ counter = 0 })
    local inc1, inc2 = realm:ref("increment", e1), realm:ref("increment", e2)
    local read1 = realm:ref("read", e1)
    local cell1, cell2 = realm:cell("counter", e1), realm:cell("counter", e2)
    assert(cell1 ~= cell2 and inc1 ~= inc2)
    assert(inc1() == 1 and inc1() == 2 and read1() == 2 and inc2() == 1)
    publish(realm, { functions = {
        increment = { captures = { "counter" }, body = function(ctx)
            local counter = ctx:cell("counter")
            counter.value = counter.value + 10
            return counter.value
        end },
    } })
    assert(inc1() == 12 and read1() == 12 and inc2() == 11)
    assert(realm:cell("counter", e1) == cell1 and realm:cell("counter", e2) == cell2)
    local incompatible = realm:prepare({ cells = { extra = 0 }, functions = {
        increment = { captures = { "counter", "extra" }, body = increment },
    } }, 2)
    rejects("INCOMPATIBLE_ENVIRONMENT", function() realm:plan(incompatible) end)
    assert(inc1() == 22)
end)

check("function variable reassignment remains business state", function()
    local realm = hot.new()
    publish(realm, { cells = { calc = false }, functions = {
        h = { body = function(_, x) return x + 1 end },
        g = { body = function(_, x) return x * 3 end },
        run = { deps = { "h", "g" }, captures = { "calc" }, body = function(ctx, x)
            return ctx:cell("calc").value(x)
        end },
    } })
    local h, g, run = realm:ref("h"), realm:ref("g"), realm:ref("run")
    local calc = realm:cell("calc")
    calc.value = h
    assert(run(3) == 4)
    calc.value = g
    publish(realm, { cells = { calc = false }, functions = {
        h = { body = function(_, x) return x + 100 end },
    } })
    assert(calc.value == g and run(3) == 9 and h(3) == 103)
end)

check("state export is a captured value not a live cell getter", function()
    local realm = hot.new()
    publish(realm, { cells = { state = { marker = "T0" } }, scripts = {
        state = { original = { cell = "state" } },
    } })
    local script = realm:script("state")
    local t0 = script.original
    local t1 = { marker = "T1" }
    local cell = realm:cell("state")
    cell.value = t1
    publish(realm, { cells = { state = { marker = "ignored initializer" } }, scripts = {
        state = { original = { cell = "state" }, added = { cell = "state" } },
    } })
    assert(script.original == t0 and script.added == t1)
    assert(cell.value == t1 and realm:cell("state") == cell)
    local candidate = realm:prepare({ scripts = { state = {
        original = { cell = "state" }, added = { cell = "state" }, newest = { cell = "state" },
    } } }, 2)
    local plan = realm:plan(candidate)
    local t2 = { marker = "T2" }
    cell.value = t2
    realm:commit(plan, 2)
    assert(script.original == t0 and script.added == t1 and script.newest == t2)
end)

check("fixed callback migration releases V1 after V3", function()
    local realm = hot.new()
    publish(realm, { functions = { f = { body = function() return 1 end } } })
    local f = realm:ref("f")
    local fixed, independent = realm:callback(f, "fixed"), realm:callback(f)
    local _, p2, plan2 = publish(realm, { functions = { f = { body = function() return 2 end } } })
    collectgarbage("collect")
    assert(fixed:fire() == 1 and independent:fire() == 2)
    assert(versions(realm, "f") == "1,2")
    local _, p3, plan3 = publish(realm, { functions = { f = { body = function() return 3 end } } })
    fixed:migrate()
    collectgarbage("collect")
    assert(fixed:fire() == 3 and versions(realm, "f") == "3")
    assert(p2 and p3 and plan2 and plan3, "retain consumed handles to test graph release")
    assert(fixed:release() and not fixed:release())
    rejects("CALLBACK_RELEASED", function() fixed:fire() end)
end)

check("unchanged implementations share code and uncaptured calls fail", function()
    local realm = hot.new()
    local body = function() return "stable" end
    publish(realm, { functions = {
        stable = { body = body }, other = { body = function() return 1 end },
        invalid = { body = function(ctx) return ctx:call("other") end },
    } })
    local stable = realm:ref("stable")
    for i = 1, 8 do
        publish(realm, { functions = {
            stable = { body = body }, other = { body = function() return i end },
        } })
    end
    collectgarbage("collect")
    assert(stable() == "stable" and versions(realm, "stable") == "1")
    rejects("VERSION_CONFLICT", function() realm:ref("invalid")() end)
    assert(#realm:diagnostics().segments == 0)
end)

check("errors unwind contexts and dead coroutine stacks do not pin code", function()
    local realm, escaped = hot.new(), nil
    publish(realm, { functions = {
        fail = { body = function(ctx) escaped = ctx; error("business failure") end },
        wait = { body = function() coroutine.yield(); return "old" end },
    } })
    rejects("business failure", function() realm:ref("fail")() end)
    rejects("STALE_CONTEXT", function() escaped:cell("x") end)
    assert(#realm:diagnostics().segments == 0)
    local thread = coroutine.create(function() return realm:ref("wait")() end)
    resume(thread)
    publish(realm, { functions = {
        wait = { body = function() return "new" end }, fail = false,
    } })
    thread = nil
    collectgarbage("collect")
    collectgarbage("collect")
    assert(versions(realm, "wait") == "2")
    assert(versions(realm, "fail") == "")
    assert(#realm:diagnostics().segments == 0)
end)

check("closing a suspended coroutine clears live model leases", function()
    local realm, escaped = hot.new(), nil
    publish(realm, { functions = {
        wait = { body = function(ctx) escaped = ctx; coroutine.yield("wait"); return 1 end },
    } })
    local thread = coroutine.create(function() return realm:ref("wait")() end)
    assert(resume(thread) == "wait")
    publish(realm, { functions = { wait = { body = function() return 2 end } } })
    assert(coroutine.close(thread))
    assert(coroutine.status(thread) == "dead")
    rejects("STALE_CONTEXT", function() escaped:cell("x") end)
    collectgarbage("collect")
    assert(#realm:diagnostics().segments == 0)
    assert(versions(realm, "wait") == "2")
end)

check("initializer metadata does not keep a reassigned state object", function()
    local realm = hot.new()
    publish(realm, { cells = { state = { value = "initial" } } })
    local observed = setmetatable({ realm:cell("state").value }, { __mode = "v" })
    realm:cell("state").value = { value = "replacement" }
    collectgarbage("collect")
    assert(observed[1] == nil, "initializer metadata retained retired state")
end)

check("stable identity indexes do not own discarded wrapper references", function()
    local realm = hot.new()
    publish(realm, { functions = { f = { body = function() return 1 end } }, scripts = { f = { run = "f" } } })
    local observed = setmetatable({ realm:ref("f"), realm:script("f") }, { __mode = "v" })
    collectgarbage("collect")
    assert(observed[1] == nil and observed[2] == nil)
    assert(realm:ref("f")() == 1)
end)

print(string.format("hot model: %d scenarios passed (%s)", passed, _VERSION))
