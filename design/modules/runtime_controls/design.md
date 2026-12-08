# 信号激活与异常保护

调度安全边界按需调试、进程信号所有权、protected Lua/C/OOM 和宿主故障诊断。

系统：运行控制与异常系统；公开名称：运行控制与异常边界。

已实现的全局日志配置段初始化、内部嵌入选项和可恢复/致命错误边界。原生内存破坏保留诊断后退出，由外部重启。 Lua兼容片段未逐条独立严格WS类型检查；完整WS业务示例与构建方式见examples/README.md。

## 实现范围

implemented：1 项；internal：16 项。完整逐项契约见本模块所附功能文档。

功能状态按当前 API 数据保留；implemented 表示该入口已存在，仍需阅读其限制（例如热更新端点可以明确返回不支持），不表示全部架构目标已落地。

## 功能目录

- [信号按需加载 debug module](http://127.0.0.1:8770/p/ws/?node=runtime_controls&document=contracts-runtime_controls-1#module-documents) — 默认 SIGUSR1 触发；在初始工作目录读取 debug.conf，选择加载 Telnet 或 HTTP Debug。（implemented）
- [WsRuntimeOptions](http://127.0.0.1:8770/p/ws/?node=runtime_controls&document=contracts-runtime_controls-2#module-documents) — 选择诊断、日志、分配器、系统module和全局配置数据预载。（internal）
- [WsRuntimeAllocator](http://127.0.0.1:8770/p/ws/?node=runtime_controls&document=contracts-runtime_controls-2#module-documents) — 为Lua VM与ByteBuf池提供宿主内存管理和故障注入。（internal）
- [ws_runtime_run_options](http://127.0.0.1:8770/p/ws/?node=runtime_controls&document=contracts-runtime_controls-2#module-documents) — 用显式选项运行完整服务环境并回收本次资源。（internal）
- [ws_fault_install](http://127.0.0.1:8770/p/ws/?node=runtime_controls&document=contracts-runtime_controls-2#module-documents) — 为 CLI 安装原生致命信号的最小诊断和终止路径。（internal）
- [ws_fault_write](http://127.0.0.1:8770/p/ws/?node=runtime_controls&document=contracts-runtime_controls-2#module-documents) — 有界、不分配的普通紧急诊断写入。（internal）
- [ws_fault_lua_panic](http://127.0.0.1:8770/p/ws/?node=runtime_controls&document=contracts-runtime_controls-2#module-documents) — 在未受保护的 Lua panic 上保留诊断并终止。（internal）
- [ws_fault_lua_error](http://127.0.0.1:8770/p/ws/?node=runtime_controls&document=contracts-runtime_controls-2#module-documents) — 将已有 Lua 错误及最多24个可见栈帧复制到C缓冲。（internal）
- [WsLogConfig](http://127.0.0.1:8770/p/ws/?node=runtime_controls&document=contracts-runtime_controls-3#module-documents) — 宿主持有的日志配置段控制器。（internal）
- [ws_log_config_create](http://127.0.0.1:8770/p/ws/?node=runtime_controls&document=contracts-runtime_controls-3#module-documents) — 创建控制器并同步读取已接受的 [log]。（internal）
- [ws_log_config_destroy](http://127.0.0.1:8770/p/ws/?node=runtime_controls&document=contracts-runtime_controls-3#module-documents) — 释放控制器及目录副本。（internal）
- [ws_log_config_reload](http://127.0.0.1:8770/p/ws/?node=runtime_controls&document=contracts-runtime_controls-3#module-documents) — 显式重读缓存中的 [log] 并原子替换基线。（internal）
- [ws_log_config_push_state](http://127.0.0.1:8770/p/ws/?node=runtime_controls&document=contracts-runtime_controls-3#module-documents) — 输出日志配置段状态。（internal）
- [WsDebugSignal](http://127.0.0.1:8770/p/ws/?node=runtime_controls&document=contracts-runtime_controls-4#module-documents) — 信号注册的独占宿主句柄。（internal）
- [ws_debug_signal_create](http://127.0.0.1:8770/p/ws/?node=runtime_controls&document=contracts-runtime_controls-4#module-documents) — 登记默认或选定的用户信号并保存旧处置/屏蔽位。（internal）
- [ws_debug_signal_take](http://127.0.0.1:8770/p/ws/?node=runtime_controls&document=contracts-runtime_controls-4#module-documents) — 消费并合并当前待处理通知。（internal）
- [ws_debug_signal_destroy](http://127.0.0.1:8770/p/ws/?node=runtime_controls&document=contracts-runtime_controls-4#module-documents) — 恢复信号处置与选中屏蔽位并释放句柄。（internal）