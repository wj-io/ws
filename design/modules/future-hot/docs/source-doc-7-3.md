> 来源 `docs/design/lua_runtime_architecture.md`；SHA-256 `52f6b19b294c84e3f9dbbc8a1449945add4e7197431613474789c4db24c5f7c2`；同步 2026-12-04。以下保留仓库原文，设计目标/历史时间/旧待办不代表当前已实现状态。相对链接按原仓库位置解释；当前完整能力通过实现树查询。

消费登记在 STARTING 期间不能领取；claim 提交须重校验 READY、实例/定义/登记世代、协议入口、未暂停与容量。领取绑定必须在 Session 权威处生效后才运行处理器，跨 owner 时需要生效确认而非仅投递绑定事件。未分配消费者的队列错误/定义撤销通过可信框架失败路径结算源 Session，不能要求不存在的消费者签发回复。流量、压力计数和领取额度是框架性能/接纳资料，不改变函数版本安全不变量。

pull 消费泵采用框架固定 trampoline：它等待队列时只持原生领取登记和必要资源，不持某个业务版本的 Segment/Lease；领取新工作后才从受管理入口创建新的 INDEPENDENT Segment。用户业务函数内真实的 `await`，包括用户自己编写的长期 `while pull()` 循环，仍恢复原有帧与 CONTINUATION 段，不能假称等待自动迁移了旧 PC。队列、claim 与请求源世代属于框架 Operation 生命周期，不渗入受管理函数表示或 VM 指令。

同 Realm 内的通用 channel 可以以后作为库，用队列、等待登记和唤醒实现；它与本轮框架组 MQ 分开。跨 Realm 业务消息使用自研框架协议，共享只读数据直接查询原生 Registry。close/select 等通用 channel 语义另设提案，不影响当前 module 调用与 pull 分配闭环。

等待者、队列缓冲值、claim、回调和关闭原因必须能被任务/引用诊断识别。框架路由策略、组 MQ、channel 或 module 实例 MQ 都不承担代码版本一致性的核心职责；每次实际业务入口仍遵守 Segment/FrameBinding 规则。

### 10.5 非重入、调度公平与预算

先登记 Operation 和等待协议，再启动宿主异步操作。即使宿主立即完成，也只能通过完成投递入口登记，不能 inline resume Lua；owner 在当前调用返回/挂起后的调度边界消费结果。`step` 禁止递归进入。

每轮对控制命令、完成/deadline、ready 业务任务以及迁移/诊断分别设置配额，避免管理洪水饿死业务，也避免持续业务饿死发布和关闭。事件队列同时限制数量和字节数，满时返回明确的拒绝/重试结果。

普通业务接纳不能耗尽必要完成/关闭事件的容量。启动原生操作时应预留其完成资源，或建立保证最终可投递的重试协议；不能丢失已接受操作的完成后仍让任务永久等待。

`step(budget)` 首期是协作式预算：任务返回、await、受支持检查点才提供调度机会。一次长期不 yield 的 Lua 或 C 调用可能超出预算，不能承诺硬抢占；指令时间片和强制中断另行验证。

## 11. 发布事务

### 11.1 源码变更、SourceSnapshot 与计划

未来 `hot.prepare(module_name, change_set, expected_publication)` 用 change_set 列出这次一起发布的源码；它尚未实现，不替代当前显式 `ws check/build`。准备阶段应捕获并检查完整候选，允许复用匹配的构建缓存，不强制制作归档。文件监听最多触发请求，不能自行判断一个业务批次已经完整保存。

运行时内部捕获并生成以下记录，内容哈希/格式版本用于复现和兼容验证，**不等于恢复一个用户必需的打包步骤**：

```text
SourceSnapshot
  snapshot_id / capture_generation / expected_publication
  effective_scripts: 基线未变项 + 明确替换/新增/删除 + 新导入闭包
  sources: WS 或 Lua 兼容来源 + realpath + 原始字节 + 内容哈希 + OriginScope
  language_profile / default_initialization / compiler_build_id / teal_commit / sdk_digest
  scope_dependencies: 有效 package.wd 字节/哈希及祖先解析记录
  import_closure: require位置 -> 规范路径及选定源码/声明版本
  generated_identity_sidecar / capture_layouts / dependency_metadata
  source_binding_maps: 原始定义/变量 -> IR/后端绑定及代码位置（规划）
  compiler_abi / vm_build_id / required_features
  full_restart_description: 完整有效源码/声明组合与启动配置
```

上表是完整目标记录。当前构建清单与行位置提示尚不具备稳定身份、完整源码映射或 WS IR；生成 Lua 是执行产物，不取代原始 WS 源码身份。旧帧诊断和 restart_snapshot 必须关联其实际版本的源码、声明与编译契约。

