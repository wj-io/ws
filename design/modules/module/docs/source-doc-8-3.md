> 来源 `docs/design/lua_module_framework_design.md`；SHA-256 `72205c475cb145af4d5ea54e0c857e78f2bc7bcc70962783cdf64f3fd6d281f2`；同步 2026-12-04。以下保留仓库原文，设计目标/历史时间/旧待办不代表当前已实现状态。相对链接按原仓库位置解释；当前完整能力通过实现树查询。

| 多 worker | 固定 owner、跨线程 PostPort | 不共享 Lua 指针，明确队列与 native 资源亲和 |
| 共享数据优化 | SharedDataRegistry、SharedReadLease、DataVersion | 首版先有同进程只读共享；增量结构共享、无锁获取与跨进程存储分别扩展 |
| 多进程/集群 | 名称空间、Envelope、内部 RouteSnapshot、Codec | 地址域和协议版本可扩展，不承诺首期远程投递或全局单例 |
| 更丰富的检查器 | 编译产物扩展区、发布预检阶段 | 当前不实现检查器，不让可选插件绕过内核验证 |
| 跨 module 发布 | 每 module prepare/plan/commit 结果 | 后续协调协议独立定义，不用广播模拟原子提交 |

扩展清单区分 required_features 与 advisory metadata：未知必需特性拒绝装载；允许忽略的提示信息不能改变调用、存储、GC 或提交安全语义。更改关键表示需更新相应 ABI，不能靠“扩展字段”假装二进制仍兼容。

可扩展发布预检只在 prepare/plan 中运行，输出带依据的候选记录；commit 不执行任意插件/Lua 用户代码。扩展影响的世代、依赖和持有边必须能被最终校验与诊断识别。

## 10. 最小 API、代码组织与错误

### 10.1 module 及发布接口

```text
module.define(definition_name, config)
module.start(singleton_name) -> singleton_name
module.spawn(definition_name, options_with_optional_id_and_args) -> full_instance_name
module.status(full_instance_name)
module.list(definition_name) -> full_instance_names
module.send(target_name, protocol, ...)
module.call(target_name, protocol, ...)
module.consume(config_with_protocol_handler_and_credits)
module.pause_consumer() / module.resume_consumer()
module.routing_info(definition_name)
module.queue_info(definition_name)
module.set_routing(definition_name, policy, expected_revision)
module.sleep(delay)
module.spawn_child(fn_ref, ...)
module.post_entry(entry_id, payload)
module.stop(module_name, policy)
module.restart(module_name) -> module_name -- 当前仅接纳后台重启；观察pending/error
module.fail(reason)                 -- 使当前实例按政策失败
module.set_default_source(definition_name, source_spec)

hot.prepare(module_name, change_set, expected_publication)
hot.plan(module_name, prepared_id)
hot.commit(module_name, plan_id, expected_publication)
hot.abort(module_name, prepared_id)
hot.explain(module_name, target, budget)
hot.migrate(module_name, reference_id, target, expected_generation)
hot.reclamation_status(module_name, target)

shared.open(data_name) -> SharedHandle
shared.writer(data_name) -> WriterHandle
SharedHandle:get(key, ...) -> value, data_version
SharedHandle:snapshot() -> SharedSnapshot
SharedSnapshot:get(key, ...) / root() / version() / close()
WriterHandle:version()
WriterHandle:publish(plain_table, expected_data_version) -> data_version
```

这些是逻辑接口草案。target_name 对业务 send/call 接受组名或精确 module#编号；实例控制中的 module_name 必须精确，definition_name 用于创建/默认源码/路由/组 MQ 等明确定义操作。prepared_id、plan_id、ReferenceID 是管理操作或引用记录，不是 module 导航地址；内核使用它们时仍核对所属名称、世代和 Realm，不先冻结 C 结构体布局。

