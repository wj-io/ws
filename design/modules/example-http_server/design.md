# http_server

本例直接在业务 `app` 的 VM 中使用 `ws.http`，不创建额外 HTTP module。
HTTP 解析、连接和等待由组件管理，`handle` 是同 VM 的普通回调，可以直接调用
业务函数、访问 upvalue，也可以在受管理协程中 `module.sleep` 或等待 I/O。

## 文件与入口

- `examples/http_server/README.md`
- `examples/http_server/modules/app/main.ws`
- `examples/http_server/modules/app/package.wd`
- `examples/http_server/runtime.ws`

构建/执行验证由 tools/build_examples.py、tests/test_examples.py 及所属能力回归维护；完整必要步骤见 README。