local function rejected(name, code)
    local ok, message = pcall(require, name)
    assert(not ok and type(message) == "string" and message:find(code, 1, true),
           "production loader did not reject " .. name)
    print("REJECTED", name, code)
end

return {
    init = function()
        -- 测试文件内有对应的断言；若文件体意外运行，样例会立即失败。
        _G.PRODUCTION_RUNNING = true
        rejected("policy_test", "TEST_SOURCE_FORBIDDEN")
        rejected("helper_test", "TEST_SOURCE_FORBIDDEN")
        rejected("ws.test", "TEST_MODE_REQUIRED")
        assert(require("value").answer == 42)
        print("PRODUCTION_GUARDS_OK")
    end,
}
