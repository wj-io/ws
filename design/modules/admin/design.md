# 管理能力与目标 VM 执行

可信管理身份、模块/状态/统计/日志、预算内 exec/exec_file、精确 incarnation 和限时 profile。

系统：进程管理系统；公开名称：ws.admin管理能力与目标VM脚本。

由真实内置系统module来源或可信配置的自定义实例名单授权的进程内管理接口；默认不启用额外统计。

## 实现范围

implemented：9 项；internal：6 项。完整逐项契约见本模块所附功能文档。

功能状态按当前 API 数据保留；implemented 表示该入口已存在，仍需阅读其限制（例如热更新端点可以明确返回不支持），不表示全部架构目标已落地。

## 功能目录

- [admin.modules](http://127.0.0.1:8770/p/ws/?node=admin&document=contracts-admin-1#module-documents) — 查看当前进程已创建的全部module实例和运行状态。（implemented）
- [admin.status](http://127.0.0.1:8770/p/ws/?node=admin&document=contracts-admin-1#module-documents) — 查看指定精确实例的管理快照。（implemented）
- [admin.set_stats](http://127.0.0.1:8770/p/ws/?node=admin&document=contracts-admin-1#module-documents) — 显式开启或关闭额外运行统计，默认关闭。（implemented）
- [admin.stats_status](http://127.0.0.1:8770/p/ws/?node=admin&document=contracts-admin-1#module-documents) — 读取额外统计开关及采样代次。（implemented）
- [admin.log](http://127.0.0.1:8770/p/ws/?node=admin&document=contracts-admin-1#module-documents) — 从进程内管理 module 查询和调整日志状态。（implemented）
- [admin.exec](http://127.0.0.1:8770/p/ws/?node=admin&document=contracts-admin-1#module-documents) — 在指定业务module的VM中执行WS脚本并等待结果。（implemented）
- [admin.exec_file](http://127.0.0.1:8770/p/ws/?node=admin&document=contracts-admin-2#module-documents) — 可选地读取允许目录中的WS文件并在目标VM执行。（implemented）
- [WsAdminCompiled](http://127.0.0.1:8770/p/ws/?node=admin&document=contracts-admin-3#module-documents) — 封存管理脚本编译产物、真实WS映射和诊断。（internal）
- [ws_compiler_compile_admin](http://127.0.0.1:8770/p/ws/?node=admin&document=contracts-admin-3#module-documents) — 只在隔离编译VM中编译管理脚本，不执行入口。（internal）
- [ws_compiler_admin_clear](http://127.0.0.1:8770/p/ws/?node=admin&document=contracts-admin-3#module-documents) — 释放管理编译产物并清零结构。（internal）
- [ws_loader_load_admin](http://127.0.0.1:8770/p/ws/?node=admin&document=contracts-admin-3#module-documents) — 挂接目标owner的管理来源并仅装载函数，不执行。（internal）
- [ws_runtime_admin_jobs_live_for_testing](http://127.0.0.1:8770/p/ws/?node=admin&document=contracts-admin-3#module-documents) — 故障测试检查原生管理请求的归属回收。（internal）
- [ws_loader_clear_admin](http://127.0.0.1:8770/p/ws/?node=admin&document=contracts-admin-3#module-documents) — VM关闭后释放该VM的管理来源附件并恢复额度。（internal）
- [admin.runtime_info](http://127.0.0.1:8770/p/ws/?node=admin&document=contracts-admin-1#module-documents) — 读取实际运行版本和当前引擎能力。（implemented）
- [admin.profile](http://127.0.0.1:8770/p/ws/?node=admin&document=contracts-admin-2#module-documents) — 对一个精确 VM 启动有截止时长的 WS/Lua 栈采样并查询结果。（implemented）

## 组件与功能导航

- [模块状态与日志管理](http://127.0.0.1:8770/p/ws/?node=topic-admin-management#module-design)：模块状态与日志管理，包含 6 项已记录接口/功能；实现状态与限制见完整契约。
- [目标 VM 脚本与编译附件](http://127.0.0.1:8770/p/ws/?node=topic-admin-execution#module-design)：目标 VM 脚本与编译附件，包含 8 项已记录接口/功能；实现状态与限制见完整契约。
- [限时性能采集管理](http://127.0.0.1:8770/p/ws/?node=topic-admin-profile#module-design)：限时性能采集管理，包含 1 项已记录接口/功能；实现状态与限制见完整契约。