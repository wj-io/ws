# 自研 WS module 框架总体设计 v0.6

- 日期：2026-11-04。
- 状态：架构目标与实施依据；已有 M0 热更新语义模型、M1 首轮运行框架及 WS 前端，完整目标尚未完成。可运行能力、命令及限制见 [README](../../README.md)，不能把本文全部接口视为已经实现。
- 当前选择：业务语言与开发契约统一使用 WS，保留 Lua 兼容能力；以 Teal 为前端基础、Lua 为内部执行内核，自有 WS 运行时承载服务能力和优化。类型、泛型已有首版支持；业务合同和状态权限系统仍待后续设计。兼容边界与阶段见 [WS 架构决策](ws_language_design.md)。
- 本次修订：同步 WS 语言、自有运行时与 Lua 执行内核分层，保留显式检查/构建。一个具名 module 实例一个独立 VM、共享只读数据、具名实例、负载分发、消费者拉取和单例 auto_restart 保持原有范围。
- 术语统一：业务消息队列统称 MQ（Message Queue），区分实例 MQ 与 module 组 MQ；原实例收件队列统一使用实例 MQ 名称。
- 发布方式：业务使用 WS 源码目录和 package.wd，保留显式 ws check/build；当前编译成 Lua 后由自有运行时执行，现有 .lua 应用保留兼容入口。按原始 WS 来源组织身份；已有 WSMP1 封存映射。可信 restart_sources 可在重启时生产检查/编译原入口，普通首次构建仍显式；完整保状态发布另按阶段实现。
- 产品目标：建设自己的 WS module 环境，具备 module 隔离、消息、请求响应、共享只读数据、协程调度、定时器、NIO、生命周期管理和在线热更新。不依赖 Skynet 运行。
- 实施重点：先完成最小 module 闭环与完整热更新语义，再接入真实网络和扩大 module 基础设施。
- 核心依据：[热更新需求](lua_hot_reload_design.md)、[WS 热更新内核架构](lua_runtime_architecture.md)、[WS 语言与运行时分层](ws_language_design.md)。本文负责框架边界；函数、环境、发布、GC 和官方 Lua 升级细节以热更新内核文档为准。

## 1. 产品形态与首版边界

最终交付一个可独立运行的 WS 框架进程、WS SDK、编译与管理 CLI，并保留 Lua 兼容入口。当前运行路径仍使用生成 Lua；完整 WS 来源映射与受管理代码装载分阶段落地。嵌入 ABI 保留为内核适配接口，首版以独立框架进程为主；一个框架进程容纳多个 module 实例。

| 部分 | 总体目标 | 第一轮实现 |
| --- | --- | --- |
| Lua 执行 | 官方 Lua 5.5.1 基线与受管理 VM 扩展 | 锁定来源，先做语义模型，再落原生绑定 |
| module 隔离 | 每个具名实例一 Realm/VM，见第 3 节 | 一个进程、一个 worker，至少两个实例 |
| module 通信 | send、call、自动 reply、错误和超时 | 进程内消息与可控时钟，无需先建网络集群 |
| 共享只读数据 | 原生内存保存一份当前数据，多 VM 通过只读视图直接读取 | 单发布者、整份原子发布、最新读取与固定快照、安全回收 |
| 组路由与消费 | 指定编号精确投递，省略编号按策略 push 或进组 MQ pull | 先轮询与精确路由，再补指标和主动领取闭环，均与热更共同验收 |
| 调度 | 每 module 串行进入 VM，挂起任务允许其他消息运行 | 协作式 coroutine，明确 Task/Segment/Operation |
| 热更新 | 单 module 内 N 脚本单元原子发布、状态保持、引用迁移、多代回收 | 作为首版核心，按第 11 节逐步验收 |
| 定时器 | 独立周期事件与旧任务 sleep 分开 | 单调时钟、一次/周期事件、sleep/timeout |
| NIO | TCP/UDP、连接、缓冲、取消、关闭与背压 | 先用假适配器验证等待；随后接真实 TCP |
| 管理与恢复 | 启停、健康、队列、任务栈、版本/引用诊断 | 本地 CLI 与结构化结果；重启恢复单列 |
| 单例监督 | auto_restart、退避、重启预算与稳定名称 | 最小 module 骨架纳入；不承诺恢复旧 VM 的内存状态 |
| 后续扩展 | 多 worker、库适配、channel、远程 module、协调发布 | 保留明确入口，不预先实现空框架 |

**首版完整热更新的原子范围是一个 module 实例/Realm 内的多个脚本单元。** 一次管理命令可以管理多个 module 的发布，但结果逐 module 记录；首期没有跨 Realm 或跨进程的全局原子提交。

