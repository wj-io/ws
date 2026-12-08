# 具名实例、MQ 与生命周期

已实现单例/多例、精确/组路由、push/pull、RPC/send、任务等待、监督及异步源码重启。

系统：Module 运行系统；公开名称：ws.module。

当前 C 运行框架实际注册的 Lua API。按实例生命周期、消息与 RPC、协程与调度、队列消费和诊断分类；它们用于 M1 执行框架，不表示完整受管理 VM 热更新已经实现。 Lua兼容片段未逐条独立严格WS类型检查；完整WS业务示例与构建方式见examples/README.md。

## 实现范围

implemented：20 项。完整逐项契约见本模块所附功能文档。

功能状态按当前 API 数据保留；implemented 表示该入口已存在，仍需阅读其限制（例如热更新端点可以明确返回不支持），不表示全部架构目标已落地。

## 功能目录

- [module.self](http://127.0.0.1:8770/p/ws/?node=module&document=contracts-module-3#module-documents) — 取得当前实际 module 实例的完整名称。（implemented）
- [module.call](http://127.0.0.1:8770/p/ws/?node=module&document=contracts-module-1#module-documents) — 投递一个请求并挂起当前框架任务，等待目标处理器的自动回复。（implemented）
- [module.call_timeout](http://127.0.0.1:8770/p/ws/?node=module&document=contracts-module-1#module-documents) — 使用本次指定的毫秒超时发起 RPC。（implemented）
- [module.send](http://127.0.0.1:8770/p/ws/?node=module&document=contracts-module-1#module-documents) — 投递单向事件，只确认框架是否接纳。（implemented）
- [module.sleep](http://127.0.0.1:8770/p/ws/?node=module&document=contracts-module-2#module-documents) — 挂起当前框架任务至指定毫秒延迟到期。（implemented）
- [module.spawn_child](http://127.0.0.1:8770/p/ws/?node=module&document=contracts-module-2#module-documents) — 在当前 VM 中创建一个独立调度的子任务。（implemented）
- [module.start](http://127.0.0.1:8770/p/ws/?node=module&document=contracts-module-5#module-documents) — 启动已登记的单例或多例定义，多例可指定全局唯一实例名。（implemented）
- [module.spawn](http://127.0.0.1:8770/p/ws/?node=module&document=contracts-module-5#module-documents) — 为多例定义创建一个独立 VM 的具名实例。（implemented）
- [module.status](http://127.0.0.1:8770/p/ws/?node=module&document=contracts-module-3#module-documents) — 查询一个精确实例的当前状态和计数。（implemented）
- [module.list](http://127.0.0.1:8770/p/ws/?node=module&document=contracts-module-3#module-documents) — 列出定义下保留的全部实例名称。（implemented）
- [module.stop](http://127.0.0.1:8770/p/ws/?node=module&document=contracts-module-5#module-documents) — 请求精确实例停止，执行可选关闭回调，并取消其自动重启意图。（implemented）
- [module.restart](http://127.0.0.1:8770/p/ws/?node=module&document=contracts-module-5#module-documents) — 接纳精确实例的后台源码重启，保留名称、编号和原启动参数。（implemented）
- [Module shutdown callback](http://127.0.0.1:8770/p/ws/?node=module&document=contracts-module-5#module-documents) — 在旧实例中执行有界退出清理，旧VM完全关闭后才启动替代实例。（implemented）
- [module.fail](http://127.0.0.1:8770/p/ws/?node=module&document=contracts-module-5#module-documents) — 标记当前实例发生致命业务故障，交由监督流程关闭/重建。（implemented）
- [module.consume](http://127.0.0.1:8770/p/ws/?node=module&document=contracts-module-4#module-documents) — 为当前实例登记 pull 消费处理器及并发领取额度。（implemented）
- [module.pause_consumer](http://127.0.0.1:8770/p/ws/?node=module&document=contracts-module-4#module-documents) — 暂停当前实例开始新的消费者任务。（implemented）
- [module.resume_consumer](http://127.0.0.1:8770/p/ws/?node=module&document=contracts-module-4#module-documents) — 恢复当前实例领取/执行新的消费消息。（implemented）
- [module.stats](http://127.0.0.1:8770/p/ws/?node=module&document=contracts-module-3#module-documents) — 取得当前框架进程的消息、实例和 Call 对象统计。（implemented）
- [module.now_ms](http://127.0.0.1:8770/p/ws/?node=module&document=contracts-module-3#module-documents) — 读取框架单调时钟的毫秒值。（implemented）
- [module.caller](http://127.0.0.1:8770/p/ws/?node=module&document=contracts-module-3#module-documents) — 取得当前 RPC 的真实来源名称和 VM 世代。（implemented）

## 组件实现文档

- [后台源码重启与关闭回调](http://127.0.0.1:8770/p/ws/?node=module&document=merged-restart-overview#module-documents)

## 组件与功能导航

- [后台源码重启与关闭回调](http://127.0.0.1:8770/p/ws/?node=restart#module-design)：每 Runtime 单后台准备槽；旧 READY 继续服务，准备失败保留旧 VM，成功在调度安全边界 quiesce/close 后以原 startup_args 新建 incarnation；shutdown 可 yield，失败记录并强制旧关。
- [实例身份与诊断](http://127.0.0.1:8770/p/ws/?node=topic-module-identity#module-design)：实例身份与诊断，包含 6 项已记录接口/功能；实现状态与限制见完整契约。
- [消息与 RPC](http://127.0.0.1:8770/p/ws/?node=topic-module-rpc#module-design)：消息与 RPC，包含 3 项已记录接口/功能；实现状态与限制见完整契约。
- [协程与调度](http://127.0.0.1:8770/p/ws/?node=topic-module-tasks#module-design)：协程与调度，包含 2 项已记录接口/功能；实现状态与限制见完整契约。
- [实例生命周期](http://127.0.0.1:8770/p/ws/?node=topic-module-lifecycle#module-design)：实例生命周期，包含 6 项已记录接口/功能；实现状态与限制见完整契约。
- [组队列与消费](http://127.0.0.1:8770/p/ws/?node=topic-module-queues#module-design)：组队列与消费，包含 3 项已记录接口/功能；实现状态与限制见完整契约。