框架错误包括 NO_MODULE、NO_INSTANCE、INSTANCE_ID_CONFLICT、INSTANCE_TARGET_REQUIRED、NO_AVAILABLE_INSTANCE、INVALID_INSTANCE_NUMBER、NAME_CONFLICT、STALE_INSTANCE、STALE_DEFINITION、MODULE_NOT_READY、MODULE_STOPPING、MODULE_RESTARTING、MODULE_RESTARTED、RESTART_LIMIT、BACKPRESSURE、TIMEOUT、CANCELLED、HANDLER_ERROR、BAD_PAYLOAD；热更错误另用 IDENTITY_AMBIGUOUS、INCOMPATIBLE_ENVIRONMENT、VERSION_CONFLICT、STALE_PLAN、UNMANAGED_REFERENCE、PREPARE_EFFECT_FORBIDDEN 等。

目录/源码错误另区分 INVALID_PACKAGE_DECLARATION、UNCLASSIFIED_SOURCE、IMPORT_NOT_ALLOWED、AMBIGUOUS_SOURCE_PATH 和 SOURCE_CHANGED，报告源脚本、目标路径、实际声明及捕获内容，不退回无约束 require。

共享数据错误另区分 NO_SHARED_DATA、SHARED_NOT_READY、SHARED_READ_ONLY、INVALID_SHARED_VALUE、NOT_DATA_PUBLISHER、STALE_WRITER、DATA_VERSION_CONFLICT、CLOSED_VIEW、SHARED_BUDGET_EXCEEDED 和 STALE_DATASET，报告数据名、数据集世代、期望/当前 DataVersion 和是否已经发布，不伪装成一次已接纳的 RPC。

BAD_PAYLOAD 表示不符合当前动态 codec/协议边界；WS 静态类型检查不替代实际消息校验，也不证明远端协议一致。module 相关错误带目标实例、任务/Session/Operation、发布戳、是否已接纳与可重试性；超时不默认标记为安全重试。

### 10.2 工程组织

```text
src/process/             启动、worker 和主循环
src/module/              定义、编号目录、单/多例、实例 MQ 与生命周期
src/routing/             精确/组选择、轮询、流量/负载计量与接纳预留
src/queue/               定义级消费队列、credits、claim 与 attempt 结算
src/supervisor/          单例 desired 状态、退避、预算与安全重启
src/message/             envelope、codec、session 与预算
src/scheduler/           task、segment、operation、timer
src/hot/                 发布、绑定、环境与迁移
src/io/                  driver、连接、缓冲、blocking pool
src/host/                PostPort、HostRef、原生适配边界
src/vm/lua_port/         官方 VM 私有适配
src/diagnostics/         module、任务、资源、版本/引用/回收
src/loader/              源码根、目录声明、受控 require 与 SourceSnapshot
src/shared/              命名数据集、不可变原生树、只读视图、发布与安全回收
compiler/                运行时加载/编译接点、自动身份与依赖元数据
lualib/ws/          module、timer、socket、hot 等 Lua API
tests/scenarios/         同一组 module 与热更新验收
```

目录按真实第一轮框架组件逐步创建；当前不建立大量空接口或伪实现。官方来源锁、补丁重建及后续 Lua 升级流程沿用内核文档。

## 11. 实施顺序与验收

| 阶段 | 交付 | 退出条件 |
| --- | --- | --- |
| F0 / M0：语义模型 | 账户/profile 两 module、消息/call、可控等待和 a/b/c/d 绑定模型 | 新请求、新旧段、共享 Cell 与错误分支能逐步断言；不冒充已完成原生 VM |
| F1a / M1：module 骨架 | 来源锁、自动/指定编号、单 worker 多 Realm、instance_mq/session/timer、单例监督、轮询 | 精确/组 send/call；编号不冲突、迟到响应、停止、重启退避和预算正确 |
| F1b / M1：路由与消费 | 流量/负载指标、接纳预留、组 MQ/credits、pull RPC 领取绑定 | 指标不混淆、无重复接纳；取消/领取竞争正确，已领不重投，消费泵不永久固定旧业务段 |
| F1c / M1：共享数据 | 原生数据集、单发布者、整份发布、最新读取/快照、预算与 pin 诊断 | 两个独立 VM 无 RPC 直接读同一原生树；并发发布、嵌套只读、异常关闭和发布者重启安全 |
| F2 / M2–M3：热更执行 | 元数据、原生稳定函数、环境、依赖 Lease、批次 prepare/commit | 缓存、工厂、共享 upvalue、旧 RPC、批次失败与 stale plan 满足原需求 |
| F3 / M4：维护回收 | 引用路径、回调迁移、实例/任务归属、实际销毁观测 | V3 修复 V1 保留，多代更新后代码/历史/资源无无限保留 |
| F4 / M5：真实 module I/O | 首个 TCP driver、codec、连接、背压与安全关闭 | 真实请求中旧等待与新入口并行存在；部分 I/O、断连、取消、热更和回收正确 |
| F5：扩展与性能 | 库适配、多 worker、更多监督政策与后续协议 | 每项有独立覆盖与测量，不降低已验收热更语义 |

