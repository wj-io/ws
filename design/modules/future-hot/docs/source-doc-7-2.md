> 来源 `docs/design/lua_runtime_architecture.md`；SHA-256 `52f6b19b294c84e3f9dbbc8a1449945add4e7197431613474789c4db24c5f7c2`；同步 2026-12-04。以下保留仓库原文，设计目标/历史时间/旧待办不代表当前已实现状态。相对链接按原仓库位置解释；当前完整能力通过实现树查询。

精确路由或 push 组路由在实例接纳请求时得到私有 `RouteSnapshot = { instance_name, incarnation }`，再关联目标 Realm。pull 组 MQ 接纳时尚未选实例，在 claim 时才建立该快照，详见 §10.4。快照不向业务暴露，也不允许业务拿 Incarnation、InstanceID 或 RealmID 导航。之后同名 module 重建或编号注销后复用，已经绑定实例的请求、等待和完成事件仍属于旧世代，不自动改投新 VM。

重建使旧实例的 PreparedBatch/Plan 失效并按关闭流程释放。即使新实例的发布计数碰巧相同，旧计划也不能提交给它；旧响应只能结算仍合法的旧等待或作为迟到事件清理，不能通过再次查询名称恢复新 VM 的任务。

每实例的 `restart_snapshot` 保存最后成功提交的完整有效脚本组合、所需公共依赖、目录声明、身份元数据和启动配置。hot.commit 在同一不可观察提交内更新代码目录与该重启目标；自动重建从快照重新编译/加载，不能重读当前目录而偷偷纳入后来未发布的编辑。定义的 default_source 只控制以后首次创建时从哪里捕获，不覆盖存活实例的重启目标。首期同进程 VM 重启可由内存/本地缓存持有快照；跨进程重启若要复现最后发布，还须显式保存该快照，不能把最新磁盘源码等同于最后成功发布。

restart_snapshot 不保存或回滚 SharedDataRegistry 当前值。发布者 VM 故障后保留最后成功发布的数据；重建实例取得新 WriterEpoch 的发布权，旧令牌与迟到发布无效。共享数据本身不承诺进程退出后的持久化。

## 6. 核心对象与所有权

### 6.1 身份模型

| 对象/身份 | 含义 | 不能拿什么替代 |
| --- | --- | --- |
| DefinitionName / module_name | module 定义名 / 精确实例路由名，如 room / room#17；业务组路由与实例控制分开 | 私有 InstanceID、Incarnation 或 RealmID |
| InstanceNo | 多例公开正整数编号，是精确路由字符串的一部分 | 私有 InstanceID、Incarnation、PublicationID |
| RealmID | 私有状态与调度域身份，不用于公开导航 | OS 线程号或 module_name |
| InstanceID / Incarnation | 私有运行实例身份 / 同名实例运行世代，不向业务提供导航句柄 | PublicationID 或相同的 module_name 字符串 |
| ScriptID / ScriptInstanceID | 脚本单元定义 / 在指定实例与 Realm 中的装载身份 | 文件绝对路径或业务 module 实例名 |
| ExportID / ExportSlot | 导出身份 / 本版选定的导出槽和值 | 直接发布 staging 返回表或任意重求值脚本单元 return |
| FunctionID | 静态函数定义的稳定身份 | 行号、源码哈希、函数名 |
| ClosureID | 一次运行时函数求值产生的闭包实例 | FunctionID |
| EnvironmentID | 一个捕获环境实例的身份 | upvalue 名称列表 |
| VarID / CellID | 静态变量定义 / 动态存储单元 | 相同的当前值 |
| CodeImplID | 不可变代码实现与编译 ABI | 发布版本号 |
| BatchID / PublicationID | 发布内容 / 本 Realm 的一次生效记录 | 所有代码对象的独占所有者 |
| TaskID / SegmentID | 逻辑任务 / 一段版本一致的执行 | 协程对象地址或协程终身 |
| ReferenceID / Generation | 持有关系身份 / 当前世代 | 上次诊断时的指针 |
| DatasetEpoch / DataVersion / WriterEpoch | 共享数据集的创建世代 / 不可变数据版本 / 发布权世代 | Realm 的 PublicationID、SegmentID 或同名字符串 |

同一个工厂定义可以产生多个 ClosureID、EnvironmentID 和 CellID；代码相同不允许把这些实例的状态归并。

### 6.2 五个关键运行时对象

```text
ManagedFunctionRef
  稳定 ClosureID + FunctionID
  当前兼容的默认目标 / 明确的固定绑定
  当前环境视图及来源、世代

CodeImpl
  不可变 Proto/指令 + 编译 ABI + 身份/捕获/依赖描述

EnvironmentView
  某实现的捕获槽 -> 真实 Cell/UpVal 的映射
  不承诺复制或隔离这些 Cell 中的业务数据

FrameBinding
  本次进入时选定的 CodeImpl + EnvironmentView
  必要的依赖 Lease 与调试信息

DependencyLease
  某执行段/固定回调仍可能使用的代码与环境绑定
  只保留声明或实际需要的依赖域，记录保留理由
```

