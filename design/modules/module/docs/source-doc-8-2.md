> 来源 `docs/design/lua_module_framework_design.md`；SHA-256 `72205c475cb145af4d5ea54e0c857e78f2bc7bcc70962783cdf64f3fd6d281f2`；同步 2026-12-04。以下保留仓库原文，设计目标/历史时间/旧待办不代表当前已实现状态。相对链接按原仓库位置解释；当前完整能力通过实现树查询。

目标 module 退出、启动失败或关闭时，精确目标的实例 MQ 和已绑定该 Incarnation 的已接纳请求必须通过框架错误或 DOWN 结算；不能依赖从未开始的处理器自动 reply。尚未绑定消费者的同 DefinitionEpoch 组工作不因某个实例 DOWN 被扫掉。框架维护足够的在途调用/队列归属，失败清理不丢失调用方关联。

成功发送的本地接纳、网络送达、业务完成是不同阶段。框架不承诺分布式恰好一次；重试、幂等键和外部事务由应用协议另行处理。

### 5.3 接纳与背压

每 module 限制实例 MQ 消息数/字节、活动处理器、待响应 Session、等待发送者和输出缓冲。队列满返回 BACKPRESSURE/明确超时，不隐式无限排队，不通过无限 spawn 绕过限制。

send 首版采用可拒绝的接纳接口，call 在接纳后才进入 WAITING；后续阻塞发送须复用 Operation 并占等待预算。完成、关闭和取消控制容量保留，避免业务消息填满后连清理都无法推进。

call 在接纳前按 max_response_bytes 预留一项响应描述符、允许大小的结果容量和最小框架错误容量；预算不足时直接拒绝。被调 module 编码遵守该上限，异常/不可编码/超限统一产生可放入预留额度的错误。自动 reply 使用一次 ReplyToken，成功、编码错误和异常路径最多结算一次。

回复走保留完成通道，不与普通请求竞争未预留额度；如后端暂不能投递，由有界在途记录持有并重试，不能丢弃或无限新增缓存。源请求已超时/取消/关闭时，迟到结果释放一次，不恢复等待，也不继续无界重试。预留是本地资源策略，不代表远程可靠投递已经实现。

同一来源串行成功接纳到同一实例 MQ 的普通请求按入队顺序开始分发；不同来源不提供全局顺序，完成/控制可有独立配额。处理器一旦挂起，其他处理器可以先完成，因此开始顺序不代表业务完成顺序。

组路由可能把连续请求交给不同实例，因此不保证跨实例的开始/完成顺序，也不保证同一玩家/会话一直命中相同实例。依赖某实例私有状态的请求应明确使用 #编号或由业务建立实例绑定。

### 5.4 push 模式的三种负载策略

策略属于 module 定义，只处理未带 #编号的新业务 send/call；reply、原生完成、timer continuation、hot/stop/restart 不经过负载选择。单例 push 没有选择问题。

| 配置值 | 名称 | 首版选择依据 |
| --- | --- | --- |
| round_robin | 轮询 | 在可接纳候选间依编号顺序循环，成功接纳后推进游标 |
| least_traffic | 流量均衡 | 选择近期成功接纳的消息 payload 字节率最低者，计入本次预留 |
| least_load | 负载均衡 | 选择实例 MQ、活动处理器、等待资源等归一化压力最低者 |

