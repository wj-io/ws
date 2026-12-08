# 结构化日志与动态控制：运行时控制

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `log.set_name_enabled` — 立即修改指定日志名的开关覆盖。（implemented）
- `log.set_enabled` — 立即修改进程总日志开关。（implemented）

---

## log.set_name_enabled

实现状态：**implemented**；契约来源：`docs/api/data/log.json`，条目 `log-set-name-enabled`。

### 名称

log.set_name_enabled

### 完整签名

log.set_name_enabled(name, enabled_or_nil) -> true

### 分类

运行时控制

### 用途

立即修改指定日志名的开关覆盖。

### 行为与约束

- 完整名字精确匹配。false 关闭该名，true 表示该名允许；总 enabled=false 时不能通过按名 true 重新开启。nil 清除此名字的运行时开关覆盖，恢复[log] 配置段基线，基线未指定时默认开启。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

src/log/log_controls.inc

### 参数

#### name

##### 名称

name

##### 类型

string | nil

##### 必填

true

##### 行为与约束

nil/空字符串等于 default；最多127字节且无 NUL。

##### 默认值

default

#### enabled_or_nil

##### 名称

enabled_or_nil

##### 类型

boolean | nil

##### 必填

false

##### 行为与约束

true/false 为显式覆盖；nil/省略恢复基线。

##### 默认值

nil

### 返回值

#### ok

##### 名称

ok

##### 类型

true

##### 行为与约束

覆盖已生效。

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
- 配置依次叠加内置默认、最近成功的[log] 配置段基线、运行时覆盖。configure 和旧 setter 写运行时覆盖；管理显式 reload 从全局缓存重新读取 [log] 并只替换基线；reset 清全部运行时覆盖。更改不写回文件。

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
    log.set_name_enabled("noisy",false)
    assert(log.info("noisy","ignored",true)==false)
    log.set_name_enabled("noisy",nil)
end}
```

### 源码溯源

- `src/log/log_controls.inc`；SHA-256 `3c1fe603e8b238dd28d1209e400b53344bdded190a5a2bba4bf741f2bdf29c51`；[实现归属](http://127.0.0.1:8770/p/ws/?node=log)。


---

## log.set_enabled

实现状态：**implemented**；契约来源：`docs/api/data/log.json`，条目 `log-set-enabled`。

### 名称

log.set_enabled

### 完整签名

log.set_enabled(enabled) -> true

### 分类

运行时控制

### 用途

立即修改进程总日志开关。

### 行为与约束

- false 时业务记录返回 false，阻止渲染和写入；true 仍须满足按名开关、等级、mute 和限流。
- 配置依次叠加内置默认、最近成功的[log] 配置段基线、运行时覆盖。configure 和旧 setter 写运行时覆盖；管理显式 reload 从全局缓存重新读取 [log] 并只替换基线；reset 清全部运行时覆盖。更改不写回文件。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

src/log/log_controls.inc

### 参数

#### enabled

##### 名称

enabled

##### 类型

boolean

##### 必填

true

##### 行为与约束

true 开启；false 关闭全部日志输出。仅接受 boolean；关闭时仍保留配置与查询状态。

##### 默认值

true

### 返回值

#### ok

##### 名称

ok

##### 类型

true

##### 行为与约束

运行时覆盖已原子生效。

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
- 强制/周期摘要同样尊重总开关。开关筛选不增加洪泛计数；关闭期间的 pending 摘要暂留，重新开启后可输出。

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
    assert(log.set_enabled(false))
    assert(log.error(nil,"unpaired") == false)
    assert(log.set_enabled(true))
end}
```

### 源码溯源

- `src/log/log_controls.inc`；SHA-256 `3c1fe603e8b238dd28d1209e400b53344bdded190a5a2bba4bf741f2bdf29c51`；[实现归属](http://127.0.0.1:8770/p/ws/?node=log)。