首次加载从 default_source/source_dir 和配置入口捕获必要导入闭包；增量 prepare 以当前已发布内容为基线。未列出的已有依赖使用基线捕获版本，即使磁盘已被编辑也不自动一并发布；新增且不在基线中的必要依赖随闭包捕获，并在实际变更报告列出。声明修改影响多个文件的归属/可见性时须分析受影响域，不能只替换某个文件而漏掉新的边界；首期有效归属变化按 §7.6 拒绝普通热更，不能确定完整范围也拒绝准备。

捕获时记录真实路径、源码和有效 package.wd 链；还需检查较近祖先原先“无声明”的位置是否新增声明。读取/复核发现本次捕获的文件、链接目标或声明发生变化即返回 `SOURCE_CHANGED`，本次候选不发布；不能只比较文件名、mtime 或相信读到的一半内容。复核只针对本次实际读取的输入；复用基线的未变更源码/声明保持原捕获版本，不为复核又从磁盘更新它们。编译和计划只使用封存后的字节，不一边编译一边重新打开依赖文件。

复核只能检测捕获期间的可观察变化，不能把多文件哈希相同或两遍读取稳定写成“证明它们属于同一业务提交”。调用者应先完成相关文件保存，再用一次 change_set 请求该批次；保存到一半时内容恰好稳定仍可能是业务上不完整的选择，语法/依赖检查无法替代这项边界。

prepare 完成后磁盘再编辑不改变本次 SourceSnapshot，也不偷偷更新已准备计划；发布这些新编辑需要新 prepare。commit 不读磁盘，不因目录最新内容与捕获版本不同就混用。旧 FrameBinding、ScriptRef 与 DependencyLease 永远解析其选定目录和已捕获源码/声明；源码被覆盖、删除或归属声明改变均不要求旧段回读磁盘。首期未捕获的任意动态 require 继续拒绝，不在旧栈中临时找最新文件。

PreparedBatch 保存候选目录、隔离对象、预分配绑定、迁移计划、目标对象世代与预计内存。兼容决策分为：

```text
shared / migratable / wait_for_frame / needs_migration / unknown / rejected
```

PreparedBatch 与计划的生命周期分开记录：prepare 返回 PreparedID；plan 产生带 PlanGeneration 的不可变报告和预分配提交集；commit 消费该计划并核对其所属 SourceSnapshot、PreparedID 与 module 实例。成功后标记 COMMITTED，重复提交不重复发布；abort 对未提交准备项释放一次，已提交项不能通过 abort 撤销。

发布只接受精确 module_name；PreparedBatch/Plan 私下绑定 prepare 时的 InstanceID、Incarnation、RealmID 与期望 PublicationID。commit 在 owner 安全点核对名称和这组内部归属；同名重建、编号复用或计划跨实例使用均拒绝，不能只比较名称和发布计数。PreparedID/PlanID 是管理操作标识，不是业务 module 地址。

当前实例的 restart_snapshot 必须能重建全部有效源码、公共依赖、目录声明与启动配置，因此在实例当前恢复责任内强持这些字节/描述；只热更一个文件也不能只留下该增量。它不强持全部历史 Lua 实现。旧帧/Lease 按真实需要持单个源码/声明对象和执行实现，不能仅因保存 SnapshotID 就反向 pin 整批历史源码；历史报告只保留摘要，必要字节可由有界内容缓存去重。

### 11.2 Prepare 的隔离要求

prepare 可以在编译 worker 验证源码，但不能把另一个 state 中构造的普通闭包/表直接搬成目标 Realm 的既有业务对象。

目标 Realm 中的 staging 对象图与线上图分开：旧 Cell 只作为待连接身份描述，不能交给任意准备代码写入；新对象只能引用已允许的常量或能力。首次状态初始化和候选纯计算可以执行，既有状态不通过“重新跑脚本单元”覆盖。

首期采用受限制的脚本单元初始化形式，并禁止准备代码调用真实 I/O、创建线上定时器、发布消息或接触可变线上表。`_ENV` 换表、浅拷贝和 `pcall` 都不能单独构成副作用隔离。

staging 禁止创建需要执行业务 `__gc/__close` 的对象与资源；abort 只释放隔离图和内核资源，不执行未发布代码的业务终结器。GC 标记/清扫可以推进，但可重入的线上 Lua finalizer 在正常调度边界执行，不进入准备/提交临界段。分段准备期间线上任务或 finalizer 若改变相关前提，最终校验必须发现并重新计划。

迁移计划若读取了会变化的状态，必须记录可验证的读集/版本，或者推迟到暂停相关写入后的单独事务。对无法跟踪的任意表修改，首期不自动承诺事务迁移。