同一源码目录可以供多个 module 实例启动/更新，实例各有自己的 SourceSnapshot、PublicationID、Cell 和对象图。源码字节可做有界缓存；不同 Lua state 不直接共用 Proto、闭包、表或 upvalue。保存源码不会自动替换所有运行实例，发布目标仍须明确指定。

## 2. 框架组成与依赖方向

```mermaid
flowchart TB
    USER[Lua 业务 module] --> API[module / shared / timer / socket / hot API]
    API --> SVC[module 管理与路由：InstanceName / Incarnation / InstanceMQ]
    SVC --> RUN[执行与等待：Task / Segment / Operation]
    RUN --> HOT[热更新内核：引用 / 环境 / 批次 / 回收]
    HOT --> VM[Lua VM 私有适配层]
    RUN --> IO[I/O Driver / 时钟 / blocking pool]
    IO --> POST[完成投递：PostPort / 有界事件队列]
    POST --> RUN
    API --> SHARE[SharedDataRegistry：原生不可变数据]
    TOOL[源码目录 / package.wd / CLI] --> SVC
    TOOL --> HOT
    SVC --> OBS[任务 / 资源 / 队列 / 版本诊断]
    HOT --> OBS
```

| 组件 | 职责 | 不能承担的隐含职责 |
| --- | --- | --- |
| Process/Worker | 进程配置、调度循环、worker 所属资源 | 不按进程全局变量替代每 module 发布上下文 |
| ModuleRegistry/Router | 定义、编号目录、实例世代、路由政策与接纳预留 | 不把实例编号当作重启世代；不把名字重新指向新 VM 当作热更 |
| GroupMQ | 定义级有界工作队列、领取额度与 attempt 结算 | 不归属任意消费者 VM，不自动成为持久化或可重投队列 |
| InstanceMQ/Session | 接纳、预算、请求与响应关联 | 不决定函数/脚本单元版本 |
| SharedDataRegistry | 数据名称、发布者世代、不可变版本、直接读取与原生回收 | 不存普通 Lua 对象指针，不调用另一 VM，不承担业务消息处理 |
| Task/Operation | coroutine、等待、取消与唯一结果结算 | 不把整个协程终身固定为出生版本 |
| HotCore | 函数与 Cell 身份、段内解析、原子提交、迁移、GC 根 | 不实现业务事务、类型证明或数据库一致性 |
| I/O Adapter | 原生操作、连接、缓冲和关闭 | 不直接 resume Lua、不持无登记脚本裸指针 |
| Diagnostics | 持有者、路径、预算、版本和可执行维护动作 | 不永久强持查询过的所有历史对象 |
| Supervisor | 单例 desired 状态、故障记录、重启源码快照目标与预算 | 不运行在被监督实例的 Lua VM 内，不把 native 进程崩溃当成可安全局部恢复 |

module 路由在热更新内核外层。换网络库、增加 channel 或远程路由，不应要求重新实现函数版本选择与 Cell 迁移。

### 2.1 MQ 的两个归属范围

| 名称 | 归属与用途 | 消息路径 |
| --- | --- | --- |
| 实例 MQ（InstanceMQ） | 归属具体 module 实例，消息已绑定实例及世代 | 精确 module#编号直接投递；push 组请求先选实例，再进入它的 MQ |
| module 组 MQ（GroupMQ） | 归属 module 定义，由框架持有，待领取工作尚未指定实例 | pull 组请求先入组 MQ，再由有额度的消费者领取 |

两者使用独立容量与持有记录，继续遵守既有接纳、领取、热更与重启规则。worker 就绪队列、原生完成队列和等待记录仍按其调度用途命名，不与业务 MQ 混为一层。

## 3. module 定义、具名实例与 VM 边界

### 3.1 module 与 Lua 脚本单元分开

| 概念 | 含义 | 例子 |
| --- | --- | --- |
| module 定义 | 源码目录与入口、配置、实例模式和启动入口 | world、room |
| module 实例 | 具有完整字符串名称、实例 MQ、状态和生命周期的运行单元 | world、room#1、room#17 |
| Lua 脚本单元 | 实例内通过 require 加载的源代码单元 | a.lua、account_rules.lua |
| VM / Realm | 一个独立 Lua 堆、全局环境及其所有 coroutine | 每个具名实例一个，不是每个 .lua 一个 |

本设计的 module 是框架部署/运行单元。此前内核中的 ModuleID/ModuleRef 改称 ScriptID/ScriptRef，专门描述 require 脚本；这些内部身份不用于业务路由。

单例与多例的区别是实例数量：单例 world 在当前框架命名空间内最多一个活动实例；多例 room 的每个实例有一个公开 InstanceNo。**唯一性范围是当前框架进程/命名空间，首期不提供集群全局编号或单例。**

