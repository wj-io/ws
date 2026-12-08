# Profiler、monitor 与离线报告

显式 runtime/lua-samples/calls、限时本地 monitor、有界结果、speedscope/trace 和基线比较。

系统：诊断与报告系统；公开名称：profiler、离线报告与 ws monitor。

显式开启的Lua指令火焰图、函数耗时散点、runtime trace及本地在线诊断。报告默认关闭；CPU/RSS资源guard只停止采集，不终止业务。 Lua兼容片段未逐条独立严格WS类型检查；完整WS业务示例与构建方式见examples/README.md。

## 实现范围

implemented：7 项；internal：27 项。完整逐项契约见本模块所附功能文档。

功能状态按当前 API 数据保留；implemented 表示该入口已存在，仍需阅读其限制（例如热更新端点可以明确返回不支持），不表示全部架构目标已落地。

## 功能目录

- [ws test --profile](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-1#module-documents) — 按需采集测试/基准性能信息，默认关闭。（implemented）
- [ProfileResult](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-2#module-documents) — 描述采集容量、完整性、函数身份和时间指标。（implemented）
- [PerformanceReport](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-5#module-documents) — 显式生成可离线查看的测试与性能报告。（implemented）
- [ws --admin-socket](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-1#module-documents) — 显式启用本地在线性能诊断控制入口。（implemented）
- [ws monitor](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-1#module-documents) — 向已启用admin socket的正常运行进程请求有界采集。（implemented）
- [WsProfiler](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-3#module-documents) — 有界采集器句柄。（internal）
- [WsProfileSource](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-3#module-documents) — 将原始Lua source tag映射到规范化源码路径。（internal）
- [ws_profiler_create](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-3#module-documents) — 固定预分配采集器。（internal）
- [ws_profiler_memory_required](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-3#module-documents) — 返回固定collector分配预算。（internal）
- [ws_profiler_destroy](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-3#module-documents) — 释放采集器固定缓冲。（internal）
- [ws_profiler_register_coroutine](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-3#module-documents) — 登记协程身份与来源。（internal）
- [ws_profiler_resume](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-3#module-documents) — 开始协程实际运行片段。（internal）
- [ws_profiler_suspend](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-3#module-documents) — 结束运行片段，记录yield或终止。（internal）
- [ws_profiler_hook](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-3#module-documents) — 组合hook的collector观察入口。（internal）
- [ws_profiler_hook_mask](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-3#module-documents) — 返回组合hook需要的事件mask。（internal）
- [ws_profiler_hook_count](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-3#module-documents) — 返回COUNT事件的指令间隔。（internal）
- [ws_profiler_unregister_coroutine / ws_profiler_unregister_vm](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-3#module-documents) — 退役C侧协程/VM记账。（internal）
- [ws_profiler_event](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-3#module-documents) — 记录有界runtime瞬时事件。（internal）
- [ws_profiler_push_result](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-3#module-documents) — 输出有界纯数据profile与标准导出。（internal）
- [ws_report_write](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-3#module-documents) — 写显式要求的离线报告。（internal）
- [WsMonitor](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-3#module-documents) — 单owner线程的本地诊断控制器。（internal）
- [WsMonitorStart](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-3#module-documents) — owner安全点启动collector的回调。（internal）
- [WsMonitorFinish](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-3#module-documents) — 停止/卸载后输出profile的回调。（internal）
- [ws_monitor_create](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-4#module-documents) — 创建有界本地控制socket。（internal）
- [ws_monitor_poll](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-3#module-documents) — 在scheduler/指令安全点非阻塞处理在线请求。（internal）
- [ws_monitor_destroy](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-3#module-documents) — 释放控制器和自身socket路径。（internal）
- [ws_monitor_main](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-3#module-documents) — 执行ws monitor客户端子命令。（internal）
- [ws_runtime_run_monitored](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-3#module-documents) — 运行正常业务执行器并显式启用本地诊断。（internal）
- [ws report](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-1#module-documents) — 只读摘要、显式离线重渲染及保守性能基线比较。（implemented）
- [ws_report_main](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-4#module-documents) — 执行只读/显式输出的离线报告CLI。（internal）
- [report_tools.decode](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-6#module-documents) — 严格解析有界UTF-8 JSON数据。（internal）
- [report_tools.validate](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-6#module-documents) — 验证报告schema和有界结果记录。（internal）
- [report_tools.compare](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-6#module-documents) — 计算有元数据校验的中位数/范围对比。（internal）
- [ws_profiler_select_instance](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-7#module-documents) — 为新建 collector 固定一个精确实例的输出范围。（implemented）

## 组件与功能导航

- [采集与在线监控入口](http://127.0.0.1:8770/p/ws/?node=topic-diagnostics-control#module-design)：采集与在线监控入口，包含 4 项已记录接口/功能；实现状态与限制见完整契约。
- [采集结果与离线报告](http://127.0.0.1:8770/p/ws/?node=topic-diagnostics-report#module-design)：采集结果与离线报告，包含 5 项已记录接口/功能；实现状态与限制见完整契约。
- [原生采集器与调度接入](http://127.0.0.1:8770/p/ws/?node=topic-diagnostics-collector#module-design)：原生采集器与调度接入，包含 25 项已记录接口/功能；实现状态与限制见完整契约。