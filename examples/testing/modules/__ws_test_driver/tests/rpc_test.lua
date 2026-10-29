local test = require "ws.test"
local module = require "ws.module"
return test.suite {
    name = "真实 RPC",
    cases = {
        test.case("订单请求", function(t)
            t:eq(module.call("app", "lua", "total", 7, 3), 36)
        end),
    },
    benchmarks = {
        test.bench("订单 RPC", function()
            return module.call("app", "lua", "total", 7, 3)
        end, {kind="rpc", concurrency=4, warmup_ms=50, measure_ms=100, repeats=3}),
    },
}
