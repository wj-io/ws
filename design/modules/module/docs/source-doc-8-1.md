> 来源 `docs/design/lua_module_framework_design.md`；SHA-256 `72205c475cb145af4d5ea54e0c857e78f2bc7bcc70962783cdf64f3fd6d281f2`；同步 2026-12-04。以下保留仓库原文，设计目标/历史时间/旧待办不代表当前已实现状态。相对链接按原仓库位置解释；当前完整能力通过实现树查询。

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

