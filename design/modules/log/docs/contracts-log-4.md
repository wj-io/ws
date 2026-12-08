# 结构化日志与动态控制：写入日志

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `log.debug` — 以 debug 等级写入一条调试日志。（implemented）
- `log.error` — 以 error 等级写入一条错误日志。（implemented）
- `log.warn` — 以 warn 等级写入一条告警日志。（implemented）
- `log.info` — 以 info 等级写入一条常规信息日志。（implemented）

---

## log.debug

实现状态：**implemented**；契约来源：`docs/api/data/log.json`，条目 `log-debug`。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

src/log/log_controls.inc

### 名称

log.debug

### 完整签名

log.debug(name, field_name1, value1, ...) -> true | false | nil, error

### 分类

写入日志

### 用途

以 debug 等级写入一条调试日志。

### 行为与约束

- 第一个参数固定为日志名，nil 或空字符串使用 default；其后按字段名、字段值交替传入。
- 先检查总/按名开关和等级；未通过时不收集源码上下文。通过后收集上下文，再检查临时 mute 与位置限流。任何筛选命中均返回 false，发生在字段配对校验、对象遍历和 global 渲染之前。位置限流按日志名、相对源码路径、行号、等级分桶；同位置的不同 module 实例共用配额。
- 字段按传入顺序输出。支持 string、number、boolean、nil 和嵌套 table；其他 Lua 值使用诊断表示。table 使用原始遍历，不执行 __pairs、__index 或 __tostring。展开受 log.set_limits 的深度、逐表项数、字符串、总节点和整行预算限制；达到上限停止继续展开并留下标记。
- 每次调用形成一整行，字符串中的换行和控制字符转义。宿主线程、协程、实际 module 实例、调用文件及行号自动提供给格式模板；不要从业务手工填写这些字段。

### 参数

#### name

##### 名称

name

##### 类型

string | nil

##### 必填

true

##### 行为与约束

逻辑日志名；nil 或空字符串等同 default。数字不会自动转换成名字。 非空名称最多 127 字节，不允许 NUL。

#### field_name1, ...

##### 名称

field_name1, ...

##### 类型

string

##### 必填

false

##### 默认值

可不传字段

##### 行为与约束

每个字段名必须是非空字符串；参数总数须能组成完整的字段名/值对。只在日志通过所有筛选时检查。

#### value1, ...

##### 名称

value1, ...

##### 类型

any

##### 必填

false

##### 行为与约束

对应字段值，显式 nil 也占一个参数位置；允许多个字段。对象不跨 VM，不保存在输出队列中。

### 返回值

#### result

##### 名称

result

##### 类型

true | false | nil

##### 行为与约束

true 已同步完成本次输出（文件 fflush、终端直接 write）；false 被开关、等级、mute 或 token bucket 过滤；nil 输出 I/O 失败。

#### error

##### 名称

error

##### 类型

string | nil

##### 行为与约束

仅 I/O 失败时返回 LOG_IO 诊断；部分数据可能已经写入。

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

日志名无效，或筛选通过后字段配对/字段名错误；抛 Lua 错误。

#### LOG_IO

##### 错误码/代码

LOG_IO

##### 行为与约束

写入、刷新或滚动失败返回 nil,error，不自动切换目标。

### 限制与注意

- Lua 会先求值实参；需要避免昂贵计算时先使用 log.is_enabled。
- 同步执行、不 yield；目标文件所在磁盘变慢时会阻塞当前 worker。当前没有异步写盘线程或消息丢弃队列。
- 输出顺序保证同一进程中完整行互斥；跨进程不提供顺序或滚动协调。
- 终端管道关闭时返回 nil,LOG_IO；本次日志调用隔离其产生的 SIGPIPE，不修改进程全局信号处理器，也不刷新宿主 print/C stdio 缓冲。
- 一次写入的 max_nodes 由字段值及所有 global 占位符共用；格式、限制和输出目标在所有筛选通过后一起快照。默认 table 深度 3，根 table 为第 1 层，可通过 log.set_limits 调整为 0..16。
- 格式省略真实 {fields} 时只检查字段参数语法，不遍历这些值；存在时字段先渲染一次，global 占位符再按格式顺序使用剩余节点预算。
- 位置限流默认关闭，启用后所有等级（包括 error）均受限；names.<name>.rate_limit=false 可豁免审计日志。显式开关、等级和 mute 过滤计入 filtered，不计入洪泛 suppressed。
- 格式、限制、输出目标来自同一配置世代；渲染期间发生重载，本条仍写入原世代目标。周期摘要用固定 ws.log suppressed=... 单行格式，绕过等级、mute 和限流，但尊重总/按名 enabled=false；摘要不使用业务 global。
- console.enabled=true 时，日志及摘要也发送到独立 console 目标；主路由和附加终端的同一 stdout/stderr 会去重。任一目标失败可能已有另一目标写入；普通记录不自动重试。