首个原型就有 module 和请求响应，不先建设完整网络/数据库生态。热更新首版只有在身份、迁移、失败原子性、旧依赖和实际回收闭环均通过后才算完成；echo module 或导出表替换演示不能代替。

额外必须验收：实例重建后的迟到响应被拒绝；同 module 等待期间其他请求可运行；module 停机仍消费完成；实例 MQ 满不丢已接受响应；未开始请求与旧 continuation 在发布后选择不同正确版本；多 module 发布部分成功如实报告；非 yield 循环不能被误报为即时热更成功。

本次新增验收：world 重复启动不产生两个实例；room#17 与 room#1 状态/版本独立；仅热更其中一个实例不连带更新另一个；默认源码位置更新不改已有实例；auto_restart 保持名称、更新世代且不重放旧请求；stop 与 BACKOFF/启动完成竞争不会复活；手动/自动重启按可信来源准备新代、复用原args并保留name/#id；准备失败旧VM继续、stop取消不复活、新init失败不误报回滚；旧重启计划、RPC 和原生完成不能命中同名新 VM。

编号/分发验收还须包括：自动和指定编号并发启动不重号；编号复用后旧响应不命中新实例；#目标缺失/满载不转投；裸组名只对业务分配，实例管理拒绝歧义。轮询数量、不同尺寸消息流量、CPU/等待不同负载分别测量；选择后接纳失败有界改选且不重复计费；成功接纳后绝不偷偷 failover。pull 同时领取/取消只获选一次、暂停/重启不丢未领组工作、已领失败不重投、定义删除不遗留旧队列；V1 工作挂起时热更，V1 恢复旧依赖而下一个领取进入 V2。

加载边界验收：本 module 目录内脚本正常互调；其他归属目录引用报错；公共目录在不同 VM 保持各自状态；请求/返回值中嵌套函数不能穿过 codec；路径改写、动态装载和原生引用不能建立跨实例直调；仅热更某实例的公共源码版本不改变其他实例。

归属/源码发布验收：子目录正确继承与覆盖，public 覆盖清空父归属；无声明拒绝，package.wd 不执行任意代码；软链接按真实文件归属校验；即使目标已缓存仍先校验访问；公共脚本不继承调用方私有身份；修改归属不瞬时改变旧帧；捕获期间文件变化拒绝，捕获后磁盘变化不混入候选；旧段/首次旧依赖调用不读新磁盘；不同实例选择性更新/源码重启不改其它VM正在使用的捕获，未授权display根不能变成读取权限。

共享数据验收：两个及多个独立 VM 的 latest 读取不产生 call/Session/MQ 流量，不随 VM 数量复制完整原生树；发布后新 acquire 看到该版或更晚版本，固定快照多字段一致。缓存 SharedHandle 仍能读新版；缓存子视图保持旧版，父快照 GC 后子视图仍安全，显式 close 使所有派生视图/迭代器失效。嵌套赋值、rawset/table 写操作、元表/循环/函数输入均拒绝；发布后改输入表不影响共享内容。覆盖获取/切换/最后 pin 释放的并发竞争，以及包装分配失败、构建失败、版本冲突、内存预算、同名重建和 Runtime 退出。发布者崩溃保留最后值，旧 token 拒绝，新实例不得隐式清空数据。V1 代码挂起时更新数据和代码，恢复后 latest/snapshot 各守其语义，源码重启不回退共享数据。单独测按需 Lua 字符串与视图成本、发布峰值及长期快照保留，不能仅凭 RSS 宣称零复制或已回收。
