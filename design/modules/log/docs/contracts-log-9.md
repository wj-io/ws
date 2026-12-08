# 结构化日志与动态控制：临时屏蔽

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `log.mute` — 立即启用一条到期自动删除的日志屏蔽规则。（implemented）
- `log.unmute` — 立即移除一条临时屏蔽规则。（implemented）
- `log.list_mutes` — 查询尚未过期的临时屏蔽规则。（implemented）

---

## log.mute

实现状态：**implemented**；契约来源：`docs/api/data/log.json`，条目 `log-mute`。

### 名称

log.mute

### 完整签名

log.mute(rule, duration_ms) -> id

### 分类

临时屏蔽

### 用途

立即启用一条到期自动删除的日志屏蔽规则。

### 行为与约束

- 命中任一有效mute时业务写入返回false，跳过字段校验和渲染。已给规则字段按AND连接，不使用表达式、前缀、正则或通配符。规则拷贝至宿主，修改原Lua表不影响已安装规则。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

src/log/log_controls.inc

### 参数

#### rule

##### 名称

rule

##### 类型

table

##### 必填

true

##### 行为与约束

精确匹配规则，所有已给字段必须同时匹配；空表匹配全部日志。只接受以下字段。

#### rule.name

##### 名称

rule.name

##### 类型

string

##### 必填

false

##### 行为与约束

完整日志名，空字符串表示default，最多127字节无NUL。

##### 默认值

任意

#### rule.module

##### 名称

rule.module

##### 类型

string

##### 必填

false

##### 行为与约束

完整实例名（例如 room#17）；单例为module名字，最多511字节无NUL。不匹配room#18，不支持通配符。

##### 默认值

任意

#### rule.file

##### 名称

rule.file

##### 类型

string

##### 必填

false

##### 行为与约束

与实际sys.file相同的相对路径；已映射WS如app/main.ws，兼容Lua或无WS映射时可为app/main.lua。逐字节精确匹配，无NUL，最多平台PATH_MAX-1字节。

##### 默认值

任意

#### rule.line

##### 名称

rule.line

##### 类型

integer

##### 必填

false

##### 行为与约束

源码行号，1..INT_MAX。

##### 默认值

任意

#### rule.level

##### 名称

rule.level

##### 类型

string

##### 必填

false

##### 行为与约束

debug/info/warn/error，匹配这一个等级而非最低等级。

##### 默认值

任意

#### duration_ms

##### 名称

duration_ms

##### 类型

integer

##### 必填

true

##### 行为与约束

从调用成功提交时立即开始，持续1..86400000毫秒；使用CLOCK_MONOTONIC，系统时钟校时不影响到期。

### 返回值

#### id

##### 名称

id

##### 类型

integer

##### 行为与约束

正数进程内递增规则标识；用于unmute。

### 失败方式

#### PREPARE_EFFECT_FORBIDDEN

##### 错误码/代码

PREPARE_EFFECT_FORBIDDEN

##### 行为与约束

加载/准备阶段禁止使用；在 init、dispatch 或运行中的协程调用。

#### LOG_ARGUMENT

##### 错误码/代码

LOG_ARGUMENT

##### 行为与约束

参数类型、未知字段或取值越界，抛 Lua 错误；配置变更失败时保留旧配置。

#### OUT_OF_MEMORY

##### 错误码/代码

OUT_OF_MEMORY

##### 行为与约束

原生配置、规则、世代分配失败/超过规则上限，或 Lua 分配失败；抛错误。

#### LOG_LIMIT

##### 错误码/代码

LOG_LIMIT

##### 行为与约束

同时有效规则达到256个，或进程mute ID空间耗尽；抛错误，不安装规则。

### 限制与注意

- 进程范围，跨 module VM 共用并在 VM 重启后保留；不 yield。加载/准备阶段禁止调用，业务放在 init 或消息处理器内。配置和查询返回表为当前 VM 的独立副本，不保留业务 table 引用。
- 最多256条尚未过期的规则；多个VM共享并可用ID删除。重载、reset和module重启不重置到期时间，进程重启不恢复。
- 运行时按调度tick或下一次日志/查询处理到期；判断使用单调时钟，不要求恰好在某个毫秒有业务调度。定时器不让已无业务工作的短进程继续存活。

### 具体示例

#### Lua兼容片段：在启动任务中使用

##### 标题