### 11.3 Commit 的线性化点

```mermaid
stateDiagram-v2
    [*] --> PREPARING
    PREPARING --> READY: 代码、环境、计划准备成功
    PREPARING --> ABORTED: 任一准备失败
    READY --> VALIDATING: owner 安全点
    VALIDATING --> ABORTED: 基线、世代或前提变化
    VALIDATING --> COMMITTING: 资源与绑定已就绪
    COMMITTING --> PUBLISHED: 发布新目录与必要绑定
    PUBLISHED --> RETIRING: 被后续发布替代
    RETIRING --> RELEASED: 无必要所有者且实际回收
```

`RELEASED` 表示相应退休代码实际释放；一个批次中仍由当前版共享的 CodeImpl 不应被要求销毁，也不重复计入独占保留。

提交前在 owner 上完成最终校验。短提交期间暂停普通任务进入，禁止 yield、任意 Lua 回调、metamethod、finalizer 和可重入宿主调用；所有必要对象、日志容量和绑定已预分配。

**线性化点是一次发布目录/提交戳的切换。** 必须与本次要求共同生效的函数、脚本单元与环境绑定修改处于同一不可观察临界段。若需要多次内存写入，内核应保证无业务观察者进入，并在更新过程中维护正确 GC 屏障。

提交成功前不执行可能任意失败的用户迁移函数。准备中的错误、资源不足、校验失败均保持原线上发布；短提交本身设计为已验证、无用户代码、无可恢复失败的原语。

### 11.4 Prepare 后对象变化怎么办

候选计划不是永久有效的。新建闭包、回调重绑、资源取消、环境变化、另一发布生效，都可能使计划过期。这些是运行对象前提变化；prepare 已完成后发生的磁盘编辑不改变捕获版本，不能在重计划时悄悄替换该 SourceSnapshot 的字节。

内核维护发布戳、引用/环境世代和相关创建序号。最终校验检查计划覆盖的对象及依赖集合；变化后返回 `STALE_PLAN`，重新计划，不能漏迁移后来新增的受影响引用。

大扫描分段进行时，使用变更记录/重校验保证一致性。首期允许为受影响域设置有界的接纳暂停以完成最后一轮准备；不能无限暂停，也不能以“单线程”替代跨多个调度轮次的快照验证。

### 11.5 必须共同提交与可以延后迁移

- 脚本单元批次、当前入口以及新代码运行所必需的环境绑定，必须一起生效。
- 兼容待执行回调可以作为批次计划一起迁移，或在触发前重新验证并迁移。
- 不兼容旧回调不能在新段中静默执行旧实现；依政策暂停该入口、显式固定旧段，或要求迁移。
- 旧活动帧自然继续，不把等待它退出当成所有新代码无法发布的唯一理由；若状态变化与它冲突，则需要相应发布前置条件。

### 11.6 回退

回退是一项新的发布操作，同样校验当前状态是否兼容旧代码。保留的源码/声明快照可以重新编译，但已经丢失的环境、旧数据含义和外部副作用不能凭发布记录重建；不能把重读当前目录冒充回退到旧版本。

若需要快速回退 pin，明确记录其强持有范围、成本和期限。默认历史列表只保留元数据，不默认保留每一代完整对象图。

## 12. 兼容迁移与维护

### 12.1 迁移检查输入

迁移器检查 FunctionID 与身份映射、Lua 调用方式差异、已排队 payload/结果路径的已知信息、EnvironmentID、捕获槽与 CellID、共享关系、依赖域、当前是否进入执行、是否会恢复旧栈，以及实际原生引用归属。不依赖尚未建设的类型、泛型、业务合同或状态权限检查器。

捕获布局和结构检查只能提供部分证据。发布政策可以接受显式业务兼容声明，但必须区分“结构验证通过”和“业务含义由声明接受”。

首版提供本次变更级 `structural_replace` 政策：结构前提全部成立时，接受本次函数实现变化，保留真实状态并迁移未来调用。它不要求每个函数写业务合同，也不声称证明行为等价。参数数目/vararg 变化单独列差异；Lua 允许缺参/多参，不能仅凭 arity 放行或拒绝业务兼容。

捕获来源不明、共享关系冲突、未知原生根或域外动态依赖不能被政策覆盖。新增必要捕获无法取得原 Cell 时仍须 needs_migration/rejected。每项报告分别给出 `structural_evidence`、`policy_acceptance` 和 `missing_information`。

