return {
    runtime = "runtime.lua",
    files = {
        {file="app/tests/pricing_test.lua", mode="unit"},
        {file="__ws_test_driver/tests/rpc_test.lua", mode="integration", start={{name="app"}}},
    },
}
