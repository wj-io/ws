local test = require "ws.test"
return test.suite {
    name = "订单价格",
    before_each = function(t)
        t:mock_import("repository", {find=function(id) return {id=id, price=12} end})
        t.pricing = require "pricing"
    end,
    cases = {
        test.case("计算金额", function(t) t:eq(t.pricing.total(7, 3), 36) end),
        test.case("拒绝负数量", function(t)
            t:raises(function() t.pricing.total(7, -1) end, "invalid quantity")
        end),
        test.case("批量计算", function(t)
            local sum = 0
            for _=1,20000 do sum = sum + t.pricing.total(7, 3) end
            t:eq(sum, 720000)
        end),
    },
    benchmarks = {
        test.bench("计算金额", function(t) return t.pricing.total(7, 3) end,
                   {warmup_ms=50, measure_ms=100, repeats=3}),
    },
}