轮询均衡的是请求分配次数，不保证字节量或执行耗时均衡。请求持续时间不同需要不同选择指标，成熟负载均衡器也区分轮询、连接数和时间指标；本文的 module 指标由框架另行定义，不直接照搬 HTTP 连接数。[NGINX 负载策略说明](https://nginx.org/en/docs/http/load_balancing.html)

流量默认按输入消息编码后的 payload 字节计算，不把消息条数、网络连接数或 CPU 时间混成同一指标。每实例维护时间常数 tau 的指数衰减字节计数 F：在时间差 dt 后 `F = F * exp(-dt/tau)`，仅成功接纳时增加 payload_bytes；选择时比较 `(F + reserved_bytes + incoming_bytes) / weight`，再除以共同 tau 可得到同序的近期字节率。weight 默认 1；tau、weight 和各预算分母必须是经配置校验的有限正值。这是对输入流量的近似均衡，不预测未知结果大小；需要条数口径可显式配置 unit=messages。

负载首版使用可直接计量的资源压力：`L = max((queued + active + reserved + 1)/handler_budget, (queued_bytes + reserved_bytes + incoming_bytes)/instance_mq_byte_budget, live_operations/operation_budget)`。queued、active 和 reserved 互不重复；active 中包含已挂起处理器，因为它们仍占状态和等待资源，但不把这些数量解释成 CPU 使用率。后续可增加实际执行片段时长或延迟指标，并公开采样口径；共享 worker 的 CPU 百分比不冒充每 VM 的 CPU 百分比。

候选必须是当前 READY、route_enabled、协议入口可用且有接纳额度的实例；DRAINING/FAILED/RESTARTING 不参与。先按策略选择，再在同一接纳过程校验世代/状态并预留数量、字节和 Session 相关资源。没有就绪实例返回 NO_AVAILABLE_INSTANCE，全部满载返回 BACKPRESSURE，不偷偷转成无界组 MQ。

仅当能确定尚未 ACCEPTED、也未执行时，组路由可在本次调用内有界改选其他候选；一旦 ACCEPTED 即固定实例。轮询游标、流量计数和预留在最终成功接纳时提交，失败释放一次，不重复计费。指标同分按轮询破同分；多 worker 的样本可能过期，最终接纳校验仍是权威，负载策略不构成业务正确性保证。

### 5.5 pull 模式：消费者按处理额度主动领取

`routing.mode = "pull"` 是另一种分发模式，不是第四种 push 打分。裸 module 消息先进入由框架持有的同进程有界组 MQ，暂不指定消费者；实例有空闲处理额度时主动申请领取，快实例自然取得更多工作，忙实例不预领无限消息。

```lua
-- 定义配置示意
routing = { mode = "pull" }
queue = { max_messages = 10000, max_bytes = 16 * 1024 * 1024 }

-- 在实例启动入口登记消费处理器；API 尚未实现
module.consume {
    protocol = "lua",
    max_inflight = 4,
    batch_size = 1,
    handler = handle_work,
}
```

consume 是受管理的主动领取循环封装：实例完成一个工作槽后才再请求额度，允许暂停/恢复领取。它也可以处理精确 #编号投递到本实例的 MQ 的消息，但其他实例不能领取该实例 MQ；本实例的 MQ 与组 MQ 按配额公平交替，不能让一种消息永久饿死另一种。精确消息不会因本实例忙而被其他消费者取走。

startup 期间 consume 只建立登记，不领取工作。claim 提交时必须重新校验定义 epoch、实例 Incarnation/READY 状态、消费登记世代、未暂停、当前协议处理器可用及所有额度；校验、预留和转移领取权同一线性化点。STARTING/FAILED/RESTARTING 实例不能因为较早登记过消费者而领取消息。

组 MQ 独立于任何一个消费者 VM，保存规范化字节载荷、提交方、deadline、排队/领取状态和结果归属；实例崩溃不会直接销毁尚未领取的组工作。队列按待领和已领载荷的总数/总字节限额，另限消费者等待、active 和 Session，不用 batch_size/prefetch 绕过预算。框架进程退出会丢失内存队列，首版不提供持久化或分布式 MQ。

组 MQ 关联私有 DefinitionEpoch，区别于路由策略的修订号。撤销定义须停止提交并结算其待领/已领记录；同名定义重建使用新 epoch，不能把旧组请求留给含义不同的新定义。精确实例 MQ 的旧请求仍按实例退出规则失败，不因组 MQ 能存活就自动跨实例重放。

组 MQ 可以在当前暂无 READY 消费者时有界接纳工作，区别于 push 的 NO_AVAILABLE_INSTANCE；提交方的 deadline 与队列预算仍生效。call 在入队前登记 Session 和响应额度，QUEUED_UNASSIGNED 不假装已经指定目标；claim 与取消/过期竞争同一个排队状态，先取消则不领取，先领取则按普通在途调用处理。

调用方取消/退出时，尚未领取的 call 可由协调者撤销并结算；已接纳的 send 工作则不因发送方退出自动撤销，因为其载荷所有权已经转交队列，仍按自身 deadline/队列关闭政策处理。

每次领取创建绑定具体实例/世代的 DeliveryAttempt。自动确认发生在处理器结束后：send 工作记录成功或错误；call 先准备有界结果/错误，再在同一结算中确认工作并接管响应。reply、确认、取消和实例退出不能让同一 attempt 完成两次。调用方已失效时结果释放，但不能把已执行工作当成从未发生。

首版默认只让**未领取**的工作继续等待其他消费者；已领取工作在消费者退出时明确失败，不自动重投，也不把已接纳 RPC 转给另一实例。之后若增加异步任务重投，应有显式幂等/重投政策、最大次数、deadline 和新 attempt 世代；租约超时本身不证明旧处理已停止，也不能保证副作用恰好发生一次。ack 与重投是队列机制，需要单独实现，不能从“有队列”自动推导出来。[消费确认机制参考](https://www.rabbitmq.com/docs/confirms)

首版优先提供 consume，而不要求业务手写永久 `while take(); handle()`。固定框架 trampoline 的领取等待不持业务旧段；领取后为 handler 创建当前兼容新段。已经进入 V1 handler 并等待 RPC 的工作仍恢复 V1，下一次新工作才可进入 V2；普通用户协程直接 take/yield 的旧栈不能被伪装成已迁移。

路由政策和消费登记都有修订/世代：改变 push 策略只影响尚未接纳请求；首版只允许排空后切换 push/pull，不把已接受工作隐式搬到另一模式。没有配置 push 策略时默认 round_robin，pull 模式拒绝同时配置 push strategy。pause_consumer 停止新 claim 并撤销未获选领取等待，已经领取的工作继续结算；resume 使用当前登记和代码绑定恢复领取。

## 6. module 语义如何与热更新结合

### 6.1 入口选择版本的时刻

| 情况 | 版本规则 |
| --- | --- |
| 尚在实例 MQ 中的新请求 | 实际开始 dispatch 时选择当前兼容发布，不按入队时间固定 |
| 已开始执行并等待 RPC 的旧请求 | 旧 FrameBinding 与必要依赖继续，响应只恢复旧段 |
| 独立周期事件下一次触发 | 经入口登记选择当前兼容实现 |
| 当前处理器中的 `module.sleep` | 恢复旧 coroutine，不自动创建新段 |
| 同一操作的 child coroutine | 继承必要依赖上下文，不能只因首次运行晚于发布就选新版 |
| pull 组 MQ 尚未领取的工作 | 不固定某个实例或业务版本；claim 后实际进入处理器时选择当前兼容发布 |
| 明确独立后台入口 | 通过单独登记入口，在进入时选当前兼容发布 |
| 维护命令 | 独立维护上下文，不继承被诊断旧任务的历史依赖 |

独立请求采用新版的前提是请求/入口含义兼容；第一版没有消息类型证明系统。发布报告列明命令/协议变化与已排队请求覆盖范围，发布者负责兼容业务约定。破坏性变化应暂停接纳、排空或做显式协议过渡，不能自动把旧数据解释成新版。

### 6.2 热更新保持哪些东西

同实例发布不改变 InstanceName、Incarnation、RealmID、已有业务表/Cell、原生资源句柄及正在等待的 Session。仅修改本次发布允许迁移的未来绑定；旧活动帧仍强持自己的实现、环境和未来必要依赖。

新建一个 V2 module 并切换名字，是重建/切流方案，具有新实例和状态恢复问题，不能代替同实例热更新。状态复制到新表也不能冒充原对象身份保持。

### 6.3 一个必须通过的 module 场景

1. account module 实例内加载 a/b/c/d；profile 为另一个 Realm。
2. 请求 R1 进入 b_v1，call profile 后挂起，此时尚未首次调用 c。
3. account 内 prepare b_v2/c_v2；不重启 profile 或 account，不修改线上 Cell。
4. account owner 提交批次；新请求 R2 经 a 的缓存进入 b_v2/c_v2。
5. profile 响应 R1；R1 恢复 b_v1，首次调用 c 时仍取得 c_v1。
6. 旧独立定时回调兼容时迁到 V2；R1 退出后释放其必要 Lease。
7. 若旧订阅仍保留 V1，通过 V3 或维护重绑解决，再观察 V1 独占代码真实释放。

R1 挂起时别的请求可能修改同一业务表。旧代码继续执行不代表读取旧数据快照；第一版不增加业务状态权限或跨 await 事务系统。

### 6.4 多 module 发布边界

`hot.prepare(module_name, ...)` 用字符串精确选择实例，生成的 plan 内部固定名称、Incarnation、Realm 和预期发布戳；`hot.commit(module_name, plan_id, expected_publication)` 只提交该名称下计划原属的实例。prepare 后若同名实例重启，commit 返回 STALE_INSTANCE/STALE_PLAN，不重新按名字把计划提交进新 VM。

多例实例管理与业务组路由严格分开：hot、stop、restart、实例级诊断必须使用 room#编号，裸 room 返回 INSTANCE_TARGET_REQUIRED，哪怕当前只有一个实例。批量管理先显式选择 all/编号列表，冻结名称与世代快照，再逐实例执行并报告结果；新加入实例不自动纳入。定义默认源码位置、路由策略和组 MQ 统计是明确的定义级操作，不复用实例热更入口。

面向多个 module 的发布任务记录每实例 prepared/committed/failed 状态，可中止未提交项；已经成功的实例不因其他实例失败自动回退。

跨 module 一致性首期使用兼容的消息协议逐步发布，或在明确维护窗口暂停相关接纳并排空。暂停和排空本身也不是跨 VM 事务；协调屏障、参与者故障和提交恢复需要后续独立协议。

### 6.5 单个 module 热更新的明确范围

| 操作 | 影响范围 |
| --- | --- |
| `hot.prepare("world", { files = {"world_rules.lua"} }, ...)` | 从配置的源码范围捕获改动，仅更新 world，可只改一个脚本 |
| `hot.prepare("room#17", change_set, ...)` | 仅编号 17 的实例；room#1 的已发布代码、状态和当前来源捕获都不改变 |
| 明确选择多个完整实例名称分别更新 | 每实例独立批次与结果；没有跨 VM 原子保证 |
| `module.set_default_source("room", source_spec)` | 修改定义的默认源码位置/启动配置，不更新现存实例；新实例读取其启动时内容 |
| `module.restart("world", ...)` / auto_restart | 后台准备可信新来源，成功后新建 VM 与世代，保留原参数，不作为热更新 |

一个脚本单元有依赖修复时仍可将多个脚本一起发布，N 可以为 1。无关运行实例不因共享同一源文件路径或源码缓存而自动更新；新建实例读取默认来源的当时内容；既有实例手动/自动重启重新准备可信新来源，复用原启动参数，其它 VM 仍保持各自当前捕获。一个定义对应多个实例时，“更新全部运行实例”必须明确选择并展示范围。

| 性质 | 同实例热更新 | 自动重启 |
| --- | --- | --- |
| 完整字符串名称 | 保持 | 保持 |
| VM / Incarnation | 保持 | 新建 / 递增 |
| 内存对象、Cell、旧等待栈 | 保留并按热更规则继续 | 默认丢弃，靠明确持久化恢复业务数据 |
| 正在处理的请求 | 旧帧继续，新入口可用新版 | 旧请求明确失败，不默认重放 |
| 启动入口 | 不重跑 | 在新 VM 重新执行 |

## 7. 热更新首版需要明确的数据与政策

### 7.1 受管理编译器承担有限职责

WS 前端已提供类型、泛型和当前框架规则检查；Lua 执行内核负责执行通过检查的代码，不负责这些静态分析。当前使用显式 ws check/build 生成 Lua；业务合同和状态权限系统尚未实现。后续从原始 WS 的检查后 AST/中间表示建立 ScriptID、FunctionID、VarID、创建点、捕获/共享关系、依赖描述和映射，再关联执行代码；自动编译可另作便利入口，不能替代已确认的显式构建流程，也不能宣称当前已有完整受管理元数据。

```text
SourceSnapshot（框架内部对象，不是用户生成的发布包）
  snapshot_id / compiler_abi / vm_build_id / required_features
  resolved_source_roots / captured_source_bytes / content_hashes
  directory_declarations（package.wd 字节 / hash / 有效继承范围）
  script_ids / effective_owners / origin_scope_bindings
  module_entry / entry_exports / import_graph / dependency_closure
  generated_identity_map / capture_layouts / initializer_plan
  change_set（changed / added / removed）/ replacement_policy / extension_sections

PerInstancePlan
  module_name / expected_incarnation / realm_id / expected_publication
  affected_definition_ids / target_environment_ids
  expected_reference_generations / creation_watermarks
  decision_items / required_commit_set / optional_migration_set
```

change_set 确定本次请求范围；框架捕获源码和有效目录声明，重用未变更的已发布绑定，并解析新实现实际需要的静态依赖。若已有依赖也要变更，需明确纳入同批；不能因磁盘碰巧有另一份新文件就更新未选中脚本。缺失依赖或捕获期间输入变化时拒绝本次准备。

定义身份映射由加载器自动维护，必要时保存为框架生成的 sidecar，辅助后续修改和重启匹配，不要求业务人工枚举文件或打包。重命名/拆分歧义仍输出 IDENTITY_AMBIGUOUS，允许本次变更提供显式映射。运行时 ClosureID/EnvironmentID/CellID 仍按实例产生。

SourceSnapshot 在准备结束后不可变，commit 只提交所捕获内容；不在短提交内扫描磁盘或执行 package.wd。准备后又修改源码不自动改候选，管理结果显示实际内容 hash，发布后续修改须重新 prepare。旧帧/Lease 只强持真正需要的代码、源码与声明对象，不能仅因持 SnapshotID 就反向强持整批历史源文件。

未来受管理发布的 SourceSnapshot 必须记录完整代码组合，才能支持审计/回退等明确操作，不能只存 files 增量。当前 restart 不默认读取历史 restart_snapshot，而是按可信配置准备新来源；历史发布恢复与进程崩溃后持久恢复尚未实现。

### 7.2 动态 Lua 下的迁移依据

每项决策分别记录结构检查结论、缺失信息和发布政策依据：

- 同一定义、同一实现及兼容依赖/环境可以共享，避免仅因发布号变化复制代码。
- 改函数体时检查身份、捕获来源、Cell 共享关系、依赖覆盖和调用方式；通过后按本次替换政策接受未来调用迁移。
- 参数数量/vararg 变化是报告信号，不是业务类型证明；Lua 允许灵活实参，不能把同参数数目当作充分兼容条件。
- 重命名/移动歧义、需要无法定位的新捕获、共享关系冲突或未知原生边界，返回具体差异，不猜测安全。
- 业务含义由发布者负责；报告使用 `structural_checked / accepted_by_policy / unknown` 等证据字段，不声称自动证明行为等价。

首版默认是保留业务状态的代码替换，不自动执行破坏性状态结构变换。需要变换时先输出 needs_migration，设计此次显式方案；未知项不能借“Lua 动态”静默放行。

待执行旧回调若结构兼容，应主动迁移。不能迁移的独立入口必须明确选择阻止发布、暂停入口或有理由地固定旧段；不能在新段里偷偷调用旧实现，也不能无条件永久 pin 全部旧版本。

### 7.3 初始化与代码定义分开

首版 profile 使用脚本单元 local 函数/匿名函数定义、静态 require、字面量/受限表初始化与 `return { key = local_name }` 形式的静态导出；首次加载初始化业务状态，重发布不重跑整个脚本单元。

持久业务表上的 `function M.f()` 或 `M.f = ...` 是表字段写入。仅更新已有 ManagedFunctionRef 可改变原方法体，不代表新增/删除/改绑方法字段已安装；首版准备阶段拒绝这类顶层赋值，后续支持时以显式表更新计划处理，不能暗改原业务表。

| 变更 | 首版行为 |
| --- | --- |
| 已有脚本单元状态变量改初始化表达式 | 已有值不覆盖，报告 initializer_changed_ignored |
| 函数体变化 | 构造新 CodeImpl，检查环境映射，未来调用按计划迁移 |
| 静态导入变化 | 更新段内依赖描述，不把导入变成永久旧表缓存 |
| 新增状态变量 | 仅允许受限隔离初始化，commit 时连接新 Cell |
| 删除捕获 | 新视图可少持相应 Cell；旧帧仍保留真实需要的 Cell |
| 新增捕获 | 能唯一连接原环境 Cell 时检查映射；否则需要显式方案，不重跑工厂 |
| 需要任意函数调用的顶层初始化 | 首版拒绝或移到发布后的启动/业务动作，不能伪装成可回滚 prepare |

普通脚本单元局部变量默认持久化；静态导入和函数定义另作元数据分类。首版明确将 nil/boolean/number/string 的 `<const>` 字面量初始化记录为 `version_constant`，随选定代码版本绑定；`<const>` 表引用按持久业务对象处理，不能当成深不可变数据。该分类落入身份清单和编译报告，不由加载器按当前值猜测。[Lua const 语义](https://www.lua.org/manual/5.5/manual.html#3.3.7)

如果业务运行时给函数变量赋了另一个值，该变量作为状态 Cell 保留，不能用重发布初始化覆盖它。原受管理函数引用仍可按自身身份迁移；代码定义槽和业务赋值的区别必须由编译元数据和实际世代共同验证。

每个导出有稳定 ExportID 与按版本选择的 ExportSlot：首次链接取得实际值，重发布按导出类别处理，不能直接发布 staging chunk 返回的临时表。已有状态/普通值导出默认保留首次导出值；已有函数导出保留相同 ManagedFunctionRef 并迁移其兼容目标；version_constant 按代码版本选值。

`return { state = s }` 导出的是当时 s 的值。若业务后来把 s Cell 从 T0 改为 T1，既有导出仍保持 T0，函数读取 s 则看到 T1；热更不应重新求值导出表达式把它悄悄改为 T1。新增状态导出可显式从原 VarID/Cell 取得当前值，已有导出的来源/种类变更须列出 EXPORT_REBIND 计划并检查旧段，不能按同名字段自动认定兼容。无业务重赋值时，直接导出 players 与函数捕获 players 都应保持原表身份。

## 8. 定时器与 NIO 扩展

### 8.1 定时器

`module.sleep(delay)` 创建恢复旧栈的 Operation；`timer.every(delay, entry_ref)` 创建独立入口订阅。两者登记不同种类，周期触发不因注册时间永久绑定旧版。

定时器记录 TimerID、generation、所属实例、回调 ReferenceID 和 deadline。取消阻止尚未获得分发权的触发；已进入的处理器按活动任务处理，不能假装取消意味着没有发生。

周期漂移、追赶/合并和实例 MQ 拥塞策略要显式配置；首版可采用不追赶、最多一个未完成触发，避免积压无限补发。

### 8.2 I/O 适配器的共同入口

```text
owner: operation_register(task, kind, deadline, resource_owner)
owner: adapter_start(operation_id, generation, request)
driver: post_complete(post_port, operation_id, generation, native_result)
owner: settle_wait_once(...) -> 恢复旧段或分发独立入口
owner: resource_close(...) -> 等待 native_quiescent -> 回收
```

先登记再启动；立即完成也入队，不 inline resume。原生适配器使用独立存活的 PostPort，不保存可随意访问的 Lua state 指针；跨线程结果为字节、ID 或有明确释放回调的原生对象。

统一 Operation 结果模型，平台驱动可以用 epoll/kqueue readiness 或 IOCP completion；readiness 仍需实际读写，不能等同于完整消息。libuv 可作为原型后端候选，框架语义不直接暴露它的内部句柄。[libuv 设计](https://docs.libuv.org/en/v1.x/design.html)

### 8.3 网络资源与关闭

TCP 连接首期只有一个活动 reader，写入通过有界字节队列保持顺序。处理短读/短写、EAGAIN、EOF、连接错误、最大帧及部分传输后的超时；TLS、DNS、文件和阻塞工作分别适配，不用异步函数名掩盖阻塞。

ConnectionID/ResourceID 带世代，明确归属 module 实例和 I/O owner。热更保留同实例连接；module 重建不默认继承旧 fd，只有显式资源转移协议才能改变所有者。

逻辑等待已超时不等于内核停止使用请求/缓冲。取消先竞争一次逻辑结算，实际内存保留到 native_quiescent；迟到完成只清理，不再次恢复任务。资源关闭与 module 关闭都观察这两个阶段。

### 8.4 跨 VM 共享只读数据

#### 8.4.1 目标与存储位置

增加独立于所有 Lua VM 的 **SharedDataRegistry**。它在框架进程的原生内存中保存命名数据集：一个精确 module 实例负责发布，其他 module 直接通过 C 接口读取，不经过 module.call、Session 或 MQ，也不按 VM 复制整份数据。

```mermaid
flowchart LR
    W[config 发布者 VM] -->|构建并发布新版本| REG[SharedDataRegistry]
    REG --> CUR[当前不可变数据版本]
    A[room#1 VM 的只读句柄] -->|直接查询原生内存| CUR
    B[room#2 VM 的只读句柄] -->|直接查询原生内存| CUR
    C[world VM 的只读句柄] -->|直接查询原生内存| CUR
    REG --> OLD[仍被快照持有的旧数据版本]
```

一实例一 VM 不等于每实例一进程。首版各 VM 在同一框架进程中，因此先使用进程原生堆即可，不需要先做跨进程 mmap/shm 协议。共享树里不能有任何 VM 的 Lua table、TString、闭包、upvalue、coroutine 或裸 lua_State 指针。各 VM 只创建小型 userdata 句柄和按需子视图，具体数据由独立的原生存储持有；userdata 的扩展方式见 [Lua C API](https://www.lua.org/manual/5.5/manual.html#lua_newuserdatauv)。

目录 package.wd 的 public=true 表示**公共代码可以装载**；SharedDataRegistry 表示**数据在 VM 之外共享**。公共 Lua 文件 return 一张 table，仍会得到各 VM 独立的 Lua 对象，不会自动变成共享配置。

#### 8.4.2 名称、发布者与数据格式

数据集使用字符串名称，如 global_config、item_catalog，与 module 路由名称分开。框架启动配置登记数据名、精确发布实例和容量上限；首版数据集面向本进程所有业务 module 公开读取，一个数据集只有一个发布者。建议由 config 这类单例负责发布；多例必须指定 config#17，不能把写资格授给一个会负载分发的裸组名。

发布者身份由框架配置与实际 InstanceName/Incarnation 决定，不能通过 shared.writer 的参数冒充。WriterToken 带 DatasetEpoch、WriterEpoch 和实例世代；普通 SharedHandle 没有写入口。这只是原生资源的最小写资格校验，不建设前述暂缓的通用状态权限或类型系统。

实例初始代码提交后，可在 STARTING 的启动任务中完成首次数据发布，READY 后按普通任务继续更新；停止、失败或授权变更时先使旧 WriterEpoch 失效。publish 在最后切换处重验这些条件，不能让停机前已构建的候选在实例失效后生效。

首版输入为普通 Lua 数据表：键允许字符串、整数；值允许布尔、整数、有限浮点数、字节字符串和嵌套表，nil 表示键不存在。拒绝函数、thread、userdata、带 metatable 的表、循环引用和不支持的键。输入中同一子表多处出现可按树展开，不保留 Lua 表身份；须计入展开后的大小预算。根必须是表。发布过程使用原始读取，不执行 __pairs、__index 或其他业务代码。

格式校验不是业务 schema 证明：字段意义、单位、兼容约定仍由发布者负责。原生数据格式有自己的格式标识，不依赖某一 Lua VM 对象布局。

#### 8.4.3 API 与两种读取语义

```lua
-- 以下在启动后的普通任务中执行，不放在隔离的代码 prepare 中
local shared = require "ws.shared"

-- 只有配置登记的发布者能取得写句柄
local writer = shared.writer("global_config")
local v1 = writer:publish({
    limits = { max_online = 10000, max_rooms = 2000 },
    notice = "welcome",
}, 0) -- 0 表示该数据集尚未首次发布

-- 修改由发布者显式提交，所有新 latest 读取随后可见
local v2 = writer:publish({
    limits = { max_online = 12000, max_rooms = 2400 },
    notice = "welcome",
}, v1)

-- 任意 module：稳定句柄本身不固定某个数据版本
local config = shared.open("global_config")
local limit, version = config:get("limits", "max_online")

-- 多字段须读到同一版本时，显式获取快照
do
    local snapshot <close> = config:snapshot()
    local limits = snapshot:root().limits
    local online = limits.max_online
    local rooms = limits.max_rooms
    -- online 和 rooms 来自同一个 snapshot:version()
    -- limits.max_online = 1 -- SHARED_READ_ONLY
end -- 关闭该快照及其派生视图
```

| 对象/API | 语义 |
| --- | --- |
| shared.open(name) → SharedHandle | 绑定一个数据集身份，常驻保存不会固定旧版本；名称未配置则报错 |
| handle:get(key, ...) → value, DataVersion | 一次调用只 acquire 一次当前根，整条路径在同版查询；缺失返回 nil 和该版号 |
| handle:snapshot() → SharedSnapshot | 固定 acquire 时的版本；可通过 snapshot:get、root、version 读取 |
| SharedView | 固定版本的嵌套只读视图，支持索引、pairs；# 只定义于连续数组，映射不伪装成有确定长度的数组 |
| snapshot:close() / __close | 关闭整个 SharedReadLease；该快照的所有派生视图和迭代器随后报 CLOSED_VIEW，可重复关闭 |
| shared.writer(name) → WriterHandle | 仅授权精确实例可取得，句柄不能经消息传递或转授给其他 VM |
| writer:version() | 查询该数据集当前版本，首次发布前为 0 |
| writer:publish(table, expected_data_version) → DataVersion | 构建候选，再核验写资格和预期版本，一次发布整份；冲突返回 DATA_VERSION_CONFLICT |

get 返回表状子树时，得到固定本次读取版本的 SharedView，视图自行持有租约，不是会随每一步索引刷新版本的“活表”。要重新读最新值，再从 SharedHandle 发起 get/snapshot。SharedSnapshot 的方法与用户字段分开，通过 root() 访问字段，避免配置键与 get/close 等方法名冲突。SharedView 不是普通 table，不能使用 rawset、table.insert 等表写操作，元表也不可由业务替换；所有层级均只读。

“实时可见”指原生读操作的线性化语义：publish 成功返回后才开始 acquire 的 latest 读取，得到该版本或之后版本；与发布重叠的读取可以得到完整旧版或完整新版。无需等消息通知、定时刷新或刷新每 VM 缓存，但不表示让其他 VM 主动执行一段代码。两次独立 get 之间可以发生发布，因此可能读到不同版本；固定快照不会自动刷新。首版只承诺一个数据集内的原子切换，相关配置应放入同一个数据集，不承诺多个数据名联合原子发布。

数据名已登记但尚未发布时，open 可取得句柄，get/snapshot 返回 SHARED_NOT_READY。删除或重建同名数据集必须改变 DatasetEpoch；旧句柄不能静默转到新数据集。首版不提供普通业务动态删除数据集的 API。

#### 8.4.4 发布、同步与内存成本

发布者也不能原地修改已发布内存。首版 publish 从其私有 Lua 表验证并构建一棵新的原生不可变树，成功后替换当前根；候选准备、格式错误、内存不足、世代变化或版本冲突均不改变当前数据。调用返回后再修改原始 Lua 表，不影响已发布树。首版只提供整份发布，路径增量更新和持久化结构共享以后优化，不先承诺 COW 的成本。

一期用每个数据集的一把短 mutex 保护两个动作：读取时“获取当前根并增引用”；提交时“核验资格/版本并切换当前根”。树已不可变，持有引用后的索引、遍历在锁外进行。不能 atomic_load(root) 后再随意 refcount++，两步之间根可能已被发布线程释放。以后若优化为 hazard/epoch 或其他无锁获取，须保持相同安全和可见性语义；当前不能把实现写成完全无锁。

锁内不执行 Lua API、分配 Lua 对象、业务回调、yield、整树销毁或大块复制。先在 owner 的原生持有记录中安全登记 pin，再构造 Lua 包装对象；Lua 分配异常也必须解除尚未交付的 pin，不能因 longjmp 遗漏释放。构建输入时在发布者 owner 中原始读取、不让出或重入，避免构建到一半源表被其他任务修改；大表构建会占用该 worker，须有大小/深度/节点数限制并测量耗时，不能把原始 Lua 指针交给后台线程遍历。

**不按 VM 完整复制，不等于所有操作零分配。** 当前版本的原生树只有一份；旧快照未释放时，多个版本可暂时共存；发布时还会有发布者输入表和候选树。每个 VM 持有小型句柄、按需子视图及实际读取的值。数字、布尔直接转值，返回普通 Lua 字符串会在该 VM 创建或复用内部字符串；大字节串的零拷贝只读 buffer 可后置。[Lua 字符串 C API](https://www.lua.org/manual/5.5/manual.html#lua_pushlstring)

容量统计须覆盖当前版本、准备区、所有尚未实际释放的旧版本（包括读者 pin 和等待回收队列）、索引和包装对象，避免只统计最新根。进入回收队列不等于内存已经释放；预算在实际销毁后才返还。超预算拒绝新发布，不能强制释放仍被读取的旧树。这一方案优先服务配置、字典和规则数据等读多写少场景；高频原地计数器另定义同步 API，不套用可写 Lua table。

#### 8.4.5 快照持有、故障与回收

Registry 对当前根持有一个引用。SharedSnapshot、子视图与迭代器通过原生 SharedReadLease 安全 pin 对应版本；子视图不能只保一个悬空节点指针。未显式 close 时，每个 Lua 包装对象的 __gc 释放自己的租约引用，父快照被 GC 后，仍存活的子视图继续有效。显式 close 或 <close> 会将整条租约置为关闭，连同派生视图一起失效；已返回的普通数字、布尔和 Lua 字符串仍是普通本地值。handle:get 返回的子视图持有自己这次读取的租约。

当某版不再是 current 且所有 pin 已释放，才进入原生回收队列；批量销毁在锁外按预算进行，不执行 Lua 回调。Registry、Lease 与控制块的实际存活期必须覆盖全部读者，实例关闭/异常/分配失败路径由 owner 持有记录保证解除一次；Runtime 关闭先使入口失效，再关闭 VM/释放 pin，最后销毁存储。ID/世代检查不能替代内存所有权。

数据不归发布者 VM 的 GC 管理。发布者崩溃或自动重启时，保留最后成功数据供读者继续使用；未完成候选不生效。旧 WriterToken 失效，新 Incarnation 经框架授权取得新 token。重启后的发布者从当前 DataVersion 继续，不因启动就无条件覆盖仍在服务的数据。框架进程退出后首版不承诺持久恢复，来源配置由启动流程重新加载。

诊断至少提供数据名、DatasetEpoch、当前 DataVersion、发布者状态、当前/准备/历史字节、固定版本的 Realm/Task/视图持有者及持有时长；能区分 Lua 包装对象未 GC、显式快照长期缓存和等待回收。不能把某次内存采样或“请求 GC”误报为原生版本已释放。

#### 8.4.6 与代码热更新的关系及首版范围

共享数据版本 DataVersion 与代码 PublicationID 独立。旧代码调用 SharedHandle:get 也读取当时最新数据；需要处理全程使用旧数据，业务显式保留 SharedSnapshot，包括跨 module.call、sleep 等真实等待。热更新不能把 SharedHandle 永久自动固定到旧数据版本，也不能在旧帧背后改写其已获取快照。

hot.prepare 不能读取线上变化中的共享数据来构造候选闭包/初始化状态，也不能 publish；必要时只能使用显式封存的准备输入，首期不开放该混用入口。代码 hot.commit 不隐式发布数据，writer:publish 不触发代码更新；当前实例重启准备新代码/声明并复用原启动参数，不恢复或覆盖当前全局共享数据；未来历史来源恢复也须单独保持该数据边界。不同 VM 的代码版本可以不同，旧帧也可能长期存活，数据删除字段/改变含义须兼容这些读者及可能由重启恢复的代码；不能宣称仅有内存安全就自动证明业务兼容。

首版纳入：同进程原生内存、单精确发布者、公开只读、整份原子发布、latest/snapshot、嵌套只读视图、短锁安全获取、容量与持有诊断、发布者重启和代码热更共同验收。跨进程共享内存、跨主机、持久恢复、多发布者、增量结构共享、无锁获取、任意对象共享、代码与共享数据联合原子发布均后置。

## 9. 扩展点与稳定边界

| 后续能力 | 复用接口 | 当前保留什么 |
| --- | --- | --- |
| channel / module 实例 MQ | Operation、等待队列、HostRef、预算 | 缓冲值/等待者/选择记录均有真实持有者，不建设泛型系统 |
| 网络/RPC 库 | Driver、Codec、Session、入口登记 | 不能直接 resume 或绕过单次结算 |
| 数据库客户端 | Operation、blocking pool/异步适配 | 库自身长期回调与 Lua 值通过 HostRef 登记 |
| 更丰富的监督政策 | 名称声明、desired 状态、Incarnation、重启预算 | 首版纳入单例 auto_restart；多例监督与依赖恢复另行扩展 |
