local test = require "ws.test"
local type T = require "ws.types"
local type Pricing = require "pricing"
local pricing: Pricing
return test.suite {
    name = "订单价格",
    before_each = function(t: T.WsTestContext)
        t:mock_import("repository", {find=function(id: integer): {string: integer}
            return {id=id, price=12}
        end})
        pricing = require "pricing"
    end,
    cases = {
        test.case("计算金额", function(t: T.WsTestContext) t:eq(pricing.total(7,3),36) end),
        test.case("拒绝负数量", function(t: T.WsTestContext)
            t:raises(function() pricing.total(7,-1) end, "invalid quantity")
        end),
        test.case("批量计算", function(t: T.WsTestContext)
            local sum = 0
            for _=1,20000 do sum = sum + pricing.total(7,3) end
            t:eq(sum,720000)
        end),
    },
    benchmarks = {
        test.bench("计算金额", function(): integer return pricing.total(7,3) end,
                   {warmup_ms=50,measure_ms=100,repeats=3}),
    },
}
