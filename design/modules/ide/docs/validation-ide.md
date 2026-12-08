# 验证与运行示例

以下为仓库已有资产；本次同步未执行这些测试，不将存在测试文件视为通过结论。

## 对应回归

- `tests/test_vscode_debug.js`
- `tests/test_ws_emmy.js`
- `tests/test_ws_language_vscode.js`
- `tests/test_ws_navigation.js`
- `tests/test_ws_symbols.js`

## 可运行示例

- [debugging](http://127.0.0.1:8770/p/ws/?node=example-debugging)：`examples/debugging/`
- [ws_language](http://127.0.0.1:8770/p/ws/?node=example-ws_language)：`examples/ws_language/`

具体构建前提与验收命令见 Makefile、示例 README 及功能契约；全部回归由质量系统索引。