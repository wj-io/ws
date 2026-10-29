# 生产与测试代码加载隔离样例

在仓库根目录构建并运行全部检查：

```sh
make
python3 examples/test_loading/run.py
```

检查器运行下面七个场景，并核对退出码、错误码和测试文件体未执行；全部符合预期时输出 `7/7 examples passed`。它不会生成测试报告。可通过 `--binary build/sanitize/bin/ws` 验证其他构建。

| 场景 | 手动运行命令（仓库根目录） | 预期 |
| --- | --- | --- |
| 生产加载普通入口 | `build/bin/ws examples/test_loading/runtime.lua` | 退出 0；程序捕获并核对 `policy_test`、`helper_test` 和 `ws.test` 被拒绝，输出 `PRODUCTION_GUARDS_OK` |
| 生产入口误设为测试文件 | `build/bin/ws examples/test_loading/bad_entry.lua` | 退出 1，`TEST_SOURCE_FORBIDDEN` |
| 测试文件误作启动配置 | `build/bin/ws examples/test_loading/support/startup_test.lua` | 退出 1，`TEST_SOURCE_FORBIDDEN` |
| 配置引用测试模块 | `build/bin/ws examples/test_loading/bad_config_import.lua` | 退出 1，`TEST_MODE_REQUIRED` |
| 配置标准加载器及缓存 | `build/bin/ws examples/test_loading/config_helpers.lua` | 退出 0；验证 `loadfile`、`dofile`、标准 `require` 不能加载测试文件，`ws.test` 的 `package.loaded/preload` 也不能绕过限制，输出 `CONFIG_GUARDS_OK` |
| 正常运行单元测试 | `build/bin/ws test --config examples/test_loading/ws.test.lua` | 退出 0，2 条用例通过 |
| 正常运行基准测试 | `build/bin/ws bench --config examples/test_loading/ws.test.lua` | 退出 0，1 轮测量通过 |

`modules/app/policy_test.lua` 是生产模式尝试导入、测试执行器实际运行的同一份文件。它引用 `helper_test.lua` 并使用 `ws.test`，说明限制由生产/测试加载器区分。单元测试不会运行生产 `app/main.lua`。

`ws.test.lua` 是交给 `ws test --config` 的测试清单，其文件名本身不匹配 `_test.lua` 后缀规则；它不应作为普通生产启动配置运行。

`modules/app/ws/test.lua` 是故意放置的同名业务文件：生产模式在文件回退前拒绝 `ws.test`，测试模式得到框架内置库，两者都不执行这个伪装文件。`support/startup_test.lua` 内含故意抛错的标记，用于验证加载策略在文件体执行前阻止它。

生产模式的 `main.lua`、`config_helpers.lua` 会捕获预期错误，所以这两个命令成功退出。其他三个生产负例让错误直接传播，因此退出 1 是正确结果。配置中的 `loadfile` 保持 `nil,error` 返回；`dofile` 和 `require` 抛错。

后缀规则精确匹配 `_test.lua`，区分大小写。软链接和缓存别名的自动回归见 [loader 测试](../../tests/test_loader.c) 与 [runtime 测试](../../tests/test_runtime.py)。受信配置仍保留 `io`、`load` 等能力，本样例不把文件命名规则当作任意代码沙箱。
