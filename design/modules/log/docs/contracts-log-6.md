# 结构化日志与动态控制：等级过滤

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `log.set_level` — 设置所有日志共用的最低等级。（implemented）
- `log.set_name_level` — 设置或清除指定日志名的最低等级。（implemented）
- `log.is_enabled` — 检查指定日志名和等级是否会通过当前等级筛选。（implemented）

---

## log.set_level

实现状态：**implemented**；契约来源：`docs/api/data/log.json`，条目 `log-set-level`。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

src/log/log_controls.inc

### 名称

log.set_level

### 完整签名

log.set_level(level) -> true

### 分类

等级过滤

### 用途

设置所有日志共用的最低等级。

### 行为与约束

- 支持 `debug`、`info`、`warn`、`error`，等级按此顺序升高。默认总等级为 info。写入等级必须同时达到总等级和该日志名自己的最低等级才输出。
- 总等级为 warn 时，即使某个名字设为 debug，其 debug/info 仍被总筛选拦截。没有单独规则的日志名仅受总等级约束。

### 参数

#### level

##### 名称

level

##### 类型

string

##### 必填

true

##### 默认值

info

##### 行为与约束

最低等级，取 debug、info、warn 或 error；使用小写。

### 返回值

#### ok

##### 名称

ok

##### 类型

true

##### 行为与约束

总等级已更改；对后续写入立即生效，不 yield。

### 失败方式

#### PREPARE_EFFECT_FORBIDDEN

##### 错误码/代码

PREPARE_EFFECT_FORBIDDEN

##### 行为与约束

业务源码加载/准备阶段禁止调用。可在 init、dispatch、运行中的普通协程及关闭阶段的 __close/__gc 诊断中使用；logger 必须仍存活。

#### LOG_ARGUMENT

##### 错误码/代码

LOG_ARGUMENT

##### 行为与约束

等级无效，抛 Lua 错误并保留原值。

#### OUT_OF_MEMORY

##### 错误码/代码

OUT_OF_MEMORY

##### 行为与约束

原生配置/命名规则分配失败或有效日志名配置超过 1024 个，抛 Lua 错误；Lua 结果分配还可能抛内存错误。

### 限制与注意

- 等级配置对所有 VM 生效；不会修改 Lua 本身的错误处理，也不会把 error 日志变成 module.fail。
- 配置依次叠加内置默认、最近成功的[log] 配置段基线、运行时覆盖。configure 和旧 setter 写运行时覆盖；管理显式 reload 从全局缓存重新读取 [log] 并只替换基线；reset 清全部运行时覆盖。更改不写回文件。
- 配置先准备并验证整体候选，再原子切换配置世代；本条日志持有短期世代引用，格式、限制和输出目标不会混用。失败保留旧配置；预创建的目录及空文件不承诺删除。

### 具体示例

#### Lua兼容片段：线上保留告警和错误

##### 标题

Lua兼容片段：线上保留告警和错误

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local log = require "ws.log"
return { init = function()
    log.set_level("warn")
    assert(log.info("", "event", "ignored") == false)
    assert(log.warn("", "event", "slow_request", "elapsed_ms", 750))
end }
```

### 源码溯源

- `src/log/log_controls.inc`；SHA-256 `3c1fe603e8b238dd28d1209e400b53344bdded190a5a2bba4bf741f2bdf29c51`；[实现归属](http://127.0.0.1:8770/p/ws/?node=log)。


---

## log.set_name_level

实现状态：**implemented**；契约来源：`docs/api/data/log.json`，条目 `log-set-name-level`。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

src/log/log_controls.inc

### 名称

log.set_name_level

### 完整签名

log.set_name_level(name, level_or_nil) -> true

### 分类

等级过滤

### 用途

设置或清除指定日志名的最低等级。

### 行为与约束

- 按完整日志名精确匹配，不使用前缀或通配符。nil/空字符串日志名均代表默认名 default。传 nil 等级清除此日志名的运行时等级覆盖，恢复[log] 配置段基线中的规则；基线无规则时仅受总等级约束。
- 命名规则是总筛选以外的附加条件，不能降低总等级的限制。规则属于进程日志对象，而不是创建规则的 module 私有状态。

### 参数

#### name

##### 名称

name

##### 类型

string | nil

##### 必填

true

##### 默认值

default

##### 行为与约束

目标日志名；nil 或空字符串归一为 default。 非空名称最多 127 字节，不允许 NUL。

#### level_or_nil

##### 名称

level_or_nil

##### 类型

string | nil

##### 必填

true

##### 行为与约束

debug/info/warn/error；nil 或省略清除该名字的运行时等级覆盖，恢复[log] 配置段基线。

### 返回值

#### ok

##### 名称

ok

##### 类型

true

##### 行为与约束

规则已更新；不 yield。

### 失败方式

#### PREPARE_EFFECT_FORBIDDEN

##### 错误码/代码

PREPARE_EFFECT_FORBIDDEN

##### 行为与约束

业务源码加载/准备阶段禁止调用。可在 init、dispatch、运行中的普通协程及关闭阶段的 __close/__gc 诊断中使用；logger 必须仍存活。

#### LOG_ARGUMENT

##### 错误码/代码

LOG_ARGUMENT

##### 行为与约束

等级或日志名无效，抛 Lua 错误。

#### OUT_OF_MEMORY

##### 错误码/代码

OUT_OF_MEMORY

##### 行为与约束

命名规则达到 1024 个的限制，或原生内存分配失败；抛 Lua 错误。

### 限制与注意

- 默认日志名 default 也是普通的精确名字；为其设置等级不会成为其他日志名的等级回退规则。输出目标的默认回退规则与等级规则不同。
- 最多同时配置 1024 个日志名的等级/独立输出规则；清除最后一项规则会回收该名字的配置。单纯写入不同名字不占用配置条目。
- 配置依次叠加内置默认、最近成功的[log] 配置段基线、运行时覆盖。configure 和旧 setter 写运行时覆盖；管理显式 reload 从全局缓存重新读取 [log] 并只替换基线；reset 清全部运行时覆盖。更改不写回文件。
- 配置先准备并验证整体候选，再原子切换配置世代；本条日志持有短期世代引用，格式、限制和输出目标不会混用。失败保留旧配置；预创建的目录及空文件不承诺删除。

### 具体示例

#### Lua兼容片段：压低审计噪声，再恢复继承

##### 标题

Lua兼容片段：压低审计噪声，再恢复继承

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local log = require "ws.log"
return { init = function()
    log.set_level("debug")
    log.set_name_level("audit", "warn")
    assert(not log.is_enabled("audit", "info"))
    assert(log.info("request", "event", "received"))
    log.set_name_level("audit", nil)
    assert(log.is_enabled("audit", "info"))
end }
```

