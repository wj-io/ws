-- 预期失败：生产入口不能指向测试文件。
return {
    source_root = "modules",
    modules = {app = {entry_script="app/policy_test.lua"}},
    start = {{name="app"}},
}
