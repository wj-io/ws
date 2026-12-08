> 来源 `examples/test_loading/README.md`；SHA-256 `0a7bb4a01782c8222a43507a84eca4ad0ccdbeb3798186239a218bbf6e55a24b`；同步 2026-12-04。以下保留仓库原文，设计目标/历史时间/旧待办不代表当前已实现状态。相对链接按原仓库位置解释；当前完整能力通过实现树查询。

# 生产与测试代码加载隔离

在仓库根目录执行：

```sh
make
python3 examples/test_loading/run.py
```

检查器先构建本组 `.ws`，再运行九个场景并核对退出码、诊断与禁止执行标记。可加 `--binary build/<platform>/sanitize/bin/ws` 验证其他构建，不生成测试报告。

| 场景 | 入口或命令 | 预期 |
| --- | --- | --- |
| 生产编译引用测试API | `ws check --project examples/test_loading/bad_sources/test_api` | 退出1，`TEST_MODE_REQUIRED` |
| 生产编译引用测试助手 | `ws check --project examples/test_loading/bad_sources/test_helper` | 退出1，`TEST_SOURCE_FORBIDDEN` |
| 生产普通入口 | `ws examples/test_loading/runtime.ws` | 退出0，`PRODUCTION_GUARDS_OK` |
| 生产入口误设为测试文件 | `ws examples/test_loading/bad_entry.ws` | 退出1，`TEST_SOURCE_FORBIDDEN` |
| 测试文件误作配置 | `ws examples/test_loading/support/startup.test.ws` | 退出1，文件体未执行 |
| 配置引用测试API | `ws examples/test_loading/bad_config_import.ws` | 退出1，`TEST_MODE_REQUIRED` |
| 配置标准加载器与缓存 | `ws examples/test_loading/config_helpers.ws` | 退出0，`CONFIG_GUARDS_OK` |
| 单元测试 | `ws test --project examples/test_loading/modules --config examples/test_loading/ws.tests.ws` | 2条用例通过 |
| 基准测试 | `ws bench --project examples/test_loading/modules --config examples/test_loading/ws.tests.ws` | 1轮测量通过 |

生产与测试分别使用 `build/examples/test_loading/current` 和 `build/examples/test_loading-test/current`，生成物都来自当前严格WS编译器。`bad_entry.ws` 故意让普通生产运行器指向测试代中的原 `.ws` 入口，验证即使文件已编译也不放宽生产加载规则。

严格WS会在编译期拒绝禁用的测试依赖，因此不再把故意违规导入放进正常生产模块的 `pcall`。这些负例放在独立 `bad_sources` 工程，仍验证拒绝发生在代码执行前。`modules/app/policy.test.ws` 与 `helper.test.ws` 在显式测试构建中编译，并由 `ws test/bench` 执行；测试局部状态使用明确的类型，没有把动态字段塞进测试上下文声明。

`modules/app/ws/test.ws` 是故意放置的同名业务文件：生产模式拒绝测试API，测试模式使用框架内置库，两者都不执行该伪装文件。`support/startup.test.ws` 包含禁止执行标记。可信配置仍能使用标准 `debug/package/loadfile/dofile`，但加载器在读取测试配置或访问 `ws.test` 时先执行生产禁令，缓存与preload不能绕过。

后缀规则区分大小写，覆盖源码 `.test.ws` 和生成 `.test.lua`。`ws.tests.ws` 是测试清单，其名称不匹配 `.test.ws`，应通过 `ws test/bench --config` 使用。文件名规则不构成任意宿主代码沙箱。
