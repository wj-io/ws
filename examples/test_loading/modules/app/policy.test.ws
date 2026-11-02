local test = require "ws.test"
local module = require "ws.module"
local type T = require "ws.types"
local record Helper answer: integer end
local helper: Helper
return test.suite {
    name = "测试代码加载隔离",
    before_each = function(_: T.WsTestContext)
        helper = require "helper.test"
    end,
    cases = {
        test.case("测试模式允许 ws.test", function(t: T.WsTestContext)
            t:eq(module.self(),"app")
            t:eq(type(test.case),"function")
        end),
        test.case("测试模式允许测试助手", function(t: T.WsTestContext)
            t:eq(helper.answer,42)
        end),
    },
    benchmarks = {
        test.bench("读取测试助手", function(): integer return helper.answer end,
                   {warmup_ms=10,measure_ms=20,repeats=1}),
    },
}
