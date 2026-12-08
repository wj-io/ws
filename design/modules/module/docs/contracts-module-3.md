# 具名实例、MQ 与生命周期：实例身份与诊断

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `module.self` — 取得当前实际 module 实例的完整名称。（implemented）
- `module.stats` — 取得当前框架进程的消息、实例和 Call 对象统计。（implemented）
- `module.status` — 查询一个精确实例的当前状态和计数。（implemented）
- `module.list` — 列出定义下保留的全部实例名称。（implemented）
- `module.now_ms` — 读取框架单调时钟的毫秒值。（implemented）
- `module.caller` — 取得当前 RPC 的真实来源名称和 VM 世代。（implemented）

---

## module.self

实现状态：**implemented**；契约来源：`docs/api/data/module.json`，条目 `module-self`。

### 名称

module.self

### 完整签名

module.self() → instance_name

### 分类

实例身份与诊断

### 用途

取得当前实际 module 实例的完整名称。

### 行为与约束

- 返回绑定当前 VM 的实际实例名称，不根据负载均衡策略选择实例。单例返回定义名，例如 config；多例返回自动编号名称（如room#17）或module.start指定的精确名称（如worker-east）。
- 不产生消息、不挂起当前任务，也不创建新的 VM。

### 实现状态

implemented

### 适用语言/范围

Lua

### 参数



### 返回值

#### instance_name

##### 名称

instance_name

##### 类型

string

##### 行为与约束

当前实例的完整名称；可用作精确业务路由或实例管理参数。

### 失败方式

#### PREPARE_EFFECT_FORBIDDEN

##### 错误码/代码

PREPARE_EFFECT_FORBIDDEN

##### 行为与约束

在业务源码加载/准备期间调用 ws.module 的操作会抛出此错误。把操作放在 init、dispatch 或框架子任务中。

#### MODULE_STOPPING

##### 错误码/代码

MODULE_STOPPING

##### 行为与约束

当前调用方的 VM 正在关闭、已经 CLOSED/FAILED，或框架进程正在关闭。

### 限制与注意

- 先在文件顶层执行 local module = require "ws.module" 取得 API；顶层只保存引用，实际操作放在 init、dispatch 或已调度任务中。
- 下面的错误通过 Lua error 抛出，除非该条明确说明为 nil, error 返回；需要恢复处理时使用 pcall。
- 没有参数。实例名称是公开地址，不能用它判断某次旧 RPC 是否属于重启后的世代；RPC 世代校验由框架处理。

### 具体示例

#### Lua兼容片段：在启动任务中打印当前身份

##### 标题

Lua兼容片段：在启动任务中打印当前身份

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local module = require "ws.module"
return {
    init = function()
        print("current instance:", module.self())
    end,
}
```

### 实现来源

src/runtime.c

### 源码溯源

- `src/runtime.c`；SHA-256 `b703391525cdf163a20e110808c5229cec9cafed13e8ee80ed949017ede1e58e`；[实现归属](http://127.0.0.1:8770/p/ws/?node=runtime)。


---

## module.stats

实现状态：**implemented**；契约来源：`docs/api/data/module.json`，条目 `module-stats`。

### 名称

module.stats

### 完整签名

module.stats() → statistics

### 分类

实例身份与诊断

### 用途

取得当前框架进程的消息、实例和 Call 对象统计。

### 行为与约束

- 直接生成一张本地普通 table，不经过 MQ、不挂起。所有字段都是进程范围，不仅是当前 module。
- 这是诊断快照，不保持后续实时更新；不会清零累计计数或触发 GC。

### 实现状态

implemented

### 适用语言/范围

Lua

### 参数



### 返回值

#### statistics

##### 名称

statistics

##### 类型

table

##### 行为与约束

本次查询的进程统计副本。

#### statistics.messages_accepted

##### 名称

statistics.messages_accepted

##### 类型

integer

##### 行为与约束

累计成功接纳的业务消息数，包括 send 事件和 call 请求；接纳失败不计入，共享数据直接读取不产生该计数。

#### statistics.rpcs_started

##### 名称

statistics.rpcs_started

##### 类型

integer

##### 行为与约束

累计成功接纳并进入等待的 RPC 次数；失败于投递前的调用不计入。

#### statistics.instances

##### 名称

statistics.instances

##### 类型

integer

##### 行为与约束

保留的 module 实例记录总数，包括停止/失败记录；不是仅活动 VM 数。

#### statistics.live_calls

##### 名称

statistics.live_calls

##### 类型

integer

##### 行为与约束

仍未实际释放的原生 Call 记录数量，可能包含已结算但处理器/调用方尚持有的对象；不等于待响应 Session 数。

### 失败方式

#### PREPARE_EFFECT_FORBIDDEN

##### 错误码/代码

PREPARE_EFFECT_FORBIDDEN

##### 行为与约束

在业务源码加载/准备期间调用 ws.module 的操作会抛出此错误。把操作放在 init、dispatch 或框架子任务中。

#### MODULE_STOPPING

##### 错误码/代码

MODULE_STOPPING

##### 行为与约束

当前调用方的 VM 正在关闭、已经 CLOSED/FAILED，或框架进程正在关闭。

### 限制与注意

- 先在文件顶层执行 local module = require "ws.module" 取得 API；顶层只保存引用，实际操作放在 init、dispatch 或已调度任务中。
- 下面的错误通过 Lua error 抛出，除非该条明确说明为 nil, error 返回；需要恢复处理时使用 pcall。
- 没有参数。统计不是内存完整持有图；当前 API 不提供逐 Task、共享数据 Lease 关联链或跨进程统计。

### 具体示例

#### Lua兼容片段：查看进程级计数

##### 标题

Lua兼容片段：查看进程级计数

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local module = require "ws.module"
return {
    init = function()
        local s = module.stats()
        print("accepted", s.messages_accepted, "RPCs", s.rpcs_started)
        print("instances", s.instances, "live calls", s.live_calls)
    end,
}
```

