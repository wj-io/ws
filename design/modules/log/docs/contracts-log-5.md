# 结构化日志与动态控制：渲染限制

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `log.set_limits` — 配置表深度、逐表项数、字符串、节点数和整行大小的安全上限。（implemented）
- `log.get_limits` — 取得当前进程日志渲染限制的一致快照。（implemented）

---

## log.set_limits

实现状态：**implemented**；契约来源：`docs/api/data/log.json`，条目 `log-set-limits`。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

src/log/log_controls.inc

### 名称

log.set_limits

### 完整签名

log.set_limits([options]) -> true

### 分类

渲染限制

### 用途

配置表深度、逐表项数、字符串、节点数和整行大小的安全上限。

### 行为与约束

- 限制在进程日志对象中保存，所有日志名、VM 及重启后的 VM 共用。传 table 时仅覆盖列出的字段，未列出的字段保留当前值；空 table 不改变配置。传 nil 或省略参数清除此层限制覆盖，恢复[log] 配置段基线（缺少 [log] 段时为默认值）。
- 配置先读取并检查所有字段，再一次性替换；未知字段、非 integer 或越界值导致 LOG_ARGUMENT，原配置整体保持不变。选项使用原始 table 读取，不调用 __index 或其他元方法。
- 每条通过等级筛选的写入取得格式和限制的同一时刻快照，本条记录不会因另一线程更新限制而中途改变规则。对 table 的工作量限制在遍历阶段生效，达到上限即停止继续展开，不是先遍历整个对象后才裁剪结果。
- max_nodes 是一次写入的总值节点预算，字段值与全部 global 占位符展开共用，包括重复的全局占位符；表本身及其键、值都消耗节点。每个 table 另受 max_table_items 限制。节点、项数、深度、字符串和整行限制彼此独立，任一个达到上限都可提前停止展开并留下对应标记。

### 参数

#### options

##### 名称

options

##### 类型

table | nil

##### 必填

false

##### 默认值

nil：恢复[log] 配置段基线/默认值

##### 行为与约束

部分更新选项，只能包含下列字段。nil/省略清除运行时限制覆盖并恢复[log] 配置段基线；没有[log] 配置段基线时恢复内置默认；{} 不改变配置。

#### options.max_depth

##### 名称

options.max_depth

##### 类型

integer

##### 必填

false

##### 默认值

3

##### 行为与约束

允许展开的 table 层数，范围 0..16。根 table 是第 1 层；3 展开根及两层嵌套表，后续表显示 <depth-limit>。0 不展开任何 table。

#### options.max_table_items

##### 名称

options.max_table_items

##### 类型

integer

##### 必填

false

##### 默认值

64

##### 行为与约束

每个 table 最多展开的键值对数，范围 1..1024；有剩余项时显示 <item-limit>。不是整条日志的总表项数。

#### options.max_string_bytes

##### 名称

options.max_string_bytes

##### 类型

integer

##### 必填

false

##### 默认值

1024

##### 行为与约束

单个业务字符串的输入字节上限，范围 16..65536，作用于字段名、表中字符串键/值、字段字符串值及 global 字符串值；超过显示 <string-limit>。UTF-8 保留完整字符前缀，非法字节转义；限制转义前字节，不是输出字符数。

#### options.max_nodes

##### 名称

options.max_nodes

##### 类型

integer

##### 必填

false

##### 默认值

256

##### 行为与约束

一次写入中字段及所有 global 值共享的总值节点预算，范围 1..4096；用尽显示 <node-limit> 并停止继续遍历对象。

#### options.max_record_bytes

##### 名称

options.max_record_bytes

##### 类型

integer

##### 必填

false

##### 默认值

16384（16 KiB）

##### 行为与约束

整条物理日志的输出字节上限，包含结尾换行，范围 128..65536；超出使用 <truncated> 标记。转义后的字符串、系统元数据、模板文本都计入。

### 返回值

#### ok

##### 名称

ok

##### 类型

true

##### 行为与约束

全部指定字段已作为一次更新生效；不 yield。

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

options 不是 table/nil，含未知字段，或某一字段不是范围内的 Lua integer；抛 Lua 错误并保留全部原限制。

#### OUT_OF_MEMORY

##### 错误码/代码

OUT_OF_MEMORY

##### 行为与约束

原生配置/命名规则分配失败或有效日志名配置超过 1024 个，抛 Lua 错误；Lua 结果分配还可能抛内存错误。

### 限制与注意

- 只有 max_depth 允许 0，含义是隐藏全部 table 内容；其他字段不提供 0 或无限制模式。
- max_string_bytes 不限制系统上下文字符串与格式文本；这些内容仍受 max_record_bytes 总限制。小字符串预算可防止单个巨型业务字符串挤掉其后全部字段。
- 达到预算是正常的有界诊断输出，不会让日志调用失败；仍按 true/false/nil,error 区分写入、等级筛选与 I/O 失败。
- get_limits 返回有效配置的本 VM 快照；更改此快照不会替代 set_limits。
- 格式存在真正的 {fields} 占位符时，先渲染字段一次，再按格式中 global 占位符的出现顺序消耗剩余节点预算，即使 global 在输出文本中位于 {fields} 前面也是如此。重复 {fields} 复用已渲染文本，不再次遍历对象；重复 global 则再次计费。
- 格式没有真正的 {fields}（例如只有转义字面量 {{fields}}）时，仍检查字段参数配对及字段名，但不展开未输出的字段值，也不消耗其节点预算。
- 配置依次叠加内置默认、最近成功的[log] 配置段基线、运行时覆盖。configure 和旧 setter 写运行时覆盖；管理显式 reload 从全局缓存重新读取 [log] 并只替换基线；reset 清全部运行时覆盖。更改不写回文件。
- 配置先准备并验证整体候选，再原子切换配置世代；本条日志持有短期世代引用，格式、限制和输出目标不会混用。失败保留旧配置；预创建的目录及空文件不承诺删除。