```lua
local room1 = module.spawn("room", { args = {} })          -- 自动编号，如 "room#1"
local room17 = module.spawn("room", { id = 17, args = {} }) -- 指定编号，返回 "room#17"

module.call("world", "lua", "status")
module.call("room#17", "lua", "join", player) -- 精确投递，绕过组负载选择
module.call("room", "lua", "do_work", job)   -- 不指定编号，按 room 的分发模式处理
```

编号规则：InstanceNo 为定义内的正整数，字符串后缀使用无前导零的十进制；定义名禁止包含 #，完整地址统一为“定义名#编号”。首版范围 1..2^63-1，越界、非整数和歧义写法拒绝。单例用裸名称，首版不接受 world#1 作为另一个别名。

注册表在启动 VM 前原子预留编号。自动编号从 1 的游标递增并跳过已保留编号；指定编号已占用时返回 INSTANCE_ID_CONFLICT。启动失败且配置/重试仍保留实例时继续占号；stop 保留实例记录供 restart，显式 remove 在安全关闭后才释放编号。auto_restart 保持原编号，不重新申请自动号。

默认自动分配不回收旧空洞；显式 remove 后可指定复用编号，但必须取得新内部世代。新发出的 call("room#17") 会指向此刻的实例，不能判断调用者是否误用了很久以前保存的地址；需要长期业务身份稳定时，应保留该编号或采用显式业务绑定。

普通业务省略编号时，push 模式下单例直达唯一实例、多例走组路由；pull 模式下进入该定义的工作队列，单例也可以作为唯一消费者。不会广播或自动创建实例。精确 #编号目标不存在、未就绪、重启或满载时返回相应错误，不转给其他编号。管理/热更操作的范围规则不同，见第 6.4 节。

| 数据 | 用途 | 是否由业务用于导航 |
| --- | --- | --- |
| DefinitionName | module 定义字符串，如 room | 声明/创建/默认源码位置操作；普通 send/call 也可用它选择实例组 |
| InstanceNo | 定义内公开实例编号，如 17 | 是，用于构成 room#17，不是全局 VM 地址 |
| InstanceName / module_name | 精确实例字符串，如 room#17；单例为 world | stop/restart/hot.prepare 必须使用精确目标 |
| Incarnation | 同名实例的一次运行世代 | 否，框架内部校验迟到响应和过期计划 |
| RealmID / PublicationID | 实际 Lua 堆 / 当前代码组合 | 否，用于内核管理和诊断 |

公开实例编号与内部 InstanceID/Incarnation 分开。业务用 module#编号字符串导航，框架内部保存选中实例的 RouteSnapshot；一旦选中并接纳，就不因重启或下一次负载计算改变对端。pull 组请求在领取前尚未选实例，领取时才绑定；reply 始终沿请求上下文返回，不再次负载选择。

Incarnation 在当前框架生命周期内不重复；名称被删除后又创建，也不能从旧世代编号重新开始。名称复用、重启及监督操作世代都要防止迟到消息或旧启动完成命中新实例；这些值由框架处理，调用者仍只提供名称。

### 3.2 一个 module 是否必须一个 VM

热更新本身不要求独立 VM。只要实现隔离环境和受管理绑定，共享 VM 也可以更新其中一个逻辑单元；VM 边界主要决定状态/GC 隔离、单实例退出与故障重建的难度。

| 方案 | 好处 | 代价与限制 | 当前判断 |
| --- | --- | --- | --- |
| 多个实例共享一个 VM | 库和 Lua 堆复用较多，内部调用可少编码 | 共享 GC/全局/引用；不能单独重启这个 VM 而不影响其他实例，局部清空对象图更难 | 当前不采用 |
| 一个定义一个 VM，多例共用它 | 同种实例间可复用 Lua 对象与代码 | 单例/多例隔离行为不一致，某实例故障/GC 仍影响同类其他实例 | 当前不采用 |
| 一个具名实例一个 VM | 状态、GC、生命周期与更新目标一致；单例自动重建边界清楚 | 每实例 Lua 库/堆/代码对象占用增加，跨实例业务调用需编码，不能共享普通 Cell | **当前确定采用** |

当前方案中，单例 world 有一个 VM；多例 room#1 和 room#17 各有一个 VM，实例编号不改变这一映射。一个 VM 内仍可加载许多 Lua 脚本单元。实际状态隔离须用独立 Lua state；lua_newthread/coroutine 只是共享全局环境的执行栈，不能充当独立 VM。[Lua 独立 state 与 thread](https://www.lua.org/manual/5.5/manual.html#lua_newstate)

一 VM 不等于一 OS 线程或一进程。VM 隔离的是 Lua 状态；native 段错误、abort 或内存破坏仍可能终止整个框架进程。若需要此类硬故障隔离，应后续引入进程边界，不把 Lua VM 当作操作系统隔离容器。

