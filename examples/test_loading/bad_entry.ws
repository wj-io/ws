-- 预期失败：生产入口不能指向测试文件。
return {
    source_root = "../../build/examples/test_loading-test/current",
    modules = {app = {entry_script="app/policy.test.ws"}},
    start = {{name="app"}},
}
