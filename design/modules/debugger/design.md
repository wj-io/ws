# WS/Lua 调试与 DAP

捕获版本源码、行断点、单步、有界只读变量；launch 子进程所有权与外部 attach 分离。

系统：WS 调试系统；公开名称：WS源码调试与VSCode。

原始WS快照/行映射、只读变量、本机多进程会话及统一WS Language插件；兼容Lua调试。

## 实现范围

implemented：5 项；internal：17 项。完整逐项契约见本模块所附功能文档。

功能状态按当前 API 数据保留；implemented 表示该入口已存在，仍需阅读其限制（例如热更新端点可以明确返回不支持），不表示全部架构目标已落地。

## 功能目录

- [ws --debug-connect / --debug-wait](http://127.0.0.1:8770/p/ws/?node=debugger&document=contracts-debugger-2#module-documents) — 让当前 ws 主动连接 VSCode 的本机统一监听入口。（implemented）
- [VSCode: WS Debug Listener](http://127.0.0.1:8770/p/ws/?node=debugger&document=contracts-debugger-1#module-documents) — 一个VSCode监听入口接纳多个独立ws会话。（implemented）
- [WsDebugger](http://127.0.0.1:8770/p/ws/?node=debugger&document=contracts-debugger-3#module-documents) — 持有单进程调试连接和受限控制 state。（internal）
- [WsDebuggerRequest](http://127.0.0.1:8770/p/ws/?node=debugger&document=contracts-debugger-3#module-documents) — 在受保护控制state中构造只读DAP响应体。（internal）
- [ws_debugger_connect](http://127.0.0.1:8770/p/ws/?node=debugger&document=contracts-debugger-3#module-documents) — 连接IDE并发送有界握手。（internal）
- [ws_debugger_destroy](http://127.0.0.1:8770/p/ws/?node=debugger&document=contracts-debugger-3#module-documents) — 关闭连接并释放全部调试资源。（internal）
- [ws_debugger_poll](http://127.0.0.1:8770/p/ws/?node=debugger&document=contracts-debugger-3#module-documents) — owner线程非阻塞处理最多32个DAP请求。（internal）
- [ws_debugger_connected](http://127.0.0.1:8770/p/ws/?node=debugger&document=contracts-debugger-3#module-documents) — 连接仍有效，NULL返回false。（internal）
- [ws_debugger_waiting](http://127.0.0.1:8770/p/ws/?node=debugger&document=contracts-debugger-3#module-documents) — 连接有效且尚待configurationDone，NULL返回false。（internal）
- [ws_debugger_stopped](http://127.0.0.1:8770/p/ws/?node=debugger&document=contracts-debugger-3#module-documents) — 当前有效连接暂停全部业务，NULL返回false。（internal）
- [ws_debugger_pause_requested](http://127.0.0.1:8770/p/ws/?node=debugger&document=contracts-debugger-3#module-documents) — 已configurationDone且收到了pause请求，NULL返回false。（internal）
- [ws_debugger_step](http://127.0.0.1:8770/p/ws/?node=debugger&document=contracts-debugger-3#module-documents) — 当前步进模式：0 continue、1 next、2 stepIn、3 stepOut；关闭返回0。（internal）
- [ws_debugger_step_thread](http://127.0.0.1:8770/p/ws/?node=debugger&document=contracts-debugger-3#module-documents) — 最新continue/步进threadId；NULL返回0，脱离后旧值无执行意义。（internal）
- [ws_debugger_hook_mask](http://127.0.0.1:8770/p/ws/?node=debugger&document=contracts-debugger-3#module-documents) — 连接有效时LUA_MASKLINE|LUA_MASKCOUNT，否则0。（internal）
- [ws_debugger_hook_count](http://127.0.0.1:8770/p/ws/?node=debugger&document=contracts-debugger-3#module-documents) — 连接有效时10000条Lua指令，否则0。（internal）
- [ws_debugger_stop](http://127.0.0.1:8770/p/ws/?node=debugger&document=contracts-debugger-3#module-documents) — 发送当前WS全部线程已停止的事件。（internal）
- [ws_debugger_exited](http://127.0.0.1:8770/p/ws/?node=debugger&document=contracts-debugger-3#module-documents) — 正常退出前尽力发送exited与terminated事件。（internal）
- [ws_debugger_extension](http://127.0.0.1:8770/p/ws/?node=debugger&document=contracts-debugger-3#module-documents) — 延迟创建一块有界owner线程扩展存储。（internal）
- [ws_loader_source_content](http://127.0.0.1:8770/p/ws/?node=debugger&document=contracts-debugger-3#module-documents) — 读取当前VM不可变捕获版本的原始Lua文本。（internal）
- [VSCode: WS launch](http://127.0.0.1:8770/p/ws/?node=debugger&document=contracts-debugger-1#module-documents) — 在统一WS Language插件中预构建业务并启动一个由该会话拥有的WS进程。（implemented）
- [VSCode: WS语言命令与配置](http://127.0.0.1:8770/p/ws/?node=debugger&document=contracts-debugger-1#module-documents) — 同一插件提供.ws/.wd高亮、保存检查、构建和离线SDK提示。（implemented）
- [wsLanguage.defaultExecutable](http://127.0.0.1:8770/p/ws/?node=debugger&document=contracts-debugger-1#module-documents) — 为仓库调试配置选择本机平台的WS二进制路径。（implemented）