# 具名实例、MQ 与生命周期：消息与 RPC

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `module.send` — 投递单向事件，只确认框架是否接纳。（implemented）
- `module.call` — 投递一个请求并挂起当前框架任务，等待目标处理器的自动回复。（implemented）
- `module.call_timeout` — 使用本次指定的毫秒超时发起 RPC。（implemented）

---

## module.send

实现状态：**implemented**；契约来源：`docs/api/data/module.json`，条目 `module-send`。

### 名称

module.send

### 完整签名

module.send(target, protocol, ...) → true | nil, error

### 分类

消息与 RPC

### 用途

投递单向事件，只确认框架是否接纳。

### 行为与约束

- 成功接纳后立即返回 true，不等待目标执行，不创建 RPC Session，也不接收目标返回值。成功接纳后 payload 归框架所有。
- 精确目标和 push/pull 组的选择规则与 module.call 相同。输入格式错误仍然抛 Lua 错误；路由和容量接纳拒绝返回 nil, error 字符串。
- ByteBuf参数/返回值通过进程内不可变sidecar pin跨VM零负载复制；目标获得只读包装，来源后续修改COW。发送者close或VM重启不撤销已接纳快照，目标可独立close；普通表仍复制，其他userdata（含socket）拒绝。

### 实现状态

implemented

### 适用语言/范围

Lua

### 参数

#### target

##### 名称

target

##### 类型

string

##### 必填

true

##### 行为与约束

业务目标。单例可用 config；多例可用精确名称room#17/worker-east，或未被自定义实例同名占用的定义名room 让框架按该定义的 push/pull 配置分配。必须是非空、不含 NUL、少于 128 字节的字符串。

#### protocol

##### 名称

protocol

##### 类型

string

##### 必填

true

##### 行为与约束

消息协议；当前仅支持 "lua"。

#### ...

##### 名称

...

##### 类型

CodecValue...

##### 必填

false

##### 行为与约束

传给目标处理器的参数。lua 协议通常把第一个参数用作 command，框架不强制命令名称。允许 nil、boolean、整数、有限浮点、二进制字符串及无环普通 table；table 键限字符串/整数。实参数量和中间、末尾 nil 保留。

### 返回值

#### accepted

##### 名称

accepted

##### 类型

true | nil

##### 行为与约束

true 表示已经接纳；nil 表示尚未接纳，可查看第二个返回值。

#### error

##### 名称

error

##### 类型

string | nil

##### 行为与约束

仅接纳失败时提供，例如 BACKPRESSURE、NO_INSTANCE、MODULE_NOT_READY、NO_AVAILABLE_INSTANCE。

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

目标/协议类型或名称格式错误，直接抛错。

#### UNSUPPORTED_PROTOCOL

##### 错误码/代码

UNSUPPORTED_PROTOCOL

##### 行为与约束

协议不是 lua，直接抛错。

#### BAD_PAYLOAD

##### 错误码/代码

BAD_PAYLOAD

##### 行为与约束

输入值不符合跨 VM 数据格式，直接抛错。

#### OUT_OF_MEMORY

##### 错误码/代码

OUT_OF_MEMORY

##### 行为与约束

无法创建原生消息，直接抛错。

### 限制与注意

- 先在文件顶层执行 local module = require "ws.module" 取得 API；顶层只保存引用，实际操作放在 init、dispatch 或已调度任务中。
- 下面的错误通过 Lua error 抛出，除非该条明确说明为 nil, error 返回；需要恢复处理时使用 pcall。
- 不需要等待当前处理器，因此本函数本身不 yield；仍受加载期和关闭期限制。
- true 不是业务成功确认；目标的 EVENT 处理器异常不会通过返回值发给发送者。
- 被接纳的单向事件不会仅因发送者退出而自动取消。
- 对已接纳事件进行应用重试可能重复业务效果；框架不承诺恰好一次。
- max_payload与MQ预算包含编码元数据、sidecar描述符和ByteBuf可读逻辑长度；接纳拒绝/超时/取消/队列清理/解码OOM释放对应pin。零拷贝仍占原生pool和owner预算。
- 自定义实例名称由module.start登记；精确自定义名优先于同名Definition的组路由，名称不存在不会猜测所属定义或回退其它实例。

### 具体示例

#### Lua兼容片段：检查接纳结果

##### 标题

