# lualib

`lualib/example/library.json` 登记三种实现：标准 Lua C binding、WS 和兼容 Lua。
它们在构建时链接或嵌入唯一的 `ws` 可执行文件；业务代码直接 `require`，
不创建具名 module，也不经过 MQ。`example.*` 仅用于演示扩展机制。

## 文件与入口

- `examples/lualib/README.md`
- `examples/lualib/hello.ws`
- `examples/lualib/modules/app/main.ws`
- `examples/lualib/modules/app/package.wd`
- `examples/lualib/modules/peer/main.ws`
- `examples/lualib/modules/peer/package.wd`
- `examples/lualib/runtime.ws`

构建/执行验证由 tools/build_examples.py、tests/test_examples.py 及所属能力回归维护；完整必要步骤见 README。