实例粒度仍须结合预计数量确定。首个原型应测空 VM/实例的内存、加载时间、消息编码与多代热更成本；大量轻量业务对象可以作为某个 module 内的数据存在，不必每个对象都变成一个 VM。当前没有测量，不能承诺海量实例的成本可接受。

### 3.3 一实例一 VM 的 worker 模型

一个 module 实例独占一个独立 Lua state 和一个有界实例 MQ。内部多个 coroutine 共享本实例的 Lua 对象和 Cell，保持原有共享 upvalue 需求；不同实例的业务调用通过消息传值，不直接共享 Lua 指针。纯共享数据另由进程原生 SharedDataRegistry 持有，VM 只保存本地只读句柄，见第 8.4 节。

首期一个 worker 轮转多个 module，每次只进入一个 Realm。module 处理器等待 RPC、sleep 或 I/O 时让出 coroutine，框架继续运行其他消息及 module。**module 状态按同步执行片段串行访问，不保证一个跨等待的完整处理器拥有事务隔离。**

后续多 worker 先采用创建时固定 module owner：各 module 仍只有一个 worker 可进入 VM，通过跨线程队列通信。暂不做任意 coroutine 的跨 worker 迁移，也不把多个 I/O 线程称作单 Lua state 并行执行。

普通长 Lua 循环或阻塞 C 调用会拖住其 worker；首版协作调度无法承诺硬抢占、即时停止或即时提交。多 worker 可限制部分故障影响面，不能解决同一 module 内部不让出的执行。

## 4. module 生命周期与业务代码组织

### 4.1 生命周期

```text
CREATED -> LOADING -> STARTING -> READY -> QUIESCING -> DRAINING -> CLOSED
                         |          |
                         +-> FAILED +-> FAILED -> DRAINING
```

LOADING 使用热更新 prepare/commit 发布初始脚本单元；STARTING 在提交后运行启动任务，可进行真实资源操作。只有启动成功进入 READY 才开放普通业务入口。启动失败可能已产生外部效果，需要清理或补偿，不能称为准备事务已撤销。

module 配置指定 entry_script、dispatch_export、可选 startup_export 和 startup_args。startup_export 仅在该 Incarnation 首次启动时运行一次；后续 hot.commit 更新定义与入口，不重跑启动任务。新增实例重新执行启动，显式维护动作另行登记，不借热更偷偷重新初始化。

停止接纳不等于丢弃已接受消息。QUIESCING 明确处理已有实例 MQ、活动处理器、RPC、定时器和连接的策略；DRAINING 仍消费完成、取消确认与清理事件。不能通过停止所有调度来实现“优雅关闭”。

无法终止的任务或原生操作应显示 STOPPING/BUSY 及保留资源，不能提前释放 Lua state。进程崩溃后的数据恢复、实例 MQ 持久化 和请求重放不属于业务代码热更新，需要单独的持久化方案。

module 定义增加 instance_mode = singleton | multiple。单例可配置 auto_restart=true；首版多例默认 false，按完整实例名显式创建/停止，不因单例配置而自动补起任意多例。

```lua
-- 配置草案；API 和字段尚未实现
modules = {
    world = {
        instance_mode = "singleton",
        source_dir = "app/world",
        entry_script = "world_main",
        auto_restart = true,
        restart = { min_delay_ms = 200, max_delay_ms = 10000,
                    max_attempts = 5, window_seconds = 60 },
    },
    room = {
        instance_mode = "multiple",
        source_dir = "app/room",
        entry_script = "room_main",
        auto_restart = false,
        routing = { mode = "push", strategy = "round_robin" },
        -- strategy 也可为 "least_traffic" / "least_load"
    },
}
-- 声明定义后：module.start("world")
-- 多例：module.spawn("room", { id = 17, args = args }) 返回 "room#17"
```

### 4.2 常规 Lua 脚本单元与 module 入口

业务保持 Lua 语法，不增加新语言。下例的基础加载与消息调用已进入 M1 实现；其中受管理函数、细粒度旧依赖和热更新绑定仍属后续 M2–M4 的目标：

```lua
-- modules/account.lua
local module = require "ws.module" -- 固定框架库
local accounts = require "account_state" -- 受管理业务脚本单元
local rules = require "account_rules"

local function dispatch(command, ...)
    if command == "login" then
        return accounts.login(...)
    elseif command == "query_remote" then
        local result = module.call("profile", "lua", "query", ...)
        return rules.finish(result) -- 真正旧栈恢复时沿用旧段依赖
    end
    error("unknown command: " .. tostring(command))
end

return { dispatch = dispatch }
```

启动配置把 module 的 `lua` 协议入口连接到受管理 `dispatch` 导出。push 使用实例 MQ 的分发 trampoline，pull 使用按额度领取的 consumer trampoline；每个独立请求调用一次业务入口，返回后结束该段，不让常驻框架循环强持某一代业务函数。consume 可按协议登记处理器，框架把消息按同一命令/参数约定解码后调用。