### 源码溯源

- `src/log/log_controls.inc`；SHA-256 `3c1fe603e8b238dd28d1209e400b53344bdded190a5a2bba4bf741f2bdf29c51`；[实现归属](http://127.0.0.1:8770/p/ws/?node=log)。


---

## log.is_enabled

实现状态：**implemented**；契约来源：`docs/api/data/log.json`，条目 `log-is-enabled`。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

src/log/log_controls.inc

### 名称

log.is_enabled

### 完整签名

log.is_enabled(name, level) -> boolean

### 分类

等级过滤

### 用途

检查指定日志名和等级是否会通过当前等级筛选。

### 行为与约束

- 只检查总/按名 enabled 开关与等级，不消耗 token、检查 mute、生成日志、读取业务全局变量或进行 I/O。返回 true 后实际写入仍可能被 mute/限流过滤，也可能输出失败或受后续配置变化影响。
- Lua 会在调用 log.debug 等函数前求值全部实参；昂贵的对象构建应放进 is_enabled 判断内部。日志库能延迟自身的字段检查、遍历与渲染，不能撤销调用方已经执行的 Lua 表达式。

### 参数

#### name

##### 名称

name

##### 类型

string | nil

##### 必填

true

##### 行为与约束

日志名；nil/空字符串使用 default。 非空名称最多 127 字节，不允许 NUL。

#### level

##### 名称

level

##### 类型

string

##### 必填

true

##### 行为与约束

要检查的 debug/info/warn/error 等级。

### 返回值

#### enabled

##### 名称

enabled

##### 类型

boolean

##### 行为与约束

true 表示当前总/按名开关与等级均允许；不保证实际写入。

### 失败方式

#### PREPARE_EFFECT_FORBIDDEN

##### 错误码/代码

PREPARE_EFFECT_FORBIDDEN

##### 行为与约束

业务源码加载/准备阶段禁止调用。可在 init、dispatch、运行中的普通协程及关闭阶段的 __close/__gc 诊断中使用；logger 必须仍存活。

#### LOG_ARGUMENT

##### 错误码/代码

LOG_ARGUMENT

##### 行为与约束

等级或日志名无效，抛 Lua 错误。

### 限制与注意

- 不 yield，不接触输出流；建议仅用于需要避免昂贵实参求值的场景。

### 具体示例

#### Lua兼容片段：按需构造详细诊断数据

##### 标题

Lua兼容片段：按需构造详细诊断数据

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local log = require "ws.log"
return { init = function()
    log.set_level("info")
    if log.is_enabled("request", "debug") then
        local details = {query = "heavy diagnostic data"}
        log.debug("request", "details", details)
    end
end }
```

### 源码溯源

- `src/log/log_controls.inc`；SHA-256 `3c1fe603e8b238dd28d1209e400b53344bdded190a5a2bba4bf741f2bdf29c51`；[实现归属](http://127.0.0.1:8770/p/ws/?node=log)。


