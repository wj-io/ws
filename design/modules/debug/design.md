# 统一业务调试工具

业务 VM 注册函数及声明式页面；管理端目录/调用走 codec 快照、精确世代与原生预算。

系统：业务调试工具；公开名称：ws.debug。

业务回调只实现一次；Telnet和Web统一发现、校验与执行，页面为声明式描述。

## 实现范围

implemented：4 项。完整逐项契约见本模块所附功能文档。

功能状态按当前 API 数据保留；implemented 表示该入口已存在，仍需阅读其限制（例如热更新端点可以明确返回不支持），不表示全部架构目标已落地。

## 功能目录

- [debug.register](http://127.0.0.1:8770/p/ws/?node=debug&document=contracts-debug-1#module-documents) — 注册一次业务功能，由Telnet和Web共用。（implemented）
- [debug.unregister](http://127.0.0.1:8770/p/ws/?node=debug&document=contracts-debug-1#module-documents) — 撤销当前VM自己的工具。（implemented）
- [debug.list](http://127.0.0.1:8770/p/ws/?node=debug&document=contracts-debug-1#module-documents) — 管理端查询当前READY实例的工具快照。（implemented）
- [debug.call](http://127.0.0.1:8770/p/ws/?node=debug&document=contracts-debug-1#module-documents) — 在精确业务实例VM中执行已注册功能。（implemented）