`ManagedFunctionRef` 的默认目标可以更新，已经进入的 `FrameBinding` 不能因此改变。不能简单原地替换旧 `LClosure.p` 或捕获数组，指望旧帧仍拥有原有语义。

### 6.3 强引用规则

| 所有者 | 可以强持有什么 | 释放时机 |
| --- | --- | --- |
| 当前发布目录 | 当前脚本单元导出、当前定义实现和必要状态绑定 | 被新发布替换且没有其他需要时 |
| 活动/挂起 FrameBinding | 本帧代码、环境和必要依赖 | 帧退出/合法关闭后 |
| 待执行回调 | 当前选定目标和环境；确需固定时持 Lease | 迁移、注销或消费后 |
| 原生 HostRef | 已登记的 Lua 值及创建归属 | 宿主明确释放/资源清理后 |
| PreparedBatch | 候选代码、隔离对象、迁移计划 | commit 后丢弃准备对象，或 abort |
| 回退 pin | 明确选择保留的目标与期限 | 显式释放或政策到期 |
| 历史/诊断记录 | ID、摘要、弱引用 | 按元数据预算淘汰 |
| SharedDataRegistry 当前槽 | 当前不可变原生树的一份引用 | 切换当前 root 或删除数据集时 |
| SharedReadLease | 一个已取得的原生数据版本；由 snapshot/view/iterator 包装对象共同持有 | 整 lease 显式关闭，或最后包装对象释放时 |

**Task 不能仅因为带有 PublicationID 就强持整套旧脚本单元；历史目录不能永久强持所有 CodeImpl。** 活动旧段保留 b_v1、c_v1 是真实需要，连带保留无关 d_v1 则需要额外理由。

历史实例绑定建议采用由 Lease 拥有的弱键/ephemeron 索引：只有 Lease 与实际闭包仍存活时，相关旧环境才有保留价值。具体 GC 表示需要原型验证；普通弱指针不能替代未来调用所需的强所有权。

弱索引只用于裁剪实例关联。Lease 仍须强持未来旧调用可重新取得的必要脚本单元导出槽、函数引用、模板与环境。例如旧 b 挂起、V2 删除 c.f、旧 b 恢复后才访问 c.f 时，旧导出引用仍必须可用；只保 CodeImpl 加弱闭包键不满足这一要求。

删去旧绑定前，必须保证存活 Lease 所允许的未来调用仍能取得所需实现和环境。不能先回收，再指望凭 ID 重新构造捕获状态。

代码按函数定义或实际不可分割的 Proto 图组织，不让一个闭包反向强持整批历史实现。物理上仍由同一 Proto 图持有的子代码如实按共享/保留粒度计量；EnvironmentView 也只持所需 Cell，不因 EnvironmentID 的历史谱系保留所有删除槽。

### 6.4 跨 VM 共享只读数据