Lua兼容片段：在启动任务中使用

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local log = require "ws.log"
return {init=function()
    local id=log.mute({name="noisy",module="app"},2000)
    assert(log.info("noisy","ignored",true)==false)
    assert(log.unmute(id))
end}
```

### 源码溯源

- `src/log/log_controls.inc`；SHA-256 `3c1fe603e8b238dd28d1209e400b53344bdded190a5a2bba4bf741f2bdf29c51`；[实现归属](http://127.0.0.1:8770/p/ws/?node=log)。


---

## log.unmute

实现状态：**implemented**；契约来源：`docs/api/data/log.json`，条目 `log-unmute`。

### 名称

log.unmute

### 完整签名

log.unmute(id) -> removed

### 分类

临时屏蔽

### 用途

立即移除一条临时屏蔽规则。

### 行为与约束

- 仅移除指定ID，不影响其他规则或文件配置。已到期或已删除的ID返回false，适合重复清理。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

src/log/log_controls.inc

### 参数

#### id

##### 名称

id

##### 类型

integer

##### 必填

true

##### 行为与约束

mute返回的正整数，1..Lua最大整数。

### 返回值

#### removed

##### 名称

removed

##### 类型

boolean

##### 行为与约束

true找到并移除；false该ID当前不存在。

### 失败方式

#### PREPARE_EFFECT_FORBIDDEN

##### 错误码/代码

PREPARE_EFFECT_FORBIDDEN

##### 行为与约束

加载/准备阶段禁止使用；在 init、dispatch 或运行中的协程调用。

#### LOG_ARGUMENT

##### 错误码/代码

LOG_ARGUMENT

##### 行为与约束

参数类型、未知字段或取值越界，抛 Lua 错误；配置变更失败时保留旧配置。

#### OUT_OF_MEMORY

##### 错误码/代码

OUT_OF_MEMORY

##### 行为与约束

原生配置、规则、世代分配失败/超过规则上限，或 Lua 分配失败；抛错误。

### 限制与注意

- 进程范围，跨 module VM 共用并在 VM 重启后保留；不 yield。加载/准备阶段禁止调用，业务放在 init 或消息处理器内。配置和查询返回表为当前 VM 的独立副本，不保留业务 table 引用。
- 不 yield；任何module可操作进程共享规则。

### 具体示例

#### Lua兼容片段：在启动任务中使用

##### 标题

Lua兼容片段：在启动任务中使用

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local log = require "ws.log"
return {init=function()
    local id=log.mute({},1000)
    assert(log.unmute(id))
    assert(not log.unmute(id))
end}
```

### 源码溯源

- `src/log/log_controls.inc`；SHA-256 `3c1fe603e8b238dd28d1209e400b53344bdded190a5a2bba4bf741f2bdf29c51`；[实现归属](http://127.0.0.1:8770/p/ws/?node=log)。


---

## log.list_mutes

实现状态：**implemented**；契约来源：`docs/api/data/log.json`，条目 `log-list-mutes`。

### 名称

log.list_mutes

### 完整签名

log.list_mutes() -> mutes

### 分类

临时屏蔽

### 用途

查询尚未过期的临时屏蔽规则。

### 行为与约束

- 先按当前单调时钟移除到期项，再返回普通Lua数组。顺序不保证；快照之后规则可能被其他VM删除或自然到期。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

src/log/log_controls.inc

### 参数



### 返回值

#### mutes

##### 名称

mutes

##### 类型

table[]

##### 行为与约束

独立规则列表，最多256项。

#### mutes[i].id

##### 名称

mutes[i].id

##### 类型

integer

##### 行为与约束

规则标识。

#### mutes[i].remaining_ms

##### 名称

mutes[i].remaining_ms

##### 类型

integer

##### 行为与约束

快照时距到期剩余毫秒，非负；不包含绝对单调时钟值。

#### mutes[i].rule

##### 名称

mutes[i].rule

##### 类型

table

##### 行为与约束

安装时规则副本，仅含原来给出的name/module/file/line/level，类型和含义同mute。

### 失败方式

#### PREPARE_EFFECT_FORBIDDEN

##### 错误码/代码

PREPARE_EFFECT_FORBIDDEN

##### 行为与约束

加载/准备阶段禁止使用；在 init、dispatch 或运行中的协程调用。

#### Lua 内存错误

##### 错误码/代码

Lua 内存错误

##### 行为与约束

构造快照失败，抛内存错误；宿主规则仍然有效。

### 限制与注意

- 进程范围，跨 module VM 共用并在 VM 重启后保留；不 yield。加载/准备阶段禁止调用，业务放在 init 或消息处理器内。配置和查询返回表为当前 VM 的独立副本，不保留业务 table 引用。
- 不 yield，不影响有效规则；修改返回表不修改宿主屏蔽行为。

### 具体示例

#### Lua兼容片段：在启动任务中使用

##### 标题

Lua兼容片段：在启动任务中使用

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local log = require "ws.log"
return {init=function()
    local id=log.mute({name="trace",level="debug"},1000)
    for _,item in ipairs(log.list_mutes()) do
        print(item.id,item.remaining_ms,item.rule.name)
    end
    log.unmute(id)
end}
```

### 源码溯源

- `src/log/log_controls.inc`；SHA-256 `3c1fe603e8b238dd28d1209e400b53344bdded190a5a2bba4bf741f2bdf29c51`；[实现归属](http://127.0.0.1:8770/p/ws/?node=log)。


