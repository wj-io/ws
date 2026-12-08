# 具名实例、MQ 与生命周期：协程与调度

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `module.sleep` — 挂起当前框架任务至指定毫秒延迟到期。（implemented）
- `module.spawn_child` — 在当前 VM 中创建一个独立调度的子任务。（implemented）

---

## module.sleep

实现状态：**implemented**；契约来源：`docs/api/data/module.json`，条目 `module-sleep`。

### 名称

module.sleep

### 完整签名

module.sleep(delay_ms)

### 分类

协程与调度

### 用途

挂起当前框架任务至指定毫秒延迟到期。

### 行为与约束

- 使用单调时钟记录唤醒期限，不阻塞 worker 线程等待；同一 VM 的其他任务也可在这段时间执行。
- 唤醒后从原调用栈继续。sleep(0) 也会让出当前任务，在后续调度中恢复。

### 实现状态

implemented

### 适用语言/范围

Lua

### 参数

#### delay_ms

##### 名称

delay_ms

##### 类型

integer

##### 必填

true

##### 行为与约束

非负整数，单位毫秒；表示最早可恢复时间，实际恢复受调度和其它任务影响。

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

#### NO_MANAGED_TASK

##### 错误码/代码

NO_MANAGED_TASK

##### 行为与约束

只能从框架调度的任务调用。

#### NOT_YIELDABLE

##### 错误码/代码

NOT_YIELDABLE

##### 行为与约束

当前 C 调用边界不允许让出，且在改变任务等待状态前拒绝。

#### Lua 参数错误

##### 错误码/代码

Lua 参数错误

##### 行为与约束

delay_ms 为负数或不是可接受的整数。

### 限制与注意

- 先在文件顶层执行 local module = require "ws.module" 取得 API；顶层只保存引用，实际操作放在 init、dispatch 或已调度任务中。
- 下面的错误通过 Lua error 抛出，除非该条明确说明为 nil, error 返回；需要恢复处理时使用 pcall。
- 没有正常返回值。延迟是最早可恢复时间，不是硬实时定时保证；长 Lua 循环或阻塞 C 调用仍会拖住 worker。

### 具体示例

#### Lua兼容片段：等待 10 ms 后继续同一任务

##### 标题

Lua兼容片段：等待 10 ms 后继续同一任务

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local module = require "ws.module"
return {
    init = function()
        print("before")
        module.sleep(10)
        print("after")
    end,
}
```

### 实现来源

src/runtime.c

### 源码溯源

- `src/runtime.c`；SHA-256 `b703391525cdf163a20e110808c5229cec9cafed13e8ee80ed949017ede1e58e`；[实现归属](http://127.0.0.1:8770/p/ws/?node=runtime)。


---

## module.spawn_child

实现状态：**implemented**；契约来源：`docs/api/data/module.json`，条目 `module-spawn-child`。

### 名称

module.spawn_child

### 完整签名

module.spawn_child(fn, ...) → task_id

### 分类

协程与调度

### 用途

在当前 VM 中创建一个独立调度的子任务。

### 行为与约束

- 创建新的框架 coroutine，但不创建 module、实例编号或 VM；子任务计入当前实例的 max_active 额度。
- 函数及参数保留本 VM 中的真实 Lua 引用，不经过跨 VM codec；table 别名、函数和 userdata 身份保持，中间及末尾 nil 保留。

### 实现状态

implemented

### 适用语言/范围

Lua

### 参数

#### fn

##### 名称

fn

##### 类型

function

##### 必填

true

##### 行为与约束

子任务入口函数；可捕获当前 VM 的 upvalue。

#### ...

##### 名称

...

##### 类型

LuaValue...

##### 必填

false

##### 行为与约束

原样传给 fn 的本地 Lua 参数，最多 65535 个；允许同 VM 函数、userdata 等无需跨 VM 传输的值。

### 返回值

#### task_id

##### 名称

task_id

##### 类型

integer

##### 行为与约束

框架内部任务标识，用于诊断；不是 module 地址，不提供 join/cancel 能力。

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

#### BACKPRESSURE: tasks

##### 错误码/代码

BACKPRESSURE: tasks

##### 行为与约束

当前实例已达到 max_active 任务预算。

#### TOO_MANY_ARGUMENTS

##### 错误码/代码

TOO_MANY_ARGUMENTS

##### 行为与约束

除函数外的参数个数超过 65535。

#### OUT_OF_MEMORY

##### 错误码/代码

OUT_OF_MEMORY

##### 行为与约束

无法构建任务/协程或增长参数栈。

#### Lua 参数错误

##### 错误码/代码

Lua 参数错误

##### 行为与约束

fn 不是函数。

### 限制与注意

- 先在文件顶层执行 local module = require "ws.module" 取得 API；顶层只保存引用，实际操作放在 init、dispatch 或已调度任务中。
- 下面的错误通过 Lua error 抛出，除非该条明确说明为 nil, error 返回；需要恢复处理时使用 pcall。
- 本函数返回后，子任务由调度器执行，不 inline 调用 fn。父任务需要 yield/返回，worker 才能继续执行新任务。
- 当前没有 join API，子任务的正常返回值会被丢弃；可用共享的本 VM table 或业务消息显式协调。
- 子任务未处理错误会被运行时报告；不是自动重启整个 module 的默认条件。

### 具体示例

#### Lua兼容片段：子任务保留本地 table 身份

##### 标题

Lua兼容片段：子任务保留本地 table 身份

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local module = require "ws.module"
return {
    init = function()
        local state = {done = false}
        local id = module.spawn_child(function(s)
            s.answer = 42
            s.done = true
        end, state)
        while not state.done do module.sleep(0) end
        print(id, state.answer)
    end,
}
```

### 实现来源

src/runtime.c

### 源码溯源

- `src/runtime.c`；SHA-256 `b703391525cdf163a20e110808c5229cec9cafed13e8ee80ed949017ede1e58e`；[实现归属](http://127.0.0.1:8770/p/ws/?node=runtime)。


