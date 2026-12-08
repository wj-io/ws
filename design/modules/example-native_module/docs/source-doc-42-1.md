> 来源 `examples/native_module/README.md`；SHA-256 `2ca9c54ef8121dc579b2471b5bb98a411ba37379b70b644acae0fe0e3dfcb223`；同步 2026-12-04。以下保留仓库原文，设计目标/历史时间/旧待办不代表当前已实现状态。相对链接按原仓库位置解释；当前完整能力通过实现树查询。

# C / WS 框架 module

在仓库根目录执行显式构建，再启动示例：

```sh
WS=$(make -s print-ws-path)
make framework-modules
"$WS" build --project examples/native_module/modules --out build/examples/native_module
"$WS" examples/native_module/runtime.ws
```

成功输出 `NATIVE_MODULE_EXAMPLE_OK`。`module.load("c.counter")` 从二进制同级的 `../modules/c/counter/module.dylib`（Linux为`module.so`）加载原生 module；`module.load("ws.counter")` 使用 `../modules/ws/counter/current` 中已经构建的 WS module。不会从当前工作目录查找，也不会在 `ws check/build` 中加载动态库。

两者都是独立实例/VM，经 `module.call/send` 通信。C counter 只包含版本化 WS host 函数表调用，不需要 Lua 头文件、不链接第二份 Lua，也没有宿主全局 Lua 符号依赖。每个实例分配自己的状态；C 静态 descriptor 仅包含只读元数据。

示例使用导出的 `contracts/client.ws`：`connect(target)` 经 MQ 校验原生契约标识，之后提供有类型的普通 dot 方法。这是 RPC 代理，不是从其他 VM 直接调用 C 函数。`interface.wd` 是声明，不包含 binding；`schema.json` 记录实际导出模式。ByteBuf 经 MQ 返回只读原生快照，来源修改/关闭不影响已经接纳的字节。

`modules/c/counter/module.c` 展示同步方法、`init` 等待、`host.invoke` 的协程 sleep、跨 module call，以及 continuation/cancel 的资源转移。`Wait` 在任何可分配的 host 调用之前归实例链表所有；正常恢复/取消时解除，实例销毁仍能回收准备阶段异常留下的记录。不能保存 `WsNativeCall` 或借用字符串跨 yield，不能从其他线程调用 host。

构建工具将导出放在 `BUILD/native-contracts/<动态库SHA256>-<导出器SHA256前16>/`，通常只比较本目录 checked-in 的四份生成文件，不静默覆盖。接口或导出器改变后，先审查新导出，再整体更新 `modules/contracts/{interface.wd,client.ws,package.wd,schema.json}`。首次初始化空目录可显式使用：

```sh
BUILD_DIR=$(make -s print-build-dir)
WS=$(make -s print-ws-path)
python3 tools/build_framework_modules.py --binary "$WS" --build "$BUILD_DIR" --initialize-contracts
```

库保持加载到运行时退出；本例不提供 C 动态卸载、C 代码热替换或原生崩溃隔离。