| 具体变化 | 首版确定行为 |
| --- | --- |
| 代码、环境及依赖组合均不变 | shared；复用同一实现 |
| 函数体变，身份/真实捕获/依赖可兼容连接 | structural_replace 接受后迁移未来调用；旧帧不变 |
| 代码未变但依赖变 | 重建未来依赖绑定；不能仅按代码 hash 判全绑定共享 |
| 捕获槽重排或删除 | 以 VarID/CellID 建新视图；原帧槽与存储不改 |
| 捕获新增且有唯一实际 Cell 来源 | 校验来源、世代与共享关系后构造视图 |
| 新捕获需要已消失的旧局部值 | needs_migration，拒绝伪造值或重新执行工厂 |
| 已有状态含义/结构改变 | 不自动证明；明确维护/适配或推迟，旧帧也必须可继续访问 |
| 身份歧义、未知原生引用或无法界定动态域 | 给具体缺失信息；不能静默 fallback 当前代码或无限 pin 全历史 |

### 12.2 决策与动作

| 结果 | 动作 |
| --- | --- |
| shared | 复用相同代码与兼容环境，不因 BatchID 不同复制 |
| migratable | 为未来调用换目标/环境视图；保留已进入帧 |
| wait_for_frame | 等待真实旧帧或其必要依赖结束 |
| needs_migration | 需要显式环境/状态映射，或先调整入口政策 |
| unknown | 报缺失信息与覆盖边界；必要时阻止必须迁移项生效 |
| rejected | 明确身份/结构/版本或运行前提冲突，拒绝本次指定操作 |

稳定引用会减少逐个改写业务表的需要，但并不免除环境和上下文检查。遇到未受管理的原始闭包时，不能靠全堆盲替换宣称迁移成功。

### 12.3 回调入场与迁移时序

注册项记录 REGISTERED/QUEUED/ENTERED/DONE/CANCELLED、ReferenceID/Generation、用途、函数/环境、预绑定参数和结果/清理路径。QUEUED 不代表没有环境；有旧参数或旧结果消费者时，已知差异仍进入迁移报告。

“选择绑定并创建第一帧”是相对 commit 不可交错的入场动作：此前提交则按新兼容入口进入；已创建帧则当前次继续旧实现。周期订阅的未来触发与当前活动帧分开，不能迁移未来目标时顺带改已进入帧。

通知回调若只是使 Operation 完成，其自身迁移不改变被恢复 coroutine 的 FrameBinding/段。首版不兼容独立入口必须在计划中选定拒绝发布、暂停入口或有理由的固定旧段，不能默认在新段执行旧实现。

### 12.4 维护入口

维护代码可检查订阅、等待、缓存和 pin，并申请迁移、注销或取消。每项动作以所属 module/Realm、ReferenceID/TaskID、期望世代和前置条件调用内核；这里不引入业务状态权限语言。

维护入口自身不借用旧业务段的版本 Lease；如果运行 Lua 维护脚本，它的代码生命周期另有可解释归属。module 陷入不返回的原生调用时，维护同样无法保证即时进入 VM。

## 13. 引用诊断与回收

### 13.1 两层观测

- **持续轻量登记：** 任务、等待、入口、定时器、订阅、HostRef、pin 的创建/释放、来源和世代。
- **按需 VM 图：** 表键值、metatable、闭包、Proto、upvalue、协程栈、userdata 全部 Lua uservalue、registry 与运行时新增对象边。

