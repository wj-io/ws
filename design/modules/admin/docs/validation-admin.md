# 验证与运行示例

以下为仓库已有资产；本次同步未执行这些测试，不将存在测试文件视为通过结论。

## 对应回归

- `tests/test_admin_compiler.c`
- `tests/test_admin_runtime.py`
- `tests/test_runtime_faults.c`

## 可运行示例

- [debug_tools](http://127.0.0.1:8770/p/ws/?node=example-debug_tools)：`examples/debug_tools/`
- [http_debug](http://127.0.0.1:8770/p/ws/?node=example-http_debug)：`examples/http_debug/`
- [telnet_debug](http://127.0.0.1:8770/p/ws/?node=example-telnet_debug)：`examples/telnet_debug/`

具体构建前提与验收命令见 Makefile、示例 README 及功能契约；全部回归由质量系统索引。