### 具体示例

#### Lua兼容片段：降低表深度并限制单个对象

##### 标题

Lua兼容片段：降低表深度并限制单个对象

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local log = require "ws.log"
return {init=function()
    assert(log.set_limits({max_depth = 2, max_table_items = 32,
        max_string_bytes = 512, max_nodes = 128, max_record_bytes = 8192}))
    assert(log.info("", "user", {id = 42, profile = {
        level = 7, internal = {details = "hidden below depth 2"}
    }}))
    -- profile 可以展开，internal 显示 <depth-limit>。
end}
```

#### Lua兼容片段：部分更新、校验失败与恢复默认

##### 标题

Lua兼容片段：部分更新、校验失败与恢复默认

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local log = require "ws.log"
return {init=function()
    log.set_limits({max_depth = 1}) -- 其他限制保持当前值
    local before = log.get_limits()
    local ok = pcall(log.set_limits, {max_depth = 2, max_nodes = 0})
    assert(not ok and log.get_limits().max_depth == before.max_depth)
    log.set_limits(nil) -- 清运行时限制覆盖；缺少 [log] 段时 max_depth 回到 3
end}
```

### 源码溯源

- `src/log/log_controls.inc`；SHA-256 `3c1fe603e8b238dd28d1209e400b53344bdded190a5a2bba4bf741f2bdf29c51`；[实现归属](http://127.0.0.1:8770/p/ws/?node=log)。


---

## log.get_limits

实现状态：**implemented**；契约来源：`docs/api/data/log.json`，条目 `log-get-limits`。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

src/log/log_controls.inc

### 名称

log.get_limits

### 完整签名

log.get_limits() -> limits

### 分类

渲染限制

### 用途

取得当前进程日志渲染限制的一致快照。

### 行为与约束

- 在宿主日志对象中读取同一时刻的全部限制，返回新建的普通 Lua table。所有字段都给出有效值，包括没有通过 set_limits 显式设置的默认项。
- 结果由当前 VM 拥有，与宿主配置脱离；修改或保存返回表不会改变日志行为，也不跨 VM 共享该 table。读取不渲染日志对象、不读取格式中的 global 占位符、不检查文件输出是否可写。

### 参数



### 返回值

#### limits

##### 名称

limits

##### 类型

table

##### 行为与约束

本次读取创建的完整配置快照；不是 live 代理。

#### limits.max_depth

##### 名称

limits.max_depth

##### 类型

integer

##### 行为与约束

table 展开层数，0..16，默认 3；根 table 计第 1 层。

#### limits.max_table_items

##### 名称

limits.max_table_items

##### 类型

integer

##### 行为与约束

每个 table 的键值对展开上限，1..1024，默认 64。

#### limits.max_string_bytes

##### 名称

limits.max_string_bytes

##### 类型

integer

##### 行为与约束

单个业务字符串的输入字节上限，16..65536，默认 1024。

#### limits.max_nodes

##### 名称

limits.max_nodes

##### 类型

integer

##### 行为与约束

单次写入共享值节点预算，1..4096，默认 256。

#### limits.max_record_bytes

##### 名称

limits.max_record_bytes

##### 类型

integer

##### 行为与约束

含结尾换行的整行输出字节上限，128..65536，默认 16384。

### 失败方式

#### PREPARE_EFFECT_FORBIDDEN

##### 错误码/代码

PREPARE_EFFECT_FORBIDDEN

##### 行为与约束

业务源码加载/准备阶段禁止调用。可在 init、dispatch、运行中的普通协程及关闭阶段的 __close/__gc 诊断中使用；logger 必须仍存活。

#### Lua 内存错误

##### 错误码/代码

Lua 内存错误

##### 行为与约束

分配结果 table 或字段时可能抛 Lua 内存错误，不改变宿主限制。

### 限制与注意

- 不 yield；可用于诊断当前进程配置。该快照之后，其他 module 仍可通过 set_limits 修改后续日志规则。
- 返回值可以作为 set_limits 参数重新设置全部限制；仍会按当前参数范围完整校验。

### 具体示例

#### Lua兼容片段：查询配置，确认返回表独立

##### 标题

Lua兼容片段：查询配置，确认返回表独立

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local log = require "ws.log"
return {init=function()
    local limits = log.get_limits()
    assert(limits.max_depth >= 0 and limits.max_record_bytes >= 128)
    local current_depth = limits.max_depth
    limits.max_depth = 16
    assert(log.get_limits().max_depth == current_depth)
    assert(log.info("", "log_limits", log.get_limits()))
end}
```

### 源码溯源

- `src/log/log_controls.inc`；SHA-256 `3c1fe603e8b238dd28d1209e400b53344bdded190a5a2bba4bf741f2bdf29c51`；[实现归属](http://127.0.0.1:8770/p/ws/?node=log)。


