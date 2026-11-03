# 静态类库示例

`lualib/example/library.json` 登记三种实现：标准 Lua C binding、WS 和兼容 Lua。
它们在构建时链接或嵌入唯一的 `ws` 可执行文件；业务代码直接 `require`，
不创建具名 module，也不经过 MQ。`example.*` 仅用于演示扩展机制。

```sh
WS=$(make -s print-ws-path)
make
python3 tools/build_examples.py --only lualib
"$WS" examples/lualib/runtime.ws
"$WS" run examples/lualib/hello.ws
```

服务示例验证重复 require 的对象相同、C/WS/Lua 依赖可用，以及两个 VM 的
C 闭包计数器相互独立。运行不需要部署 `lualib` 源码；对应 `.wd` 自动进入
`language/sdk/example/` 和 `make vscode-extension` 生成的 VSIX。