业务普通表对象可存方法，方法也走统一 ManagedFunctionRef。首版受管理脚本单元的导出引用是稳定 ScriptRef，raw API 与任意表行为限制见内核设计；不宣传任意旧 Lua 项目无需调整即可运行。

#### 4.2.1 内部函数调用与跨 module 引用边界

同一实例内的函数/脚本调用保持普通 Lua 写法，继承当前 Segment，由受管理 VM 处理热更版本绑定；不经过 MQ。跨实例业务调用必须经过 module.call，单向消息经过 module.send；不提供取得另一实例导出函数、状态表或 lua_State 指针的业务 API。

这里分开两件事：独立 VM 隔离了运行对象，但不会自动禁止把另一份源码加载到本 VM。因而还须限定代码加载范围，而不能只说“每实例一个 VM 就不会绕过”。

| require 来源 | 首版规则 |
| --- | --- |
| 目录声明归属当前 module 的脚本 | 允许，正常函数调用访问本实例状态 |
| 目录声明 public=true 的公共脚本 | 允许，在本 VM 建立本地闭包/状态，不取得其他实例的对象 |
| 固定框架库，如 ws.module | 由框架受控装载，不接受业务任意替换 |
| 另一个业务 module 的入口或私有脚本 | 拒绝，返回 IMPORT_NOT_ALLOWED；应改为消息调用或明确抽取公共库 |

```lua
local rules = require "account_rules" -- 本包私有脚本：允许
local money = require "shared.money"  -- 公共目录：允许
local n = rules.calculate(input)      -- 本 VM 内普通调用

local value = module.call("inventory#3", "lua", "query", item)
-- require "modules.inventory.internal" 不能取得另一个 module 的业务实现
```

require 先解析真实源码路径，再按有效 package.wd 声明、当前代码来源和 VM 归属校验，不接受业务自行修改的 package.path 绕过，也不把 module 路由名称当成本地脚本路径。这里仅定义目录可见性与加载规则，不引入类型系统、业务合同或状态权限语言。

业务环境拿不到原始不受限的 require/searchers、loadfile/dofile、package.loadlib 或能够重新装出它们的 registry/debug 入口。普通任意 load 仍按首版加载 profile 拒绝；原生库与文件能力通过已登记适配器提供，不能额外暴露任意代码装载通道。仅换 _ENV 或只修改 package.path 不足以落实这些边界。

debug 只保留框架封装的栈/版本等查询；能取回原始 registry、隐藏 upvalue、宿主对象或原始装载器的读接口同样不开放。诊断完整图由受控维护入口提供，不等同于向业务开放原版 debug 库。

真实装载缓存不向业务暴露为原版 package.loaded，原始 package 表也不提供；否则公共脚本可直接读取已缓存私有 ScriptRef，绕过 require 的目录检查。将来若提供兼容查询，只能返回按调用代码 OriginScope 过滤的受控视图，不能借 rawget/next 访问内部缓存。

消息 codec 递归拒绝函数、coroutine、userdata、原生指针和携带函数的对象表，不能通过请求/返回值把另一个 VM 的函数引用带回来；同 worker 也走相同路径。原生 HostRef 只能在其所属 Realm/owner 使用，不作为跨 VM 调用句柄。

公共 Lua 库可以被多个实例复用代码产物，但各 VM 的闭包和可变状态独立；若公共库需要调用某个 module 的行为或查询其私有状态，其内部仍使用 module.call/send。需要被所有实例直接读取的纯数据须显式发布到 SharedDataRegistry，按第 8.4 节读取；这不是取得发布者的私有 Lua table。公共库代码的具体版本属于各实例发布目录和依赖 Lease，不能通过进程全局改一张库表连带更新所有实例。

首版保持显式 module.call/send；以后即使提供方法代理语法，也只能封装相同的消息/Session 路径，不能返回远端原始函数。以上约束覆盖框架管理的 Lua/适配器，任意原生代码本身不是独立 VM 能隔离的信任边界；若未来改变为共享 VM，模块间对象泄露须重新设计隔离边界。

#### 4.2.2 目录 package.wd 与运行时归属判断

业务以 WS 源码目录及 package.wd 组织，保留显式检查/构建；现有 .lua 兼容入口仍可直接使用源码。无需手写 JSON 清单或逐文件列 scripts/imports/exports。当前 WS 构建产物仍为 Lua，后续由框架按原始 WS 来源组织装载和发布，并保存目录归属与编译元数据；不能把该目标写成当前已自动加载 .ws。

```text
app/                       配置的源码根
  order/
    package.wd            return { module = "order" }
    main.lua
    rules.lua
    detail/check.lua       没有新声明，继承 order
  inventory/
    package.wd            return { module = "inventory" }
    query.lua
  shared/
    package.wd            return { public = true }
    money.lua
```