SharedDataRegistry 在进程原生堆保存不可变纯数据树，不存 Lua Table、TString、Proto、闭包或其他 VM 对象。每个 VM 只创建小型 SharedHandle/SharedView userdata，查询直接访问原生树，不经过 MQ，也不为每个 VM 复制整份数据。首版每次发布重建整棵树，输入只在发布时转换为一份原生表示；按需返回的 Lua 字符串仍可能复制。完整用法与数据规则见[跨 VM 共享只读数据](lua_module_framework_design.md#84-跨-vm-共享只读数据)。

`shared.open(name)` 取得稳定数据名句柄。`handle:get(path...)` 每次安全取得一个最新 root，在该版查询完整路径并返回值及 DataVersion；返回子树时建立自己的 SharedReadLease 和只读视图。`handle:snapshot()` 固定一个版本，其 get/root 及派生视图都沿用同版；需要多字段一致读取时必须显式使用 snapshot。SharedView 支持只读索引、pairs 和仅限 dense array 的 `#`，不是普通 table；写入、rawset 和要求可写 table 的库操作拒绝，业务不能替换其元表。读取不返回另一 VM 的 Lua 指针。

发布根必须为 plain table。原生树只接受 string/int key，以及 bool、int、有限 float、bytestring 和嵌套纯表；nil 表示缺失。拒绝 function、userdata、metatable、循环和其他值；重复子表 alias 可按树展开，计入展开后的大小，不保留 Lua 表身份。发布者 owner 用原始读取构建，不 yield、不重入或执行用户方法，不把 Lua 输入指针交给后台线程；限制大小/深度/节点数并测量构建占用 worker 的时间。

启动配置只给一个精确实例登记发布权，建议由单例配置 module 承担；裸多例组名不能成为发布者。`shared.writer(name)` 返回持有关联 Incarnation/WriterEpoch 之 WriterToken 的写句柄。初始代码提交后可在 STARTING 启动任务首次 publish，READY 后正常更新；停止、失败或授权变更须先使旧 WriterEpoch 失效。`writer:publish(plain_table, expected_data_version)` 在锁外构建并验证候选，在切换时原子重校验发布权、DatasetEpoch 和期望版本，成功后完整替换当前 root，返回新版本。失效实例的预构建候选不能迟到生效。`writer:version()` 查询当前版本，首次发布前为 0；此时 open 可用，但 get/snapshot 报 SHARED_NOT_READY。失败不改变当前值；切换完成后才开始的 acquire 立即可见该版或之后的版本，无需消息通知或轮询。只保证单数据集原子切换，不保证多个数据名联合发布。

**取得 root 和增加引用必须在同一短 mutex 下完成，发布者也在该锁下切换 root。** 取得安全 pin 后在锁外遍历；禁止 atomic_load root 后另行 ref++ 的释放竞态。锁内不调用 Lua API、不分配、不 yield、不执行用户代码。原生 pin 须先进入 owner 的 NativeRef 清理登记，再分配 Lua 包装对象；Lua 分配失败或异常跳转也必须释放未交接引用。

snapshot、子视图和迭代器各持同一 SharedReadLease 的引用。普通 `__gc` 只释放该包装对象的引用，因此子视图可独立于父包装对象存活并 pin 原版本；显式 `snapshot:close()` 或 Lua 5.5 `<close>` 则关闭整条 lease，使所有派生视图/迭代器得到 CLOSED_VIEW，已经返回的普通标量和 Lua 字符串仍有效。`handle:get` 的子树视图也必须拥有版本 pin，不能在返回时释放其 root。Registry 的 current 槽持一份引用，退休树在最后 pin 释放后于锁外按预算销毁，不能在短锁内递归释放整树；预算不足拒绝 publish，不强制释放活版本。

Registry 独立于发布者 VM 存活；发布者故障保留最后值，重启更换 WriterEpoch。数据名删除重建须更换 DatasetEpoch，旧句柄不静默转向同名新数据集。初版所有实例可公开读取，仅限制这一个数据集的精确发布者；这不是通用权限语言或类型系统。

共享数据 latest 明确不随旧 Segment/DependencyLease 固定；旧帧恢复后再次 get 可以读到新数据，需要固定版本须自行保留 snapshot。prepare 禁止 live 读取共享数据及 publish，代码 commit 不调用数据 publish；数据发布与代码发布相互独立，不提供代码/数据联合事务或跨 VM 原子批次。restart_snapshot 不覆盖共享数据，旧新代码并存期间由发布者保证数据布局兼容。

## 7. 受管理编译与语言边界

### 7.1 自动生成的编译元数据

未来运行时在加载/prepare 时调用受管理编译组件，从 WS 检查后的 AST/未来 IR（或 Lua 兼容前端）自动生成以下信息，再关联实际后端代码；这些完整元数据尚未实现：

- ScriptID、FunctionID、VarID 与可审查的身份匹配清单。
- 函数捕获布局、共享变量关系、函数创建点和环境实例化规则。
- 静态导入与可能调用的依赖描述；动态依赖位置和无法确认项。
- 代码哈希、编译器/运行时 ABI、源码映射和兼容规则输入。
- 脚本单元首次初始化与重发布绑定计划，不通过再次运行整个脚本单元来重置旧状态。

同一受管理函数的未来调用都必须经过统一解析，包括局部函数、匿名闭包、递归调用、表内缓存和宿主回调。只转换 `require` 返回的导出函数是不够的。

### 7.2 稳定身份怎么产生

运行时维护与已捕获源码版本关联的身份 sidecar。首次生成身份；后续以当前发布的 sidecar 为基线，按语法结构、作用域和历史映射提出匹配，并把歧义写入发布报告。sidecar 可以自动保存供重启/诊断复用，不要求业务先手工创建身份文件或运行打包命令。

- 行号和哈希只辅助匹配，不能独自决定同一性。
- 重命名、移动、拆分、合并或多个相似匿名函数出现歧义时，需要声明迁移映射，或作为新定义处理。
- 删除一个定义不允许把旧身份自动分配给另一个相似函数。
- 已存在的工厂闭包按自己的 EnvironmentID/CellID 绑定新版模板，不重新执行工厂并把新实例当旧实例。

显式身份映射是对变更的发布说明，不能变成要求业务为每个可能的未来修复提前写访问桥接。

### 7.3 首个可验证支持集

首个原型支持：静态可解析的脚本单元依赖、受管理函数导出、脚本单元局部状态、已知捕获布局、普通缓存函数引用，以及经过运行时注册的回调。逐步增加工厂多实例与更多语法。

首期限制任意脚本单元顶层副作用、任意动态 `load/require`、无登记原生引用和绕开管理器的协程恢复。循环脚本单元通过“先声明导出身份、再连接实现”的两阶段链接支持；若初始化要求未就绪脚本单元的实际值，准备阶段明确拒绝，不返回半初始化脚本单元。

对无法建立依赖边界的动态加载，只有两个合法选择：在受支持范围内声明较宽依赖 Lease，或拒绝本次自动迁移/发布。不能同时承诺“未来任意动态访问旧世界”和“完全不保留旧世界”。

### 7.4 WS 受管理模式与 Lua 行为兼容范围

| 行为 | 目标语义 / 首期政策 |
| --- | --- |
| `type(f)`、函数相等性、函数作 table key | 目标 VM 支持中保持受管理函数身份；修改实现不改变同一引用的身份 |
| 两次独立工厂调用 | 即使实现相同，仍是不同 ClosureID，不因更新自动相等 |
| 脚本单元缓存 | `require` 返回稳定 ScriptRef；首期明确作为 userdata 暴露，`type(m)` 为 `userdata`，不冒充普通表 |
| ScriptRef 字段读 | `m.key` 根据调用段读取对应导出槽；无业务段的宿主查询必须显式指定当前发布或目标绑定 |
| ScriptRef 字段写 | `m.key = value` 返回 `READONLY_EXPORT`；业务状态通过导出状态对象或原脚本单元 Cell 修改 |
| `rawget/rawset/next/pairs` 等访问 ScriptRef | 首期明确拒绝，报告类型/不支持错误；不静默读取空代理表。以后增加遍历时另定义快照和 Lease 寿命 |
| debug 查询 | 活动帧显示实际实现与版本；函数对象查询区分默认目标与指定旧绑定 |
| `debug.setupvalue/upvaluejoin` 写操作 | 通过受控维护接口；不允许任意写绕开身份与兼容检查 |
| `string.dump`、外部 luac 二进制 | 首期不作为正常热更输入；直接接收源码 change_set，由运行时生成身份和目标 ABI 元数据 |
| 原生扩展 | 只承诺逐项验证过的 API 范围，不预先承诺改 VM 后的二进制 ABI 兼容 |

这是 WS 的目标受管理运行模式，执行内核仍为 Lua。保留现有 `.lua` 兼容路径，不代表任意 Lua 程序都能直接通过严格 WS 检查；WS profile 与受管理身份、脚本单元访问和调试语义分别说明支持范围。

首期脚本单元导出支持受管理函数、不可变常量与被管理的业务状态引用。`ScriptRef` 的导出身份及选定版本与其内部元数据不直接向普通表操作开放。若以后要求脚本单元完全保持 table 类型及原生 raw API 行为，需要独立兼容性决策，不在原型中悄悄改变此合同。

### 7.5 WS 前端、执行后端与热更新元数据

当前链路为 `WS 源码 → Teal 基础上的 WS 检查/AST 适配 → Lua 产物 → Lua 5.5 parser/代码生成器 → VM`，保留显式 `ws check/build`；现有 `.lua` 由兼容入口运行。未来规划 WS IR、源码/绑定映射和受管理编译，并评估直接代码后端，均不是本轮已实现能力。定义、作用域、捕获和创建点的身份应来自原始 WS/兼容源码，不能用生成 Lua 的临时名称或行号代替。官方 Lua parser 没有公开的完整 AST 输入接口，直接后端与 VM 内部布局的耦合需集中适配和单独验收。

下表是未来受管理热更 profile 的目标政策，不是当前 WS 编译器的全部语法限制：

| 写法/入口 | 首版政策 |
| --- | --- |
| 静态字符串 require、local 声明、函数定义、字面量导出 | 目标受管理加载 profile；导入/状态/代码/导出分别链接 |
| 函数体内常规 Lua 控制流、方法、递归、多返回值、varargs | 沿用 Lua 语义；全部实际函数调用均需覆盖受管理解析，M0 未覆盖项明确报告 |
| 函数变量重新赋值、函数作表键/值 | 目标 VM 需要保持；包装模型若暂不支持则拒绝，不静默覆盖或改变身份 |
| 工厂闭包、共享/打开 upvalue、捕获重排 | M2 必验；动态实例分开，不能按名字串接 |
| 任意顶层循环、真实 I/O、调用未知构造函数、修改旧状态 | prepare profile 拒绝；需要的启动行为在发布后执行 |
| 任意动态 load/dofile、替换 searchers、改写 _ENV | 首版受管理业务域拒绝；固定框架库通过单独入口登记 |
| 全局变量和 global 声明 | 当前 WS 已支持并实施默认初始化；未来受管理 profile 优先脚本单元 local，global 的身份、迁移和写入边界须另行明确，不能据此宣称当前 WS 禁止 global |
| named vararg、只读 for 变量、const/close 等 5.5 路径 | 按锁定 release 的真实规则验证；未覆盖不能借“兼容 Lua”默认接受 |
| coroutine 创建/resume/yield/close | 经框架入口登记；不允许原始 resume 偷换当前段 |
| debug 读、pcall/xpcall、尾调用、C continuation | VM 阶段逐条验证；绑定退出/错误/合法关闭都释放对应引用 |
| debug 写、任意原生长期引用 | 经受控维护/HostRef 接口，否则不进入完整覆盖范围 |
| 业务 __gc/__close | staging 禁止；首期资源清理由固定框架适配器负责，任意业务析构热迁移单列验证 |

Lua 5.5 新语法与对应规则以[官方语法/语句说明](https://www.lua.org/manual/5.5/manual.html#3.3)为准。上表区分语法识别、运行时支持与热更新支持，不把它们混为一个“兼容”开关。

### 7.6 目录 package.wd、require 可见性与跨实例调用

业务源码放在框架登记的 source roots 下；目录内的 `package.wd` 是**目录归属声明**，不是要用户构建的发布包。首期只接受受限字面量返回表的两种形式，不执行其中任意 Lua 代码：

私有目录的 package.wd：

```lua
return { module = "order" }
```

或者，公共目录的 package.wd：

```lua
return { public = true }
```

package.wd 是保留元数据，不作为普通业务脚本 require。两种声明互斥；同时指定、两者都缺失、public 非 true 或无法解析均报声明错误。`module` 对应 DefinitionName，不是 order#17 这类实例名。首期不需要逐文件 exports/imports 可见性清单；public 作用域中受当前 profile 支持的脚本可被 require。WS 编译器同时检查类型导入权限；当前产物仍由 Lua 加载器再次检查，未来 ScriptRef 导出规则另按受管理模式验收。

从目标脚本的真实目录向 source root 查找最近祖先 `package.wd`；没有有效声明拒绝加载。子目录有自己的声明时**完整覆盖**父作用域，不合并字段：public 子作用域清空父 module 身份；module 子作用域也不继承父 public。更深层声明可继续覆盖，因此“整个目录公开”仅指该声明实际控制的范围。

框架先规范化路径并解析 realpath，再判定真实目录的有效声明；符号链接、相对路径和别名不能扩大可见范围。框架固定 runtime Lua 目录及受支持 native 目录由启动配置单独登记，不靠业务 `public=true` 取得原生装载资格；Lua 标准库按固定框架入口处理。域外路径、无声明业务目录和另一 module 的私有目录均不能通过扩大 package.path/cpath 访问。

每个脚本/CodeImpl 保留不可伪造的 `OriginScope`：真实路径、有效目录声明的捕获版本、private module owner 或 public 标志及内容版本。Realm 另保存实际实例的 DefinitionName；二者来自框架注册与 SourceSnapshot，不接受业务参数、_ENV、文件注释或借来的 require 闭包重标来源。判断目标可见性时同时检查实际 FrameBinding 的来源域与 VM 上下文：

| 目标脚本 | 允许规则 |
| --- | --- |
| module=X 的私有目录 | 当前 VM 实例属于 X，且导入调用的 OriginScope 也属于 X |
| public=true 的目录 | 来自 module 私有域或其他 public 域均可导入；不需要逐文件公开白名单 |
| 已登记 runtime/native 入口 | 按固定框架/native 登记范围加载，不全局搜索任意工程目录 |
| 无声明、其他 module 私有目录或域外路径 | 拒绝；错误指出来源脚本、目标真实路径及有效声明 |

首次入口尚无业务调用帧，由可信加载器核对定义配置、真实目录声明与实际 VM DefinitionName 后建立 OriginScope；配置中的 module 字符串也不能替代目录校验。

公共脚本在调用方 VM 内建立自己的闭包/状态，仍以 public OriginScope 执行；它不能借调用方 VM 的 module 身份访问该 module 私有脚本。公共代码的嵌套 require 同样检查自身来源域。它的版本进入本实例目录和必要 Lease，不指向其他实例的业务对象。

缓存命中不能跳过归属检查：先按捕获的来源域、VM 上下文和目标目录声明判定可见，再查“规范真实路径 + 选定源码/声明版本”的缓存；必要时纳入实例/编译 ABI。真实装载缓存和原始 `package.loaded` 不向普通业务裸露，首期禁止直接读写/遍历它来取得私有项；若以后提供兼容视图，每项访问也必须经过相同来源校验。业务给 require 起的别名不是授权依据；不同实例不得共用 Lua 闭包/Proto。已进入帧的归属和依赖来自其不可变绑定，不因磁盘声明后来变化被原地重标。

原版 package 表、原始 searchers、任意 load/dofile/loadfile、动态原生装载及可取回这些入口的 debug/registry 不向普通业务开放；debug 查询只保留封装的栈/版本摘要，不开放可提取隐藏 upvalue/宿主根的读操作。前述 debug 读支持均以此受控范围为限。已登记原生适配器遵守相同边界；HostRef 与 ScriptRef 只能按所属 Realm/owner 使用。

内部业务写普通函数调用，由 VM 做段内受管理解析；跨实例业务调用经 module.call/send，codec 递归拒绝函数/闭包/原生指针，同 worker 不走直调快捷路径。共享只读数据经 §6.4 的原生句柄直接读取，不通过调用另一 VM 实现。Lua 的 lua_xmove 也只适用于同一独立 state 内的执行线程，不是跨 VM 对象桥。[官方 lua_xmove](https://www.lua.org/manual/5.5/manual.html#lua_xmove)

静态 require 调用位置和导入闭包由运行时分析生成，不要求用户预写 imports 清单；本期仍采用可分析的静态 require profile。新源码、声明覆盖或 public/private 变化必须在 prepare 中重验受影响导入，不把声明文件当成可以绕过迁移的普通数据补丁。首版对活跃目录新增/删除声明而改变 module/public 归属，拒绝作为普通代码热更，要求显式维护/重建流程；不能只清缓存就让新归属生效。详细目录规则见[目录 package.wd 与运行时归属判断](lua_module_framework_design.md#422-目录-packagelua-与运行时归属判断)。

## 8. 状态与闭包环境

### 8.1 脚本单元重发布不是重新初始化

以下代码应保持普通业务写法：

```lua
local players = {}
local total_login = 0

local function login(id)
    total_login = total_login + 1
    return players[id]
end

return { login = login }
```

编译/加载器将脚本单元级存储连接到 `ScriptInstanceID + VarID` 对应的 Cell，首次实例化时初始化。重发布时保持 `players` 的表身份与 `total_login` 的存储；新实现连接到原 Cell。

WS 的基础类型默认值属于首次创建/正常执行声明的语言语义，不授权热更重新执行声明并覆盖既有 Cell；业务 global 的默认赋值同样不能在准备阶段直接写入线上状态。

改变初始化表达式不自动覆盖已有值。新增变量可以在隔离准备区初始化；删除变量后，旧帧仍需要的 Cell 由旧环境持有，当前状态目录不永久保留所有删除项。

脚本单元导入、代码定义、业务数据应在元数据中区分：导入不是永久固定旧脚本单元表，代码定义不是每次更新都要重新创造的业务状态。

导出描述按稳定 ExportID 和函数/持久值/版本常量分类链接，不直接发布 staging chunk 返回的临时表。已有持久值导出默认保留原 ExportSlot 中的实际值；函数导出保留原 ManagedFunctionRef 并迁移未来兼容目标；版本常量按段选定值。新增导出可按明确来源从原 VarID/Cell 取当前值，来源/种类变更列为 EXPORT_REBIND 计划。

`return { state = players }` 首次导出的是当时 players 的值，不是自动联动 Cell 的访问器。若业务后来把 players Cell 从 T0 改到 T1，原导出仍应保持 T0，函数读取 players 则看到 T1；热更不能重新求值 return 改变此关系。无业务重赋值时，验收同时检查“导出 state”与“函数捕获 state”仍指原对象，不能只 upvaluejoin 后发布准备区新表。

### 8.2 EnvironmentView 与共享存储

EnvironmentView 是槽位映射，Cell 是变量存储。多个函数捕获同一变量时，对应同一个 Cell；布局兼容时新旧视图可以连接同一个 Cell。

不同工厂实例具有不同 Cell。相同名称、相同类型、相同当前值均不能作为合并依据。打开的 upvalue 还与活动栈有关，新增视图必须遵守其实际生命周期，不把它当独立可拷贝内存。

Lua 的 `upvalueid/upvaluejoin` 可用于验证和连接存储，但编译身份与环境分析仍需由运行时建立。[官方 upvalue API](https://www.lua.org/manual/5.5/manual.html#pdf-debug.upvaluejoin)

### 8.3 兼容性不是数据快照隔离

旧帧和新帧可能操作同一个 `players` 表或计数 Cell。保留旧代码不保证旧帧看到旧数据快照。

首期依据确定身份、真实 Cell/共享关系、捕获布局、依赖覆盖和发布替换政策作判断，不要求静态类型或业务合同。业务含义变化由发布者负责，通过包级说明和业务测试接受，诊断明确区分结构检查事实与政策接受依据。

破坏性 schema 迁移不能在旧帧仍依赖原结构时直接执行。可选择等待相关帧退出、提供双结构适配，或单独实施可回退的数据事务；这些不能被隐藏在一次代码指针切换中。

### 8.4 函数值赋值仍是普通业务状态

```lua
local calc = function(x) return x + 1 end
local function set_calc(f) calc = f end
local function run(x) return calc(x) end
```

原闭包引用 H 的未来目标可以更新，但 calc Cell 的当前值必须保留。若业务已把 calc 改成别的函数，重发布不能把它恢复为 H；`local function` 写法也不能作为“永不重新赋值”的假设。普通赋值继续修改真实 Cell；优化直连调用不得绕开可能发生的赋值。

### 8.5 初始化 profile 与新增捕获

首版状态初始化仅允许无副作用的基本值、受支持的无 metatable 表字面量及明确的声明链接。新增 Cell 在隔离图内建立；无法安全读取的线上可变值、未知函数调用或资源创建不在 prepare 内执行。

非导入/代码定义的脚本单元 local 默认保持实例状态；修改旧初始化值只报告 `initializer_changed_ignored`。首版把 nil/boolean/number/string 的 const 字面量明确记录为 `version_constant`，按代码版本绑定；const 表按持久业务对象处理，不能把 const 当成深不可变或重置表的依据。分类由编译元数据给出，不按运行时一次取值猜测。

新增捕获能唯一定位同环境谱系下已有 Cell 时，可以构造新视图；若需要旧工厂当时未保存且现已消失的局部值，返回 needs_migration，不用 nil/同名值补齐，也不重跑工厂。捕获减少只裁剪新版视图，旧帧仍持其真实需要的槽。

## 9. 执行段、调用与版本解析

### 9.1 执行段的定义

执行段是一组受管理调用所遵守的一致版本域。它从一个业务入口或受支持的重新进入点开始，包含该入口的普通嵌套调用及其必要依赖。

- 普通函数调用继承当前段的依赖上下文。
- `await`、sleep 或一般 `yield` 挂起当前段，不自动创造新段。
- 独立消息、一次独立定时触发或独立订阅事件可以创建新段。
- 已有任务中的独立后续回调，在没有真实旧栈约束且环境兼容时可以转入新段。

段不是整个请求链的永久版本标签，也不是每次 resume 都重新选择版本。

### 9.2 每次调用的解析步骤

```text
收到 ManagedFunctionRef
  -> 取得当前 SegmentContext
  -> 在该段允许的依赖域中选择 FunctionID 对应实现
  -> 依据 ClosureID/EnvironmentID 取得兼容 EnvironmentView
  -> 验证固定绑定、依赖和捕获前提
  -> 创建不可变 FrameBinding
  -> 进入实际 Lua 实现
```

调用命中允许缓存快速解析结果，但缓存键至少包含引用世代、依赖域/发布戳、环境布局世代。更新后必须失效，且缓存本身不能永久持有已退休绑定。

旧段无法解析一个只属于新版的函数，或者新版段收到不兼容的固定旧引用时，应返回结构化 `VERSION_CONFLICT`，交由明确政策处理。不能悄悄换成另一个版本继续执行。

独立入口确实被配置为固定旧版本时，调度器可以创建有明确理由的旧段；它必须出现在诊断中，不作为所有回调的默认行为。

### 9.3 稀疏依赖 Lease

编译/链接器为段生成依赖描述，覆盖尚未执行但以后可能调用的代码。旧 b_v1 挂起后还可能调用 c，因此必须保留 c_v1，即使当前没有 c 的活动帧。

Lease 保留必要的传递依赖、环境与尚可能进入的代码，递归依赖按对象图处理；不把整个历史 Publication 当强引用快照。无法精确分析的动态依赖可以扩大保留域，但必须报告 `dynamic_dependency` 等具体原因。

阶段性原型允许较粗的依赖域，但必须显示覆盖范围，且在段结束时释放。不能因为任务曾经创建于 V1 就永久保留 V1。

### 9.4 常驻协程与检查点

建议由不可热更的运行时 trampoline 等待事件，每次独立事件调用一次受管理业务处理函数，返回后结束该业务段。这样常驻框架协程不必持有上一事件的业务版本。

如果业务函数自己在循环中长期挂起，旧业务帧真实存在，首期不会伪装成已迁移。后续可加入编译器生成的状态机/检查点，但必须显式保存可恢复状态并重新验证环境；普通 `yield` 不等于可迁移检查点。

在旧任务内进入明确独立的新段时，段上下文须入栈，返回后恢复外层旧段；禁止通过这种嵌套入口无意改变外层帧的依赖解析。

### 9.5 a/b/c/d 时序验算

| 时刻 | 行为 | 必须得到的结果 |
| --- | --- | --- |
| T0 | 发布 V1，a 缓存 `b.handle` | 缓存的是稳定引用，不是永久固定的 b_v1 原始闭包 |
| T1 | 任务 R1 进入 b_v1，等待异步结果 | b_v1 帧与必要 c_v1 Lease 存活 |
| T2 | prepare b_v2、c_v2 | 线上入口、共享状态和已有绑定不改变 |
| T3 | 提交 V2 | 新入口可同时解析 b_v2、c_v2；R1 的帧不变 |
| T4 | 新事件经 a 的缓存调用 b | 兼容时进入 b_v2，再调用 c_v2 |
| T5 | R1 的异步结果到达 | 恢复 b_v1；随后需要 c 时仍解析 c_v1 |
| T6 | 旧定时回调待触发，环境兼容 | 迁移未来入口到 V2，不因注册时间永久固定 V1 |
| T7 | R1 结束、无其他旧引用或 pin | b_v1/c_v1 可达性消失，GC 后观测实际回收 |
| T8 | V3 修复旧订阅保留问题 | 注销/重绑后再次检查，而不是强行释放仍存活代码 |

a、d 未改动时可以共享同一 CodeImpl；它们在新旧段中的依赖解析仍可能不同，因此不能让共享代码携带唯一全局版本指针。

## 10. 任务与事件调度

### 10.1 任务状态与等待记录

```text
NEW -> READY -> RUNNING -> WAITING -> READY
                  |
                  +-> COMPLETED / FAILED / CANCELLED
```

Task 保存 TaskID、父任务、业务归属、当前 SegmentID、协程、等待原因和取消状态。等待记录单独登记 OperationID、世代、期限、结果投递状态、是否恢复旧栈以及资源清理方法。

协程可以复用，但每次逻辑任务开始和结束都必须重建/清理上下文。首期先不使用协程池，待生命周期验收通过再优化。

### 10.2 三类入口

| 类别 | 例子 | 版本行为 |
| --- | --- | --- |
| INDEPENDENT | 新消息、独立定时触发、独立订阅 | 按当前发布及兼容环境创建新段 |
| CONTINUATION | await 结果、sleep 后恢复、挂起旧栈 | 保留当前帧与段；在受支持边界才考虑迁移 |
| MAINTENANCE | 诊断、迁移、取消、状态修复 | 使用维护上下文；不继承被诊断旧任务的 Lease |

一个 I/O 完成事件可以只是恢复 continuation，也可以触发独立回调，不能只根据底层事件类型或请求来源推断。

### 10.3 最小调度接口

以下为接口形态，不是已确定的 ABI：

```text
rt.entry.register(name, function_ref)
rt.post(entry_id, payload)
rt.spawn(function_ref, args, kind)
rt.await(operation)
rt.timer.register(delay, callback_ref, kind)
rt.task.request_cancel(task_id, expected_generation)
```

`spawn` 需要区别继承旧操作上下文与独立后台事件；首期要求调用意图可判定，不把所有 spawn 一律固定旧版或一律选最新版。

取消采用请求状态与明确清理路径，完成、超时和取消竞争时只允许一个有效结算者，迟到结果按 OperationID/世代处理。取消不会撤销已发生的外部写入。

### 10.4 module 路由、组 MQ 与 channel 的位置

module 实例 MQ、send/call/自动 reply 是首轮框架能力，框架内 RPC 等待可直接复用 Operation，不机械建设第二套 Session 状态管理器。跨 module 载荷按明确 codec 传值，响应按目标实例世代/Session 找到旧等待，不能继承调用方本地 Lease 到远端。

push 下 `send/call("world", ...)` 直达单例；`send/call("room#17", ...)` 精确选择多例实例且不 fallback；`send/call("room", ...)` 才进入组分配。pull 下裸定义名进入该定义队列，单例也可作为唯一消费者；精确 #编号消息留在指定实例的 MQ，只由它领取。框架目录负责候选实例、READY/接纳状态、容量与策略配置。push 可配置轮询、按明确流量指标均衡或按明确负载指标均衡；指标、窗口、平局规则及动态更新 API 由框架定义。VM 只接收已确定归属的入口，不实现这些策略。

push 在目标接管请求前可按有界规则选择可用候选；接管后固定精确名字与 Incarnation。策略变更、超时或实例重启不能把同一已接纳 RPC 自动转投另一实例。精确目标不存在/不可接纳与组内无候选/无容量分别返回明确错误，不隐式创建或无限排队。

pull 是框架持有的有界组工作队列：请求先以 `QUEUED_UNASSIGNED` 接纳，未领取时只归属定义/队列与源请求身份（call 还关联源 Session），尚无目标实例或消费者业务 Segment；发送方真实的等待仍保留自己的旧帧与段。可接纳的消费者主动 claim 时，框架原子移出待领取集合并绑定精确目标与 Incarnation，载荷与预算转由 DeliveryAttempt 记录持有，之后按普通 RPC 调度与结算。处理器结束的内部确认与有界响应交付共同结算一次；已领取工作不因故障/超时自动重新投递，尚未领取时的取消、源关闭和 deadline 由队列结算并释放一次。用户手动 ack/租约重投、可重放任务及进程崩溃持久化需要另设协议，不包含在此 RPC 队列保证中。

定义级队列带私有 DefinitionEpoch；撤销定义须结算原队列，同名重建不得接收旧 epoch 的未领取请求。它与实例 Incarnation、路由策略 revision 各自独立，不作为公开路由地址。一个实例 DOWN 只结算其精确目标的实例 MQ/已绑定等待，不扫掉同 epoch 尚未领取的组工作；源关闭撤销未领取 call，已接纳 send 仍按其队列/deadline 政策处理。