图查询返回快照戳、扫描范围、预算、是否完整、根到目标路径和兼容决策。分段扫描必须验证一致性；弱表/ephemeron、终结器和对象复活遵守 GC 语义，不按普通强边统计。[Lua GC 机制](https://www.lua.org/manual/5.5/manual.html#2.5)

所有宿主长期持有的 Lua 值走 HostRef API。registry 中可见的未知引用仍可报告路径，但其业务归属可能未知；隐藏在未登记原生组件中的语义不能凭空推断。

### 13.2 实际回收

```text
迁移兼容引用
  -> 旧帧/固定段结束，释放相应 Lease
  -> 清理准备对象、回退 pin、历史强索引与调用缓存
  -> Lua GC 判定对象不可达
  -> 无分配的回收观测记录实际销毁的对象 ID
  -> 诊断显示独占旧代码已释放、共享对象仍由当前版使用
```

运行时新增对象必须纳入 GC 标记/屏障。不得采用“成功编译一次就永不释放”的全局代码仓库；首期所有代码对象都属于单 Realm 可追踪对象图，不做跨 state 共享 Proto。

回收 hook 不执行 Lua、不重新持有被释放对象；记录进入预分配或有界的原生环形缓冲，空间不足则标记观测丢失，不能伪造完整结论。

### 13.3 预算与指标

分别统计当前代码、退休独占代码、跨版本共享代码、业务状态、准备区、任务/等待、原生引用和诊断元数据。观察稳态调用开销、提交暂停、迁移/扫描成本与 GC 延迟。

代码对象释放、Lua 堆用量下降和进程 RSS 下降是不同指标。预算不足时拒绝或延后新发布、限制入口或要求释放 pin，不释放仍需执行的代码。

共享数据另外统计 candidate/current/retired 原生树字节、各 DataVersion 的 pin，以及 owner/Task/lease 的持有路径；不能只看单 VM 的 Lua 堆。预算覆盖构建峰值和所有尚未实际释放的退休版本，包括无 pin 但等待预算回收的队列；只有实际销毁后才返还容量，超额拒绝新 publish。记录最后 native pin 释放与原生树实际销毁，区别于包装对象被 Lua GC 回收或进程 RSS 变化；诊断不为观察而强持历史树。

## 14. 对外接口草案

接口以可验证行为为主，名称后续可以调整：

```text
Host ABI
  runtime_create(config) / runtime_destroy(handle)
  module_create(definition_name, config, optional_instance_no) -> module_name
  module_info(module_name) / module_request_stop(module_name, policy)
  module_load_initial(module_name, source_dir) / runtime_request_shutdown(policy)
  module_register_native_adapter(module_name, ...) / module_register_entry(module_name, ...)
  post_port_acquire(module_name) / post_port_release(port)
  module_post(module_name, event) / post_port_complete(port, operation, result)
  runtime_step(budget)
  hostref_acquire(module_name, value, owner) / hostref_release(id, generation)

发布
  hot.prepare(module_name, change_set, expected_publication)
  hot.plan(module_name, prepared_id)
  hot.commit(module_name, plan_id, expected_publication)
  hot.abort(module_name, prepared_id)

共享只读数据（各 VM 的 Lua API）
  shared.open(name) -> SharedHandle
  handle:get(path...) -> value, DataVersion
  handle:snapshot() -> SharedSnapshot
  snapshot:version() -> DataVersion
  snapshot:get(path...) -> value
  snapshot:root() -> SharedView
  snapshot:close()                  -- 亦支持 Lua <close>，关闭整条读取 lease
  shared.writer(name) -> WriterHandle
  writer:version() -> DataVersion    -- 首次发布前为 0
  writer:publish(plain_table, expected_data_version) -> DataVersion

诊断与维护
  hot.versions(module_name) / hot.explain(module_name, target)
  hot.references(module_name, target, budget) / hot.task_stack(module_name, task_id)
  hot.migrate(module_name, reference_id, target, expected_generation)
  hot.request_cancel(module_name, task_id, expected_generation)
  hot.release_pin(module_name, pin_id, expected_generation)
  hot.collect(module_name) / hot.reclamation_status(module_name, target)
```

ABI 契约：创建、加载、step、查询、提交、最终销毁和 HostRef 实际增减均由 owner 执行；跨线程只使用已取得的 PostPort 投递入口、完成、控制或关闭请求。HostRef 的跨线程释放应转成 owner 请求。

共享数据 Lua API 和包装对象也只由所属 VM 的 owner 操作；不同 owner 可通过 Registry 的短锁并发取得原生 pin，不允许跨线程操作另一 VM 的 userdata。SharedHandle 按数据名及 DatasetEpoch 绑定，DataVersion 与代码 PublicationID 独立；WriterToken 由内核核对启动登记的精确实例、Incarnation/WriterEpoch，不接受业务自行填写这些身份。SharedView 不是普通 Lua table，不能经原生适配器取得可写指针或借调试接口绕过只读检查。

创建时以 `definition_name` 选择定义，多例编号可由框架自动分配或通过 `optional_instance_no` 显式指定；返回精确字符串 `module_name`，例如 `room#17`。上述 Host ABI、发布、诊断和维护接口的 `module_name` 均为精确目标；多例裸组名必须拒绝，即使只有一个实例。显式 target-list 由外层展开为精确目标、固定私有世代并逐项报告结果，不隐式做负载选择，也不提供跨 VM 原子承诺。

框架普通业务 `module.send/call(business_target, ...)` 可以使用裸组名，经 push 或 pull 分配后才进入精确目标投递。`module_post` 是上述底层精确投递入口，不再次执行负载选择；原生完成通过既有 PostPort/Operation 投递，不能借组名选择消费者。default_source/路由配置等定义操作接受 DefinitionName，不复用热更 API。PostPort 是原生适配器的投递端点，不是可供业务查找 module 的地址。底层 VM 适配仍可使用私有 Realm 句柄，但不作为另一套公开导航入口。

change_set 是源码文件的本次变更请求；目标 SourceSnapshot、编译元数据和身份 sidecar 由工具链/运行时生成，不要求手写身份文件或制作归档，也不禁止显式检查/构建。prepared_id、plan_id、ReferenceID 等内含/关联所属私有 InstanceID/Incarnation/RealmID，不允许拿一个实例的计划提交另一个实例。函数/依赖解析不以 OS 线程 TLS 或进程全局 current_publication 替代 Realm/Segment 上下文；所有 target 参数表示当前名称下的代码/引用等诊断目标，不接受内部实例 ID 代替 module_name。

`post` 返回 ACCEPTED 只表示已接管事件，不表示业务已执行。统一采用“成功接管 payload，拒绝时仍归调用方”的规则，完成、重复/迟到事件、关闭与满队列路径都遵守相同释放合同。输出返回字节或稳定 ID，不泄露可在任意线程访问的 Lua 指针。

操作结果应包含：module_name、实际发布戳、代码/引用等目标身份与世代、覆盖范围、兼容依据、错误码、可重试性及允许的下一步动作。Incarnation/RealmID 等路由生命周期细节由内核保存和核对，不要求业务据此重新导航。`hot.collect(module_name)` 只请求 GC，不直接返回“所有旧代码已回收”。

建议错误码：`COMPILE_ERROR`、`IDENTITY_AMBIGUOUS`、`PREPARE_EFFECT_FORBIDDEN`、`INCOMPATIBLE_ENVIRONMENT`、`STATE_MIGRATION_REQUIRED`、`VERSION_CONFLICT`、`STALE_PLAN`、`MODULE_RESTARTED`、`INVALID_MODULE_NAME`、`INVALID_INSTANCE_NUMBER`、`INSTANCE_ID_CONFLICT`、`INSTANCE_ID_EXHAUSTED`、`INSTANCE_TARGET_REQUIRED`、`NO_AVAILABLE_INSTANCE`、`BACKPRESSURE`、`BUDGET_EXCEEDED`、`UNMANAGED_REFERENCE`、`SAFEPOINT_UNAVAILABLE`、`SOURCE_CHANGED`、`SOURCE_MISSING`、`PACKAGE_DECLARATION_ERROR`、`PACKAGE_DECLARATION_MISSING`、`IMPORT_NOT_ALLOWED`。PREPARE_EFFECT_FORBIDDEN 只是准备期禁止副作用错误，不表示实现了语言 effect 系统。

共享数据错误须区分不存在/失效的数据集、无发布权/过期 WriterToken、期望 DataVersion 冲突、不合法纯数据、预算拒绝和 `CLOSED_VIEW`。这些失败不改变已发布 root；数据集删除重建不能被当成一次普通版本冲突后静默重试到新 DatasetEpoch。

## 15. VM 修改边界与工程组织

### 15.1 必要扩展范围

| 部位 | 目标新增内容 | 主要风险 |
| --- | --- | --- |
| 编译器/链接器 | 稳定定义、捕获/依赖描述、脚本单元链接与来源映射 | 身份歧义与未覆盖动态行为 |
| 函数对象/脚本单元引用 | 受管理引用与不可变实现分离 | 类型、相等性、table key 与 C API 行为 |
| 调用与 CallInfo | 选定 FrameBinding、段上下文、正确的返回/异常恢复 | 尾调用、递归、pcall、yield/C continuation |
| 闭包/upvalue | 环境视图、真实 Cell 共享与打开 upvalue 生命周期 | 状态串接、旧栈被间接改写 |
| GC | 新对象边、条件持有索引、对象 ID 和回收观测 | 漏标、错误强引用与屏障遗漏 |
| debug | 实际执行版本、默认目标、受控写操作 | 行号/栈与函数身份失真 |

这些是设计方向，不能解释成只改一个函数指针即可完成。Lua 的对象、调用和 GC 结构分别可参考官方 [lobject.h](https://www.lua.org/source/5.5/lobject.h.html)、[lstate.h](https://www.lua.org/source/5.5/lstate.h.html)、[ldo.c](https://www.lua.org/source/5.5/ldo.c.html)、[lgc.c](https://www.lua.org/source/5.5/lgc.c.html)。

### 15.2 建议目录

```text
vendor/lua/<release>/    干净官方源码；锁文件位于其外层
vendor/lua-tests/        对应官方测试与来源记录
patches/lua/             上游回移、自有扩展与有序 series
src/vm/lua_port/         对上游内部布局的集中适配
src/process/             启动、worker 与主循环
src/module/             module 实例、registry、实例 MQ 与生命周期
src/message/             envelope、codec、session
src/shared/              进程原生不可变数据、Registry、发布世代与读取 lease
src/hot/                 Realm、身份、绑定、提交与引用
src/scheduler/           Task、Segment、Operation、事件循环
src/host/                PostPort、HostRef 与原生适配
src/io/                  NIO driver、连接、缓冲和 blocking pool
src/diagnostics/         引用图、预算、回收观测
src/loader/              目录声明、realpath、受控 require 与不可变源码快照
compiler/                运行时编译、自动身份 sidecar 与依赖元数据；离线工具可选
lualib/ws/          加载、发布政策、迁移、维护与 shared 受控入口
tools/                   独立启动器与管理 CLI
tests/scenarios/         语义和失败注入场景
bench/                   调用、发布、扫描与多代内存成本
docs/                    后续 ADR 与接口说明
```

这是完整目标的目录组织；首轮已经落地的源码、工具、示例与测试见 [README](../../README.md)，尚未创建的 VM 扩展/NIO 等目录不以占位实现冒充完成。

## 16. 实施顺序与退出条件

| 阶段 | 交付 | 进入下一阶段前必须通过 |
| --- | --- | --- |
| M0：可执行语义样例 | 目录 package.wd、源码 change_set、a/b/c/d 与两个 module call/response；允许包装模型 | 无业务打包步骤；归属/公开边界、缓存引用、新旧段和状态可断言；模型不冒充原生 VM 或跨 module 原子性 |
| M1：最小 module 执行内核 | 固定官方基线、单 worker 多 Realm、编号目录、instance_mq/session/timer、HostRef、push/pull 与 SharedDataRegistry | 自动/指定编号、两个独立 VM 实际通信及直接读取同一原生数据；精确控制/组分配分开；push 接纳/pull claim 固定世代；完成/取消/超时/关闭正确 |
| M2：受管理函数与状态 | 在 SourceSnapshot 上运行时编译、自动身份 sidecar、原生绑定、脚本单元链接、Cell/环境 | 普通缓存、递归、闭包工厂、共享 upvalue 不破坏身份；错误归属在缓存命中前拒绝 |
| M3：批次发布与迁移 | 源码/声明稳定捕获、staging、计划、世代校验、短提交与完整 restart_snapshot | SOURCE_CHANGED 不发布；commit 不回读磁盘；任一准备失败不生效，过期计划拒绝，兼容回调迁移 |
| M4：诊断与回收闭环 | 根路径、兼容差异、维护操作、代码及共享数据实际回收 | V3 可修复 V1 保留原因；共享树 pin/close/GC 路径可解释；多代历史/诊断不制造泄漏 |
| M5：扩大 module 能力与优化 | 真实 TCP/NIO、更多语法/必要库、固定 owner 多 worker 与成本测量 | module 资源/背压/关闭、共享数据并发 acquire/publish 和热更共同通过；支持限制明确，优化不破坏 I1–I11 |

M0 是实验用模型，不因包装器能运行就承诺函数/debug/C API 完整兼容。M2 要保留 M0 场景作为行为依据。

关键验收矩阵：

| 场景 | 验收重点 |
| --- | --- |
| b/c 一次源码 change_set，任一编译、链接或准备失败 | 无需用户先打包；当前目录、旧 Cell、消息与外部系统均未受准备影响 |
| 目录声明继承、public覆盖、realpath别名与缓存命中 | 最近声明完整覆盖；无声明/其他module私有脚本拒绝；不能借公共代码或缓存绕归属 |
| 保存中源码/声明变化、prepare后再次编辑、源码删除 | 捕获竞态报SOURCE_CHANGED；已封存候选和旧Lease不变；commit不读最新磁盘 |
| 只更新room#17后编辑目录，再分别auto_restart | 两实例各用最后提交完整restart_snapshot，不把后续编辑或另一实例发布带入 |
| a 缓存 b 与 b.handle 后发布 | 新段跟随兼容新版，旧段仍有一致解析 |
| b_v1 先挂起，发布后才调用 c | c_v1 在此前没有活动帧也不能提前回收 |
| 回调代码不变但依赖 c 改变 | 检查环境与依赖，可迁移时转向新组合 |
| 相同代码的两个工厂实例 | 不合并捕获状态；兼容迁移后各自状态正确 |
| 共享可变 upvalue、打开 upvalue | 存储身份与共享关系保持，旧帧不被换捕获数组 |
| 脚本单元直接导出状态表、函数变量运行时重赋值 | 导出与捕获仍指原表；不覆盖业务当前函数值 |
| 两个 module RPC、同实例内 b/c 更新 | 新消息用新组合，旧响应恢复旧段；module_name、实例世代与 Realm 不变 |
| 自动/指定编号、精确目标与裸组业务目标 | 编号原子保留；策略只分配普通业务；hot/停止/重启/诊断拒绝裸多例名；精确目标不 fallback |
| push 接纳与 pull claim 的并发边界 | 接管后固定目标和世代；未 claim 队列取消释放一次；已 claim RPC 不自动重投 |
| module 重建、迟到响应、多 module 部分发布成功 | 新实例不被旧响应命中；不把重启或逐实例提交算作保状态/全局原子更新 |
| 两个独立 VM 直接读取、反复发布共享配置 | 读者不全量复制；每次 get 返回同一次 acquire 的值和版本；snapshot 多字段固定同版；无 MQ/轮询 |
| 共享发布冲突、发布者重建、同名数据集删除重建 | 校验期望版本及发布权世代；故障保留最后数据；旧令牌/旧句柄不命中新世代；restart_snapshot 不回滚数据 |
| 子视图/迭代器独立存活、显式 close、Lua 分配失败 | GC 仅释放自身引用；close 使整 lease 派生对象 CLOSED_VIEW；返回标量仍可用；原生 pin 不泄漏 |
| 并发 root 取得/切换、长期 pin 与共享内存超预算 | acquire 与加引用同锁，最后 pin 后才销毁；预算覆盖候选/所有未销毁退休树，回收排队不提前返还容量；只拒绝新 publish，不释放活树 |
| 旧 Segment 读取最新数据、prepare/commit 尝试 shared 操作 | latest 不随代码段冻结；prepare 禁止 live 读/发布，commit 不发数据；旧新代码的数据布局兼容由发布者负责 |
| pull trampoline、长期业务循环与真实旧 await | 消费泵空等不持业务旧段；新 claim 起新段；真实旧帧与旧 await 继续原段 |
| 回调创建或状态在 prepare 后变化 | 检测过期前提，不漏迁移新增引用 |
| 尾调用、异常、pcall、yield、C continuation | 进入/退出/错误路径均恢复正确段与绑定 |
| 函数相等、table key、ScriptRef 遍历 | 满足已声明模式，不把包装器差异隐藏 |
| 弱引用、ephemeron、终结器复活、userdata 多 uservalue | 引用图与 GC 语义一致，覆盖完整性可见 |
| V3 释放订阅/缓存/pin | V1 独占代码实际释放，共享状态和当前共享代码仍有效 |
| 连续发布、诊断、abort、失败重试 | 准备对象、历史索引与调用缓存无无限保留 |
| 长计算/阻塞 C 调用与预算耗尽 | 真实报告安全点不可达或拒绝发布，不伪造已提交 |

## 17. 尚需通过原型确定的决策

架构已经确定对象与职责边界，以下实现问题仍需实验，不宣称已经解决：

1. 受管理函数/ScriptRef 的具体 VM 表示，以及保留 Lua/C API 行为所需补丁大小。
2. 身份匹配的可靠覆盖范围、匿名函数/代码移动时的歧义处理体验。
3. 稀疏依赖与历史环境的条件保留数据结构，特别是动态高阶调用的保留范围。
4. 单次提交允许的对象数、暂停预算，以及大量闭包迁移的分阶段策略。
5. GC 图快照、回收事件与弱引用/终结器的实现接口和测量成本。

这些问题由 M0–M4 的退出条件驱动。第一步实现最小 module 场景及热更语义模型，再落实 VM 数据结构；网络/数据库生态和分布式发布分阶段推进。总体 module 目标与 F0–F5 对应见[框架实施顺序](lua_module_framework_design.md#11-实施顺序与验收)。

## 18. 后续扩展的内核边界

内核当前要求目录声明与不可变源码快照、可扩展诊断原因、稳定身份、owner/entry/wait/complete/HostRef 接口，以及受控共享只读数据入口，不先实现通用插件市场、类型系统或新语言。

- module、timer、socket、数据库与后续 channel 用统一入口/等待模型，不能自行 lua_resume 或长期藏原始 Lua 引用。
- 内部快照/元数据扩展区区分必需特性与可忽略提示；无需用户生成发布包；未知必需特性拒绝，布局/调用/GC 变化仍更新 ABI。
- 扩展预检在 prepare/plan 运行，不能在 commit 注入任意 Lua 回调；它新增的绑定前提必须进入世代校验。
- 原生适配器停止要注销入口、结算等待、释放 HostRef 并等待原生静止；业务代码热更不等于原生库在线替换。
- 共享数据扩展只通过原生 Registry 和已登记 NativeRef/lease 持有纯数据；不能共享 VM 内部指针、绕过只读视图或偷偷与代码 commit 合并发布。
- 多 worker 只改变 Realm 所属 owner 和消息路径；跨 Realm 发布需新协调协议，不扩张单 Realm commit 的含义。
- 未来静态分析器可以提供附加证据，当前热更正确性不能依赖尚不存在的类型、合同或状态权限系统。