私有目录只需要：

```lua
-- app/order/package.wd
return { module = "order" }
```

公共目录只需要：

```lua
-- app/shared/package.wd
return { public = true }
```

首版规则固定如下：

| 情况 | 规则 |
| --- | --- |
| 本目录有 package.wd | 该声明管理本目录及未被子声明覆盖的后代文件 |
| 子目录无 package.wd | 继承最近祖先声明，查找到配置的源码根为止 |
| 子目录另有 package.wd | 完整覆盖，不拼接父字段；public 子目录不保留父 module 的私有身份 |
| 找不到声明 | 归属未知，拒绝业务装载，不自动当公共代码 |
| module 字段 | 指 module 定义名 order，而不是 order#1；各编号实例可加载相同归属的代码 |
| public=true | 有效作用域内的 Lua 脚本均为公共库代码，首版不再要求逐文件 exports/imports |
| 同时设置 module 与 public、缺少两者或取值非法 | INVALID_PACKAGE_DECLARATION，拒绝加载/发布 |
| package.wd 本身 | 保留的元数据文件，不作为普通业务脚本 require |

package.wd 是 Lua 数据格式，不是可任意执行的初始化程序：首版只接受 return 字面量表及允许的字符串/布尔字段，不用普通 dofile 执行，不允许函数、循环、require 或真实 I/O。实例模式、编号、路由和启动参数仍在 module 启动配置中，不混入每个目录的归属字段。

框架在初始加载/prepare 时建立 require 的解析记录，步骤如下；已经运行的业务 require 使用执行段选定的记录/声明快照，不重新去磁盘找最新 package.wd：

1. 根据当前代码来源作用域和配置的源码根，把导入名解析为候选文件；支持约定的 name.lua/name/init.lua 形式。当前位置的归属目录可以解析本地短名，多个源码根产生歧义时拒绝，不随工作目录变化选文件。
2. 对实际文件规范化真实路径，在允许源码根内查最近 package.wd；软链接的别名目录不代替真实目标归属。读取/核验过程中目标或声明变化时返回 SOURCE_CHANGED，不把一次 realpath 当作完整快照协议。
3. 若目标 public=true，允许导入；若目标 module=order，要求当前发起代码的 owner 和本 VM 的 module 定义均为 order，否则 IMPORT_NOT_ALLOWED。
4. 校验归属后才查装载缓存。缓存按真实 ScriptID/目录声明版本/执行段绑定索引，不按一个裸字符串 package.loaded[name] 直接返回，防止不同来源使用同一短名时错拿已缓存对象。
5. 在本 VM 编译/装载脚本，记录不可修改的 OriginScope：真实文件、有效目录声明快照、owner/public 和内容 hash。普通文件不会因此创建新的框架 module 或 VM。

```lua
-- 在 order 实例内
local rules = require "rules"           -- order 目录内：允许
local money = require "shared.money"    -- public 目录：允许
local other = require "inventory.query" -- inventory 私有目录：报错
```

框架在创建 VM 时记录实际实例/定义，私有入口的目录声明必须与启动的定义一致，不接收业务传入的 current_module 作为依据。公共库即使被 order 调用，其 OriginScope 仍是 public，不能自动 require order 私有目录；order 传入的普通回调按该回调自己的来源运行。首版静态 require 调用位置由加载编译器记录，不能借用另一作用域的 require 来扩大范围。

order#1 和 order#2 可加载同一 order 目录，归属相同但 VM、闭包及 Cell 各自独立。固定 runtime 库由框架保留入口登记，不被业务目录或同名 package.wd 覆盖。修改目录声明只是修改磁盘上的待发布输入，不能即时改变已加载代码的 OriginScope。

不打包也要固定本次热更内容：hot.prepare 直接读取指定源码、实际静态依赖和生效的 package.wd 祖先链，形成内存 SourceSnapshot；文件捕获期间变化则重试或拒绝。prepare 完成后再改磁盘不会混入已准备候选，需重新 prepare。旧 Frame/Lease 继续使用已绑定源码、声明及依赖，不按当前路径重新读取磁盘。

目录声明增加/删除会影响继承范围，不能只把 package.wd 当一个普通 Lua 文件更新。首版对活跃目录改变 module/public 归属拒绝普通代码热更，要求显式维护/重建流程；不兼容变化不能仅靠清理缓存生效。普通函数修复不需要改目录声明。

同一批多个文件何时保存/复制完成仍须由发布请求明确给出 files/目录范围；文件 watcher 只提示变化，不推断业务批次完整。稳定 hash 能标识捕获内容，不证明若干文件属于开发者期望的同一次修改。具体捕获与发布见第 7.1 节。

### 4.3 源码重启、单例 auto_restart 与故障范围

