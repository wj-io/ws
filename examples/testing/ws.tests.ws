return {
    runtime = "runtime.ws",
    source_root = "../../build/examples/testing-test/current",
    files = {
        {file="app/tests/pricing.test.ws", mode="unit"},
        {file="__ws_test_driver/tests/rpc.test.ws", mode="integration", start={{name="app"}}},
    },
}
