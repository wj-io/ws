> 来源 `examples/lualib/README.md`；SHA-256 `f9647a3f0f7065914e58f31006d2fb45d43ea352aa7b3672fcebb7935f611177`；同步 2026-12-04。以下保留仓库原文，设计目标/历史时间/旧待办不代表当前已实现状态。相对链接按原仓库位置解释；当前完整能力通过实现树查询。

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
