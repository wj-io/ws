# http_debug

本例启动业务 `app`，再通过 `module.load("ws.http_debug")` 显式加载可选的
系统调试 module。HTTP 基础能力由调试 module 自己使用 `ws.http` 提供；
不需要在业务配置里设置 `admin_modules` 或加载独立 HTTP 传输 module。

## 文件与入口

- `examples/http_debug/README.md`
- `examples/http_debug/http_debug.yaml`
- `examples/http_debug/modules/app/main.ws`
- `examples/http_debug/modules/app/package.wd`
- `examples/http_debug/runtime.ws`

构建/执行验证由 tools/build_examples.py、tests/test_examples.py 及所属能力回归维护；完整必要步骤见 README。