### 具体示例

#### Lua兼容片段：写入调试日志

##### 标题

Lua兼容片段：写入调试日志

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local log = require "ws.log"
return { init = function()
    local obj1 = {uid = 42, roles = {"reader"}}
    local obj2 = {elapsed_ms = 12, ok = true}
    local ok, err = log.debug("name", "fname1", obj1, "fnam2", obj2)
    assert(ok ~= nil, err)
end }
```

### 源码溯源

- `src/log/log_controls.inc`；SHA-256 `3c1fe603e8b238dd28d1209e400b53344bdded190a5a2bba4bf741f2bdf29c51`；[实现归属](http://127.0.0.1:8770/p/ws/?node=log)。


---

## log.error

实现状态：**implemented**；契约来源：`docs/api/data/log.json`，条目 `log-error`。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

src/log/log_controls.inc

### 名称

log.error

### 完整签名

log.error(name, field_name1, value1, ...) -> true | false | nil, error

### 分类

写入日志

### 用途

以 error 等级写入一条错误日志。

### 行为与约束

- 第一个参数固定为日志名，nil 或空字符串使用 default；其后按字段名、字段值交替传入。写 error 日志不会抛业务异常或使 module 自动失败。
- 先检查总/按名开关和等级；未通过时不收集源码上下文。通过后收集上下文，再检查临时 mute 与位置限流。任何筛选命中均返回 false，发生在字段配对校验、对象遍历和 global 渲染之前。位置限流按日志名、相对源码路径、行号、等级分桶；同位置的不同 module 实例共用配额。
- 字段按传入顺序输出。支持 string、number、boolean、nil 和嵌套 table；其他 Lua 值使用诊断表示。table 使用原始遍历，不执行 __pairs、__index 或 __tostring。展开受 log.set_limits 的深度、逐表项数、字符串、总节点和整行预算限制；达到上限停止继续展开并留下标记。
- 每次调用形成一整行，字符串中的换行和控制字符转义。宿主线程、协程、实际 module 实例、调用文件及行号自动提供给格式模板；不要从业务手工填写这些字段。

### 参数

#### name

##### 名称

name

##### 类型

string | nil

##### 必填

true

##### 行为与约束

逻辑日志名；nil 或空字符串等同 default。数字不会自动转换成名字。 非空名称最多 127 字节，不允许 NUL。

#### field_name1, ...

##### 名称

field_name1, ...

##### 类型

string

##### 必填

false

##### 默认值

可不传字段

##### 行为与约束

每个字段名必须是非空字符串；参数总数须能组成完整的字段名/值对。只在日志通过所有筛选时检查。

#### value1, ...

##### 名称

value1, ...

##### 类型

any

##### 必填

false

##### 行为与约束

对应字段值，显式 nil 也占一个参数位置；允许多个字段。对象不跨 VM，不保存在输出队列中。

### 返回值

#### result

##### 名称

result

##### 类型

true | false | nil

##### 行为与约束

true 已同步完成本次输出（文件 fflush、终端直接 write）；false 被开关、等级、mute 或 token bucket 过滤；nil 输出 I/O 失败。

#### error

##### 名称

error

##### 类型

string | nil

##### 行为与约束

仅 I/O 失败时返回 LOG_IO 诊断；部分数据可能已经写入。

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

日志名无效，或筛选通过后字段配对/字段名错误；抛 Lua 错误。

#### LOG_IO

##### 错误码/代码

LOG_IO

##### 行为与约束

写入、刷新或滚动失败返回 nil,error，不自动切换目标。

### 限制与注意

- Lua 会先求值实参；需要避免昂贵计算时先使用 log.is_enabled。
- 同步执行、不 yield；目标文件所在磁盘变慢时会阻塞当前 worker。当前没有异步写盘线程或消息丢弃队列。
- 输出顺序保证同一进程中完整行互斥；跨进程不提供顺序或滚动协调。
- 终端管道关闭时返回 nil,LOG_IO；本次日志调用隔离其产生的 SIGPIPE，不修改进程全局信号处理器，也不刷新宿主 print/C stdio 缓冲。
- 一次写入的 max_nodes 由字段值及所有 global 占位符共用；格式、限制和输出目标在所有筛选通过后一起快照。默认 table 深度 3，根 table 为第 1 层，可通过 log.set_limits 调整为 0..16。
- 格式省略真实 {fields} 时只检查字段参数语法，不遍历这些值；存在时字段先渲染一次，global 占位符再按格式顺序使用剩余节点预算。
- 位置限流默认关闭，启用后所有等级（包括 error）均受限；names.<name>.rate_limit=false 可豁免审计日志。显式开关、等级和 mute 过滤计入 filtered，不计入洪泛 suppressed。
- 格式、限制、输出目标来自同一配置世代；渲染期间发生重载，本条仍写入原世代目标。周期摘要用固定 ws.log suppressed=... 单行格式，绕过等级、mute 和限流，但尊重总/按名 enabled=false；摘要不使用业务 global。
- console.enabled=true 时，日志及摘要也发送到独立 console 目标；主路由和附加终端的同一 stdout/stderr 会去重。任一目标失败可能已有另一目标写入；普通记录不自动重试。

### 具体示例

#### Lua兼容片段：写入错误日志

##### 标题

Lua兼容片段：写入错误日志

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local log = require "ws.log"
return { init = function()
    local obj1 = {uid = 42, roles = {"reader"}}
    local obj2 = {elapsed_ms = 12, ok = true}
    local ok, err = log.error("name", "fname1", obj1, "fnam2", obj2)
    assert(ok ~= nil, err)
end }
```