当前 `module.restart(name)` 允许对精确实例 READY、STARTING、QUIESCING、CLOSED 或
FAILED 直接请求重启，无需先 stop；LOADING/原生 closing 拒绝。它不按组路由选择
实例、不广播，返回同一名称只表示接纳，不能据返回值宣布新代码已生效。

每 Runtime 最多一个后台源码准备任务。它只接收复制的定义、入口和受信来源选择，
不触碰业务 Lua state、其他 VM 堆或管理调用者权限，不执行业务入口。旧 READY
在准备时继续接纳请求；同实例已有未完成重启报 RESTART_PENDING，准备槽被占用报
RESTART_BUSY。候选来源、编译、归属或语法预检失败，旧 VM/世代保持，错误写入
最多 2047 字节的 restart_error。

来源选择分两类：

- 可信配置 `restart_sources[定义名]={project_root,build_root?}` 最多 128 项。
  项目/输出路径相对配置目录固定，在后台准备时解析；仅原 entry_script 普通 `.ws`
  （普通目录 module 为 main.ws）可用，拒系统 catalog、c. 与已知 native 定义。
  使用 server 生产 profile、独立缓存，缺省输出为项目 `.ws-restart/<定义名>`。
  按 compiler report build_id 固定 `.ws-generations/<id>`，不覆盖共享生产 output。
- 未登记源码项目时，从保存的原 source_root 或可信 catalog/current 捕获最新已发布
  Lua/WS 代，不能退回首次 realpath 后永久固定的物理目录。manifest、WSMP1/display
  的原始根只提供来源身份，绝不是重新读取构建机文件的授权。

候选成功后的当前切换步骤：

1. 在 owner 调度安全边界停止旧 VM 接纳，进入 QUIESCING，保留字符串名称和编号。
   可选 `shutdown(reason)` 在旧捕获中作为 managed task 执行，reason 为 restart；
   `shutdown_export` 可改导出名，`shutdown_timeout_ms` 默认 5000ms，范围 1..60000。
   回调可 yield/call 其它实例；完成或报错/超时后才执行下一步。用户选择错误后强制
   关闭继续启动：保留独立 `shutdown_error`、写 `ws.module` 错误日志，不并发新旧 VM。
2. 关闭/取消旧任务与协程、实例 MQ、RPC 等待、网络和原生所有权；旧请求以
   MODULE_RESTARTED 等明确结束，不搬到新 VM，也不自动重放。尚未绑定实例的
   pull 组工作继续按原队列规则管理，不借重启转成已领取。
3. 在旧 VM 已停止执行及诊断观察者安全注销后销毁旧 loader，安装候选不可变捕获。
4. 分配新 Incarnation，保留该实例最初实际保存的 startup_args（含 spawn/load 覆盖），
   以相同宿主预算创建新 VM 并重新执行 init。name/#id 保持，其它实例不更新。
5. restart_pending 包含准备、提交与新 VM 的 STARTING；READY/FAILED 后结束。
   成功清除 restart_error；新初始化失败已不能保留旧 VM，不回滚已发生副作用。

准备时原 READY 仍可用；旧关闭阶段 QUIESCING 和新 LOADING/STARTING 不接纳新业务。
`shutdown_pending` 标识关闭回调未结束，新 READY 保留上一关闭错误，下一次关闭开始
才清空。普通 stop 无回调继续排空；有回调时传 stop，结束后取消剩余旧任务。重复
stop 不重复回调，取消正在关闭的 restart 复用已开始的回调但不再启动候选。
fatal/OOM/初始化失败/进程销毁直接清理，不执行业务 shutdown。关闭预算可以中断
纯 Lua 回调及协程等待，不能安全抢占阻塞 C 调用或 Lua finalizer。

准备、同步拒绝、关闭、启动、监督限额等相关失败均走 error 级 `ws.module` 日志，
带精确名称、编号、阶段及旧/新世代；遵守日志配置，日志自身失败有有界 stderr 兜底。
重启不保留 Lua 全局、表、闭包、upvalue、旧栈或连接；共享数据 Registry 保持最后
发布值。C 动态库仍驻留，实例重建不会换载磁盘 .so/.dylib；原生实现升级仍需宿主
进程重启。不 yield 长循环/阻塞 C 可能延迟安全边界，不能并发 lua_close 正在执行的
state；原生致命错误仍需进程级诊断/恢复。

自动监督状态在 VM 外保存 desired、原参数、来源选择、故障和退避/次数。
普通消息异常默认只结束该 Task；启动任务失败、module.fail 等按 auto_restart 处理。
单例自动恢复沿用既有退避与累计尝试上限，每次也准备新来源，失败写 restart_error；
当前没有滑动时间窗口复位，人工 restart 重置累计次数。不能把后续更丰富的监督政策
或未来热更新历史发布恢复写成现有能力。

