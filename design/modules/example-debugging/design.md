# debugging

先在仓库根目录执行 `make vscode-language-extension`，在 VSCode 中通过“从 VSIX 安装”安装 `build/<platform>/extensions/ws-language-<VERSION>.vsix`。`<VERSION>` 可用 `make -s print-version` 查询，读取根目录 `VERSION`。这个安装包同时包含 WS 语言工具和调试器。

## 文件与入口

- `examples/debugging/README.md`
- `examples/debugging/modules/demo/main.ws`
- `examples/debugging/modules/demo/package.wd`
- `examples/debugging/runtime.ws`

构建/执行验证由 tools/build_examples.py、tests/test_examples.py 及所属能力回归维护；完整必要步骤见 README。