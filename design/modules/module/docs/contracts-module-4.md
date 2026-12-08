# 具名实例、MQ 与生命周期：队列消费

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `module.resume_consumer` — 恢复当前实例领取/执行新的消费消息。（implemented）
- `module.pause_consumer` — 暂停当前实例开始新的消费者任务。（implemented）
- `module.consume` — 为当前实例登记 pull 消费处理器及并发领取额度。（implemented）

---

## module.resume_consumer

实现状态：**implemented**；契约来源：`docs/api/data/module.json`，条目 `module-resume-consumer`。

### 名称

module.resume_consumer

### 完整签名

module.resume_consumer()

### 分类

队列消费

### 用途

恢复当前实例领取/执行新的消费消息。

### 行为与约束

- 清除当前实例 paused 标记。恢复后仍须满足 READY、已登记 handler、可用 credit 和实例任务预算，才能由调度器领取。
- 本函数不 inline 执行 handler；它不创建消费者登记，也不重试已经结束/失败的请求。

### 实现状态

implemented

### 适用语言/范围

Lua

### 参数



### 返回值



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
- 没有参数和正常返回值。未登记 consume 时，仅清除暂停标记不会产生可用 handler。
- 调用仅作用于当前实例；不会恢复同定义下的其他编号实例。

### 具体示例

#### Lua兼容片段：在当前实例任务中结束维护暂停

##### 标题

Lua兼容片段：在当前实例任务中结束维护暂停

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local module = require "ws.module"
return {
    init = function()
        module.consume {handler = function(command) return command end}
        module.pause_consumer()
        module.sleep(10)
        module.resume_consumer()
    end,
}
```

### 实现来源

src/runtime.c

### 源码溯源

- `src/runtime.c`；SHA-256 `b703391525cdf163a20e110808c5229cec9cafed13e8ee80ed949017ede1e58e`；[实现归属](http://127.0.0.1:8770/p/ws/?node=runtime)。


---

## module.pause_consumer

实现状态：**implemented**；契约来源：`docs/api/data/module.json`，条目 `module-pause-consumer`。

### 名称

module.pause_consumer

### 完整签名

module.pause_consumer()

### 分类

队列消费

### 用途

暂停当前实例开始新的消费者任务。

### 行为与约束

- 设置当前实例 paused 标记。pull 组队列和精确实例 MQ 中尚未开始的消费消息暂不由该实例处理。
- 已经领取/开始的 handler 继续运行，允许完成或从已有 RPC/sleep 恢复；暂停不撤销业务效果，也不归还它仍占用的 credit。

### 实现状态

implemented

### 适用语言/范围

Lua

### 参数



### 返回值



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
- 没有参数和正常返回值。不暂停整个 VM，也不阻止普通框架子任务或在途完成处理。
- 暂停后新消息仍可在容量允许时被队列接纳；暂停不是关闭接纳入口，排队 RPC 仍可能超时。
- 如果所有消费者都暂停且没有任何可运行任务/期限，本轮执行器可能报告无法推进；请明确安排恢复或停机流程。

### 具体示例

#### Lua兼容片段：暂停领取，并用本 VM 子任务恢复

##### 标题

Lua兼容片段：暂停领取，并用本 VM 子任务恢复

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local module = require "ws.module"
return {
    init = function()
        module.consume {handler = function(command) return command end}
        module.pause_consumer()
        module.spawn_child(function()
            module.sleep(10)
            module.resume_consumer()
        end)
    end,
}
```

### 实现来源

src/runtime.c

### 源码溯源

- `src/runtime.c`；SHA-256 `b703391525cdf163a20e110808c5229cec9cafed13e8ee80ed949017ede1e58e`；[实现归属](http://127.0.0.1:8770/p/ws/?node=runtime)。


---

## module.consume

实现状态：**implemented**；契约来源：`docs/api/data/module.json`，条目 `module-consume`。

### 名称

module.consume

### 完整签名

module.consume(options)

### 分类

队列消费

### 用途

为当前实例登记 pull 消费处理器及并发领取额度。

### 行为与约束

- 在 routing.mode="pull" 的定义下，实例 READY 且未暂停、有 credit 时主动领取定义级组 MQ 工作。精确 # 请求仍留在实例 MQ，也通过本实例的消费 handler 处理并受暂停/credit 限制。
- 重复登记替换后续领取使用的 handler 和额度，并清除暂停标记；已领取任务拥有自己的 handler 引用，不因重注册而换成新函数。

### 实现状态

implemented

### 适用语言/范围

Lua

### 参数

#### options

##### 名称

options

##### 类型

table

##### 必填

true

##### 行为与约束

消费者登记选项；必须提供 handler，其余字段见下方 options.*，未知字段拒绝。

#### options.protocol

##### 名称

options.protocol

##### 类型

string

##### 必填

false

##### 行为与约束

消费协议；当前仅支持 "lua"。

##### 默认值

"lua"

#### options.handler

##### 名称

options.handler

##### 类型

function

##### 必填

true

##### 行为与约束

处理函数 handler(command, ...)；参数来自消息 payload，返回值用于 REQUEST 自动回复，EVENT 返回值被丢弃。

#### options.max_inflight

##### 名称

options.max_inflight

##### 类型

integer

##### 必填

false

##### 行为与约束

该实例同时存活的消费者任务上限，包含已挂起任务；合法范围 1..当前定义 max_active。

##### 默认值

1

### 返回值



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

#### UNSUPPORTED_PROTOCOL

##### 错误码/代码

UNSUPPORTED_PROTOCOL

##### 行为与约束

消费协议不是 lua。

#### INVALID_CONSUMER_CREDIT

##### 错误码/代码

INVALID_CONSUMER_CREDIT

##### 行为与约束

max_inflight 小于1或大于定义 max_active。

#### Lua 参数错误

##### 错误码/代码

Lua 参数错误

##### 行为与约束

options/handler 或字段类型不符合要求。

### 限制与注意

- 先在文件顶层执行 local module = require "ws.module" 取得 API；顶层只保存引用，实际操作放在 init、dispatch 或已调度任务中。
- 下面的错误通过 Lua error 抛出，除非该条明确说明为 nil, error 返回；需要恢复处理时使用 pcall。
- 没有正常返回值。通常在 init 中登记，init 成功后框架开始领取；登记操作不会在 STARTING 状态提前执行业务。
- 只有 pull 模式的分发路径使用该登记；push 模式仍按入口 dispatch 处理消息。
- max_inflight 不是新 worker 数量；同一 VM 仍串行进入，任务通过协作等待交错执行。
- 已领取工作不因超时/失败自动重投；组容量在已领任务真正结束后才返还。
- 当前没有 batch_size、ack、lease 或持久队列 API。

### 具体示例

#### Lua兼容片段：登记一个最多4个在途任务的消费者

##### 标题

Lua兼容片段：登记一个最多4个在途任务的消费者

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local module = require "ws.module"
-- 启动配置中，该定义需设置 routing = {mode = "pull"}。
local function handle(command, value)
    assert(command == "double")
    return value * 2
end
return {
    init = function()
        module.consume {protocol = "lua", handler = handle, max_inflight = 4}
    end,
}
```

### 实现来源

src/runtime.c

### 源码溯源

- `src/runtime.c`；SHA-256 `b703391525cdf163a20e110808c5229cec9cafed13e8ee80ed949017ede1e58e`；[实现归属](http://127.0.0.1:8770/p/ws/?node=runtime)。


