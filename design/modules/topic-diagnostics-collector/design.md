# 原生采集器与调度接入

Profiler、monitor 与离线报告的功能主题。逐项契约保留在所属模块文档，本节点用于按职责导航。

## 功能与契约

- [WsProfiler](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-3#module-documents)：有界采集器句柄。（internal）
  `typedef struct WsProfiler WsProfiler`
- [WsProfileSource](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-3#module-documents)：将原始Lua source tag映射到规范化源码路径。（internal）
  `const char *(*WsProfileSource)(void *context, const char *source_tag, int *line, int *last_line)`
- [ws_profiler_create](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-3#module-documents)：固定预分配采集器。（internal）
  `WsProfiler *ws_profiler_create(const char *mode, const char *filter)`
- [ws_profiler_memory_required](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-3#module-documents)：返回固定collector分配预算。（internal）
  `size_t ws_profiler_memory_required(void)`
- [ws_profiler_destroy](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-3#module-documents)：释放采集器固定缓冲。（internal）
  `void ws_profiler_destroy(WsProfiler *profiler)`
- [ws_profiler_register_coroutine](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-3#module-documents)：登记协程身份与来源。（internal）
  `void ws_profiler_register_coroutine(WsProfiler *, lua_State *co, lua_State *main_vm, const char *module, uint64_t incarnation, uint64_t task_id, WsProfileSource resolver, void *context)`
- [ws_profiler_resume](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-3#module-documents)：开始协程实际运行片段。（internal）
  `void ws_profiler_resume(WsProfiler *profiler, lua_State *coroutine)`
- [ws_profiler_suspend](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-3#module-documents)：结束运行片段，记录yield或终止。（internal）
  `void ws_profiler_suspend(WsProfiler *profiler, lua_State *coroutine, int status)`
- [ws_profiler_hook](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-3#module-documents)：组合hook的collector观察入口。（internal）
  `void ws_profiler_hook(WsProfiler *profiler, lua_State *coroutine, lua_Debug *event)`
- [ws_profiler_hook_mask](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-3#module-documents)：返回组合hook需要的事件mask。（internal）
  `int ws_profiler_hook_mask(const WsProfiler *profiler)`
- [ws_profiler_hook_count](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-3#module-documents)：返回COUNT事件的指令间隔。（internal）
  `int ws_profiler_hook_count(const WsProfiler *profiler)`
- [ws_profiler_unregister_coroutine / ws_profiler_unregister_vm](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-3#module-documents)：退役C侧协程/VM记账。（internal）
  `void ws_profiler_unregister_coroutine(WsProfiler *, lua_State *co); void ws_profiler_unregister_vm(WsProfiler *, lua_State *main_vm)`
- [ws_profiler_event](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-3#module-documents)：记录有界runtime瞬时事件。（internal）
  `void ws_profiler_event(WsProfiler *, const char *name, const char *module, uint64_t task_id, uint64_t call_id)`
- [ws_profiler_push_result](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-3#module-documents)：输出有界纯数据profile与标准导出。（internal）
  `void ws_profiler_push_result(WsProfiler *profiler, lua_State *output)`
- [ws_report_write](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-3#module-documents)：写显式要求的离线报告。（internal）
  `int ws_report_write(lua_State *L, int summary, const char *directory)`
- [WsMonitor](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-3#module-documents)：单owner线程的本地诊断控制器。（internal）
  `typedef struct WsMonitor WsMonitor`
- [WsMonitorStart](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-3#module-documents)：owner安全点启动collector的回调。（internal）
  `int (*WsMonitorStart)(void *context,const char *mode,const char *filter,char *error,size_t capacity)`
- [WsMonitorFinish](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-3#module-documents)：停止/卸载后输出profile的回调。（internal）
  `int (*WsMonitorFinish)(void *context,lua_State *output,const char *stop_reason)`
- [ws_monitor_create](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-4#module-documents)：创建有界本地控制socket。（internal）
  `WsMonitor *ws_monitor_create(const char *path,char *error,size_t capacity)`
- [ws_monitor_poll](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-3#module-documents)：在scheduler/指令安全点非阻塞处理在线请求。（internal）
  `void ws_monitor_poll(WsMonitor *,void *context,WsMonitorStart start,WsMonitorFinish finish)`
- [ws_monitor_destroy](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-3#module-documents)：释放控制器和自身socket路径。（internal）
  `void ws_monitor_destroy(WsMonitor *monitor)`
- [ws_monitor_main](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-3#module-documents)：执行ws monitor客户端子命令。（internal）
  `int ws_monitor_main(int argc,char **argv)`
- [ws_runtime_run_monitored](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-3#module-documents)：运行正常业务执行器并显式启用本地诊断。（internal）
  `int ws_runtime_run_monitored(const char *configuration_path,unsigned long long max_steps,const char *socket_path)`
- [ws_report_main](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-4#module-documents)：执行只读/显式输出的离线报告CLI。（internal）
  `int ws_report_main(int argc, char **argv)`
- [ws_profiler_select_instance](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-7#module-documents)：为新建 collector 固定一个精确实例的输出范围。（implemented）
  `void ws_profiler_select_instance(WsProfiler *profiler, const char *module, uint64_t incarnation);`

## 完整文档

- [Profiler、monitor 与离线报告：内部C接口（文档 3）](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-3#module-documents)
- [Profiler、monitor 与离线报告：内部C接口（文档 4）](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-4#module-documents)
- [Profiler、monitor 与离线报告：内部 C 接口（文档 7）](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-7#module-documents)