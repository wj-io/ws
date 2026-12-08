> 来源 `examples/debugging/README.md`；SHA-256 `1c308c0f0b6ddb763bf6b712b3b7f3d0900f35fe8567996d28c569eb0a9f3c79`；同步 2026-12-04。以下保留仓库原文，设计目标/历史时间/旧待办不代表当前已实现状态。相对链接按原仓库位置解释；当前完整能力通过实现树查询。

# WS 源码与多进程调试样例

先在仓库根目录执行 `make vscode-language-extension`，在 VSCode 中通过“从 VSIX 安装”安装 `build/<platform>/extensions/ws-language-<VERSION>.vsix`。`<VERSION>` 可用 `make -s print-version` 查询，读取根目录 `VERSION`。这个安装包同时包含 WS 语言工具和调试器。

打开 `modules/demo/main.ws`，在 `state.count = previous + 1` 行设置断点。仓库 `.vscode/launch.json` 已提供 **WS: Debug WS example**：按 F5 会先构建业务源码，再启动 `runtime.ws` 并连接调试。查看 `state`、`previous`，使用单步进入、单步跳过和跳出；停止这个 launch 会话会终止插件启动的对应进程。

需要同时调试多个外部进程时，先构建并执行 **WS: Start Debug Listener**：

```sh
WS=$(make -s print-ws-path)
python3 tools/build_examples.py --only debugging
"$WS" --debug-connect SOCKET --debug-wait examples/debugging/runtime.ws
"$WS" --debug-connect SOCKET --debug-wait examples/debugging/runtime.ws
```

将插件输出的 socket 路径替换 `SOCKET`。每个 PID 独立显示在 Call Stack 中；暂停一个进程不影响另一个进程。外部 attach 会话停止时仅分离并恢复该进程，终端 Ctrl+C 用于结束外部进程。样例每秒输出一次，共运行 120 次。

断点和源码查看直接使用原始 `.ws`；来源与生成代码通过产物内的 WSMP1 映射绑定，调试器提供 VM 捕获的原始源码版本。代码变更后须重新构建并启动新进程，当前未实现活跃栈热更新。条件/日志断点、表达式求值和改写变量尚不支持；性能采集与调试不能同时启用。更多配置见 [WS Language 扩展说明](../../extensions/ws-language/README.md)。