Lua兼容片段：检查接纳结果

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local module = require "ws.module"
return {
    init = function()
        local accepted, err = module.send("room#17", "lua", "notify", {text = "hello"})
        if not accepted then
            print("not accepted:", err)
        end
    end,
}
```

### 实现来源

src/runtime.c

### 源码溯源

- `src/runtime.c`；SHA-256 `b703391525cdf163a20e110808c5229cec9cafed13e8ee80ed949017ede1e58e`；[实现归属](http://127.0.0.1:8770/p/ws/?node=runtime)。


---

## module.call

实现状态：**implemented**；契约来源：`docs/api/data/module.json`，条目 `module-call`。

### 名称

module.call

### 完整签名

module.call(target, protocol, ...) → ...

### 分类

消息与 RPC

### 用途

投递一个请求并挂起当前框架任务，等待目标处理器的自动回复。

### 行为与约束

- 先登记等待与 Session，再尝试接纳请求；接纳失败抛错且不会遗留等待。成功接纳后当前 coroutine 让出，worker 可执行其他任务。
- 请求处理器正常返回时，框架把返回值按数据编码传回调用方；响应恢复原来的调用栈，不重新进入 dispatch。返回值数量及 nil 位置保持。
- ByteBuf参数/返回值通过进程内不可变sidecar pin跨VM零负载复制；目标获得只读包装，来源后续修改COW。发送者close或VM重启不撤销已接纳快照，目标可独立close；普通表仍复制，其他userdata（含socket）拒绝。

### 实现状态

implemented

### 适用语言/范围

Lua

### 参数

#### target

##### 名称

target

##### 类型

string

##### 必填

true

##### 行为与约束

业务目标。单例可用 config；多例可用精确名称room#17/worker-east，或未被自定义实例同名占用的定义名room 让框架按该定义的 push/pull 配置分配。必须是非空、不含 NUL、少于 128 字节的字符串。

#### protocol

##### 名称

protocol

##### 类型

string

##### 必填

true

##### 行为与约束

消息协议；当前仅支持 "lua"。

#### ...

##### 名称

...

##### 类型

CodecValue...

##### 必填

false

##### 行为与约束

传给目标处理器的参数。lua 协议通常把第一个参数用作 command，框架不强制命令名称。允许 nil、boolean、整数、有限浮点、二进制字符串及无环普通 table；table 键限字符串/整数。实参数量和中间、末尾 nil 保留。

### 返回值

#### ...

##### 名称

...

##### 类型

CodecValue...

##### 行为与约束

目标 dispatch/consumer handler 的返回值；处理或传输格式失败时抛错误，没有成功/失败布尔前缀。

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

调用发生在普通用户 coroutine 等非框架任务中。

#### NOT_YIELDABLE

##### 错误码/代码

NOT_YIELDABLE

##### 行为与约束

当前跨越不允许 yield 的 C 调用边界，例如 table.sort 比较器；请求在投递前被拒绝。

#### INVALID_MODULE_NAME / Lua 参数错误

##### 错误码/代码

INVALID_MODULE_NAME / Lua 参数错误

##### 行为与约束

目标/协议不是字符串、目标为空、过长或含 NUL，或参数类型不符合当前函数要求。

#### UNSUPPORTED_PROTOCOL

##### 错误码/代码

UNSUPPORTED_PROTOCOL

##### 行为与约束

protocol 不是 "lua"。

#### BAD_PAYLOAD

##### 错误码/代码

BAD_PAYLOAD

##### 行为与约束

参数或响应含不可跨 VM 的值、循环/metatable、非有限数字，或编码深度/节点数/大小超过限制。

#### BACKPRESSURE

##### 错误码/代码

BACKPRESSURE

##### 行为与约束

调用方 Session 额度耗尽，或精确实例/组 MQ 容量不足；目标的 payload 容量限制也可能产生接纳拒绝。

#### NO_INSTANCE / INVALID_INSTANCE_NUMBER

##### 错误码/代码

NO_INSTANCE / INVALID_INSTANCE_NUMBER

##### 行为与约束

精确目标不存在，或 #编号不是合法规范正整数。

#### MODULE_NOT_READY

##### 错误码/代码

MODULE_NOT_READY

##### 行为与约束

精确目标还在启动、停止或重建，尚不能接纳新的业务请求。

#### NO_AVAILABLE_INSTANCE

##### 错误码/代码

NO_AVAILABLE_INSTANCE

##### 行为与约束

push 组当前没有 READY 且可接纳该请求的实例。

#### TIMEOUT

##### 错误码/代码

TIMEOUT

##### 行为与约束

本地等待超时；不表示对方业务没有执行，也不自动重试或撤销已执行效果。

#### HANDLER_ERROR

##### 错误码/代码

HANDLER_ERROR

##### 行为与约束

目标处理器抛出错误；非字符串错误对象会报告为框架可传递的错误。

#### MODULE_RESTARTED / MODULE_STOPPED / RUNTIME_CLOSED

##### 错误码/代码

MODULE_RESTARTED / MODULE_STOPPED / RUNTIME_CLOSED

##### 行为与约束

已绑定的目标世代退出，或运行时关闭，请求由框架以终态错误结算。

#### OUT_OF_MEMORY / SESSION_EXHAUSTED

##### 错误码/代码

OUT_OF_MEMORY / SESSION_EXHAUSTED

##### 行为与约束

原生请求/任务资源不足，或 Session 标识空间耗尽。

### 限制与注意

- 先在文件顶层执行 local module = require "ws.module" 取得 API；顶层只保存引用，实际操作放在 init、dispatch 或已调度任务中。
- 下面的错误通过 Lua error 抛出，除非该条明确说明为 nil, error 返回；需要恢复处理时使用 pcall。
- 当前默认超时来自启动配置 call_timeout_ms，默认 5000 ms；单次覆盖使用 module.call_timeout。
- 接纳成功后绑定具体实例和世代；后续负载变化、重启或超时不会把同一个请求偷偷改投其他实例。
- pull 组请求在领取前尚未绑定消费者；没有就绪消费者时仍可能成功排队，最终由领取或超时决定结果。
- 对同一实例的 call 也走 MQ，并在当前处理器让出后执行新请求；同步内部函数调用直接写普通 Lua 函数调用。
- 目标必须已 READY；init 中对当前仍在 STARTING 的自身调用不会作为同步内部调用执行。
- max_payload与MQ预算包含编码元数据、sidecar描述符和ByteBuf可读逻辑长度；接纳拒绝/超时/取消/队列清理/解码OOM释放对应pin。零拷贝仍占原生pool和owner预算。
- 自定义实例名称由module.start登记；精确自定义名优先于同名Definition的组路由，名称不存在不会猜测所属定义或回退其它实例。

### 具体示例

#### Lua兼容片段：客户端在启动任务中查询已就绪的 room#17

##### 标题

Lua兼容片段：客户端在启动任务中查询已就绪的 room#17

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local module = require "ws.module"
-- 前提：room#17 已启动并进入 READY。
return {
    init = function()
        local ok, result = pcall(module.call, "room#17", "lua", "query", 42)
        if not ok then
            print("query failed:", result)
            return
        end
        print("query result:", result)
    end,
}
```

