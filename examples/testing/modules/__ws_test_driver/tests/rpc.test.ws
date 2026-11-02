local test = require "ws.test"
local module = require "ws.module"
local type T = require "ws.types"
return test.suite {
    name = "真实 RPC",
    cases = {
        test.case("订单请求", function(t: T.WsTestContext)
            t:eq(module.call("app","lua","total",7,3),36)
        end),
    },
    benchmarks = {
        test.bench("订单 RPC", function(): integer
            local total = module.call("app","lua","total",7,3)
            assert(total is integer, "RPC total must be integer")
            return total
        end, {kind="rpc",concurrency=4,warmup_ms=50,measure_ms=100,repeats=3}),
    },
}
