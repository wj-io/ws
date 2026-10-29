assert(not rawget(_G, "PRODUCTION_RUNNING"), "FORBIDDEN_TEST_BODY_EXECUTED")
local test = require "ws.test"
local module = require "ws.module"

return test.suite {
    name = "测试代码加载隔离",
    before_each = function(t)
        t.helper = require "helper_test"
    end,
    cases = {
        test.case("测试模式允许 ws.test", function(t)
            t:eq(module.self(), "app")
            t:eq(type(test.case), "function")
            t:eq(rawget(_G, "PRODUCTION_RUNNING"), nil)
        end),
        test.case("测试模式允许测试助手", function(t)
            t:eq(t.helper.answer, 42)
        end),
    },
    benchmarks = {
        test.bench("读取测试助手", function(t) return t.helper.answer end,
                   {warmup_ms=10, measure_ms=20, repeats=1}),
    },
}