```text
manual: READY（旧VM继续） -> 后台prepare -> 安全提交 -> LOADING -> STARTING -> READY/FAILED
                   prepare失败 -> 原VM/世代保持，restart_error
fatal:  FAILED -> BACKOFF -> 后台prepare -> LOADING -> STARTING -> READY/FAILED
```

人工 stop 清 desired/pending，取消自动退避和未提交准备并记录 RESTART_CANCELLED。
后台编译不可强制中断，只丢弃迟到结果；旧通知/完成不能复活实例。新 init 已开始的
副作用不能通过取消回滚。默认 `.ws-restart/<定义名>` 缓存只在正规 marker 匹配项目
时由 clean 逐叶删除，未知/错误 marker/符号链接保留；自定义 build_root 不额外扫描。

未来完整热更新的 SourceSnapshot 仍须记录完整发布组合，而非增量列表；历史恢复
策略需明确的另行接口，不能静默把当前“读取可信新来源”的 restart 改回旧快照。
set_default_source、稳定 PublicationID/Cell 与多代栈等仍属后续设计。

## 5. 消息、请求响应与协程等待

### 5.1 消息信封与载荷

```text
Envelope
  kind: REQUEST | RESPONSE | EVENT | CONTROL
  source: InstanceName + Incarnation
  destination_selector: DefinitionName + optional InstanceNo
  bound_destination: InstanceName + Incarnation | UNASSIGNED
  route_mode / routing_revision / delivery_attempt
  protocol + envelope_version
  session_id / operation_generation（无响应事件可为空）
  payload_bytes + payload_size
  accepted_at / deadline / trace_id
```

第一版载荷支持 nil、boolean、integer、float、string，以及受限的无环普通表。参数列表单独编码实参数量，保留中间及末尾 nil；整数/浮点、表键和值的允许范围及大小在 codec 中明确，不依赖 Lua 源码 `load` 解码。

首期表键限定整数和字符串；拒绝循环、metatable、函数、coroutine、userdata 及原生指针。重复引用的子表若按值展开，应明确不保留跨消息对象别名。接收者拥有解码后的对象图，不能把该复制语义描述为跨 module 共享 Cell。

### 5.2 send / call / reply

| 操作 | 语义 |
| --- | --- |
| `module.send(target, protocol, ...)` | 返回是否接纳；不等待对方执行，不保证远端业务成功 |
| `module.call(target, protocol, ...)` | 先登记 Session/Operation，再投递请求并挂起当前 coroutine；返回响应或结构化错误 |
| 自动 reply | REQUEST 正常返回时编码结果；异常、结果不可编码或过大时生成有界框架错误；EVENT 返回值不产生响应 |
| 延迟 reply | 后续扩展为显式一次性 ReplyToken；不能与自动 reply 对同一个请求重复结算 |
| timeout / cancel | 结束本地等待的竞争结果；不自动撤销对方已执行的业务操作 |

Session 键包含请求方实例世代、SessionID 和 Operation generation。复用 SessionID 必须更换 generation；同一 Incarnation 下已用过的完整键不再重用，生成空间耗尽时拒绝新请求或创建新实例，不能以当前已经无等待记录为复用依据。

push 精确或组路由在选择并接纳时固定内部 RouteSnapshot；pull 组请求可以先处于 QUEUED_UNASSIGNED，领取时才绑定实际消费者/世代。绑定后同名重启、负载变化、策略切换均不改变已接纳 RPC 的对端，也不自动重试另一个实例。

消费者响应必须核验请求方名称/世代、完整关联键及实际消费者名称/世代，再竞争结算。pull 的领取与 Session 绑定必须在权威记录中已经生效，随后才允许运行处理器；若跨 owner 分开存放，要收到绑定生效确认，不能只投递一个绑定事件就运行快速处理器。协调者不跨线程写调用方 Lua 对象，RouteSnapshot 不作为业务地址暴露。

未领取请求没有消费者，定义撤销、队列失败或排队超时通过框架协调者的可信失败路径结算，校验 DefinitionEpoch 和源 Session，而不是伪造消费者回复。正常消费者回复与框架失败各按已登记来源验证，并竞争同一终态；普通 send 不能自行构造这些信封。

请求接纳前登记等待，防止快速响应先于等待记录；接纳失败撤销登记并明确归还载荷所有权。call 到同一 module 也按排队新请求处理，在当前处理器 yield 后分发；旧段内部调用仍使用普通受管理函数调用，不用 self-call 偷换上下文。

响应直接定位等待记录，按唯一结算规则恢复旧 coroutine；**不把响应当成一个新业务命令再次调用最新版 dispatch**。超时、取消、正常响应、目标 module 退出只能有一个有效结算者；重复/迟到响应释放资源并计数，不再唤醒第二次。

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