### 实现来源

src/runtime.c

### 源码溯源

- `src/runtime.c`；SHA-256 `b703391525cdf163a20e110808c5229cec9cafed13e8ee80ed949017ede1e58e`；[实现归属](http://127.0.0.1:8770/p/ws/?node=runtime)。


---

## module.status

实现状态：**implemented**；契约来源：`docs/api/data/module.json`，条目 `module-status`。

### 名称

module.status

### 完整签名

module.status([instance_name]) → info | nil

### 分类

实例身份与诊断

### 用途

查询一个精确实例的当前状态和计数。

### 行为与约束

- 省略名称或传 nil 时查询当前实例。该查询直接读取框架元数据，不通过 MQ，也不会挂起。
- 参数被作为精确名称查找；它不会对裸多例定义名执行负载选择。不存在的名称返回 nil，包括通常没有精确记录的裸多例名。

### 实现状态

implemented

### 适用语言/范围

Lua

### 参数

#### instance_name

##### 名称

instance_name

##### 类型

string | nil

##### 必填

false

##### 行为与约束

精确实例名，如 config 或 room#17；省略时为当前实例。

##### 默认值

当前 module.self()

### 返回值

#### info

##### 名称

info

##### 类型

table | nil

##### 行为与约束

不存在时 nil；存在时返回一次查询生成的本地普通 table。

#### info.name

##### 名称

info.name

##### 类型

string

##### 行为与约束

精确实例完整名称。

#### info.state

##### 名称

info.state

##### 类型

string

##### 行为与约束

CREATED、LOADING、STARTING、READY、QUIESCING、CLOSED 或 FAILED。

#### info.incarnation

##### 名称

info.incarnation

##### 类型

integer

##### 行为与约束

该名称最近一次 VM 运行世代；重建后变化，仅作诊断，不作业务路由地址。

#### info.active

##### 名称

info.active

##### 类型

integer

##### 行为与约束

该实例仍存活的框架任务数，包含启动、消息、子任务和已挂起任务。

#### info.queued

##### 名称

info.queued

##### 类型

integer

##### 行为与约束

实例 MQ 待处理消息数，不包含定义级组 MQ 或已领取任务。

#### info.sessions

##### 名称

info.sessions

##### 类型

integer

##### 行为与约束

该实例作为请求方仍在等待响应的 RPC 数量；不等于所有尚未释放的 Call 对象数。

#### info.restart_pending

##### 名称

info.restart_pending

##### 类型

boolean

##### 行为与约束

是否有未完成重启：包含自动退避等待、后台源码准备、切换提交及新VM的STARTING。准备时旧state可仍为READY；完成到READY/FAILED或取消后为false。

#### info.restart_error

##### 名称

info.restart_error

##### 类型

string|nil

##### 行为与约束

最近重启准备/新VM启动失败或取消说明，最多2047字节；无错时nil。接纳新请求和新VM进入READY时清空；准备失败可同时state=READY，表示仍在运行旧VM。

#### info.shutdown_pending

##### 名称

info.shutdown_pending

##### 类型

boolean

##### 行为与约束

是否正在执行旧VM的关闭回调；此时为QUIESCING，不接纳新业务，不允许重复启动/重启。回调结束、失败或超时并完成旧VM清理后为false。

#### info.shutdown_error

##### 名称

info.shutdown_error

##### 类型

string|nil

##### 行为与约束

最近一次关闭回调报错/超时或关闭清理异常，最多2047字节；没有时nil。下一次关闭尝试开始时清空，新VM成功进入READY仍保留该诊断。此错误按约定不阻止强制旧关后的新实例启动。

### 失败方式

#### PREPARE_EFFECT_FORBIDDEN

##### 错误码/代码

PREPARE_EFFECT_FORBIDDEN

##### 行为与约束

在业务源码加载/准备期间调用 ws.module 的操作会抛出此错误。把操作放在 init、dispatch 或框架子任务中。

#### MODULE_STOPPING

##### 错误码/代码

MODULE_STOPPING

##### 行为与约束

当前调用方的 VM 正在关闭、已经 CLOSED/FAILED，或框架进程正在关闭。

#### INVALID_MODULE_NAME / Lua 参数错误

##### 错误码/代码

INVALID_MODULE_NAME / Lua 参数错误

##### 行为与约束

显式名称格式或类型不合法。

### 限制与注意

- 先在文件顶层执行 local module = require "ws.module" 取得 API；顶层只保存引用，实际操作放在 init、dispatch 或已调度任务中。
- 下面的错误通过 Lua error 抛出，除非该条明确说明为 nil, error 返回；需要恢复处理时使用 pcall。
- 返回表是本次查询结果，之后不会自动刷新；再次查询才能得到最新数据。
- 本接口没有把 FAILED 自动转换为重启成功；结合 state 与 incarnation 判断监督状态。
- 判断重启完成需同时观察restart_pending、restart_error、state与incarnation；返回名称或旧VM仍READY都不是新代码已经生效的证明。

### 具体示例

#### Lua兼容片段：查看当前实例与精确 room 状态

##### 标题

Lua兼容片段：查看当前实例与精确 room 状态

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local module = require "ws.module"
return {
    init = function()
        local own = module.status()
        print(own.name, own.state, own.incarnation)
        local room = module.status("room#17")
        if room then print(room.state, room.active, room.queued) end
    end,
}
```

### 实现来源

src/runtime.c

### 源码溯源

- `src/runtime.c`；SHA-256 `b703391525cdf163a20e110808c5229cec9cafed13e8ee80ed949017ede1e58e`；[实现归属](http://127.0.0.1:8770/p/ws/?node=runtime)。


---

## module.list

实现状态：**implemented**；契约来源：`docs/api/data/module.json`，条目 `module-list`。

### 名称

module.list

### 完整签名

module.list(definition_name) → instance_names

### 分类

实例身份与诊断

### 用途

列出定义下保留的全部实例名称。

### 行为与约束

- 返回当前框架进程中该定义的完整实例名称数组。包括 READY、启动中、停止中以及保留的 CLOSED/FAILED 记录，不仅是可接纳业务的实例。
- 定义名不存在时返回空数组，不创建定义或实例。

### 实现状态

implemented

### 适用语言/范围

Lua

### 参数

#### definition_name

##### 名称

definition_name

##### 类型

string

##### 必填

true

##### 行为与约束

定义名，例如 room；不是某个 room#17 实例名。

### 返回值

#### instance_names

##### 名称

instance_names

##### 类型

string[]

##### 行为与约束

本地普通数组，按当前实例记录的创建顺序列出完整名称；不存在则为空。

### 失败方式

#### PREPARE_EFFECT_FORBIDDEN

##### 错误码/代码

PREPARE_EFFECT_FORBIDDEN

##### 行为与约束

在业务源码加载/准备期间调用 ws.module 的操作会抛出此错误。把操作放在 init、dispatch 或框架子任务中。

#### MODULE_STOPPING

##### 错误码/代码

MODULE_STOPPING

##### 行为与约束

当前调用方的 VM 正在关闭、已经 CLOSED/FAILED，或框架进程正在关闭。

#### INVALID_MODULE_NAME / Lua 参数错误

##### 错误码/代码

INVALID_MODULE_NAME / Lua 参数错误

##### 行为与约束

定义名类型或字符串格式错误。

### 限制与注意

- 先在文件顶层执行 local module = require "ws.module" 取得 API；顶层只保存引用，实际操作放在 init、dispatch 或已调度任务中。
- 下面的错误通过 Lua error 抛出，除非该条明确说明为 nil, error 返回；需要恢复处理时使用 pcall。
- 这是一次查询副本；之后 spawn/stop/restart 不会修改已返回的数组。
- 列表不提供集群范围枚举，当前仅限一个框架进程。

### 具体示例

#### Lua兼容片段：逐个查询 room 实例

##### 标题

Lua兼容片段：逐个查询 room 实例

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local module = require "ws.module"
return {
    init = function()
        for _, name in ipairs(module.list("room")) do
            local info = module.status(name)
            print(name, info.state)
        end
    end,
}
```

### 实现来源

src/runtime.c

### 源码溯源

- `src/runtime.c`；SHA-256 `b703391525cdf163a20e110808c5229cec9cafed13e8ee80ed949017ede1e58e`；[实现归属](http://127.0.0.1:8770/p/ws/?node=runtime)。


---

## module.now_ms

实现状态：**implemented**；契约来源：`docs/api/data/module.json`，条目 `module-now-ms`。

### 名称

module.now_ms

### 完整签名

module.now_ms() -> milliseconds

### 分类

实例身份与诊断

### 用途

读取框架单调时钟的毫秒值。

### 行为与约束

- 适用于总期限与耗时计算；不是 Unix 时间，不能转换为日期。调试器暂停期间不计入该时钟，与框架 sleep/RPC 超时采用相同基准。

### 实现状态

implemented

### 适用语言/范围

Lua

### 参数



### 返回值

#### milliseconds

##### 名称

milliseconds

##### 类型

integer

##### 行为与约束

进程内单调毫秒值，仅比较同一 Runtime 中的差值。

### 失败方式

#### PREPARE_EFFECT_FORBIDDEN / MODULE_STOPPING

##### 错误码/代码

PREPARE_EFFECT_FORBIDDEN / MODULE_STOPPING

##### 行为与约束

源码准备期或关闭期间不可调用。

### 限制与注意

- 即时读取，不 yield；返回独立快照。

### 具体示例

#### Lua兼容片段：在 managed 任务中读取

##### 标题

Lua兼容片段：在 managed 任务中读取

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local module = require("ws.module")
return {init=function() print(module.now_ms()) end}
```

### 实现来源

src/runtime.c

### 源码溯源

- `src/runtime.c`；SHA-256 `b703391525cdf163a20e110808c5229cec9cafed13e8ee80ed949017ede1e58e`；[实现归属](http://127.0.0.1:8770/p/ws/?node=runtime)。


---

## module.caller

实现状态：**implemented**；契约来源：`docs/api/data/module.json`，条目 `module-caller`。

### 名称

module.caller

### 完整签名

module.caller() -> info

### 分类

实例身份与诊断

### 用途

取得当前 RPC 的真实来源名称和 VM 世代。

### 行为与约束

- 仅由 module.call/call_timeout 接纳的请求任务返回来源；启动、管理脚本、单向消息和 spawn_child 子任务返回 nil。字段由宿主提供，不读取业务请求中的名称，子任务不继承父请求身份。
- 来源名称与 incarnation 用于对特定实例世代授权；来源重启后旧请求仍保留旧世代。不要仅凭请求 table、peer.host 或 module 名称授予权限。

### 实现状态

implemented

### 适用语言/范围

Lua

### 参数



### 返回值

#### info

##### 名称

info

##### 类型

table|nil

##### 行为与约束

真实 RPC 来源，无 RPC 上下文为 nil。

#### info.name

##### 名称

info.name

##### 类型

string

##### 行为与约束

发起方精确实例名。

#### info.incarnation

##### 名称

info.incarnation

##### 类型

integer

##### 行为与约束

发起时 VM 世代。

### 失败方式

#### PREPARE_EFFECT_FORBIDDEN / MODULE_STOPPING

##### 错误码/代码

PREPARE_EFFECT_FORBIDDEN / MODULE_STOPPING

##### 行为与约束

源码准备期或关闭期间不可调用。

#### NO_MANAGED_TASK

##### 错误码/代码

NO_MANAGED_TASK

##### 行为与约束

调用来自普通Lua coroutine等未受框架管理的执行上下文；仅managed启动、消息或子任务可以查询RPC上下文。

### 限制与注意

- 即时读取，不 yield；返回独立快照。

### 具体示例

#### Lua兼容片段：在 managed 任务中读取

##### 标题

Lua兼容片段：在 managed 任务中读取

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local module = require("ws.module")
return {dispatch=function() local who=module.caller(); return who end}
```

### 实现来源

src/runtime.c

### 源码溯源

- `src/runtime.c`；SHA-256 `b703391525cdf163a20e110808c5229cec9cafed13e8ee80ed949017ede1e58e`；[实现归属](http://127.0.0.1:8770/p/ws/?node=runtime)。


