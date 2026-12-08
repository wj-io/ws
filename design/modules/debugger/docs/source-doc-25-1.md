> 来源 `extensions/ws-lua-debug/README.md`；SHA-256 `2f8fc6d7a9d9b7a20ca9c4659a94bbb640c23beb44a53a3d846d1a292990ca07`；同步 2026-12-04。以下保留仓库原文，设计目标/历史时间/旧待办不代表当前已实现状态。相对链接按原仓库位置解释；当前完整能力通过实现树查询。

# WS Lua Debug

WS Language 扩展现已包含 `type: "ws"` 的 WS 调试能力，WS 用户只需安装它的一个 VSIX。本扩展保留 `type: "ws-lua"` 和原有 Lua 调试命令作为兼容入口；同时安装时，两扩展在同一个扩展宿主共享监听，不竞争绑定同一路径。新连接优先成为 WS 会话，已建立的 Lua 会话保持独立。WS 的 launch、预构建和源码映射说明见 [WS Language](../ws-language/README.md)。

一个 VSCode 本机监听入口接收多个 `ws` 进程。每个连接创建独立的 Lua 调试会话，会话名包含 PID 和启动配置文件名。插件使用 VSCode 内置的调试界面，无第三方运行依赖。业务日志和 `print` 保留在启动 `ws` 的终端。

## 本地使用

1. 在 WS 仓库根目录运行 `python3 tools/package_vscode_debug.py`。
2. 在 VSCode 中执行 **Extensions: Install from VSIX...**，选择 `build/<platform>/extensions/ws-lua-debug-<VERSION>.vsix`，然后按提示重新加载窗口。`<VERSION>` 使用根目录 [`VERSION`](../../VERSION) 的值，可用 `make -s print-version` 查询。这里只安装自己生成的本地开发插件，不需要发布到 Marketplace。
3. 打开受信任的项目目录，执行 **WS: Start Lua Debug Listener**。输出面板 **WS Lua Debug** 会显示 socket 的完整路径和启动命令。
4. 在 Lua 源码中设置断点，然后在两个终端分别运行以下命令，将 `SOCKET` 替换为输出面板显示的路径：

```sh
WS=$(make -s print-ws-path)
"$WS" --debug-connect SOCKET --debug-wait examples/debugging/runtime.lua
"$WS" --debug-connect SOCKET --debug-wait examples/debugging/runtime.lua
```

`--debug-wait` 等待 VSCode 配置断点完成后运行应用；省略它可直接运行应用并接受调试请求。两个 PID 会显示为两个独立会话。默认断点会应用到两个进程；在 Call Stack 中选择一个会话执行暂停、继续、单步或停止。

开发插件本身也可以用 `code --extensionDevelopmentPath=/绝对路径/wslua/extensions/ws-lua-debug /绝对路径/wslua` 启动 Extension Development Host，免去安装步骤。插件采用 workspace extension host；Remote SSH 中监听端与 `ws` 应位于同一远程系统。

本扩展与 WS Language 使用同一 WS 发布版本。源码清单由 `make version-sync` 同步，打包工具直接读取 `VERSION` 并生成一致的包内清单和 VSIX 元数据；升级步骤见 [版本号维护说明](../../docs/versioning.md)。

## 配置与生命周期

- 命令 **WS: Start Lua Debug Listener**：启动监听；已启动时返回当前监听路径。也可用仓库中的 `WS: Start shared Lua listener` 调试配置按 F5 启动监听。该配置仅打开入口，进程连接后才创建真正的会话。
- 命令 **WS: Stop Lua Debug Listener**：关闭入口并分离所有当前连接；每个 `ws` 恢复业务运行。关闭 VSCode 窗口有相同的分离效果。
- `wsLuaDebug.socketPath`：默认空字符串，使用 OS 临时目录下的 `ws-lua-debug-UID.sock`。可设置不超过 103 个 UTF-8 字节的绝对 Unix socket 路径，修改后重新启动监听。多开 VSCode 窗口时分别设置不同路径。
- socket 权限为 `0600`。插件拒绝覆盖任何已存在路径，包括旧 socket；若上次 VSCode 被强制终止，确认监听进程已退出后手工删除旧 socket，或改用新路径。连接仅适用于本机同一用户，目前支持 macOS/Linux。
- 一条连接只属于一个会话。停止某个会话相当于 detach：恢复该 `ws`，不会退出它，也不会影响其他进程。当前 WS 是单 worker；断点暂停该进程的业务调度，管理控制仍可响应，RPC/sleep 的逻辑时间冻结。
- 第一版调试器与性能采集互斥。支持无条件行断点、暂停、继续、单步、调用栈、作用域及只读变量。条件断点、命中次数和日志断点会显示为未验证；表达式执行和变量修改不支持。

## 协议和资源限制

WS 主动连接后先发送一行 UTF-8 `WSDBG1 {"pid":123,"configuration":"/path/runtime.lua","protocol":1}\n`，随后使用标准 `Content-Length` DAP 帧。握手/header 上限 8 KiB，单个 DAP body 上限 1 MiB；最多 32 个连接，握手及等待会话绑定超时各 10 秒，待发送/待绑定缓存各 2 MiB。超限会分离该连接，其余会话保持运行。这个入口不是远程调试网络服务。

```sh
node --test tests/test_vscode_debug.js
```

测试使用 VSCode API 替身和真实本机 Unix socket，覆盖多会话隔离、分片和 Unicode、路径保护及 `0600` 权限；有 `build/<platform>/bin/ws` 时还通过真实 WS 进程验证握手、会话创建、断点暂停、栈回读、继续和退出。设置 `WS_BINARY=/path/to/ws` 可复用其他构建。这里验证插件 API 和协议链路，尚未执行真实 VSCode 界面的人工交互验收。打包脚本只使用 Python 标准库，按照 [官方 vsce 的 VSIX 布局](https://github.com/microsoft/vscode-vsce/blob/main/src/package.ts) 生成并重新打开 ZIP/XML 校验文件清单、CRC、身份、入口和 assets；不执行安装或发布。