#### Lua兼容片段：对应目标的处理器

##### 标题

Lua兼容片段：对应目标的处理器

##### 适用语言/范围

lua

##### 错误码/代码

```lua
return {
    dispatch = function(command, id)
        assert(command == "query", "unknown command")
        return { id = id, online = true }
    end,
}
```

### 实现来源

src/runtime.c

### 源码溯源

- `src/runtime.c`；SHA-256 `b703391525cdf163a20e110808c5229cec9cafed13e8ee80ed949017ede1e58e`；[实现归属](http://127.0.0.1:8770/p/ws/?node=runtime)。


---

## module.call_timeout

实现状态：**implemented**；契约来源：`docs/api/data/module.json`，条目 `module-call-timeout`。

### 名称

module.call_timeout

### 完整签名

module.call_timeout(timeout_ms, target, protocol, ...) → ...

### 分类

消息与 RPC

### 用途

使用本次指定的毫秒超时发起 RPC。

### 行为与约束

- 请求、路由、编码和自动回复规则与 module.call 相同；仅以 timeout_ms 替代启动配置的默认超时。
- 超时以单调时钟计量。未领取的排队请求可被移除；已开始/已领取的任务仍可能继续执行，其迟到结果不再唤醒已经结束的等待。
- ByteBuf参数/返回值通过进程内不可变sidecar pin跨VM零负载复制；目标获得只读包装，来源后续修改COW。发送者close或VM重启不撤销已接纳快照，目标可独立close；普通表仍复制，其他userdata（含socket）拒绝。

### 实现状态

implemented

### 适用语言/范围

Lua

### 参数

#### timeout_ms

##### 名称

timeout_ms

##### 类型

integer

##### 必填

true

##### 行为与约束

正整数，单位毫秒。0、负值或非整数会在投递前以 Lua 参数错误拒绝。

#### target

##### 名称

target

##### 类型

string

##### 必填

true

##### 行为与约束

业务目标。单例可用 config；多例可用精确名称room#17/worker-east，或未被自定义实例同名占用的定义名room 让框架按该定义的 push/pull 配置分配。必须是非空、不含 NUL、少于 128 字节的字符串。

#### protocol

##### 名称

protocol

##### 类型

string

##### 必填

true

##### 行为与约束

消息协议；当前仅支持 "lua"。

#### ...

##### 名称

...

##### 类型

CodecValue...

##### 必填

false

##### 行为与约束

传给目标处理器的参数。lua 协议通常把第一个参数用作 command，框架不强制命令名称。允许 nil、boolean、整数、有限浮点、二进制字符串及无环普通 table；table 键限字符串/整数。实参数量和中间、末尾 nil 保留。

### 返回值

#### ...

##### 名称

...

##### 类型

CodecValue...

##### 行为与约束

成功时为目标返回值；失败/超时通过 Lua error 抛出。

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

调用发生在普通用户 coroutine 等非框架任务中。

#### NOT_YIELDABLE

##### 错误码/代码

NOT_YIELDABLE

##### 行为与约束

当前跨越不允许 yield 的 C 调用边界，例如 table.sort 比较器；请求在投递前被拒绝。

#### INVALID_MODULE_NAME / Lua 参数错误

##### 错误码/代码

INVALID_MODULE_NAME / Lua 参数错误

##### 行为与约束

目标/协议不是字符串、目标为空、过长或含 NUL，或参数类型不符合当前函数要求。

#### UNSUPPORTED_PROTOCOL

##### 错误码/代码

UNSUPPORTED_PROTOCOL

##### 行为与约束

protocol 不是 "lua"。

#### BAD_PAYLOAD

##### 错误码/代码

BAD_PAYLOAD

##### 行为与约束

参数或响应含不可跨 VM 的值、循环/metatable、非有限数字，或编码深度/节点数/大小超过限制。

#### BACKPRESSURE

##### 错误码/代码

BACKPRESSURE

##### 行为与约束

调用方 Session 额度耗尽，或精确实例/组 MQ 容量不足；目标的 payload 容量限制也可能产生接纳拒绝。

#### NO_INSTANCE / INVALID_INSTANCE_NUMBER

##### 错误码/代码

NO_INSTANCE / INVALID_INSTANCE_NUMBER

##### 行为与约束

精确目标不存在，或 #编号不是合法规范正整数。

#### MODULE_NOT_READY

##### 错误码/代码

MODULE_NOT_READY

##### 行为与约束

精确目标还在启动、停止或重建，尚不能接纳新的业务请求。

#### NO_AVAILABLE_INSTANCE

##### 错误码/代码

NO_AVAILABLE_INSTANCE

##### 行为与约束

push 组当前没有 READY 且可接纳该请求的实例。

#### TIMEOUT

##### 错误码/代码

TIMEOUT

##### 行为与约束

本地等待超时；不表示对方业务没有执行，也不自动重试或撤销已执行效果。

#### HANDLER_ERROR

##### 错误码/代码

HANDLER_ERROR

##### 行为与约束

目标处理器抛出错误；非字符串错误对象会报告为框架可传递的错误。

#### MODULE_RESTARTED / MODULE_STOPPED / RUNTIME_CLOSED

##### 错误码/代码

MODULE_RESTARTED / MODULE_STOPPED / RUNTIME_CLOSED

##### 行为与约束

已绑定的目标世代退出，或运行时关闭，请求由框架以终态错误结算。

#### OUT_OF_MEMORY / SESSION_EXHAUSTED

##### 错误码/代码

OUT_OF_MEMORY / SESSION_EXHAUSTED

##### 行为与约束

原生请求/任务资源不足，或 Session 标识空间耗尽。

### 限制与注意

- 先在文件顶层执行 local module = require "ws.module" 取得 API；顶层只保存引用，实际操作放在 init、dispatch 或已调度任务中。
- 下面的错误通过 Lua error 抛出，除非该条明确说明为 nil, error 返回；需要恢复处理时使用 pcall。
- 本次超时不修改全局 call_timeout_ms。
- 接纳成功后绑定具体实例和世代；后续负载变化、重启或超时不会把同一个请求偷偷改投其他实例。
- pull 组请求在领取前尚未绑定消费者；没有就绪消费者时仍可能成功排队，最终由领取或超时决定结果。
- 对同一实例的 call 也走 MQ，并在当前处理器让出后执行新请求；同步内部函数调用直接写普通 Lua 函数调用。
- 目标必须已 READY；init 中对当前仍在 STARTING 的自身调用不会作为同步内部调用执行。
- max_payload与MQ预算包含编码元数据、sidecar描述符和ByteBuf可读逻辑长度；接纳拒绝/超时/取消/队列清理/解码OOM释放对应pin。零拷贝仍占原生pool和owner预算。

### 具体示例

#### Lua兼容片段：为一次组查询设置 100 ms 上限

##### 标题

Lua兼容片段：为一次组查询设置 100 ms 上限

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local module = require "ws.module"
return {
    init = function()
        local ok, value = pcall(module.call_timeout, 100, "room", "lua", "query", 42)
        if not ok then
            print("request failed or timed out:", value)
            return
        end
        print(value)
    end,
}
```

### 实现来源

src/runtime.c

### 源码溯源

- `src/runtime.c`；SHA-256 `b703391525cdf163a20e110808c5229cec9cafed13e8ee80ed949017ede1e58e`；[实现归属](http://127.0.0.1:8770/p/ws/?node=runtime)。