### 源码溯源

- `src/log/log_controls.inc`；SHA-256 `3c1fe603e8b238dd28d1209e400b53344bdded190a5a2bba4bf741f2bdf29c51`；[实现归属](http://127.0.0.1:8770/p/ws/?node=log)。


---

## log.warn

实现状态：**implemented**；契约来源：`docs/api/data/log.json`，条目 `log-warn`。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

src/log/log_controls.inc

### 名称

log.warn

### 完整签名

log.warn(name, field_name1, value1, ...) -> true | false | nil, error

### 分类

写入日志

### 用途

以 warn 等级写入一条告警日志。

### 行为与约束

- 第一个参数固定为日志名，nil 或空字符串使用 default；其后按字段名、字段值交替传入。
- 先检查总/按名开关和等级；未通过时不收集源码上下文。通过后收集上下文，再检查临时 mute 与位置限流。任何筛选命中均返回 false，发生在字段配对校验、对象遍历和 global 渲染之前。位置限流按日志名、相对源码路径、行号、等级分桶；同位置的不同 module 实例共用配额。
- 字段按传入顺序输出。支持 string、number、boolean、nil 和嵌套 table；其他 Lua 值使用诊断表示。table 使用原始遍历，不执行 __pairs、__index 或 __tostring。展开受 log.set_limits 的深度、逐表项数、字符串、总节点和整行预算限制；达到上限停止继续展开并留下标记。
- 每次调用形成一整行，字符串中的换行和控制字符转义。宿主线程、协程、实际 module 实例、调用文件及行号自动提供给格式模板；不要从业务手工填写这些字段。

### 参数

#### name

##### 名称

name

##### 类型

string | nil

##### 必填

true

##### 行为与约束

逻辑日志名；nil 或空字符串等同 default。数字不会自动转换成名字。 非空名称最多 127 字节，不允许 NUL。

#### field_name1, ...

##### 名称

field_name1, ...

##### 类型

string

##### 必填

false

##### 默认值

可不传字段

##### 行为与约束

每个字段名必须是非空字符串；参数总数须能组成完整的字段名/值对。只在日志通过所有筛选时检查。

#### value1, ...

##### 名称

value1, ...

##### 类型

any

##### 必填

false

##### 行为与约束

对应字段值，显式 nil 也占一个参数位置；允许多个字段。对象不跨 VM，不保存在输出队列中。

### 返回值

#### result

##### 名称

result

##### 类型

true | false | nil

##### 行为与约束

true 已同步完成本次输出（文件 fflush、终端直接 write）；false 被开关、等级、mute 或 token bucket 过滤；nil 输出 I/O 失败。

#### error

##### 名称

error

##### 类型

string | nil

##### 行为与约束

仅 I/O 失败时返回 LOG_IO 诊断；部分数据可能已经写入。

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

日志名无效，或筛选通过后字段配对/字段名错误；抛 Lua 错误。

#### LOG_IO

##### 错误码/代码

LOG_IO

##### 行为与约束

写入、刷新或滚动失败返回 nil,error，不自动切换目标。

### 限制与注意

- Lua 会先求值实参；需要避免昂贵计算时先使用 log.is_enabled。
- 同步执行、不 yield；目标文件所在磁盘变慢时会阻塞当前 worker。当前没有异步写盘线程或消息丢弃队列。
- 输出顺序保证同一进程中完整行互斥；跨进程不提供顺序或滚动协调。
- 终端管道关闭时返回 nil,LOG_IO；本次日志调用隔离其产生的 SIGPIPE，不修改进程全局信号处理器，也不刷新宿主 print/C stdio 缓冲。
- 一次写入的 max_nodes 由字段值及所有 global 占位符共用；格式、限制和输出目标在所有筛选通过后一起快照。默认 table 深度 3，根 table 为第 1 层，可通过 log.set_limits 调整为 0..16。
- 格式省略真实 {fields} 时只检查字段参数语法，不遍历这些值；存在时字段先渲染一次，global 占位符再按格式顺序使用剩余节点预算。
- 位置限流默认关闭，启用后所有等级（包括 error）均受限；names.<name>.rate_limit=false 可豁免审计日志。显式开关、等级和 mute 过滤计入 filtered，不计入洪泛 suppressed。
- 格式、限制、输出目标来自同一配置世代；渲染期间发生重载，本条仍写入原世代目标。周期摘要用固定 ws.log suppressed=... 单行格式，绕过等级、mute 和限流，但尊重总/按名 enabled=false；摘要不使用业务 global。
- console.enabled=true 时，日志及摘要也发送到独立 console 目标；主路由和附加终端的同一 stdout/stderr 会去重。任一目标失败可能已有另一目标写入；普通记录不自动重试。

### 具体示例

#### Lua兼容片段：写入告警日志

##### 标题

Lua兼容片段：写入告警日志

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local log = require "ws.log"
return { init = function()
    local obj1 = {uid = 42, roles = {"reader"}}
    local obj2 = {elapsed_ms = 12, ok = true}
    local ok, err = log.warn("name", "fname1", obj1, "fnam2", obj2)
    assert(ok ~= nil, err)
end }
```

### 源码溯源

- `src/log/log_controls.inc`；SHA-256 `3c1fe603e8b238dd28d1209e400b53344bdded190a5a2bba4bf741f2bdf29c51`；[实现归属](http://127.0.0.1:8770/p/ws/?node=log)。


---

## log.info

实现状态：**implemented**；契约来源：`docs/api/data/log.json`，条目 `log-info`。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

src/log/log_controls.inc

### 名称

log.info

### 完整签名

log.info(name, field_name1, value1, ...) -> true | false | nil, error

### 分类

写入日志

### 用途

以 info 等级写入一条常规信息日志。

### 行为与约束

- 第一个参数固定为日志名，nil 或空字符串使用 default；其后按字段名、字段值交替传入。
- 先检查总/按名开关和等级；未通过时不收集源码上下文。通过后收集上下文，再检查临时 mute 与位置限流。任何筛选命中均返回 false，发生在字段配对校验、对象遍历和 global 渲染之前。位置限流按日志名、相对源码路径、行号、等级分桶；同位置的不同 module 实例共用配额。
- 字段按传入顺序输出。支持 string、number、boolean、nil 和嵌套 table；其他 Lua 值使用诊断表示。table 使用原始遍历，不执行 __pairs、__index 或 __tostring。展开受 log.set_limits 的深度、逐表项数、字符串、总节点和整行预算限制；达到上限停止继续展开并留下标记。
- 每次调用形成一整行，字符串中的换行和控制字符转义。宿主线程、协程、实际 module 实例、调用文件及行号自动提供给格式模板；不要从业务手工填写这些字段。

### 参数

#### name

##### 名称

name

##### 类型

string | nil

##### 必填

true

##### 行为与约束

逻辑日志名；nil 或空字符串等同 default。数字不会自动转换成名字。 非空名称最多 127 字节，不允许 NUL。

#### field_name1, ...

##### 名称

field_name1, ...

##### 类型

string

##### 必填

false

##### 默认值

可不传字段

##### 行为与约束

每个字段名必须是非空字符串；参数总数须能组成完整的字段名/值对。只在日志通过所有筛选时检查。

#### value1, ...

##### 名称

value1, ...

##### 类型

any

##### 必填

false

##### 行为与约束

对应字段值，显式 nil 也占一个参数位置；允许多个字段。对象不跨 VM，不保存在输出队列中。

### 返回值

#### result

##### 名称

result

##### 类型

true | false | nil

##### 行为与约束

true 已同步完成本次输出（文件 fflush、终端直接 write）；false 被开关、等级、mute 或 token bucket 过滤；nil 输出 I/O 失败。

#### error

##### 名称

error

##### 类型

string | nil

##### 行为与约束

仅 I/O 失败时返回 LOG_IO 诊断；部分数据可能已经写入。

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

日志名无效，或筛选通过后字段配对/字段名错误；抛 Lua 错误。

#### LOG_IO

##### 错误码/代码

LOG_IO

##### 行为与约束

写入、刷新或滚动失败返回 nil,error，不自动切换目标。

### 限制与注意

- Lua 会先求值实参；需要避免昂贵计算时先使用 log.is_enabled。
- 同步执行、不 yield；目标文件所在磁盘变慢时会阻塞当前 worker。当前没有异步写盘线程或消息丢弃队列。
- 输出顺序保证同一进程中完整行互斥；跨进程不提供顺序或滚动协调。
- 终端管道关闭时返回 nil,LOG_IO；本次日志调用隔离其产生的 SIGPIPE，不修改进程全局信号处理器，也不刷新宿主 print/C stdio 缓冲。
- 一次写入的 max_nodes 由字段值及所有 global 占位符共用；格式、限制和输出目标在所有筛选通过后一起快照。默认 table 深度 3，根 table 为第 1 层，可通过 log.set_limits 调整为 0..16。
- 格式省略真实 {fields} 时只检查字段参数语法，不遍历这些值；存在时字段先渲染一次，global 占位符再按格式顺序使用剩余节点预算。
- 位置限流默认关闭，启用后所有等级（包括 error）均受限；names.<name>.rate_limit=false 可豁免审计日志。显式开关、等级和 mute 过滤计入 filtered，不计入洪泛 suppressed。
- 格式、限制、输出目标来自同一配置世代；渲染期间发生重载，本条仍写入原世代目标。周期摘要用固定 ws.log suppressed=... 单行格式，绕过等级、mute 和限流，但尊重总/按名 enabled=false；摘要不使用业务 global。
- console.enabled=true 时，日志及摘要也发送到独立 console 目标；主路由和附加终端的同一 stdout/stderr 会去重。任一目标失败可能已有另一目标写入；普通记录不自动重试。

### 具体示例

#### Lua兼容片段：写入常规信息日志

##### 标题

Lua兼容片段：写入常规信息日志

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local log = require "ws.log"
return { init = function()
    local obj1 = {uid = 42, roles = {"reader"}}
    local obj2 = {elapsed_ms = 12, ok = true}
    local ok, err = log.info("name", "fname1", obj1, "fnam2", obj2)
    assert(ok ~= nil, err)
end }
```

### 源码溯源

- `src/log/log_controls.inc`；SHA-256 `3c1fe603e8b238dd28d1209e400b53344bdded190a5a2bba4bf741f2bdf29c51`；[实现归属](http://127.0.0.1:8770/p/ws/?node=log)。


